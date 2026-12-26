extends SceneTree

var _failures: Array[String] = []


func _assert(cond: bool, msg: String) -> void:
	if not cond:
		_failures.append(msg)
		push_error("ASSERT FAILED: " + msg)


func _assert_approx(a: float, b: float, eps: float, msg: String) -> void:
	if absf(a - b) > eps:
		_failures.append("%s (got %f, expected %f)" % [msg, a, b])
		push_error("ASSERT FAILED: %s (got %f, expected %f)" % [msg, a, b])


func _test_layer_stack_crud_and_deltas() -> void:
	var field := SDFFieldResource.new()
	var i0 := field.add_primitive_layer(SDFFieldResource.LAYER_SPHERE, Vector3.ZERO, SDFFieldResource.COMBINE_UNION, 0.0, 0)
	_assert(i0 == 0 and field.get_layer_count() == 1, "add sphere layer should return index 0")
	_assert_approx(field.evaluate_sdf_3d(Vector3(0.5, 0.0, 0.0)), 0.0, 0.01, "sphere surface should be near r=0.5")

	# Add a carve sphere subtracting the +X side
	var i1 := field.add_primitive_layer(SDFFieldResource.LAYER_SPHERE, Vector3(0.45, 0.0, 0.0), SDFFieldResource.COMBINE_SUBTRACTION, 0.0, 1)
	_assert(i1 == 1 and field.get_layer_count() == 2, "add carve sphere should return index 1")
	_assert(field.evaluate_sdf_3d(Vector3(0.45, 0.0, 0.0)) > 0.1, "subtracted carve region should evaluate outside (>0)")

	# Hide carve layer -> surface returns to solid sphere
	var l1 := field.get_layer(1)
	l1["visible"] = false
	_assert(field.update_layer(1, l1), "update_layer should succeed")
	_assert(field.evaluate_sdf_3d(Vector3(0.45, 0.0, 0.0)) < 0.0, "hidden carve layer should restore interior (<0)")

	# Re-show and append live runtime delta -> delta must survive layer edits
	l1["visible"] = true
	field.update_layer(1, l1)
	field.append_delta_carve_sphere(Vector3(-0.4, 0.0, 0.0), 0.25, 0.0, 2)
	_assert(field.get_delta_op_count() == 2, "delta op count should be 2 after carve sphere")

	var l0 := field.get_layer(0)
	l0["radius"] = 0.65
	field.update_layer(0, l0)
	_assert(field.get_delta_op_count() == 2, "recorded deltas must be preserved across layer recompilation")
	_assert(field.evaluate_sdf_3d(Vector3(-0.4, 0.0, 0.0)) > 0.05, "replayed delta carve should still evaluate outside")

	# Bake deltas into base layers
	field.bake_deltas_into_base()
	_assert(field.get_delta_op_count() == 0, "bake_deltas_into_base should clear delta slice")
	_assert(field.get_layer_count() == 3, "bake_deltas_into_base should promote delta into layer stack")

	# Duplicate, move, remove
	var dup_idx := field.duplicate_layer(0)
	_assert(dup_idx == 1 and field.get_layer_count() == 4, "duplicate_layer should insert copy at index 1")
	_assert(field.move_layer(1, 3), "move_layer should succeed")
	_assert(field.remove_layer(3), "remove_layer should succeed")
	_assert(field.get_layer_count() == 3, "remove_layer should restore count to 3")


