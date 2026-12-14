# Ideam for Godot 4.7 (C++26 / MSVC / 6-Pack GDExtension)

## Governing Axioms
1. **DOD First:** Preserve 64-byte cache-line alignment (`alignas(64)`), contiguous SoA layouts, and single master arena ownership in `ideam_foundation` (`MemoryManagerDOD`).
2. **KISS:** Strip ceremony and keep hot paths lean.
3. **DRY:** Consolidate shared utilities instead of duplicating helpers across packs.

## Debugging Reference & Context Discipline (MANDATORY)
- **Legacy Baseline for Debugging:** Before the 6-DLL split, most of `src/legacy/` was tested and working in Godot. Treat `src/legacy/`, `legacy_doc_classes/`, and `legacy_doc_classes/legacy_project_plugin_files/REBUILD_TRACKER.md` as **primary read-only debugging references** to compare migrated behavior, bindings, initialization order, and documented cycle-breaks against the new 6-pack code.
- **Token Discipline:** NEVER bulk-scan or bulk-read `src/legacy/` or `legacy_doc_classes/`. Always locate exact file(s) via targeted path lookup or narrow search first, and read only the needed line ranges.
- NEVER read `godot-cpp/`, `src/external/`, `compile_commands.json`, or `docs/reference/doxygen/`.
- When tracing cross-pack dependencies, read headers (`.h`/`.hpp`) first; only open `.cpp` implementations when a header contract is insufficient.

## Build & Verification Guardrails (MANDATORY)
- Never run raw `scons` directly. Always build via:
  `powershell -ExecutionPolicy Bypass -File scripts/agy_build.ps1 -Pack <pack_name|all>`
- **Hard retry cap:** If a build fails, you may attempt **at most 2 fix cycles** (1 initial fix + 1 retry). If it still fails, STOP immediately, report the exact compiler error and your hypothesis, and wait for user direction.
- After editing Godot-exposed classes, run `python scripts/check_docs_sync.py --pack <pack_name>`.

## Live Godot Debugging & Agent Bridge
- Prefer live introspection via the `ideam-godot-bridge` MCP server (`godot_status`, `godot_get_logs`, `godot_scene_tree`, `godot_selection`, `godot_inspect_node`, `godot_capture_viewport`, `godot_user_notes`, `godot_ideam_telemetry`) or `godot_live.log` + `scripts/launch_godot.ps1 -Mode headless-check` over guessing from source alone.
- Respect the bridge's default **Read-Only** mode; only call interactive editor/runtime actions (`godot_editor_action` / `godot_runtime_action`) when the user has enabled `Allow Agent Actions (Interactive)` in Godot's Agent Bridge dock or explicitly asks.
