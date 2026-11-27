# Dependencies and licenses

This repository vendors no third-party source code and includes no third-party audio, image, or project assets. Dependencies are linked from the system installation.

All original application code is GPL-3.0-or-later. Dependency licenses remain those of their authors; this table is an inventory, not legal advice.

| Dependency | Used for | License reported by the verified Arch packages | Notes |
|---|---|---|---|
| Qt 6 Core / Gui / QML / Quick / Quick Controls 2 / Test | UI, QML engine, file dialogs, JSON, atomic save, tests | GPL-3.0-only, LGPL-3.0-only, LicenseRef-Qt-Commercial, Qt-GPL-exception-1.0 | Verified with `qt6-base` and `qt6-declarative` 6.12.0. Only system Qt is linked; no Qt code is copied here. |
| PipeWire 1.6.9 (`libpipewire-0.3`) | Native audio stream and process callback | MIT, LGPL-2.1-or-later | SPA helper libraries have their own LGPL exceptions; consult the installed package texts for exact terms. |
| libsndfile 1.2.2 | WAV writing/reading and float↔PCM16 conversion | LGPL-2.1-or-later | Used only at the offline export boundary, not in the real-time callback. |
| GCC 16.2.1 (build toolchain) | Compiling C++20 sources | GPL-3.0-or-later with GCC Runtime Library Exception 3.1; GFDL-1.3-or-later for manuals | Build-time dependency; resulting binary links the runtime under the exception. |
| `make`, `qmake6` | Build/test orchestration | Various (toolchain/Qt) | Build-time dependencies only. |

## Component survey (not linked)

The following were evaluated during research but are **not** dependencies and no code from them is included:

- Qt Multimedia — rejected for the first milestone.
- JACK client API — LGPL-2.1; not used.
- Lilv/LV2 — ISC-style; not used.
- VST3 SDK — MIT in current releases, but an exact tag/license review would be required before use.
- Tracktion Engine — GPLv3+/commercial; not used.
- JUCE — dual licensed; not used.
- PyFLP — GPL-3.0 public FLP research reference; not copied or linked.
- OpenRCT2 — GPL-3.0 reimplementation model; not copied or linked.

## Redistribution checklist

Before distributing a binary, verify the exact Qt license option you are relying on, include required license notices for Qt, PipeWire, and libsndfile, provide the GPL source offer for this application, and do not bundle proprietary material. See [RESEARCH.md](RESEARCH.md) for provenance notes.
