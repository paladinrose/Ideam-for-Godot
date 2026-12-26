@tool
class_name IdeamAgentBridgeProtocol
extends RefCounted

const SCRATCH_DIR_RES := "res://.agent_tmp"
const STATE_FILE_RES := "res://.agent_tmp/bridge_state.json"
const NOTES_FILE_RES := "res://.agent_tmp/user_notes.jsonl"
const SNAPSHOT_FILE_RES := "res://.agent_tmp/user_snapshot.json"
const LAST_LOGS_FILE_RES := "res://.agent_tmp/last_session_logs.json"
const MAX_LINE_BYTES := 1048576

const UNIFIED_EXTENSION := "res://addons/ideam/ideam.gdextension"

const PACK_ANCHORS := {
	"ideam_foundation": {
		"extension": UNIFIED_EXTENSION,
		"anchor_class": "MemoryManagerResource",
	},
	"ideam_spatial": {
		"extension": UNIFIED_EXTENSION,
		"anchor_class": "AnimationRigBridge",
	},
	"ideam_presentation": {
		"extension": UNIFIED_EXTENSION,
		"anchor_class": "AudioStreamManager",
	},
	"ideam_runtime_sim": {
		"extension": UNIFIED_EXTENSION,
		"anchor_class": "PhysicsSimBridge",
	},
	"ideam_worldgen": {
		"extension": UNIFIED_EXTENSION,
		"anchor_class": "ClimatologyAtmosphereResource",
	},
	"ideam_narrative_ai": {
		"extension": UNIFIED_EXTENSION,
		"anchor_class": "AgentMindResource",
	},
}

var _server: TCPServer = null
var _clients: Array[Dictionary] = []
var _port: int = 0
var _handler: Callable


func start(port: int, handler: Callable) -> int:
	stop()
	_server = TCPServer.new()
	_port = port
	_handler = handler
	return _server.listen(port, "127.0.0.1")


func stop() -> void:
	for client_rec in _clients:
		var peer: StreamPeerTCP = client_rec["peer"]
		peer.disconnect_from_host()
	_clients.clear()
	if _server != null:
		_server.stop()
		_server = null


func is_listening() -> bool:
	return _server != null and _server.is_listening()


func get_port() -> int:
	return _port


func poll() -> void:
	if _server == null or not _server.is_listening():
		return

	while _server.is_connection_available():
		var peer := _server.take_connection()
		if peer != null:
			peer.set_no_delay(true)
			_clients.append({"peer": peer, "buf": ""})

	var i := _clients.size() - 1
	while i >= 0:
		var rec: Dictionary = _clients[i]
		var peer: StreamPeerTCP = rec["peer"]
		peer.poll()
		var status := peer.get_status()
		if status == StreamPeerTCP.STATUS_ERROR or status == StreamPeerTCP.STATUS_NONE:
			_clients.remove_at(i)
			i -= 1
			continue

		if status == StreamPeerTCP.STATUS_CONNECTED:
			var avail := peer.get_available_bytes()
			if avail > 0:
				var res := peer.get_partial_data(avail)
				if int(res[0]) == OK:
					var chunk: PackedByteArray = res[1]
					var buf: String = String(rec["buf"]) + chunk.get_string_from_utf8()
					if buf.length() > MAX_LINE_BYTES:
						_send_response(peer, null, {}, {"code": -32600, "message": "Request exceeded max size"})
						peer.disconnect_from_host()
						_clients.remove_at(i)
						i -= 1
						continue

					var nl_idx := buf.find("\n")
					while nl_idx != -1:
						var line := buf.substr(0, nl_idx).strip_edges()
						buf = buf.substr(nl_idx + 1)
						if not line.is_empty():
							_handle_line(peer, line)
						nl_idx = buf.find("\n")
					rec["buf"] = buf
		i -= 1


