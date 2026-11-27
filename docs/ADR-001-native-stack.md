# ADR-001: Keep the native C++20/Qt stack

- Status: accepted by the project owner on 2026-11-27.
- Context: the goal is a professional, open-source DAW with an FL Studio 12.1-like workflow, built clean-room from public documentation only.

## Decision

Continue developing the existing native C++20 + Qt 6/QML + PipeWire + libsndfile application. Do not adopt Tracktion Engine, JUCE, LMMS, Ardour, or LYNX SHARE as a replacement foundation.

## Reasons

- No new dependency or installation is required to keep building and testing on this machine.
- The current GPL-3.0-or-later posture is simple to audit. Tracktion Engine is GPLv3+/commercial and JUCE is AGPLv3+/commercial; either would need a license audit and could force relicensing or a commercial license for distribution.
- The audio path is small enough to audit end to end: one renderer serves live playback and offline export, and determinism is covered by automated tests.
- Clean-room behavior-level imitation does not require another project's code or project format.

## Alternatives considered

| Foundation | Strength | Why not adopted now |
|---|---|---|
| Tracktion Engine + JUCE | Mature timeline, clips, recording, automation, mixer, plugin hosting | Large new dependencies; GPLv3+/AGPLv3+ implications; user chose the native path |
| LMMS | Closest open-source pattern workflow, Qt-based | GPL-2.0 Qt-era codebase; no direct audio recording; adoption would import another project's architecture |
| Ardour | Excellent recording and mixer | Linear workflow, not a pattern/clip workstation like FL Studio |
| LYNX SHARE | Closest visible FL-12 layout | AGPL-3.0 and alpha quality |

## Consequences

- Advantages: full control over the model and renderer, no proprietary SDKs, straightforward license audit, no account/activation/cloud requirement.
- Costs: recording, automation clips, sample import/time stretch, native effects, and plugin hosting must be designed and implemented incrementally. Cross-platform audio backends (ASIO/WASAPI/CoreAudio/ALSA/JACK) remain future work.
- Revisit trigger: a tested vertical slice proves a large dependency is necessary, and the owner explicitly approves the install and the resulting license terms.

The public FL 12.1 workflow inventory used for prioritization is in [FL12_PARITY.md](FL12_PARITY.md).