func _test_domain_folds_rotation_and_shell() -> void:
	var field := SDFFieldResource.new()
	var m := SDFFieldResource.make_default_layer(SDFFieldResource.LAYER_DOMAIN_MIRROR, "Mirror X")
	m["mirror_axes"] = Vector3i(1, 0, 0)
	field.add_layer(m)

	var s := SDFFieldResource.make_default_layer(SDFFieldResource.LAYER_SPHERE, "Offset Sphere")
	s["position"] = Vector3(0.8, 0.0, 0.0)
	s["radius"] = 0.3
	field.add_layer(s)

	_assert(field.evaluate_sdf_3d(Vector3(0.8, 0.0, 0.0)) < 0.0, "positive X sphere center should be inside")
	_assert(field.evaluate_sdf_3d(Vector3(-0.8, 0.0, 0.0)) < 0.0, "mirrored negative X sphere center should be inside")

	# Shell (Onion) modifier
	var sh := SDFFieldResource.make_default_layer(SDFFieldResource.LAYER_UNARY_SHELL, "Shell")
	sh["secondary_radius"] = 0.05
	field.add_layer(sh)
	_assert(field.evaluate_sdf_3d(Vector3(0.8, 0.0, 0.0)) > 0.1, "onion shell should hollow out sphere center")

	# Rotated box
	var box_field := SDFFieldResource.new()
	var b := SDFFieldResource.make_default_layer(SDFFieldResource.LAYER_BOX, "Rotated Box")
	b["size"] = Vector3(0.8, 0.2, 0.2)
	b["rotation_deg"] = Vector3(0.0, 90.0, 0.0)
	box_field.add_layer(b)
	_assert(box_field.evaluate_sdf_3d(Vector3(0.0, 0.0, 0.7)) < 0.0, "90-deg Y-rotated box should extend along Z")
	_assert(box_field.evaluate_sdf_3d(Vector3(0.7, 0.0, 0.0)) > 0.0, "90-deg Y-rotated box should be thin along X")


func _test_raycast_and_layer_picking() -> void:
	var field := SDFFieldResource.new()
	field.add_primitive_layer(SDFFieldResource.LAYER_SPHERE, Vector3(-1.0, 0.0, 0.0), SDFFieldResource.COMBINE_UNION, 0.0, 0)
	field.add_primitive_layer(SDFFieldResource.LAYER_BOX, Vector3(1.0, 0.0, 0.0), SDFFieldResource.COMBINE_UNION, 0.0, 1)

	var hit := field.raycast_local(Vector3(1.0, 0.0, 4.0), Vector3(0.0, 0.0, -1.0), 10.0)
	_assert(bool(hit["hit"]) == true, "raycast_local should hit box layer")
	_assert(int(hit["layer_index"]) == 1, "raycast_local should pick box layer index 1, got %s" % str(hit["layer_index"]))
	_assert_approx(Vector3(hit["position"]).z, 0.5, 0.05, "raycast hit should land on +Z face of box")

	var miss := field.raycast_local(Vector3(0.0, 5.0, 4.0), Vector3(0.0, 0.0, -1.0), 10.0)
	_assert(bool(miss["hit"]) == false, "raycast_local should miss above geometry")


func _test_volume_node_gizmo_and_editor() -> void:
	var vol := SDFVolumeNode3D.new()
	root.add_child(vol)

	var field := SDFFieldResource.new()
	field.add_primitive_layer(SDFFieldResource.LAYER_SPHERE, Vector3.ZERO, SDFFieldResource.COMBINE_UNION, 0.0, 0)
	field.add_primitive_layer(SDFFieldResource.LAYER_SPHERE, Vector3(0.3, 0.0, 0.0), SDFFieldResource.COMBINE_SUBTRACTION, 0.0, 1)
	vol.set_sdf_field(field)

	var sel_events: Array[int] = []
	vol.selected_layer_changed.connect(func(idx: int): sel_events.append(idx))
	vol.set_selected_layer_index(1)
	_assert(vol.get_selected_layer_index() == 1 and sel_events.size() == 1, "selected_layer_changed signal should fire")

	# Slice diagnostics
	vol.set_slice_preview_enabled(true)
	vol.set_slice_axis(SDFVolumeNode3D.SLICE_AXIS_X)
	vol.set_slice_offset(0.15)
	_assert(vol.is_slice_preview_enabled() and vol.get_slice_axis() == SDFVolumeNode3D.SLICE_AXIS_X, "slice preview setters should persist")

	# Live add delta & impostor baking
	vol.add_delta_sphere(Vector3(-0.4, 0.0, 0.0), 0.2, 0.04, 2)
	_assert(field.get_delta_op_count() == 2, "add_delta_sphere should append delta op")

	# Repeated carve + clear_deltas cycles must remain clean
	for c in range(4):
		vol.carve_sphere(Vector3(0.1 * float(c), 0.0, 0.2), 0.15, 0.04, 0)
	_assert(field.get_delta_op_count() == 10, "expected 10 delta ops after 1 add + 4 carves")
	field.clear_deltas()
	_assert(field.get_delta_op_count() == 0, "clear_deltas should reset delta ops to 0")

	# Concave collider bake must supply expanded triangle faces (multiple of 3)
	var shape := vol.bake_collision_shape(false, 12)
	_assert(shape is ConcavePolygonShape3D, "bake_collision_shape(false) should return ConcavePolygonShape3D")
	if shape is ConcavePolygonShape3D:
		var faces := (shape as ConcavePolygonShape3D).get_faces()
		_assert(faces.size() > 0 and (faces.size() % 3) == 0, "ConcavePolygonShape3D faces must be non-empty and divisible by 3, got %d" % faces.size())

	var atlas := vol.bake_impostor_atlas(4, 16, true)
	_assert(atlas != null and atlas.get_albedo_image() != null, "bake_impostor_atlas should produce valid atlas")

	# Editor control binding & gizmo instantiation
	var editor := SDFFieldEditorControl.new()
	root.add_child(editor)
	editor.bind_volume_node(vol)
	_assert(editor.get_sdf_field() == field, "SDFFieldEditorControl should bind volume's sdf_field")
	_assert(editor.get_selected_layer_index() == 1, "SDFFieldEditorControl should sync selected layer index")

	var gizmo := SDFVolumeGizmo.new()
	_assert(gizmo.get_class() == "SDFVolumeGizmo", "SDFVolumeGizmo should instantiate cleanly")

	editor.queue_free()
	vol.queue_free()