func _handle_line(peer: StreamPeerTCP, line: String) -> void:
	var parsed: Variant = JSON.parse_string(line)
	if typeof(parsed) != TYPE_DICTIONARY:
		_send_response(peer, null, {}, {"code": -32700, "message": "Invalid JSON request"})
		return

	var req: Dictionary = parsed
	var req_id: Variant = req.get("id", null)
	var method: String = str(req.get("method", ""))
	var params: Dictionary = req.get("params", {}) if typeof(req.get("params")) == TYPE_DICTIONARY else {}

	if method.is_empty():
		_send_response(peer, req_id, {}, {"code": -32600, "message": "Missing method"})
		return

	if not _handler.is_valid():
		_send_response(peer, req_id, {}, {"code": -32603, "message": "Bridge handler unavailable"})
		return

	var outcome: Variant = _handler.call(method, params)
	if typeof(outcome) == TYPE_DICTIONARY and outcome.has("error"):
		_send_response(peer, req_id, {}, outcome["error"])
	else:
		_send_response(peer, req_id, outcome, {})


func _send_response(peer: StreamPeerTCP, req_id: Variant, result: Variant, err: Dictionary) -> void:
	var payload := {"jsonrpc": "2.0", "id": req_id}
	if not err.is_empty():
		payload["error"] = err
	else:
		payload["result"] = serialize_variant(result)
	var raw := (JSON.stringify(payload) + "\n").to_utf8_buffer()
	peer.put_data(raw)


static func ensure_scratch_dir() -> String:
	var abs_dir := ProjectSettings.globalize_path(SCRATCH_DIR_RES)
	DirAccess.make_dir_recursive_absolute(abs_dir)
	return abs_dir


static func read_bridge_state() -> Dictionary:
	if not FileAccess.file_exists(STATE_FILE_RES):
		return {"allow_actions": false}
	var txt := FileAccess.get_file_as_string(STATE_FILE_RES)
	var parsed: Variant = JSON.parse_string(txt)
	if typeof(parsed) == TYPE_DICTIONARY:
		return parsed
	return {"allow_actions": false}


static func write_bridge_state(state: Dictionary) -> void:
	ensure_scratch_dir()
	var f := FileAccess.open(STATE_FILE_RES, FileAccess.WRITE)
	if f != null:
		f.store_string(JSON.stringify(state, "\t"))
		f.close()


static func is_actions_allowed() -> bool:
	return bool(read_bridge_state().get("allow_actions", false))


static func append_user_note(note_text: String, extra: Dictionary = {}) -> Dictionary:
	ensure_scratch_dir()
	var entry := {
		"timestamp_unix": Time.get_unix_time_from_system(),
		"timestamp_iso": Time.get_datetime_string_from_system(false, true),
		"note": note_text,
	}
	for k in extra.keys():
		entry[k] = serialize_variant(extra[k])

	var existing := ""
	if FileAccess.file_exists(NOTES_FILE_RES):
		existing = FileAccess.get_file_as_string(NOTES_FILE_RES)
	var f := FileAccess.open(NOTES_FILE_RES, FileAccess.WRITE)
	if f != null:
		if not existing.is_empty() and not existing.ends_with("\n"):
			existing += "\n"
		f.store_string(existing + JSON.stringify(entry) + "\n")
		f.close()
	return entry


static func read_user_notes(limit: int = 25) -> Array:
	if not FileAccess.file_exists(NOTES_FILE_RES):
		return []
	var txt := FileAccess.get_file_as_string(NOTES_FILE_RES)
	var lines := txt.split("\n", false)
	var out: Array = []
	var start_idx := maxi(0, lines.size() - maxi(1, limit))
	for i in range(start_idx, lines.size()):
		var parsed: Variant = JSON.parse_string(lines[i])
		if typeof(parsed) == TYPE_DICTIONARY:
			out.append(parsed)
	return out


static func clear_user_notes() -> void:
	ensure_scratch_dir()
	var f := FileAccess.open(NOTES_FILE_RES, FileAccess.WRITE)
	if f != null:
		f.store_string("")
		f.close()


static func read_user_snapshot() -> Dictionary:
	if not FileAccess.file_exists(SNAPSHOT_FILE_RES):
		return {}
	var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(SNAPSHOT_FILE_RES))
	return parsed if typeof(parsed) == TYPE_DICTIONARY else {}


