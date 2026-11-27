# Roadmap

No dates are promised. Each phase starts only when the previous phase's acceptance criteria are met and documented.

## M1 — Reliable beat sketch (complete)

- Four-channel, sixteen-step rack with velocity, mute, solo, gain, tempo, and loop.
- Native PipeWire playback using the shared `Engine` renderer.
- Deterministic 16-bit WAV export with explicit overwrite confirmation.
- Strict `.slb` v2 JSON, v1 migration, atomic saves, unknown-field preservation, recovery copy.
- Undo/redo, headless GUI smoke mode, CLI playback, 24 passing tests.
- Honest docs listing gaps and license provenance.

## M2 — Usability and reliability hardening (next)

- Periodic background autosave with visible timestamp and crash-safe recovery.
- Handle PipeWire device changes and show actionable status without dropping the UI.
- Allow choosing export sample rate and bit depth, with deterministic tests for each supported format.
- Add a portable desktop entry and source package; do not claim installer support until tested.
- Improve keyboard navigation, focus indicators, and screen-reader labels.
- Acceptance: recovery after simulated kill, device restart test, offscreen suite still green, manual GUI checklist recorded.

## M3 — Musical editing

- Multiple named patterns and a simple song/arrangement view.
- Piano roll for melodic channels; time signature and swing.
- User sample import with original or licensed samples only.
- Mixer buses, per-channel metering, and a small set of native effects.
- Acceptance: exported WAV matches live playback for each new feature; project format version bumped with migration tests.

## M4 — Extensibility

- MIDI input/output and external clock sync.
- LV2 hosting first (clear open-source licensing), then VST3 only after exact SDK/legal review.
- Plugin state persistence with strict unknown-state preservation.
- Acceptance: no proprietary SDK code committed, hosts tested with licensed open plugins, real-time callback remains allocation-free.

## M5 — FLP compatibility (research-gated)

- Read-only structural importer for explicitly supported FL versions.
- Fixture-based tests with legally usable, user-owned projects.
- Behavioral rendering comparison before any "compatible" wording.
- Limited export only after round-trip acceptance criteria in [FLP_RESEARCH.md](FLP_RESEARCH.md) are met.

## Non-goals

Feature parity with FL Studio, Windows binary execution, crack/license-bypass work, bundling proprietary assets, and public repo creation without user confirmation are not on the roadmap.
