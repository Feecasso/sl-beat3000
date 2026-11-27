# SL Beat3000

SL Beat3000 is an early but genuinely native Linux music workstation. It is inspired by the workflow of FL Studio 12.1, but it is **not** FL Studio, contains no FL Studio code or assets, and does not open FLP projects. It is developed clean-room from public documentation and released under GPL-3.0-or-later.

The current milestone adds a general song model: global rack channels shared by up to 32 named patterns, a piano roll, a pattern-clip playlist with Song/Pattern modes, a master/insert mixer with live meters, eight original synth voices, swing, pan, velocity, per-step probability, and editable automation clips. Playback and WAV export use the same deterministic, allocation-free renderer through native PipeWire.

Automation clips can target mixer volume/pan or channel gain/pan. The Playlist has a PATTERN/AUTO placement switch, a target selector, and a graph editor where clicking adds points, dragging changes time and value, right-click deletes, and the wheel nudges the value.

The interface is an original, clean-room FL-12-style workstation layout: custom FILE/EDIT/PAT/VIEW/OPTIONS/TOOLS/HELP menu strip, transport and pattern bar, four F-key workspaces, a filterable browser tree, compact Channel Rack and Piano Roll grids, a Playlist with timeline/clip tracks, and vertical mixer faders with live meters. All chrome is drawn from scratch; it is a workflow homage, not a copy.

> This is not suitable for irreplaceable work. Back up your projects. See [STATUS](docs/STATUS.md), [FEATURES](docs/FEATURES.md), and [FL12_PARITY](docs/FL12_PARITY.md) for exactly what is and is not implemented.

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

This copies the binary to `~/.local/bin`, installs a `SL Beat3000` desktop entry, and places the original SVG/PNG launcher icon in `~/.local/share/icons/hicolor`. It does not touch system directories or other users.

For automated GUI checks where no audio device should be opened:

```sh
QT_QPA_PLATFORM=offscreen SLBEAT_NO_AUDIO=1 timeout 4 build/sl-beat3000
```

`SLBEAT_NO_AUDIO=1` keeps the transport and UI functional but silent.

A project can also be loaded and started from the command line for reproducible checks:

```sh
build/sl-beat3000 /path/to/project.slb --play
```

## Workspaces and editing

| Workspace | What it does |
|---|---|
| Channel Rack (`F6`) | Toggle steps, set velocity, mute/solo, gain/pan knobs, add channels, choose pattern and swing |
| Piano Roll (`F7`) | Draw/move notes on the selected channel, wheel velocity, right-click/Shift-click erase, ghost notes from other channels |
| Playlist (`F5`) | Place pattern or automation clips on insert tracks; select/edit automation curves, extend or resize clips, switch to Song mode to hear clips |
| Mixer (`F9`) | Master and insert volume, pan, mute, solo, and live meters |

- **Left-click** a step or piano cell to toggle/place; **right-click** erases or cycles step velocity.
- **Mouse wheel** over a step/note adjusts velocity; over a playlist clip resizes it.
- In the Playlist, choose **PATTERN** or **AUTO**, then click an empty cell to place a clip. Click an automation clip to open its graph editor.
- In the automation graph: click empty space to add a point, drag a point to change time/value, right-click a point to delete it, and use the wheel to nudge the nearest value by 5%.
- **Space** plays/stops; **L** stops; **R** rewinds and plays.
- Tempo is 40–240 BPM; loop length is 1–16 bars; pattern swing is 0–60%.
- **Export WAV…** renders 1–16 bars at 48 kHz, 16-bit stereo, after overwrite confirmation.

### Shortcuts

| Shortcut | Action |
|---|---|
| `Space` / `L` / `R` | Play/stop · stop · rewind and play |
| `F5` / `F6` / `F7` / `F9` | Playlist · Channel Rack · Piano Roll · Mixer |
| `Ctrl+Z` | Undo |
| `Ctrl+Y`, `Ctrl+Shift+Z` | Redo |
| `Ctrl+S` | Save current project |
| `Ctrl+Shift+S` | Save as |
| `Ctrl+O` | Open |
| `Ctrl+E` | Export WAV |

### Projects and recovery

Projects use a strict native JSON format with extension `.slb`, currently version 4. Version 1 and 2 projects are migrated in memory and upgraded on the next save; version 3 projects without automation data are also migrated. Existing files are never overwritten without explicit confirmation; saves use `QSaveFile` atomic replacement. Unknown top-level and per-pattern fields are retained on save.

**Autosave** writes a recovery copy to the application's local data directory; on the next launch, a banner offers **Restore** or **Discard**. Restored work is treated as unsaved and cannot overwrite an unrelated project through Ctrl+S. This is a manual recovery copy, not periodic background autosave.

Documented capacities: 32 channels, 32 patterns, 64 steps, 512 notes per pattern, 512 playlist clips, 128 automation clips, 64 points per automation clip, 32 mixer tracks, 40 undo states, 8 MB project files.

## Verification

The automated suite covers persistence and migration (v1/v2/v3/v4), strict validation, atomic saves, engine determinism/mute/solo/velocity/tempo/looping/pattern switching/song clips/pan/mixer/automation, WAV validity and engine equivalence, backend editing/save/load/export/recovery, and QML automation-editor wiring. Latest run: **36 passed, 0 failed**.

Real PipeWire playback was verified by recording the sink monitor while a v4 project with an automation clip played: mean −23.0 dB, max −0.4 dB. A real Wayland window was mapped and screenshotted, but pixel layout was not visually inspected by this agent. Configured stream latency is `1024/48000` (about 21.3 ms); this is not a measured end-to-end round-trip latency.

Full details are in [STATUS](docs/STATUS.md).

## Documentation

- [Architecture](docs/ARCHITECTURE.md)
- [ADR-001: native stack decision](docs/ADR-001-native-stack.md)
- [FL 12.1 workflow parity checklist](docs/FL12_PARITY.md)
- [Feature matrix and gaps](docs/FEATURES.md)
- [Research sources and method](docs/RESEARCH.md)
- [FLP format research plan](docs/FLP_RESEARCH.md)
- [Dependencies and licenses](docs/DEPENDENCIES.md)
- [Roadmap](docs/ROADMAP.md)
- [Current status and verification](docs/STATUS.md)
- [Contributing](CONTRIBUTING.md)

## License

Original application code is licensed under [GPL-3.0-or-later](LICENSE). No FL Studio binaries, installer contents, crack material, samples, or proprietary assets are included or used at runtime. Third-party dependencies keep their own licenses; see [DEPENDENCIES](docs/DEPENDENCIES.md).
