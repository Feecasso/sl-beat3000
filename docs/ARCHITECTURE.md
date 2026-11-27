# Architecture

SL Beat3000 is a layered native application. Composition state, audio rendering, device I/O, and UI concerns stay separate so playback and export use exactly the same sound generator.

## Layers

```
QML UI (src/Main.qml — rack, piano roll, playlist + automation, mixer)
        |
AppBackend (src/AppBackend.{h,cpp})       UI controller, history, persistence
        |                        \
Song (src/core/Pattern.*)        Project (src/core/Project.*)
        |                              atomic .slb JSON v4
Engine (src/audio/Engine.*)              deterministic renderer
        |                        \
PipeWireOutput                   WavExporter
(native stream)                  (libsndfile PCM16 WAV)
```

## `core/`

- `Pattern.h/.cpp` actually holds a whole `Song`: global rack channels, named patterns with notes, playlist clips, automation curves, and mixer tracks. The old `Pattern` name remains as a type alias for source compatibility. Caps are explicit: 32 channels, 32 patterns, 64 steps per pattern, 512 notes per pattern, 512 playlist clips, 128 automation clips, 64 points per clip, 32 mixer tracks, 8 reserved FX slots per track.
- `Note` covers both step-sequencer rows and piano-roll events: channel, step start, step length, MIDI pitch, velocity, and probability. Steps are notes with length 1 at the channel's base pitch, so the two editors edit the same data.
- `PlaylistClip` supports pattern, audio, and automation clip types. Automation clips carry a target type/index and an ordered fixed-size array of step/value points; audio clips remain serialization-only.
- `validSong()` is the single validation gate used by both the parser and the backend. It checks automation target ranges, point count, and that points are ordered and inside the clip length.
- `Project.h/.cpp` implements strict `.slb` JSON v4. Version 1 (`steps` booleans) and version 2 (channels with step objects) are migrated in memory to notes; version 3 clips without automation fields migrate to safe defaults. Unknown top-level and per-pattern fields are preserved. `writeAtomic()` uses `QSaveFile` and an explicit overwrite policy.

## `audio/`

- `Engine` mirrors the song into atomic-only arrays so the audio thread never reads UI-owned memory. `render()` performs no allocation, locking, Qt calls, or file I/O. Automation clips are mirrored into separate atomic arrays (type, target, range, and points); at each timeline step, render-time working copies of channel/mixer parameters are refreshed from the base values plus active curves.
- The same `render()` fills live PipeWire buffers and offline export chunks. It resolves which patterns are active per timeline step (active pattern in Pattern mode, pattern clips in Song mode), applies swing, note probability, eight original synth engines, channel gain/pan/mute/solo, master/insert mixer volume/pan/mute/solo, and interpolated automation at step boundaries.
- Voices are deterministic functions of pitch, age, velocity, and sample rate: kick, snare, closed/open hat, subtractive, FM, additive, and bass. There are no samples or imported sounds.
- `PipeWireOutput` owns a native `pw_stream` and `pw_thread_loop`; stream events reach the UI via Qt signals.
- `WavExporter` builds an independent `Engine`, renders the requested bars in 4096-frame chunks, and writes 48 kHz 16-bit stereo WAV through libsndfile.

## UI controller

`AppBackend` owns the authoritative `Song`, one `Engine`, the PipeWire output, 40-state undo/redo stacks, project/recovery I/O, and QML-facing properties and invokables. Gain knob drags are coalesced within an 800 ms window. Automation invokables add, edit, retarget, move, and delete clips and points with the same validation as persistence. QML binds to `changed()`, `playheadChanged()`, `statusChanged()`, and meter updates; it never mutates the model directly. The Playlist contains a PATTERN/AUTO placement switch, a target selector, and a Canvas-based graph editor that calls these invokables.

## Audio path

1. UI edits update `Song` and call `Engine::applySong()`.
2. `applySong()` copies only atomic-compatible values into the engine mirror.
3. PipeWire's process callback calls `Engine::render(float*, frames)`.
4. When stopped, `render()` still writes silence, so device continuity is preserved.

The configured PipeWire node latency is `1024/48000` (about 21.3 ms). This is a configuration value, not a measured round-trip latency.

## Persistence path

- Save: `AppBackend::save()` → `Project::writeAtomic()` → `QSaveFile` commit → update current path, clear dirty flag, remove recovery copy.
- Open: size/JSON validation → version detection/migration → `applySong()` → clear recovery copy.
- Recovery: `autosaveNow()` writes `<AppLocalDataLocation>/autosave.slb`; a valid file enables a Restore/Discard banner on the next launch. Restoring clears the current path so Ctrl+S cannot overwrite an unrelated project.

## Verification seams

- `SLBEAT_NO_AUDIO=1` skips opening a PipeWire stream while keeping the transport usable, enabling headless GUI smoke tests.
- A positional project argument plus `--play` loads and starts a project from the CLI for reproducible playback checks.
- `bin/test` builds QtTest against the same `Engine`, `Project`, and `WavExporter` sources as the app, including a decoded-WAV vs direct-engine comparison and a QML test that loads `Main.qml`, selects an automation clip, and checks that the graph editor becomes visible with a valid canvas.

Known limits are in [FEATURES.md](FEATURES.md), [FL12_PARITY.md](FL12_PARITY.md), and [STATUS.md](STATUS.md). The decision to keep this in-house stack instead of adopting a large DAW engine is recorded in [ADR-001](ADR-001-native-stack.md).