func _test_data_owned_undo_redo() -> void:
	var field := SDFFieldResource.new()
	var ur := field.get_undo_redo()
	_assert(ur != null, "SDFFieldResource.get_undo_redo() should return valid IdeamUndoRedo")

	field.add_primitive_layer(SDFFieldResource.LAYER_SPHERE, Vector3.ZERO, SDFFieldResource.COMBINE_UNION, 0.0, 0)
	_assert(field.get_layer_count() == 1, "expected 1 layer after add_primitive_layer")
	_assert(ur.undo(), "undo after add_primitive_layer should succeed")
	_assert(field.get_layer_count() == 0, "layer count should revert to 0 on undo")
	_assert(ur.redo(), "redo after add_primitive_layer should succeed")
	_assert(field.get_layer_count() == 1, "layer count should restore to 1 on redo")

	# Continuous sculpt carve stroke grouped into ONE atomic undo step
	field.begin_undo_transaction("Sculpt Carve SDF")
	_assert(field.is_undo_transaction_active(), "transaction should be active after begin_undo_transaction")
	for i in range(3):
		field.append_delta_carve_sphere(Vector3(0.1 * float(i), 0.0, 0.25), 0.15, 0.04, 0)
	field.commit_undo_transaction()
	_assert(not field.is_undo_transaction_active(), "transaction should close after commit_undo_transaction")
	_assert(field.get_delta_op_count() == 6, "3 carved spheres should yield 6 delta ops")
	_assert(ur.undo(), "single undo should revert entire carve stroke")
	_assert(field.get_delta_op_count() == 0, "single undo must revert all 3 carved spheres")
	_assert(ur.redo(), "single redo should restore entire carve stroke")
	_assert(field.get_delta_op_count() == 6, "single redo must restore all 6 delta ops")

	# Bake deltas into base layer + undo/redo
	field.bake_deltas_into_base()
	_assert(field.get_delta_op_count() == 0 and field.get_layer_count() == 4, "bake_deltas_into_base should promote 3 deltas to layers")
	_assert(ur.undo(), "undo after bake_deltas_into_base should succeed")
	_assert(field.get_delta_op_count() == 6 and field.get_layer_count() == 1, "undo should restore deltas and layer count")
	_assert(ur.redo(), "redo after bake_deltas_into_base should succeed")
	_assert(field.get_delta_op_count() == 0 and field.get_layer_count() == 4, "redo should re-bake deltas into layers")


func _init() -> void:
	_test_layer_stack_crud_and_deltas()
	_test_domain_folds_rotation_and_shell()
	_test_raycast_and_layer_picking()
	_test_volume_node_gizmo_and_editor()
	_test_data_owned_undo_redo()

	if _failures.is_empty():
		print("PASS: test_m2_5_1_sdf_authoring.gd (all assertions passed)")
		quit(0)
	else:
		print("FAIL: test_m2_5_1_sdf_authoring.gd (%d failures)" % _failures.size())
		quit(1)
