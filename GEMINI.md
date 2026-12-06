# Ideam for Godot 4.7 (C++26 / MSVC / 6-Pack GDExtension)

## Governing Axioms
1. DOD First: Preserve 64-byte cache-line alignment (`alignas(64)`), contiguous SoA layouts, and single master arena ownership in `ideam_foundation` (`MemoryManagerDOD`).
2. KISS: Strip ceremony and keep hot paths lean.
3. DRY: Consolidate shared utilities instead of duplicating helpers across packs.

## Strict Context & Token Discipline (MANDATORY)
- NEVER scan or bulk-read `src/legacy/` (1,782 files) or `legacy_doc_classes/` (368 XML files). Only read the exact legacy source/XML file(s) needed for the current porting slice, using targeted path lookups or grep first and reading specific line ranges.
- Treat `src/legacy/` and `legacy_doc_classes/` as read-only reference inputs. Consult `legacy_doc_classes/<Class>.xml` for legacy Godot-facing APIs, properties, signals, and `DOD NOTE` design intent, but NEVER copy legacy XMLs verbatim into `src/<pack>/doc_classes/` (modernize types, descriptions, BBCode, and pack/class names to match the refactored code).
- NEVER read `godot-cpp/`, `src/external/`, `compile_commands.json`, or `docs/reference/doxygen/`.
- When tracing cross-pack dependencies, read headers (`.h`/`.hpp`) first; only open `.cpp` implementations when a header contract is insufficient.
- Keep edits scoped to the active milestone slice. Do not opportunistically refactor unrelated files.

## Milestone Tracking (MANDATORY)
- Active and upcoming milestone IDs (e.g., `B1.1`, `C2.3`, `D2.4`) are defined in `docs/REBUILD_TRACKER.md`.
- Whenever the user references a milestone ID (or asks to proceed with the next milestone), read `docs/REBUILD_TRACKER.md` FIRST to confirm its exact target pack, scope, cycle-break requirements, and deliverables before inspecting code or editing files.
- For milestones tagged `Arch-Heavy`, present a brief file-by-file plan and header/ABI contract before editing source files.
- After a milestone passes both `agy_build.ps1` and `check_docs_sync.py`, update its status in `docs/REBUILD_TRACKER.md` (and note any follow-ups or deferred items) as the final step of the slice.
- Whenever a milestone is completed, explicitly tell the user in the final handoff response what the next upcoming milestone on `docs/REBUILD_TRACKER.md` is (including its ID, title, target pack, and profile, e.g., `B3.1 — First-Class XR/MR/VR Substrate (ideam_foundation, Standard)`).
- In ambiguous conversion situations, reference already-converted files from completed milestones for architectural, DOD, and binding clarity.

## Build & Loop Guardrails (MANDATORY)
- Never run raw `scons` directly. Always build a single pack via:
  `powershell -ExecutionPolicy Bypass -File scripts/agy_build.ps1 -Pack <pack_name>`
- **Hard retry cap:** If a build fails, you may attempt **at most 2 fix cycles** (1 initial fix + 1 retry). If it still fails, STOP immediately, report the exact compiler error and your hypothesis, and wait for user direction.
- After editing Godot-exposed classes, run `python scripts/check_docs_sync.py --pack <pack_name>`.
