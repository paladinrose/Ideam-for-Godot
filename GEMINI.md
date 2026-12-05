# Ideam for Godot 4.7 (C++26 / MSVC / 6-Pack GDExtension)

## Governing Axioms
1. DOD First: Preserve 64-byte cache-line alignment (`alignas(64)`), contiguous SoA layouts, and single master arena ownership in `ideam_foundation` (`MemoryManagerDOD`).
2. KISS: Strip ceremony and keep hot paths lean.
3. DRY: Consolidate shared utilities instead of duplicating helpers across packs.

## Strict Context & Token Discipline (MANDATORY)
- NEVER scan or bulk-read `src/legacy/` (2,072 files). Only read the exact legacy file(s) needed for the current porting slice, using targeted search/grep first and reading specific line ranges.
- NEVER read `godot-cpp/`, `src/external/`, `compile_commands.json`, or `docs/reference/doxygen/`.
- When tracing cross-pack dependencies, read headers (`.h`/`.hpp`) first; only open `.cpp` implementations when a header contract is insufficient.
- Keep edits scoped to the active milestone slice. Do not opportunistically refactor unrelated files.

## Build & Loop Guardrails (MANDATORY)
- Never run raw `scons` directly. Always build a single pack via:
  `powershell -ExecutionPolicy Bypass -File scripts/agy_build.ps1 -Pack <pack_name>`
- **Hard retry cap:** If a build fails, you may attempt **at most 2 fix cycles** (1 initial fix + 1 retry). If it still fails, STOP immediately, report the exact compiler error and your hypothesis, and wait for user direction.
- After editing Godot-exposed classes, run `python scripts/check_docs_sync.py --pack <pack_name>`.