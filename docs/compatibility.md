# Compatibility policy and API stability

This document defines platform support guarantees, file format stability, and the procedure for changing the public API of b2d starting with v1.0.

## Supported platforms

b2d tests and supports these platforms:

| Platform | Minimum version | Graphics requirement | Packaging tool |
|---|---|---|---|
| Linux x86-64 and ARM64 | Modern glibc distribution | OpenGL 4.5 or OpenGL ES 3.1 | `tools/linux_bundle.py`, `B2D_PACK` |
| Windows x86-64 | Windows 10 or Windows 11 | OpenGL 4.5 | `tools/windows.py`, `tools/windows.ps1` |
| Android ARM64 | Android 9 for phones, Android 10 for VR headsets | OpenGL ES 3.1 | `tools/android.py` |
| WebAssembly | Modern browsers with WebGL2 | WebGL2 | `tools/web.py` |

## File format compatibility

b2d guarantees backward-compatible reading of binary formats across all minor and patch releases within the same major version.

- **Asset packs (`B2DPACK1`, `B2DW`).** Existing packs load without rebuilding after minor engine updates.
- **Structured saves (`B2DSAV01`).** Checksummed saves decode cleanly across minor releases. Games migrate their own fields with `SaveData.migrate_to`.
- **Replays (`B2DRPL01`, `B2DRPL02`).** Input-only replays and checkpoint replays remain readable across minor releases. Simulation determinism across engine releases is guaranteed within patch releases and verified with `Replay.verify_tick`.
- **Physics snapshots (`B2DPH2S1`, `BSP3`).** Snapshots are intended for live rollback, undo, and same-version checkpoints. Do not use raw physics snapshots as long-term save files across major physics engine upgrades.

## Semantic versioning

b2d follows semantic versioning `MAJOR.MINOR.PATCH` starting at `v1.0.0`.

- **PATCH (`1.0.x`).** Bug fixes, performance improvements, and documentation updates. No public signature changes.
- **MINOR (`1.x.0`).** New public functions, structs, enums, and optional struct fields with default values. Existing code compiles and runs without edits.
- **MAJOR (`x.0.0`).** Breaking API removals, renames, or semantic changes.

## Procedure for API changes

Every public API change follows these steps before release:

1. **Proposal.** Record the motivation, affected public symbols, and migration path in an issue or release note draft.
2. **Deprecation.** Keep the old symbol working for at least one minor release with a `/// Deprecated:` doc comment pointing to the replacement.
3. **Verification.** Regenerate `docs/api.md` with `python3 tools/api.py`, run `python3 tools/check_c.py`, run `python3 tools/check_docs.py`, and pass `python3 tools/release.py verify`.
4. **Release notes.** Document every new symbol, deprecation, and migration step in the GitHub release notes.
