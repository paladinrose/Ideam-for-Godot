@tool
extends EditorPlugin

const AUTOLOAD_NAME := "IdeamAgentRuntimeHook"
const AUTOLOAD_PATH := "res://addons/ideam_agent_bridge/runtime_agent_hook.gd"
const DEFAULT_EDITOR_PORT := 47777
const DEFAULT_RUNTIME_PORT := 47778

var _logger: IdeamAgentBridgeLogger
var _protocol: IdeamAgentBridgeProtocol
var _dock: IdeamAgentBridgeDock
var _allow_actions: bool = false
var _editor_port: int = DEFAULT_EDITOR_PORT
var _runtime_port: int = DEFAULT_RUNTIME_PORT
var _status_accum: float = 0.0


func _enter_tree() -> void:
	if not ProjectSettings.has_setting("autoload/" + AUTOLOAD_NAME):
		add_autoload_singleton(AUTOLOAD_NAME, AUTOLOAD_PATH)

	_editor_port = _env_port("IDEAM_AGENT_BRIDGE_PORT", DEFAULT_EDITOR_PORT)
	_runtime_port = _env_port("IDEAM_AGENT_RUNTIME_PORT", DEFAULT_RUNTIME_PORT)

	_allow_actions = false
	IdeamAgentBridgeProtocol.write_bridge_state({"allow_actions": false})

	_logger = IdeamAgentBridgeLogger.new()
	OS.add_logger(_logger)

	_protocol = IdeamAgentBridgeProtocol.new()
	var err := _protocol.start(_editor_port, _dispatch_request)

	_dock = IdeamAgentBridgeDock.new()
	_dock.allow_actions_changed.connect(_on_allow_actions_changed)
	_dock.snapshot_requested.connect(_on_snapshot_requested)
	_dock.clear_logs_requested.connect(_on_clear_logs_requested)
	_dock.note_submitted.connect(_on_note_submitted)
	add_control_to_bottom_panel(_dock, "Agent Bridge")

	_dock.set_editor_status(err == OK, _editor_port)
	_dock.set_runtime_status(false, _runtime_port, false)
	_dock.set_allow_actions(false)
	_dock.log_activity("Initialized in READ-ONLY mode on 127.0.0.1:%d (err=%d)" % [_editor_port, err])


func _exit_tree() -> void:
	_persist_session_logs("editor_exit")
	if _protocol != null:
		_protocol.stop()
		_protocol = null
	if _logger != null:
		OS.remove_logger(_logger)
		_logger = null
	if _dock != null:
		remove_control_from_bottom_panel(_dock)
		_dock.queue_free()
		_dock = null


func _process(delta: float) -> void:
	if _protocol != null:
		_protocol.poll()

	_status_accum += delta
	if _status_accum >= 1.0:
		_status_accum = 0.0
		if _dock != null:
			if _logger != null:
				_dock.set_error_count(_logger.get_error_count(), _logger.get_total_error_count())
			var playing := EditorInterface.is_playing_scene()
			_dock.set_runtime_status(playing, _runtime_port, false)


func _env_port(var_name: String, fallback: int) -> int:
	var raw := OS.get_environment(var_name).strip_edges()
	if raw.is_valid_int():
		var p := raw.to_int()
		if p > 0 and p <= 65535:
			return p
	return fallback


func _on_allow_actions_changed(allowed: bool) -> void:
	_allow_actions = allowed
	IdeamAgentBridgeProtocol.write_bridge_state({"allow_actions": allowed})


func _on_clear_logs_requested() -> void:
	if _logger != null:
		_logger.clear()
	if _dock != null:
		_dock.set_error_count(0)
		_dock.log_activity("Cleared live error buffer.")


func _persist_session_logs(reason: String) -> void:
	if _logger == null:
		return
	IdeamAgentBridgeProtocol.write_last_session_logs({
		"timestamp_iso": Time.get_datetime_string_from_system(false, true),
		"reason": reason,
		"error_count": _logger.get_error_count(),
		"total_error_count": _logger.get_total_error_count(),
		"entries": _logger.get_entries(0, 200, false),
	})


func _on_note_submitted(note_text: String) -> void:
	var scene_root := EditorInterface.get_edited_scene_root()
	var scene_path := scene_root.scene_file_path if scene_root != null else ""
	var sel_paths: Array[String] = []
	for n in EditorInterface.get_selection().get_selected_nodes():
		sel_paths.append("%s (%s)" % [str(n.get_path()), n.get_class()])

	IdeamAgentBridgeProtocol.append_user_note(note_text, {
		"scene_path": scene_path,
		"selected_nodes": sel_paths,
		"error_count": _logger.get_error_count() if _logger != null else 0,
	})
	_persist_session_logs("note_submitted")
	if _dock != null:
		_dock.log_activity("Saved note for Gemini: \"%s\"" % note_text)


