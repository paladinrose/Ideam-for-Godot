@tool
class_name IdeamAgentBridgeDock
extends VBoxContainer

signal allow_actions_changed(allowed: bool)
signal snapshot_requested()
signal clear_logs_requested()
signal note_submitted(note_text: String)

var _editor_status_label: Label
var _runtime_status_label: Label
var _error_count_label: Label
var _allow_actions_toggle: CheckButton
var _tools_row: HFlowContainer
var _note_input: LineEdit
var _activity_log: RichTextLabel
var _activity_lines: PackedStringArray = PackedStringArray()


func _init() -> void:
	name = "Agent Bridge"
	custom_minimum_size = Vector2(0, 175)
	_build_ui()


func _build_ui() -> void:
	var header := HBoxContainer.new()
	header.add_theme_constant_override("separation", 12)
	add_child(header)

	_editor_status_label = Label.new()
	_editor_status_label.text = "Editor Bridge: Starting..."
	header.add_child(_editor_status_label)

	_runtime_status_label = Label.new()
	_runtime_status_label.text = "Runtime Hook: Idle"
	header.add_child(_runtime_status_label)

	_error_count_label = Label.new()
	_error_count_label.text = "Errors: 0"
	header.add_child(_error_count_label)

	var spacer := Control.new()
	spacer.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	header.add_child(spacer)

	_allow_actions_toggle = CheckButton.new()
	_allow_actions_toggle.text = "Allow Agent Actions (Interactive)"
	_allow_actions_toggle.button_pressed = false
	_allow_actions_toggle.tooltip_text = "Read-Only by default. Enable to let Gemini open scenes, select nodes, play/stop scenes, or run diagnostic snippets."
	_allow_actions_toggle.toggled.connect(func(pressed: bool) -> void:
		allow_actions_changed.emit(pressed)
		log_activity("Mode switched to: %s" % ("INTERACTIVE" if pressed else "READ-ONLY"))
	)
	header.add_child(_allow_actions_toggle)

	# Extensible user-tools row: add future user-facing Gemini tools via add_user_tool_button().
	_tools_row = HFlowContainer.new()
	_tools_row.add_theme_constant_override("h_separation", 8)
	add_child(_tools_row)

	add_user_tool_button("Capture Snapshot for Gemini", func() -> void:
		snapshot_requested.emit()
	)
	add_user_tool_button("Clear Error Buffer", func() -> void:
		clear_logs_requested.emit()
	)
	add_user_tool_button("Open Scratch Folder", func() -> void:
		var abs_dir := IdeamAgentBridgeProtocol.ensure_scratch_dir()
		OS.shell_open(abs_dir)
	)

	var note_row := HBoxContainer.new()
	note_row.add_theme_constant_override("separation", 8)
	add_child(note_row)

	_note_input = LineEdit.new()
	_note_input.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_note_input.placeholder_text = "Drop a quick note for Gemini (attaches active scene, selected nodes, and error count)..."
	_note_input.text_submitted.connect(func(txt: String) -> void:
		_submit_note()
	)
	note_row.add_child(_note_input)

	var send_btn := Button.new()
	send_btn.text = "Drop Note"
	send_btn.pressed.connect(_submit_note)
	note_row.add_child(send_btn)

	_activity_log = RichTextLabel.new()
	_activity_log.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_activity_log.scroll_following = true
	_activity_log.selection_enabled = true
	add_child(_activity_log)


func add_user_tool_button(label: String, callback: Callable) -> Button:
	var btn := Button.new()
	btn.text = label
	btn.pressed.connect(callback)
	_tools_row.add_child(btn)
	return btn


func _submit_note() -> void:
	var txt := _note_input.text.strip_edges()
	if txt.is_empty():
		return
	_note_input.text = ""
	note_submitted.emit(txt)


func set_editor_status(listening: bool, port: int) -> void:
	if _editor_status_label:
		_editor_status_label.text = ("Editor Bridge: Listening :%d" % port) if listening else ("Editor Bridge: Error :%d" % port)


func set_runtime_status(playing: bool, port: int, reachable: bool) -> void:
	if _runtime_status_label:
		if reachable:
			_runtime_status_label.text = "Runtime Hook: Connected :%d" % port
		elif playing:
			_runtime_status_label.text = "Runtime Hook: Scene Running (:%d)" % port
		else:
			_runtime_status_label.text = "Runtime Hook: Idle (:%d)" % port


func set_error_count(unique_count: int, total_count: int = -1) -> void:
	if _error_count_label:
		if total_count > unique_count:
			_error_count_label.text = "Errors: %d (%d total)" % [unique_count, total_count]
		else:
			_error_count_label.text = "Errors: %d" % unique_count


func set_allow_actions(allowed: bool) -> void:
	if _allow_actions_toggle and _allow_actions_toggle.button_pressed != allowed:
		_allow_actions_toggle.set_pressed_no_signal(allowed)


func log_activity(msg: String) -> void:
	var stamp := Time.get_time_string_from_system()
	_activity_lines.append("[%s] %s" % [stamp, msg])
	if _activity_lines.size() > 120:
		_activity_lines = _activity_lines.slice(_activity_lines.size() - 120)
	if _activity_log:
		_activity_log.text = "\n".join(_activity_lines)