static func write_last_session_logs(payload: Dictionary) -> void:
	ensure_scratch_dir()
	var f := FileAccess.open(LAST_LOGS_FILE_RES, FileAccess.WRITE)
	if f != null:
		f.store_string(JSON.stringify(payload, "\t"))
		f.close()


static func serialize_variant(val: Variant, depth: int = 0) -> Variant:
	if depth > 5:
		return str(val)
	match typeof(val):
		TYPE_NIL, TYPE_BOOL, TYPE_INT, TYPE_FLOAT, TYPE_STRING:
			return val
		TYPE_STRING_NAME, TYPE_NODE_PATH:
			return str(val)
		TYPE_VECTOR2:
			var v2: Vector2 = val
			return [v2.x, v2.y]
		TYPE_VECTOR2I:
			var v2i: Vector2i = val
			return [v2i.x, v2i.y]
		TYPE_VECTOR3:
			var v3: Vector3 = val
			return [v3.x, v3.y, v3.z]
		TYPE_VECTOR3I:
			var v3i: Vector3i = val
			return [v3i.x, v3i.y, v3i.z]
		TYPE_VECTOR4:
			var v4: Vector4 = val
			return [v4.x, v4.y, v4.z, v4.w]
		TYPE_COLOR:
			var c: Color = val
			return {"r": c.r, "g": c.g, "b": c.b, "a": c.a, "html": "#" + c.to_html()}
		TYPE_QUATERNION:
			var q: Quaternion = val
			return [q.x, q.y, q.z, q.w]
		TYPE_RECT2:
			var r2: Rect2 = val
			return {"pos": [r2.position.x, r2.position.y], "size": [r2.size.x, r2.size.y]}
		TYPE_AABB:
			var box: AABB = val
			return {
				"pos": [box.position.x, box.position.y, box.position.z],
				"size": [box.size.x, box.size.y, box.size.z],
			}
		TYPE_TRANSFORM3D:
			var t3: Transform3D = val
			return {
				"origin": [t3.origin.x, t3.origin.y, t3.origin.z],
				"basis": [
					[t3.basis.x.x, t3.basis.x.y, t3.basis.x.z],
					[t3.basis.y.x, t3.basis.y.y, t3.basis.y.z],
					[t3.basis.z.x, t3.basis.z.y, t3.basis.z.z],
				],
			}
		TYPE_RID:
			return "RID(%d)" % (val as RID).get_id()
		TYPE_ARRAY, TYPE_PACKED_STRING_ARRAY, TYPE_PACKED_INT32_ARRAY, TYPE_PACKED_FLOAT32_ARRAY:
			var arr: Array = Array(val)
			var limit := mini(arr.size(), 64)
			var out: Array = []
			for i in limit:
				out.append(serialize_variant(arr[i], depth + 1))
			if arr.size() > limit:
				out.append("...(%d more)" % (arr.size() - limit))
			return out
		TYPE_PACKED_BYTE_ARRAY:
			return "<PackedByteArray len=%d>" % (val as PackedByteArray).size()
		TYPE_DICTIONARY:
			var d: Dictionary = val
			var out_d := {}
			var count := 0
			for k in d.keys():
				if count >= 64:
					out_d["__truncated__"] = "%d total keys" % d.size()
					break
				out_d[str(k)] = serialize_variant(d[k], depth + 1)
				count += 1
			return out_d
		TYPE_OBJECT:
			var obj: Object = val
			if obj == null or not is_instance_valid(obj):
				return null
			var info := {"class": obj.get_class(), "id": obj.get_instance_id()}
			if obj is Resource:
				var res: Resource = obj
				if not res.resource_path.is_empty():
					info["resource_path"] = res.resource_path
				if not res.resource_name.is_empty():
					info["resource_name"] = res.resource_name
			elif obj is Node:
				var n: Node = obj
				info["name"] = str(n.name)
				if n.is_inside_tree():
					info["path"] = str(n.get_path())
			return info
		_:
			return str(val)


