extends SceneTree

var _failures: Array[String] = []


func _assert(cond: bool, msg: String) -> void:
	if not cond:
		_failures.append(msg)
		push_error("ASSERT FAILED: " + msg)


func _test_atlas_properties_and_bake() -> void:
	var field := SDFFieldResource.new()
	field.add_primitive_layer(SDFFieldResource.LAYER_SPHERE, Vector3.ZERO, SDFFieldResource.COMBINE_UNION, 0.0, 0)

	var atlas := OctahedralImpostorAtlas.new()
	atlas.source_sdf_field = field
	atlas.grid_dim = 4
	atlas.tile_size_px = 16
	atlas.hemisphere_only = true

	_assert(atlas.get_source_sdf_field() == field, "source_sdf_field getter mismatch")
	_assert(atlas.get_grid_dim() == 4, "grid_dim should be 4")
	_assert(atlas.get_tile_size_px() == 16, "tile_size_px should be 16")
	_assert(atlas.is_hemisphere_only() == true, "hemisphere_only should be true")

	_assert(atlas.bake_from_source(), "bake_from_source() should succeed")
	_assert(atlas.get_albedo_image() != null and atlas.get_albedo_texture() != null, "albedo image/texture missing")
	_assert(atlas.get_normal_depth_image() != null and atlas.get_normal_depth_texture() != null, "normal_depth image/texture missing")
	_assert(atlas.get_albedo_image().get_format() == Image.FORMAT_RGBA8, "albedo_image should use compact FORMAT_RGBA8")
	_assert(atlas.get_normal_depth_image().get_format() == Image.FORMAT_RGBA8, "normal_depth_image should use compact FORMAT_RGBA8")

	# Binary .res save/reload round-trip
	var res_path := "user://test_m2_5_3_atlas.res"
	_assert(atlas.save_binary_res(res_path), "save_binary_res() should succeed")
	var reloaded := ResourceLoader.load(res_path, "", ResourceLoader.CACHE_MODE_IGNORE) as OctahedralImpostorAtlas
	_assert(reloaded != null, "reloaded binary .res should be OctahedralImpostorAtlas")
	if reloaded != null:
		_assert(reloaded.get_albedo_image() != null and reloaded.get_albedo_texture() != null, "reloaded atlas missing albedo image/texture")
		_assert(reloaded.get_normal_depth_image() != null and reloaded.get_normal_depth_texture() != null, "reloaded atlas missing normal_depth image/texture")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(res_path))

	var rect := atlas.get_cell_rect_for_direction(Vector3(0.0, 1.0, 0.0))
	_assert(rect.size == Vector2(16, 16), "cell rect size should match tile_size_px=16, got %s" % str(rect.size))
	_assert(rect.position.x >= 0.0 and rect.position.x < 64.0, "cell rect X out of atlas bounds")
	_assert(rect.position.y >= 0.0 and rect.position.y < 64.0, "cell rect Y out of atlas bounds")

	# Verify image setter rebuilds texture (save/load persistence path)
	var copy_atlas := OctahedralImpostorAtlas.new()
	copy_atlas.albedo_image = atlas.get_albedo_image()
	copy_atlas.normal_depth_image = atlas.get_normal_depth_image()
	_assert(copy_atlas.get_albedo_texture() != null, "setting albedo_image should rebuild texture")
	_assert(copy_atlas.get_normal_depth_texture() != null, "setting normal_depth_image should rebuild texture")


func _test_turntable_and_editor_control() -> void:
	var field := SDFFieldResource.new()
	field.add_primitive_layer(SDFFieldResource.LAYER_BOX, Vector3.ZERO, SDFFieldResource.COMBINE_UNION, 0.0, 1)

	var atlas := OctahedralImpostorAtlas.new()
	atlas.source_sdf_field = field
	atlas.grid_dim = 4
	atlas.tile_size_px = 16
	atlas.hemisphere_only = true

	var tt := OctahedralImpostorTurntablePreview.new()
	root.add_child(tt)
	tt.set_atlas(atlas)
	tt.set_yaw_deg(-45.0)
	_assert(absf(tt.get_yaw_deg() - 315.0) < 0.01, "yaw_deg should wrap into [0, 360)")
	tt.set_pitch_deg(-30.0)
	_assert(absf(tt.get_pitch_deg()) < 0.01, "hemisphere atlas should clamp negative pitch to 0")
	tt.set_preview_channel(OctahedralImpostorTurntablePreview.CHANNEL_NORMAL_DEPTH)
	_assert(tt.get_preview_channel() == 1, "preview_channel should be NORMAL_DEPTH")
	tt.reset_view()
	_assert(absf(tt.get_yaw_deg() - 35.0) < 0.01 and absf(tt.get_pitch_deg() - 25.0) < 0.01, "reset_view should restore default angles")

	var editor := OctahedralImpostorEditorControl.new()
	root.add_child(editor)
	editor.set_atlas(atlas)
	var baked_count := [0]
	editor.atlas_baked.connect(func(_res): baked_count[0] += 1)
	_assert(editor.has_meta("ideam_ui_selector"), "OctahedralImpostorEditorControl missing ui selector meta")
	_assert(editor.bake_now(), "editor.bake_now() should succeed")
	_assert(baked_count[0] == 1, "atlas_baked signal should fire once")

	editor.queue_free()
	tt.queue_free()


func _init() -> void:
	_test_atlas_properties_and_bake()
	_test_turntable_and_editor_control()

	if _failures.is_empty():
		print("PASS: test_m2_5_3_impostor_inspector.gd (all assertions passed)")
		quit(0)
	else:
		print("FAIL: test_m2_5_3_impostor_inspector.gd (%d failures)" % _failures.size())
		quit(1)