func _on_snapshot_requested() -> void:
	var img_result := _capture_viewport({"view": "3d", "filename": "user_snapshot.png"})
	var scene_root := EditorInterface.get_edited_scene_root()
	var snap := {
		"timestamp_iso": Time.get_datetime_string_from_system(false, true),
		"scene_path": scene_root.scene_file_path if scene_root != null else "",
		"selection": _get_selection_list(),
		"recent_logs": _logger.get_entries(0, 40, false) if _logger != null else {},
		"telemetry": IdeamAgentBridgeProtocol.collect_ideam_telemetry(scene_root),
		"screenshot": img_result,
	}
	IdeamAgentBridgeProtocol.ensure_scratch_dir()
	var f := FileAccess.open(IdeamAgentBridgeProtocol.SNAPSHOT_FILE_RES, FileAccess.WRITE)
	if f != null:
		f.store_string(JSON.stringify(snap, "\t"))
		f.close()
	if _dock != null:
		_dock.log_activity("Captured snapshot -> .agent_tmp/user_snapshot.json (+ PNG)")


func _dispatch_request(method: String, params: Dictionary) -> Variant:
	if _dock != null and method != "ping":
		_dock.log_activity("Query: %s" % method)

	match method:
		"ping":
			var root := EditorInterface.get_edited_scene_root()
			return {
				"role": "editor",
				"godot_version": Engine.get_version_info().get("string", ""),
				"allow_actions": _allow_actions,
				"playing_scene": EditorInterface.is_playing_scene(),
				"edited_scene_path": root.scene_file_path if root != null else "",
				"error_count": _logger.get_error_count() if _logger != null else 0,
			}
		"get_logs":
			var since_seq := int(params.get("since_seq", 0))
			var limit := int(params.get("limit", 100))
			var only_errors := bool(params.get("only_errors", false))
			return _logger.get_entries(since_seq, limit, only_errors) if _logger != null else {"entries": [], "last_seq": 0, "error_count": 0}
		"clear_logs":
			_on_clear_logs_requested()
			return {"cleared": true}
		"get_scene_tree":
			var root := _resolve_root(str(params.get("root_path", "")))
			if root == null:
				return {"open_scene": false, "tree": {}}
			var max_depth := int(params.get("max_depth", 6))
			var cls_filter := str(params.get("class_filter", ""))
			var name_filter := str(params.get("name_filter", ""))
			return {
				"open_scene": true,
				"scene_path": root.scene_file_path,
				"tree": IdeamAgentBridgeProtocol.dump_scene_tree(root, max_depth, cls_filter, name_filter),
			}
		"get_selection":
			return {"selected": _get_selection_list()}
		"inspect_node":
			var node_path := str(params.get("node_path", ""))
			var target := _resolve_node(node_path)
			if target == null:
				return {"error": {"code": -32602, "message": "Node not found in edited scene: %s" % node_path}}
			return IdeamAgentBridgeProtocol.inspect_node(
				target,
				bool(params.get("include_signals", true)),
				bool(params.get("include_methods", false))
			)
		"inspect_class":
			return IdeamAgentBridgeProtocol.inspect_class(str(params.get("class_name", "")))
		"list_classes":
			return {
				"classes": IdeamAgentBridgeProtocol.list_classes(
					str(params.get("prefix", "")),
					str(params.get("contains", "")),
					str(params.get("base_class", "")),
					int(params.get("limit", 200))
				)
			}
		"get_ideam_telemetry":
			return IdeamAgentBridgeProtocol.collect_ideam_telemetry(EditorInterface.get_edited_scene_root())
		"capture_viewport":
			return _capture_viewport(params)
		"get_user_notes":
			var notes := IdeamAgentBridgeProtocol.read_user_notes(int(params.get("limit", 25)))
			if bool(params.get("clear", false)):
				IdeamAgentBridgeProtocol.clear_user_notes()
			return {
				"notes": notes,
				"snapshot": IdeamAgentBridgeProtocol.read_user_snapshot(),
			}
		"open_scene", "select_node", "play_scene", "stop_scene", "rescan_filesystem", "eval_expression":
			if not _allow_actions:
				return {
					"error": {
						"code": -32001,
						"message": "Agent Bridge is in READ-ONLY mode. Enable 'Allow Agent Actions (Interactive)' in Godot's Agent Bridge dock to run '%s'." % method,
					}
				}
			return _dispatch_interactive(method, params)
		_:
			return {"error": {"code": -32601, "message": "Unknown editor bridge method: %s" % method}}


