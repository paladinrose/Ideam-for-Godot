extends Node

const DEFAULT_RUNTIME_PORT := 47778

var _logger: IdeamAgentBridgeLogger
var _protocol: IdeamAgentBridgeProtocol
var _port: int = DEFAULT_RUNTIME_PORT


func _ready() -> void:
	if Engine.is_editor_hint() or not OS.is_debug_build():
		set_process(false)
		return

	_port = _env_port("IDEAM_AGENT_RUNTIME_PORT", DEFAULT_RUNTIME_PORT)
	_logger = IdeamAgentBridgeLogger.new()
	OS.add_logger(_logger)

	_protocol = IdeamAgentBridgeProtocol.new()
	_protocol.start(_port, _dispatch_request)


func _exit_tree() -> void:
	if _protocol != null:
		_protocol.stop()
		_protocol = null
	if _logger != null:
		OS.remove_logger(_logger)
		_logger = null


func _process(_delta: float) -> void:
	if _protocol != null:
		_protocol.poll()


func _env_port(var_name: String, fallback: int) -> int:
	var raw := OS.get_environment(var_name).strip_edges()
	if raw.is_valid_int():
		var p := raw.to_int()
		if p > 0 and p <= 65535:
			return p
	return fallback


func _dispatch_request(method: String, params: Dictionary) -> Variant:
	var tree := get_tree()
	var current_scene := tree.current_scene if tree != null else null

	match method:
		"ping":
			return {
				"role": "runtime",
				"godot_version": Engine.get_version_info().get("string", ""),
				"allow_actions": IdeamAgentBridgeProtocol.is_actions_allowed(),
				"paused": tree.paused if tree != null else false,
				"fps": Engine.get_frames_per_second(),
				"current_scene_path": current_scene.scene_file_path if current_scene != null else "",
				"error_count": _logger.get_error_count() if _logger != null else 0,
			}
		"get_logs":
			var since_seq := int(params.get("since_seq", 0))
			var limit := int(params.get("limit", 100))
			var only_errors := bool(params.get("only_errors", false))
			return _logger.get_entries(since_seq, limit, only_errors) if _logger != null else {"entries": [], "last_seq": 0, "error_count": 0}
		"get_scene_tree":
			var root_path := str(params.get("root_path", ""))
			var root: Node = null
			if root_path.is_empty():
				root = current_scene if current_scene != null else (tree.root if tree != null else null)
			else:
				root = tree.root.get_node_or_null(root_path) if tree != null else null
			if root == null:
				return {"tree": {}}
			return {
				"current_scene_path": current_scene.scene_file_path if current_scene != null else "",
				"tree": IdeamAgentBridgeProtocol.dump_scene_tree(
					root,
					int(params.get("max_depth", 6)),
					str(params.get("class_filter", "")),
					str(params.get("name_filter", ""))
				),
			}
		"inspect_node":
			var node_path := str(params.get("node_path", ""))
			var target: Node = null
			if node_path.is_empty():
				target = current_scene if current_scene != null else (tree.root if tree != null else null)
			elif tree != null:
				target = tree.root.get_node_or_null(node_path)
				if target == null and current_scene != null:
					target = current_scene.get_node_or_null(node_path)
			if target == null:
				return {"error": {"code": -32602, "message": "Runtime node not found: %s" % node_path}}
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
			var telem_root: Node = current_scene if current_scene != null else (tree.root if tree != null else null)
			return IdeamAgentBridgeProtocol.collect_ideam_telemetry(telem_root)
		"capture_viewport":
			var filename := str(params.get("filename", "runtime_capture.png")).get_file()
			if filename.is_empty():
				filename = "runtime_capture.png"
			if not filename.ends_with(".png"):
				filename += ".png"
			var vp := get_viewport()
			if vp == null or vp.get_texture() == null:
				return {"error": {"code": -32003, "message": "Runtime viewport unavailable"}}
			var img := vp.get_texture().get_image()
			if img == null:
				return {"error": {"code": -32003, "message": "Runtime viewport image unavailable"}}
			var abs_path := IdeamAgentBridgeProtocol.ensure_scratch_dir().path_join(filename)
			var err := img.save_png(abs_path)
			if err != OK:
				return {"error": {"code": -32004, "message": "Failed to save runtime PNG (err=%d)" % err}}
			return {
				"saved": true,
				"path": abs_path,
				"res_path": IdeamAgentBridgeProtocol.SCRATCH_DIR_RES.path_join(filename),
				"width": img.get_width(),
				"height": img.get_height(),
			}
		"set_paused", "change_scene", "eval_expression":
			if not IdeamAgentBridgeProtocol.is_actions_allowed():
				return {
					"error": {
						"code": -32001,
						"message": "Agent Bridge is in READ-ONLY mode. Enable 'Allow Agent Actions (Interactive)' in Godot's Agent Bridge dock to run '%s'." % method,
					}
				}
			return _dispatch_interactive(method, params)
		_:
			return {"error": {"code": -32601, "message": "Unknown runtime bridge method: %s" % method}}


func _dispatch_interactive(method: String, params: Dictionary) -> Variant:
	var tree := get_tree()
	match method:
		"set_paused":
			if tree == null:
				return {"error": {"code": -32002, "message": "SceneTree unavailable"}}
			tree.paused = bool(params.get("paused", false))
			return {"paused": tree.paused}
		"change_scene":
			if tree == null:
				return {"error": {"code": -32002, "message": "SceneTree unavailable"}}
			var path := str(params.get("scene_path", ""))
			if path.is_empty():
				return {"error": {"code": -32602, "message": "Missing scene_path"}}
			var err := tree.change_scene_to_file(path)
			return {"ok": err == OK, "err": err, "scene_path": path}
		"eval_expression":
			var expr_src := str(params.get("expression", ""))
			if expr_src.is_empty():
				return {"error": {"code": -32602, "message": "Missing expression"}}
			var expr := Expression.new()
			var err := expr.parse(expr_src, ["scene", "tree"])
			if err != OK:
				return {"error": {"code": -32602, "message": "Expression parse error: %s" % expr.get_error_text()}}
			var cur := tree.current_scene if tree != null else null
			var res: Variant = expr.execute([cur, tree], self)
			if expr.has_execute_failed():
				return {"error": {"code": -32002, "message": "Expression execute failed: %s" % expr.get_error_text()}}
			return {"value": IdeamAgentBridgeProtocol.serialize_variant(res)}
		_:
			return {"error": {"code": -32601, "message": "Unknown runtime action: %s" % method}}