static func dump_scene_tree(
		node: Node,
		max_depth: int = 6,
		class_filter: String = "",
		name_filter: String = "",
		depth: int = 0
) -> Dictionary:
	if node == null or not is_instance_valid(node):
		return {}

	var script_path := ""
	var scr: Variant = node.get_script()
	if scr is Script:
		script_path = (scr as Script).resource_path

	var children_out: Array = []
	if depth < max_depth:
		for child in node.get_children():
			var dumped := dump_scene_tree(child, max_depth, class_filter, name_filter, depth + 1)
			if not dumped.is_empty():
				children_out.append(dumped)

	var matches_class := class_filter.is_empty() or node.is_class(class_filter) or node.get_class().containsn(class_filter)
	var matches_name := name_filter.is_empty() or str(node.name).containsn(name_filter)
	var self_matches := matches_class and matches_name

	if not self_matches and children_out.is_empty() and (not class_filter.is_empty() or not name_filter.is_empty()):
		return {}

	var rec := {
		"name": str(node.name),
		"class": node.get_class(),
		"path": str(node.get_path()) if node.is_inside_tree() else str(node.name),
		"child_count": node.get_child_count(),
	}
	if not script_path.is_empty():
		rec["script"] = script_path
	if node is Node3D:
		rec["position"] = serialize_variant((node as Node3D).position)
		rec["visible"] = (node as Node3D).visible
	elif node is Node2D:
		rec["position"] = serialize_variant((node as Node2D).position)
		rec["visible"] = (node as Node2D).visible
	elif node is Control:
		rec["visible"] = (node as Control).visible
		rec["size"] = serialize_variant((node as Control).size)

	var groups: Array[String] = []
	for g in node.get_groups():
		var gs := str(g)
		if not gs.begins_with("_"):
			groups.append(gs)
	if not groups.is_empty():
		rec["groups"] = groups

	if not children_out.is_empty():
		rec["children"] = children_out
	return rec


static func inspect_node(node: Node, include_signals: bool = true, include_methods: bool = false) -> Dictionary:
	if node == null or not is_instance_valid(node):
		return {}

	var props := {}
	for prop in node.get_property_list():
		var pname: String = str(prop.get("name", ""))
		var usage: int = int(prop.get("usage", 0))
		if (usage & PROPERTY_USAGE_STORAGE) == 0 and (usage & PROPERTY_USAGE_EDITOR) == 0:
			continue
		if pname.is_empty() or pname == "script" or pname.begins_with("metadata/"):
			continue
		props[pname] = serialize_variant(node.get(pname))

	var info := {
		"name": str(node.name),
		"class": node.get_class(),
		"path": str(node.get_path()) if node.is_inside_tree() else str(node.name),
		"process_mode": node.process_mode,
		"properties": props,
	}
	var scr: Variant = node.get_script()
	if scr is Script:
		info["script"] = (scr as Script).resource_path

	if include_signals:
		var sigs: Array = []
		for s in node.get_signal_list():
			var sname := str(s.get("name", ""))
			var conns := node.get_signal_connection_list(sname)
			if not conns.is_empty():
				var targets: Array = []
				for c in conns:
					var cb: Callable = c.get("callable", Callable())
					targets.append(str(cb))
				sigs.append({"name": sname, "connections": targets})
		info["connected_signals"] = sigs

	if include_methods:
		var mlist: Array[String] = []
		for m in node.get_method_list():
			if int(m.get("flags", 0)) & METHOD_FLAG_VIRTUAL:
				continue
			mlist.append(str(m.get("name", "")))
		info["methods"] = mlist.slice(0, 120)

	return info


static func inspect_class(cls_name: String) -> Dictionary:
	if not ClassDB.class_exists(cls_name):
		return {"error": {"code": -32602, "message": "Class not found in ClassDB: %s" % cls_name}}

	var props: Array = []
	for p in ClassDB.class_get_property_list(cls_name, true):
		var pname := str(p.get("name", ""))
		if not pname.is_empty():
			props.append({
				"name": pname,
				"type": int(p.get("type", 0)),
				"hint": int(p.get("hint", 0)),
			})

	var methods: Array = []
	for m in ClassDB.class_get_method_list(cls_name, true):
		methods.append(str(m.get("name", "")))

	var signals: Array = []
	for s in ClassDB.class_get_signal_list(cls_name, true):
		signals.append(str(s.get("name", "")))

	return {
		"class": cls_name,
		"parent_class": str(ClassDB.get_parent_class(cls_name)),
		"can_instantiate": ClassDB.can_instantiate(cls_name),
		"properties": props,
		"methods": methods,
		"signals": signals,
		"enums": Array(ClassDB.class_get_enum_list(cls_name, true)),
	}


