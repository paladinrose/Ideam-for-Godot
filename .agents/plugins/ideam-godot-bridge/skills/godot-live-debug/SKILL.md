---
name: godot-live-debug
description: Live debugging workflow for Ideam for Godot 4.7 using the ideam-godot-bridge MCP server, godot_live.log, headless smoke checks, and legacy baseline comparisons. Use whenever investigating Godot runtime/editor bugs, GDExtension loading failures, UI/gizmo issues, or ClassDB binding mismatches.
---
# Godot Live Debugging Workflow

Use this workflow whenever debugging Ideam inside Godot 4.7.2:

## 1. Check Live Bridge & User Context First
1. Call `godot_status` and `godot_user_notes` to see whether the Editor (`:47777`) and/or Runtime (`:47778`) bridge is live and whether the user dropped a note or snapshot (`godot-project/.agent_tmp/user_snapshot.png` / `user_snapshot.json`).
2. Pull live errors via `godot_get_logs` (`target="editor"`, `target="runtime"`, or `target="file"` for `godot_live.log`).

## 2. Inspect Scene, ClassDB, Telemetry & Visuals
1. Inspect structure and properties with `godot_scene_tree`, `godot_selection`, and `godot_inspect_node`.
2. Verify C++ GDExtension bindings live via `godot_inspect_class` / `godot_list_classes` and check 6-pack load status + memory stats via `godot_ideam_telemetry`.
3. For gizmo, shader, or UI issues, capture a PNG via `godot_capture_viewport` and view it directly with `read_file`.
4. Respect the bridge's default **Read-Only** mode—only invoke `godot_editor_action` / `godot_runtime_action` when Interactive mode is enabled in Godot or the user asks.

## 3. Compare Against Legacy Baseline (Targeted Reads Only)
1. When migrated behavior, bindings, or initialization diverges from expected behavior, check `legacy_doc_classes/legacy_project_plugin_files/REBUILD_TRACKER.md` for documented cycle-breaks and migration notes.
2. Locate the exact pre-split file in `src/legacy/` or `legacy_doc_classes/` (never bulk-scan) and compare against `src/<pack>/`.

## 4. Rebuild & Re-Verify
1. Build the affected pack via `powershell -ExecutionPolicy Bypass -File scripts/agy_build.ps1 -Pack <pack_name>` (2-retry cap).
2. Run `python scripts/check_docs_sync.py --pack <pack_name>` if bindings changed.
3. Run `godot_headless_smoke_check` (or `powershell -ExecutionPolicy Bypass -File scripts/launch_godot.ps1 -Mode headless-check`) to confirm clean loading.
