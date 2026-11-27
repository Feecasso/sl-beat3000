# Feature matrix and gaps

This project is inspired by FL Studio 12's channel-rack workflow. The table describes **this implementation only**; it is not a compatibility claim and is not based on executing FL Studio.

## Implemented in the first milestone

| Area | What works |
|---|---|
| Channel rack | Four channels (Kick, Snare, Closed hat, Open hat), 16 steps in four-step groups |
| Look and feel | Original classic FL-era grey/beveled channel-rack UI with gain knobs, LCD-style readouts, and grouped step pads |
| Step editing | Toggle steps; per-step velocity 1–127 via right-click or wheel |
| Channel controls | Mute, solo, 0–1 gain slider |
| Transport | Play/stop, restart, 40–240 BPM tempo, 1–4 bar loop, live playhead highlight |
| Audio output | Native PipeWire stereo stream at 48 kHz; no Qt Multimedia |
| Sound source | Original deterministic synthesized voices; no samples or external assets |
| Export | 1–16 bars, 48 kHz, 16-bit stereo WAV, explicit overwrite confirmation |
| Projects | Native `.slb` JSON v2, strict validation, v1 migration, atomic saves |
| Safety | Unknown top-level fields preserved; 4 MB project size cap; no silent overwrite |
| Recovery | Manual autosave copy with Restore/Discard prompt on next launch |
| Editing history | Undo/redo, 100 states, gain-drag coalescing |
| Automation | QtTest suite; headless GUI smoke mode; CLI project load and `--play` |

## Deliberately not implemented

| Area | Gap |
|---|---|
| FL Studio compatibility | No FLP import/export, no plugin bridge, no pattern conversion; the UI is an original visual homage, not pixel-identical to FL Studio |
| Arrangement | No playlist, no multiple patterns, no song sections, no clip automation |
| Editing | No piano roll, no note input, no sample import, no time signature or swing |
| Audio | No recording, monitoring, effect chains, sends, mixer buses, or metering beyond the playhead |
| Plugins | No VST, LV2, JACK client, CLAP, or instrument hosting |
| MIDI | No MIDI input/output or external sync |
| Persistence | No periodic background autosave, no project templates, no cloud sync |
| Devices | No sample-rate selection in the UI, no device switching, no measured latency reporting |
| UX | No localization, limited accessibility, no theme editor, no crash reporter |
| Distribution | No packaged installer or desktop entry yet; build from source |

## What "deterministic" means here

- Rendering the same `Pattern` twice produces identical float samples.
- WAV export uses the same `Engine` code and step timing as live playback; a test compares decoded WAV samples against a direct engine render within PCM16 quantization tolerance.
- Tempo changes take effect at the next render block; this does not preserve musical phase across a live tempo change.

## Non-goals for this milestone

Feature parity with FL Studio, opening proprietary project files, using unlicensed sounds, and running Windows binaries are explicitly out of scope. See [FLP_RESEARCH.md](FLP_RESEARCH.md) for how compatibility could be approached safely in the future.
