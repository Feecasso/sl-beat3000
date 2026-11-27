# Feature matrix and gaps

This project is an original, clean-room workstation inspired by FL Studio 12.1's workflow. The table describes **this implementation only**; it is not a compatibility claim. See [FL12_PARITY.md](FL12_PARITY.md) for the behavior-level comparison and [STATUS.md](STATUS.md) for verification evidence.

## Implemented

| Area | What works |
|---|---|
| Channel rack | Up to 32 named channels; M/S, gain, pan, instrument type, mixer routing; `+ CHANNEL` adds a channel and insert as needed |
| Step sequencer | 4–64 steps per pattern in four-step groups; left-click toggles, right-click/wheel cycles velocity 1–127; live playhead |
| Piano roll | Place notes on 36 visible pitches, move pitch, place/erase with left/right/Shift click, wheel velocity, ghost notes from other channels, 18–40 px zoom, note length via API/tests |
| Patterns | Up to 32 named patterns; add, duplicate, select; per-pattern step count and swing 0–60% |
| Sound sources | Eight original deterministic synth voices: kick, snare, closed/open hat, subtractive, FM, additive, bass |
| Playlist | Up to 512 pattern or automation clips across 256 bars and insert tracks; place, extend, resize, mute, remove; bar zoom; pattern/Song mode switching |
| Automation | Up to 128 clips with 64 ordered points each; targets mixer volume/pan and channel gain/pan; interpolated at step boundaries by the real-time renderer and offline export; target selector, graph editor with add/drag/delete/nudge, flat-curve helper |
| Mixer | Master plus up to 31 inserts; vertical faders, pan, mute, solo, live float meters, renameable strip names; per-channel routing |
| Transport | Play/stop/restart, 40–240 BPM, 1–16 bar loop, space/L/R shortcuts |
| Audio output | Native PipeWire stereo stream at 48 kHz; same renderer drives playback and export |
| Export | 1–16 bars, 48 kHz 16-bit stereo WAV, explicit overwrite confirmation |
| Projects | `.slb` JSON v4, strict validation, v1/v2/v3 migration, atomic saves, unknown top-level and per-pattern field preservation |
| Safety | 8 MB project size cap; no silent overwrite; recovery file cannot overwrite an unrelated project |
| Recovery | Manual autosave copy with Restore/Discard banner on next launch |
| Editing history | Undo/redo with 40 states; gain-knob drag coalescing |
| Interface | Original clean-room FL-12-style shell: custom menu strip, transport/pattern bar, F5/F6/F7/F9 workspace tabs, filterable browser, compact rack, piano-roll ruler/zoom, playlist timeline/track headers, mixer faders, LED status readouts |
| Verification seams | QtTest suite (36 checks), headless GUI smoke mode, QML automation-editor wiring test, CLI project load and `--play` |

## Documented caps

These are deliberate fixed capacities that keep the real-time renderer allocation-free; they are not claimed as unlimited:

- 32 channels, 32 patterns, 64 steps per pattern, 512 notes per pattern.
- 512 playlist clips, 128 automation clips, 64 points per automation clip, 256 playlist bars.
- 32 mixer tracks, 8 reserved FX slots per track.
- 40 undo states, 8 MB project files, 1–16 bar exports.

## Deliberately not implemented

| Area | Gap |
|---|---|
| FL compatibility | No FLP import/export, plugin bridge, or pattern conversion; the UI is an original homage, not pixel-identical |
| Recording | No audio, MIDI, automation, or performance recording; no metronome or precount |
| Automation depth | No LFO/multiply modes, right-click "create clip from control", last-tweaked parameter, or MIDI learn; targets are limited to mixer volume/pan and channel gain/pan |
| Audio clips | Audio clip type is serializable but sample import, time stretch, pitch shift, and playback are absent |
| Effects and plugins | Reserved FX slots have no DSP; no VST, LV2, CLAP, AU, or VST2 hosting or plugin manager |
| MIDI | No MIDI input/output or external sync |
| Mixer depth | No sends, sidechains, PDC, grouping, FX chains, hardware I/O, or per-track effects |
| Editing | No drag/drop, copy/paste, slicing, selection tools, quantize, note probability UI, snap menu, or note-resize UI; zoom is limited to piano-roll cell width and playlist bars |
| Window system | One resizable window with workspaces; no detachable, dockable, or snapping panels |
| Settings | No settings dialog; sample rate is fixed at 48 kHz; no device switching or measured latency |
| Persistence | Manual autosave only; no periodic background autosave, templates, or crash reporter |
| UX/distribution | No localization, advanced accessibility, theme editor, or installer package |

## What "deterministic" means here

- Rendering the same `Song` twice produces identical float samples.
- WAV export uses the same `Engine` code, voice functions, step timing, and automation interpolation as live playback; a test compares decoded WAV samples against a direct `Engine::render()` within PCM16 quantization tolerance.
- Tempo changes take effect at the next render block and do not preserve musical phase across a live change.
- Automation values are refreshed at timeline step boundaries. Parameter changes between steps are not sample-interpolated.

## License and provenance

Original application code is GPL-3.0-or-later. No FL Studio code, binaries, installer contents, samples, presets, or artwork are included. See [DEPENDENCIES.md](DEPENDENCIES.md), [RESEARCH.md](RESEARCH.md), and [ADR-001](ADR-001-native-stack.md).