static func list_classes(prefix: String = "", contains: String = "", base_class: String = "", limit: int = 200) -> Array:
	var raw: PackedStringArray
	if not base_class.is_empty() and ClassDB.class_exists(base_class):
		raw = ClassDB.get_inheriters_from_class(base_class)
	else:
		raw = ClassDB.get_class_list()

	var out: Array[String] = []
	for cls in raw:
		var s := str(cls)
		if not prefix.is_empty() and not s.begins_with(prefix):
			continue
		if not contains.is_empty() and not s.containsn(contains):
			continue
		out.append(s)
	out.sort()
	if out.size() > limit:
		out.resize(limit)
	return out


static func collect_ideam_telemetry(root: Node) -> Dictionary:
	var loaded_exts: Array = Array(GDExtensionManager.get_loaded_extensions())
	var loaded_set := {}
	for e in loaded_exts:
		loaded_set[str(e)] = true

	var pack_status := {}
	for pack_name in PACK_ANCHORS.keys():
		var spec: Dictionary = PACK_ANCHORS[pack_name]
		var ext_path: String = spec["extension"]
		var anchor_class: String = spec["anchor_class"]
		pack_status[pack_name] = {
			"extension_loaded": loaded_set.has(ext_path) or GDExtensionManager.is_extension_loaded(ext_path),
			"anchor_class": anchor_class,
			"anchor_class_exists": ClassDB.class_exists(anchor_class),
		}

	var ideam_classes := 0
	for cls in ClassDB.get_class_list():
		var s := str(cls)
		if s.begins_with("Ideam") or s.contains("DOD"):
			ideam_classes += 1

	var memory_nodes: Array = []
	if root != null and is_instance_valid(root):
		_scan_memory_nodes(root, memory_nodes, 0)

	return {
		"packs": pack_status,
		"loaded_extensions": loaded_exts,
		"ideam_class_count": ideam_classes,
		"engine_singletons": Array(Engine.get_singleton_list()),
		"enabled_editor_plugins": Array(ProjectSettings.get_setting("editor_plugins/enabled", PackedStringArray())),
		"memory_nodes": memory_nodes,
		"performance": {
			"fps": Performance.get_monitor(Performance.TIME_FPS),
			"process_sec": Performance.get_monitor(Performance.TIME_PROCESS),
			"physics_sec": Performance.get_monitor(Performance.TIME_PHYSICS_PROCESS),
			"static_memory_bytes": Performance.get_monitor(Performance.MEMORY_STATIC),
			"object_count": Performance.get_monitor(Performance.OBJECT_COUNT),
			"node_count": Performance.get_monitor(Performance.OBJECT_NODE_COUNT),
			"orphan_node_count": Performance.get_monitor(Performance.OBJECT_ORPHAN_NODE_COUNT),
			"draw_calls": Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME),
		},
	}


static func _scan_memory_nodes(node: Node, out: Array, depth: int) -> void:
	if depth > 8 or out.size() >= 16:
		return
	if node.has_method("get_memory_budget_stats"):
		out.append({
			"path": str(node.get_path()) if node.is_inside_tree() else str(node.name),
			"class": node.get_class(),
			"stats": serialize_variant(node.call("get_memory_budget_stats")),
		})
	elif node.has_method("get_projected_footprint_string"):
		out.append({
			"path": str(node.get_path()) if node.is_inside_tree() else str(node.name),
			"class": node.get_class(),
			"footprint": str(node.call("get_projected_footprint_string")),
		})
	for child in node.get_children():
		_scan_memory_nodes(child, out, depth + 1)
