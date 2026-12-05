---
name: port-milestone
description: Port and verify a numbered rebuild milestone (e.g., B1.1, C2.3) from docs/REBUILD_TRACKER.md under the Ideam C++26 DOD rubric, build guardrails, and Godot 4.7 XML doc parity rules. Use when the user asks to start, continue, or port a milestone ID.
---
# Port Milestone Workflow

Follow this exact sequence whenever porting a milestone ID (for example, `B1.1` or `C1.2`):

## 1. Load Milestone Scope
1. Read `docs/REBUILD_TRACKER.md` and locate the requested milestone ID.
2. Confirm its **Target Pack**, **Profile** (`Standard` vs `Arch-Heavy`), **Scope**, and **Cycle Breaks**.
3. Check `.agents/rules/dag-and-legacy-map.md` for any cross-pack DAG or cycle-break constraints touching this slice.

## 2. Targeted Legacy Inspection (Token Discipline)
1. Never bulk-scan `src/legacy/` or `legacy_doc_classes/`. Use targeted path lookups or grep to find only the legacy headers (`.h`/`.hpp`) and matching `legacy_doc_classes/<Class>.xml` files belonging to this milestone.
2. Read legacy headers and matching `legacy_doc_classes/<Class>.xml` files first (to capture legacy Godot-facing APIs, properties, signals, and `DOD NOTE` design intent); open `.cpp` files only when implementation details or `_bind_methods()` bindings are needed.
3. If the milestone is tagged **`Arch-Heavy`**, stop after header inspection and present a concise file-by-file plan (new files, exported `IDEAM_<PACK>_API` interfaces, cycle breaks, and `#ifdef TOOLS_ENABLED` boundaries) for user approval before editing.
4. In ambiguous conversion situations, reference already-converted files from completed milestones (e.g., in `src/ideam_foundation/`) for architectural, DOD, and binding clarity.

## 3. Port Under the Rubric
1. Port pure C++26 DOD logic to `src/<pack>/core/<domain>/` (zero `godot_cpp` includes outside whitelisted `ideam_foundation` bridges) and Godot Nodes/Resources/UI to `src/<pack>/godot/<domain>/`.
2. Enforce `.agents/rules/porting_rubrik.md`:
   - `alignas(16)` / `alignas(64)` and `static_assert(std::is_trivially_copyable_v<T>)` / `sizeof` checks on hot PODs.
   - `IDEAM_<PACK>_API` exports on cross-DLL symbols; `#ifdef TOOLS_ENABLED` and `MODULE_INITIALIZATION_LEVEL_EDITOR` on editor-only code.
   - Doxygen docblocks (`@brief`, `@param`, `@return`, `@note`) on all public types and methods.
3. Wire per-domain registration in `src/<pack>/register_types.cpp` (and run `python scripts/generate_registries.py` if the milestone adds or moves task logics).
4. Create or update matching `src/<pack>/doc_classes/<Class>.xml` files per `.agents/rules/docs-and-xml-parity.md`. Use `legacy_doc_classes/<Class>.xml` as a reference, but rewrite cleanly—never copy verbatim (replace `Variant` stubs, boilerplate descriptions, Markdown backticks, and obsolete module/class names with exact refactored bindings and Godot 4.7 BBCode).

## 4. Build & Verify (Respect 2-Retry Cap)
1. Build the target pack via:
   `powershell -ExecutionPolicy Bypass -File scripts/agy_build.ps1 -Pack <pack_name>`
   - **Hard cap:** At most 2 fix cycles (1 initial fix + 1 retry). If the build still fails, stop immediately, report the exact compiler error and root-cause hypothesis, and wait for user direction.
2. Verify Godot XML doc parity via:
   `python scripts/check_docs_sync.py --pack <pack_name>`

## 5. Update Tracker & Hand Off
1. Mark the milestone `Complete` in `docs/REBUILD_TRACKER.md` and update the **Active Notes & Session Handoffs** line to point to the next milestone ID.
2. Summarize the files added/modified, build status, and doc-sync status in a concise handoff so the user can review `git diff`, commit, and `/clear` before the next slice.
