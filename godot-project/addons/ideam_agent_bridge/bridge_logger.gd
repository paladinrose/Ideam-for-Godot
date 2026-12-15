@tool
class_name IdeamAgentBridgeLogger
extends Logger

const MAX_ENTRIES := 500

var _mutex := Mutex.new()
var _entries: Array[Dictionary] = []
var _sig_to_idx: Dictionary = {}
var _next_seq: int = 1
var _unique_error_count: int = 0
var _total_error_count: int = 0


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

	var msg := rationale if not rationale.is_empty() else code
	var now_ms := Time.get_ticks_msec()
	var sig := "E|%d|%s|%d|%s|%s|%s" % [error_type, file, line, function, code, msg]

	var entry := {
		"seq": 0,
		"last_seq": 0,
		"count": 1,
		"timestamp_ms": now_ms,
		"first_timestamp_ms": now_ms,
		"last_timestamp_ms": now_ms,
		"is_error": true,
		"error_type": error_type,
		"editor_notify": editor_notify,
		"function": function,
		"file": file,
		"line": line,
		"code": code,
		"rationale": rationale,
		"message": msg,
		"backtraces": bt_strings,
	}
	_push_entry(sig, entry)


func _log_message(message: String, error: bool) -> void:
	var trimmed := message.strip_edges(false, true)
	if trimmed.is_empty():
		return
	var now_ms := Time.get_ticks_msec()
	var sig := "M|%d|%s" % [1 if error else 0, trimmed]
	var entry := {
		"seq": 0,
		"last_seq": 0,
		"count": 1,
		"timestamp_ms": now_ms,
		"first_timestamp_ms": now_ms,
		"last_timestamp_ms": now_ms,
		"is_error": error,
		"error_type": 0 if error else -1,
		"message": trimmed,
	}
	_push_entry(sig, entry)


func _push_entry(sig: String, entry: Dictionary) -> void:
	_mutex.lock()
	var seq := _next_seq
	_next_seq += 1
	var is_err := bool(entry.get("is_error", false))

	if _sig_to_idx.has(sig):
		var idx: int = int(_sig_to_idx[sig])
		if idx >= 0 and idx < _entries.size():
			var existing: Dictionary = _entries[idx]
			existing["count"] = int(existing.get("count", 1)) + 1
			existing["last_seq"] = seq
			existing["last_timestamp_ms"] = int(entry.get("last_timestamp_ms", Time.get_ticks_msec()))
			if is_err:
				_total_error_count += 1
			_mutex.unlock()
			return

	entry["seq"] = seq
	entry["last_seq"] = seq
	if is_err:
		_unique_error_count += 1
		_total_error_count += 1

	_entries.append(entry)
	_sig_to_idx[sig] = _entries.size() - 1

	if _entries.size() > MAX_ENTRIES:
		_entries.pop_front()
		_rebuild_index_locked()

	_mutex.unlock()


func _rebuild_index_locked() -> void:
	_sig_to_idx.clear()
	for i in range(_entries.size()):
		var e: Dictionary = _entries[i]
		var sig: String
		if e.has("file"):
			sig = "E|%d|%s|%d|%s|%s|%s" % [
				int(e.get("error_type", 0)),
				str(e.get("file", "")),
				int(e.get("line", 0)),
				str(e.get("function", "")),
				str(e.get("code", "")),
				str(e.get("message", "")),
			]
		else:
			sig = "M|%d|%s" % [1 if bool(e.get("is_error", false)) else 0, str(e.get("message", ""))]
		_sig_to_idx[sig] = i


func get_entries(since_seq: int = 0, limit: int = 100, only_errors: bool = false) -> Dictionary:
	_mutex.lock()
	var out: Array[Dictionary] = []
	var clamped_limit := maxi(1, mini(limit, MAX_ENTRIES))
	for i in range(_entries.size() - 1, -1, -1):
		var e: Dictionary = _entries[i]
		if int(e.get("last_seq", e.get("seq", 0))) <= since_seq:
			continue
		if only_errors and not bool(e.get("is_error", false)):
			continue
		out.append(e.duplicate(false))
		if out.size() >= clamped_limit:
			break
	out.reverse()
	var last_seq := _next_seq - 1
	var unique_errs := _unique_error_count
	var total_errs := _total_error_count
	_mutex.unlock()
	return {
		"entries": out,
		"last_seq": last_seq,
		"error_count": unique_errs,
		"total_error_count": total_errs,
	}


func clear() -> void:
	_mutex.lock()
	_entries.clear()
	_sig_to_idx.clear()
	_unique_error_count = 0
	_total_error_count = 0
	_mutex.unlock()


func get_error_count() -> int:
	_mutex.lock()
	var c := _unique_error_count
	_mutex.unlock()
	return c


func get_total_error_count() -> int:
	_mutex.lock()
	var c := _total_error_count
	_mutex.unlock()
	return c
