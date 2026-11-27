# Roadmap

No dates are promised. Each phase starts only when the previous phase's acceptance criteria are met and documented. Progress is measured in tested milestones, not feature claims.

## Foundation decision

Keep the native C++20/Qt/PipeWire stack; see [ADR-001](ADR-001-native-stack.md). Priorities follow the public FL 12.1 workflow inventory in [FL12_PARITY.md](FL12_PARITY.md).

## M1 — Reliable beat sketch (complete)

- Four-channel, sixteen-step rack with velocity, mute, solo, gain, tempo, and loop.
- Native PipeWire playback and deterministic 16-bit WAV export.
- Strict `.slb` v2 JSON, v1 migration, atomic saves, unknown-field preservation, manual recovery copy.
- Undo/redo, headless GUI smoke mode, CLI playback, 24 passing tests.

## M2 — Native DAW core (complete)

- Generalized `Song`: 32 channels, 32 patterns, 4–64 steps, notes, playlist clips, master/insert mixer.
- Four switchable workspaces: Channel Rack, Piano Roll, Playlist, Mixer; later refined with an original FL-12-style shell (custom menu strip, transport bar, filterable browser, timeline, vertical faders).
- Eight deterministic synth voices, per-pattern swing, pan, note velocity/probability, Song/Pattern mode, live meters.
- `.slb` v3 with v1/v2 migration, strict validation, unknown-field preservation, recovery safety fixes.
- 30 passing tests; real PipeWire playback and real Wayland window verified; gap matrix published.

## M3 — Recording, automation, and audio material (in progress)

- **Complete:** automation clips linked to mixer volume/pan and channel gain/pan, with step-boundary interpolation in the live renderer and offline export, a Playlist placement mode, target selector, graph editor, `.slb` v4 serialization, and v3 migration.
- **Complete:** 36 passing tests include automation renderer, persistence/migration, backend curve editing, and QML editor wiring; real PipeWire playback was verified with a v4 automation project.
- Audio recording from a selected hardware input into playlist audio clips, with monitor and latency handling.
- MIDI note recording into the active pattern, plus metronome and precount.
- Sample import with original time-stretch/pitch-shift code; audio clips playable in the Playlist.
- Acceptance: every new path is covered by tests or documented manual verification; WAV export still matches live render; project version bumps include migration fixtures; no new proprietary assets.

## M4 — Effects, plugins, and ecosystem

- Native effects: EQ, filter, delay, reverb, compressor, with PDC and deterministic offline render parity.
- Settings dialog for audio/device/files/project options; browser improvements; plugin manager.
- LV2 hosting first (clear open-source licensing), then VST3 only after exact SDK/legal review and owner approval.
- Acceptance: no SDK code committed without license review; real-time callback stays allocation-free; plugins tested only with licensed open plugins.

## M5 — Performance and portability

- Performance mode with clip triggering, controller support, and saved per-project zones.
- Cross-platform audio backends: ALSA/JACK/PipeWire first, then WASAPI/CoreAudio/ASIO after a tested host abstraction.
- Detachable/dockable panel layout, zoom/snap tooling, accessibility and localization pass.
- Acceptance: manual checks recorded per platform; no regression in the Linux test suite.

## M6 — FLP compatibility (research-gated)

- Read-only structural importer for explicitly supported FL versions.
- Fixture-based tests with legally usable, user-owned projects.
- Behavioral rendering comparison before any "compatible" wording.
- Limited export only after the round-trip acceptance criteria in [FLP_RESEARCH.md](FLP_RESEARCH.md) are met.

## Non-goals

Running Windows binaries, crack/license-bypass work, bundling proprietary assets, accounts/subscriptions/activation/cloud requirements, and artificial feature locks are not on the roadmap.
