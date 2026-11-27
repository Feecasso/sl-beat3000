# Architecture

SL Beat3000 is a small, explicitly layered native application. The goal is to keep composition state, audio rendering, device I/O, and UI concerns separate so that playback and export use exactly the same sound generator.

## Layers

```
QML UI (src/Main.qml)
        |
AppBackend (src/AppBackend.{h,cpp})       UI controller, history, persistence
        |                        \
Pattern (src/core/Pattern.*)     Project (src/core/Project.*)
        |                              atomic .slb JSON
Engine (src/audio/Engine.*)              deterministic renderer
        |                        \
PipeWireOutput                   WavExporter
(native stream)                  (libsndfile PCM16 WAV)
```

### `core/`

- `Pattern.h/.cpp` holds plain, copyable composition state: tempo, loop length, four channels, sixteen steps each, velocity, gain, mute/solo, names, and preserved unknown JSON fields.
- `Project.h/.cpp` implements the `.slb` JSON format. `parse()` is strict: wrong types, ranges, sizes, versions, or missing fields are rejected with a human-readable error. `writeAtomic()` writes through `QSaveFile` and honours an explicit overwrite policy.
- Version 1 (`steps` rows of booleans) is migrated in memory to version 2 (`channels` with step objects). Unknown top-level fields are preserved verbatim for a future version.

### `audio/`

- `Engine` is the shared renderer. It keeps an atomic mirror of the pattern so the audio thread never reads UI-owned memory. `render()` performs no allocation, locking, Qt calls, or file I/O.
- `PipeWireOutput` owns a native `pw_stream` and a `pw_thread_loop`. Its process callback asks `Engine` to fill interleaved stereo float buffers directly. Stream events are delivered on the PipeWire loop and reported to the UI through a Qt signal.
- `WavExporter` creates an independent `Engine`, renders the requested number of bars in 4096-frame chunks, and writes a 16-bit PCM WAV through libsndfile. Live playback and export therefore cannot drift because of different synthesis code.

### UI controller

`AppBackend` owns the authoritative `Pattern`, a single `Engine`, the PipeWire output, undo/redo stacks (100 states), file operations, recovery, and status text. QML binds to Qt properties and calls `Q_INVOKABLE` methods. Gain edits are coalesced within an 800 ms window so a slider drag does not fill the undo history.

## Audio path

1. UI edits update `Pattern` and call `Engine::applyPattern()`.
2. `Engine::applyPattern()` copies only atomic-compatible values into the engine mirror.
3. PipeWire's process callback calls `Engine::render(float*, frames)`.
4. When stopped, `render()` writes silence; the same call path still runs.

The configured PipeWire node latency is `1024/48000` (approximately 21.3 ms). No plugin hosting, MIDI, recording, effects, or mixer buses exist in this milestone.

## Persistence path

- Save: `AppBackend::save()` → `Project::writeAtomic()` → `QSaveFile` commit → update current path and clear dirty flag.
- Open: file size and JSON validation → version detection/migration → `AppBackend::applyPattern()`.
- Recovery: `autosaveNow()` writes `<AppLocalDataLocation>/autosave.slb` with overwrite allowed. On startup, a valid recovery file enables a Restore/Discard banner. Restoring removes the recovery file.

## Verification seams

- `SLBEAT_NO_AUDIO=1` skips opening a PipeWire stream while leaving the transport usable, enabling headless GUI smoke tests.
- A positional project argument plus `--play` loads and starts a project from the CLI for reproducible playback checks.
- `bin/test` builds a QtTest binary with the same `Engine`, `Project`, and `WavExporter` sources used by the app. One test compares decoded WAV samples with a direct `Engine::render()` output within PCM16 quantization tolerance.

Known design limits are listed in [FEATURES.md](FEATURES.md) and [STATUS.md](STATUS.md).
