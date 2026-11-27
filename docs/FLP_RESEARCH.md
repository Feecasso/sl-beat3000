# FLP compatibility research plan

**Current status: no FLP import or export exists.** This document is a plan for future work, not a compatibility claim.

SL Beat3000 uses its own `.slb` JSON format. FLP support would be a separate, version-gated feature with its own fixtures and acceptance tests.

## Why FLP support is hard

Public research (PyFLP and Monad.FLParser) shows that FLP is a chunked binary format:

- `FLhd` header chunk, then `FLdt` data chunk.
- Data is a stream of events with numeric IDs grouped by function.
- Text encoding changed to UTF-16 in FL Studio 11.5.
- Many event payloads are version-specific, compressed, or not fully understood.
- Unknown events can carry settings that a partial importer would discard.
- Known edge cases exist, such as FL 21 playlist padding that depends on chunk size modulo 60.

A parser that reads only step data can produce a project that looks correct but loses channels, mixer settings, plugins, or arrangement data. That is unacceptable without explicit user consent.

## Proposed approach

### Phase 0 — legal and fixture baseline

- Use only public format documentation and user-owned project files supplied for testing.
- Never bundle FL Studio executables, installers, cracks, or proprietary samples.
- Record fixture sources, FL Studio version, and hashes in a private test-data manifest.
- Decide whether import is read-only, round-trip, or write-back; read-only is safer first.

### Phase 1 — read-only structural importer

- Parse `FLhd`/`FLdt` boundaries and event framing with strict bounds checks.
- Reject unknown or unsupported versions with a clear message instead of guessing.
- Decode only fields needed for channel/step/tempo display.
- Preserve unknown events verbatim in an `unsupported` section of `.slb` so saving does not erase them.
- Add fixture tests for empty projects, one-channel patterns, tempo changes, and UTF-16 names.

### Phase 2 — behavioral equivalence tests

- For each fixture, render the imported pattern with `Engine` and compare step timing/velocity against expected values verified from the source project.
- Test round-trip: import → export `.slb` → reopen → render → compare.
- Treat any unmapped event that affects sound as a blocker for calling the import "supported".

### Phase 3 — limited export

- Only write FLP files after round-trip tests pass for the supported feature subset.
- Keep a native `.slb` master; never overwrite an FLP without explicit confirmation.
- Display a visible warning listing features that may not survive export.

## Acceptance criteria before any compatibility claim

1. At least three independently sourced, legally usable fixtures per supported FL version.
2. Automated tests for every mapped event and for rejection of unmapped events.
3. No crash, hang, or silent data loss on malformed/truncated input.
4. Behavioral rendering comparison, not just successful parsing.
5. Documentation that names the exact supported versions and unsupported fields.

Until these criteria are met, documentation must say "inspired by the channel-rack workflow" rather than "compatible with FL Studio".
