# Research sources and method

This project is an original implementation. Research was used to choose native Linux audio technology and to understand what a future FLP importer would require. No FL Studio program, installer, crack, or extracted Windows binary was executed. No proprietary asset was copied into this repository.

## Method

1. Define a narrow, testable target: a four-channel step sequencer with deterministic playback and export.
2. Survey native audio APIs for low-latency output and offline rendering.
3. Use public format documentation to understand the scope of FLP compatibility, without claiming it.
4. Inspect a locally available FL Studio 12.3 installer only with static file/hash tools to record provenance; do not run it or unpack it.
5. Record every implemented feature with a test or a manual verification note, and list the rest as gaps.

## Native audio survey

| Component | Relevance | Outcome |
|---|---|---|
| PipeWire (`pw_stream`) | Native Linux audio server API on this machine; process callback can render directly into buffers | **Used** for playback. Mostly MIT; SPA parts are LGPL-2.1-or-later with exceptions. |
| libsndfile | Portable, well-defined WAV/WAV-like file writing and float↔PCM conversion | **Used** for 16-bit WAV export. LGPL-2.1-or-later. |
| Qt Multimedia | Easy prototype output | **Rejected** for the milestone: added a Qt Multimedia dependency, did not give direct PipeWire control, and early prototype output was not verified as reliable. |
| JACK client API | Mature low-latency Linux audio API | Not used. LGPL-2.1; would add a second audio server target rather than use the system default. |
| Lilv / LV2 | Plugin hosting | Not used. ISC-style license; plugin hosting is out of scope. |
| VST3 SDK | Plugin format | Not used. Current SDK is MIT, but the exact SDK tag and distribution terms would need legal review before integration. |
| Tracktion Engine / JUCE | Large DAW engine | Not used. GPLv3+/commercial and dual-licensed respectively; too broad and would not provide FL Studio compatibility. |

None of the surveyed engines is a drop-in DAW. Choosing a small in-house renderer keeps the audio path auditable and makes playback/export equivalence testable. The owner later confirmed this path after a foundation comparison; see [ADR-001](ADR-001-native-stack.md) and the public FL 12.1 workflow inventory in [FL12_PARITY.md](FL12_PARITY.md).

## FL Studio reference research

- PyFLP: <https://github.com/demberto/PyFLP> — unofficial FLP parser, GPL-3.0.
- PyFLP documentation: <https://pyflp.readthedocs.io/en/stable/> — format and event reference.
- Monad.FLParser: <https://github.com/monadgroup/FLParser> — acknowledged by PyFLP as prior reverse-engineering work.
- OpenRCT2: <https://github.com/OpenRCT2/OpenRCT2> — GPL-3.0 reimplementation studied as a model for behavior-first compatibility work, not as a code dependency.

Facts taken from public FLP research and **not** yet implemented here:

- FLP files are chunked: an `FLhd` header followed by an `FLdt` data stream.
- Data consists of events identified by numeric IDs; IDs are grouped by functional range (channel, pattern, mixer, arrangement, and so on).
- Strings are UTF-16 from FL Studio 11.5 onward.
- Many events are opaque, version-dependent, or still unknown, so partial parsers can silently lose information.
- One documented FL 21 playlist edge case adds 28 bytes when a chunk size is divisible by 60; this illustrates why byte-level compatibility needs version-specific fixtures.

These facts motivate the native `.slb` format: strict validation, explicit versions, and preservation of unknown fields. See [FLP_RESEARCH.md](FLP_RESEARCH.md) for a future compatibility plan.

## Static installer inventory

A locally available `flstudio_12.3.exe` was identified with static inspection only:

- Type: PE32 i386 Windows GUI executable, NSIS self-extracting installer stub.
- Size: 646,524,744 bytes.
- SHA-256: `3835d918f6a235b61a87919881f36cbe8df86c078607ed260dfc92043d5945c0`.
- Embedded manifest: Nullsoft Install System v2.46.

A separate `FL-Studio 12.3 Crack.reg` file was deliberately not read, executed, copied, or published. No extracted binary was executed. This inventory exists solely to document that no proprietary code became part of the application.

## License posture

- Original application code: GPL-3.0-or-later.
- No FL Studio code, samples, presets, or installer content are included.
- Dependency licenses are tracked in [DEPENDENCIES.md](DEPENDENCIES.md).
- Contributions must use original or appropriately licensed material; see [CONTRIBUTING.md](../CONTRIBUTING.md).
