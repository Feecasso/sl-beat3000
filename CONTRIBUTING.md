# Contributing

Discuss major changes before implementation, especially anything involving project formats, audio threading, FLP compatibility, or new dependencies.

## Rules

- Use original or appropriately licensed code and assets only.
- Do not submit proprietary binaries, installers, cracks, license bypasses, extracted Windows executables, samples, or private projects.
- Keep original application code GPL-3.0-or-later and preserve third-party license notices.
- Keep the audio callback allocation-free and do not add blocking calls or Qt operations to it.
- Never silently overwrite a user's project or WAV; confirmations are required.
- Document every new feature, its limitations, and its license implications.

## Before submitting

```sh
bin/build
bin/test
QT_QPA_PLATFORM=offscreen SLBEAT_NO_AUDIO=1 timeout 4 build/sl-beat3000
```

Add or update tests for behavior changes. If a claim cannot be verified, record it as a limitation in [docs/STATUS.md](docs/STATUS.md) or [docs/FEATURES.md](docs/FEATURES.md) rather than presenting it as a feature.
