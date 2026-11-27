# SL Beat3000

SL Beat3000 is an early, genuinely native Linux beat workstation. It is inspired by the channel-rack workflow of FL Studio 12, but it is **not** FL Studio, does not include FL Studio code or assets, and does not open FLP projects.

The first milestone is deliberately narrow: a four-channel, sixteen-step drum machine with reliable PipeWire playback, deterministic 16-bit WAV export, a strict native project format, undo/redo, and an automated test suite.

The interface uses an original, classic FL-era channel-rack skin: grey brushed panels, raised beveled buttons, gain knobs, inset LCD-style tempo/loop readouts, a grouped 16-step grid, and yellow/green/red LEDs. It is a visual homage — an "older twin brother", not a copy — with no FL Studio artwork, fonts, branding, or code included.

> This is not suitable for irreplaceable work. Back up your projects. See [STATUS](docs/STATUS.md) and [FEATURES](docs/FEATURES.md) for exactly what is and is not implemented.

## Requirements

- Linux with PipeWire for playback
- C++20 compiler, `make`, `qmake6`
- Qt 6 Core, Gui, QML, Quick, Quick Controls 2, and Test development packages
- PipeWire development headers (`libpipewire-0.3`)
- libsndfile development headers (`sndfile`)

Verified on PipeWire 1.6.9, Qt 6.12.0, GCC 16.2.1, and libsndfile 1.2.2.

## Build, test, and run

```sh
bin/build
bin/test
build/sl-beat3000
```

`bin/test` builds and runs the QtTest suite offscreen. `bin/build` only builds the application.

### Install for this user

```sh
bin/build
bin/install-user
```

This copies the binary to `~/.local/bin`, installs a `SL Beat3000` desktop entry, and places the original SVG/PNG launcher icon in `~/.local/share/icons/hicolor`. Search for **SL Beat3000** in the Omarchy launcher. It does not touch system directories or other users.

For automated GUI checks where no audio device should be opened:

```sh
QT_QPA_PLATFORM=offscreen SLBEAT_NO_AUDIO=1 timeout 4 build/sl-beat3000
```

`SLBEAT_NO_AUDIO=1` keeps the transport and UI functional but silent.

A project can also be loaded and started from the command line for reproducible checks:

```sh
build/sl-beat3000 /path/to/project.slb --play
```

## Using the channel rack

- **Left-click** a step to toggle it.
- **Right-click** a step to cycle velocity (32 → 64 → 96 → 120 → 32).
- **Mouse wheel** over a step adjusts velocity by 8.
- **M / S** mute or solo a channel. The slider sets channel gain.
- **Space** starts or stops playback; **Restart** rewinds and plays.
- Tempo is 40–240 BPM; loop length is 1–4 bars; playback follows the loop length.
- **Export WAV…** renders 1–16 bars at 48 kHz, 16-bit stereo.

### Shortcuts

| Shortcut | Action |
|---|---|
| `Space` | Play / stop |
| `Ctrl+Z` | Undo |
| `Ctrl+Y`, `Ctrl+Shift+Z` | Redo |
| `Ctrl+S` | Save current project |
| `Ctrl+Shift+S` | Save as |
| `Ctrl+O` | Open |
| `Ctrl+E` | Export WAV |

### Projects and recovery

Projects use a native JSON format with extension `.slb` and version 2. Version 1 projects can be opened and are upgraded on the next save. Existing files are never overwritten without an explicit confirmation. Saving uses `QSaveFile` atomic replacement.

**Autosave** writes a recovery copy to the application's local data directory; on the next launch, a banner offers **Restore** or **Discard**. This is a manual recovery copy, not a periodic background autosave.

Unknown top-level JSON fields are retained on save, so a newer project does not silently lose data when opened by this version.

## Verification

The automated suite covers project validation/migration/atomic writes, engine determinism/mute/solo/velocity/tempo/looping, WAV validity/overwrite policy/engine equivalence, and backend editing/save/load/export/recovery. Latest run: **22/22 passed**.

Real PipeWire playback was verified by recording the sink monitor while a project played: the stream reached `streaming`, and the recording contained non-silence. The configured stream latency is `1024/48000` (about 21.3 ms); this is not a measured end-to-end round-trip latency.

Full details are in [STATUS](docs/STATUS.md).

## Documentation

- [Architecture](docs/ARCHITECTURE.md)
- [Feature matrix and gaps](docs/FEATURES.md)
- [Research sources and method](docs/RESEARCH.md)
- [FLP format research plan](docs/FLP_RESEARCH.md)
- [Dependencies and licenses](docs/DEPENDENCIES.md)
- [Roadmap](docs/ROADMAP.md)
- [Current status and verification](docs/STATUS.md)
- [Contributing](CONTRIBUTING.md)

## License

Original application code is licensed under [GPL-3.0-or-later](LICENSE). No FL Studio binaries, installer contents, crack material, samples, or proprietary assets are included or used at runtime. Third-party dependencies keep their own licenses; see [DEPENDENCIES](docs/DEPENDENCIES.md).
