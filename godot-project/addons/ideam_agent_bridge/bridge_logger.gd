@tool
class_name IdeamAgentBridgeLogger
extends Logger

const MAX_ENTRIES := 500

var _mutex := Mutex.new()
var _entries: Array[Dictionary] = []
var _next_seq: int = 1
var _error_count: int = 0


func _log_error(
		function: String,
		file: String,
		line: int,
		code: String,
		rationale: String,
		editor_notify: bool,
		error_type: int,
		script_backtraces: Array[ScriptBacktrace]
) -> void:
	var bt_strings: Array[String] = []
	for bt in script_backtraces:
		if bt != null:
			bt_strings.append(str(bt))

	var entry := {
		"seq": 0,
		"timestamp_ms": Time.get_ticks_msec(),
		"is_error": true,
		"error_type": error_type,
		"editor_notify": editor_notify,
		"function": function,
		"file": file,
		"line": line,
		"code": code,
		"rationale": rationale,
		"message": rationale if not rationale.is_empty() else code,
		"backtraces": bt_strings,
	}
	_push_entry(entry)


func _log_message(message: String, error: bool) -> void:
	var trimmed := message.strip_edges(false, true)
	if trimmed.is_empty():
		return
	var entry := {
		"seq": 0,
		"timestamp_ms": Time.get_ticks_msec(),
		"is_error": error,
		"error_type": 0 if error else -1,
		"message": trimmed,
	}
	_push_entry(entry)


func _push_entry(entry: Dictionary) -> void:
	_mutex.lock()
	entry["seq"] = _next_seq
	_next_seq += 1
	if bool(entry.get("is_error", false)):
		_error_count += 1
	_entries.append(entry)
	if _entries.size() > MAX_ENTRIES:
		_entries.pop_front()
	_mutex.unlock()


func get_entries(since_seq: int = 0, limit: int = 100, only_errors: bool = false) -> Dictionary:
	_mutex.lock()
	var out: Array[Dictionary] = []
	var clamped_limit := maxi(1, mini(limit, MAX_ENTRIES))
	for i in range(_entries.size() - 1, -1, -1):
		var e: Dictionary = _entries[i]
		if int(e.get("seq", 0)) <= since_seq:
			break
		if only_errors and not bool(e.get("is_error", false)):
			continue
		out.append(e)
		if out.size() >= clamped_limit:
			break
	out.reverse()
	var last_seq := _next_seq - 1
	var err_count := _error_count
	_mutex.unlock()
	return {
		"entries": out,
		"last_seq": last_seq,
		"error_count": err_count,
	}


func clear() -> void:
	_mutex.lock()
	_entries.clear()
	_error_count = 0
	_mutex.unlock()


func get_error_count() -> int:
	_mutex.lock()
	var c := _error_count
	_mutex.unlock()
	return c