func _dispatch_interactive(method: String, params: Dictionary) -> Variant:
	match method:
		"open_scene":
			var path := str(params.get("scene_path", ""))
			if path.is_empty():
				return {"error": {"code": -32602, "message": "Missing scene_path"}}
			EditorInterface.open_scene_from_path(path)
			return {"opened": path}
		"select_node":
			var node_path := str(params.get("node_path", ""))
			var n := _resolve_node(node_path)
			if n == null:
				return {"error": {"code": -32602, "message": "Node not found: %s" % node_path}}
			var sel := EditorInterface.get_selection()
			sel.clear()
			sel.add_node(n)
			return {"selected": str(n.get_path())}
		"play_scene":
			var scene_path := str(params.get("scene_path", ""))
			if scene_path.is_empty():
				EditorInterface.play_current_scene()
			else:
				EditorInterface.play_custom_scene(scene_path)
			return {"playing": true, "scene_path": scene_path}
		"stop_scene":
			EditorInterface.stop_playing_scene()
			return {"stopped": true}
		"rescan_filesystem":
			EditorInterface.get_resource_filesystem().scan()
			return {"scanning": true}
		"eval_expression":
			var expr_src := str(params.get("expression", ""))
			if expr_src.is_empty():
				return {"error": {"code": -32602, "message": "Missing expression"}}
			var expr := Expression.new()
			var err := expr.parse(expr_src, ["root", "editor"])
			if err != OK:
				return {"error": {"code": -32602, "message": "Expression parse error: %s" % expr.get_error_text()}}
			var result: Variant = expr.execute([EditorInterface.get_edited_scene_root(), EditorInterface], self)
			if expr.has_execute_failed():
				return {"error": {"code": -32002, "message": "Expression execute failed: %s" % expr.get_error_text()}}
			return {"value": IdeamAgentBridgeProtocol.serialize_variant(result)}
		_:
			return {"error": {"code": -32601, "message": "Unknown action: %s" % method}}


func _resolve_root(root_path: String) -> Node:
	var edited := EditorInterface.get_edited_scene_root()
	if edited == null:
		return null
	if root_path.is_empty():
		return edited
	var found := edited.get_node_or_null(root_path)
	if found != null:
		return found
	return get_tree().root.get_node_or_null(root_path)


func _resolve_node(node_path: String) -> Node:
	if node_path.is_empty():
		var sel := EditorInterface.get_selection().get_selected_nodes()
		return sel[0] if not sel.is_empty() else EditorInterface.get_edited_scene_root()
	var edited := EditorInterface.get_edited_scene_root()
	if edited != null:
		var found := edited.get_node_or_null(node_path)
		if found != null:
			return found
	return get_tree().root.get_node_or_null(node_path)


func _get_selection_list() -> Array:
	var out: Array = []
	for n in EditorInterface.get_selection().get_selected_nodes():
		out.append({
			"name": str(n.name),
			"class": n.get_class(),
			"path": str(n.get_path()) if n.is_inside_tree() else str(n.name),
		})
	return out


func _capture_viewport(params: Dictionary) -> Dictionary:
	var view := str(params.get("view", "3d")).to_lower()
	var filename := str(params.get("filename", "editor_capture.png")).get_file()
	if filename.is_empty():
		filename = "editor_capture.png"
	if not filename.ends_with(".png"):
		filename += ".png"

	var vp: Viewport = null
	if view == "2d":
		vp = EditorInterface.get_editor_viewport_2d()
	elif view == "editor":
		vp = EditorInterface.get_base_control().get_viewport()
	else:
		vp = EditorInterface.get_editor_viewport_3d(0)

	if vp == null:
		return {"error": {"code": -32003, "message": "Requested viewport unavailable: %s" % view}}

	var tex := vp.get_texture()
	if tex == null:
		return {"error": {"code": -32003, "message": "Viewport texture unavailable"}}
	var img := tex.get_image()
	if img == null:
		return {"error": {"code": -32003, "message": "Viewport image unavailable"}}

	var abs_dir := IdeamAgentBridgeProtocol.ensure_scratch_dir()
	var abs_path := abs_dir.path_join(filename)
	var err := img.save_png(abs_path)
	if err != OK:
		return {"error": {"code": -32004, "message": "Failed to save PNG (err=%d): %s" % [err, abs_path]}}

	return {
		"saved": true,
		"view": view,
		"path": abs_path,
		"res_path": IdeamAgentBridgeProtocol.SCRATCH_DIR_RES.path_join(filename),
		"width": img.get_width(),
		"height": img.get_height(),
	}
