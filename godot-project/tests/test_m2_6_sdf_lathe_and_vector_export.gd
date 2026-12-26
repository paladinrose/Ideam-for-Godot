extends SceneTree

var _failures: Array[String] = []


func _assert(cond: bool, msg: String) -> void:
	if not cond:
		_failures.append(msg)
		push_error("ASSERT FAILED: " + msg)


func _test_lathe_presets() -> void:
	for preset_name in ["flask", "cauldron", "chalice", "bottle"]:
		var sp := SDFFieldResource.make_lathe_profile_preset(preset_name)
		_assert(sp != null, "preset '%s' should not be null" % preset_name)
		_assert(sp.get_point_count() >= 5, "preset '%s' should have >= 5 control points" % preset_name)
		_assert(not sp.get_wrap(), "preset '%s' should be an open profile curve" % preset_name)


func _test_hollow_flask_lathe_and_mesh() -> void:
	var field := SDFFieldResource.new()
	var idx := field.add_primitive_layer(
		SDFFieldResource.LAYER_SOURCE_SPLINE_LATHE,
		Vector3.ZERO,
		SDFFieldResource.COMBINE_UNION,
		0.0,
		0
	)
	_assert(idx == 0 and field.get_layer_count() == 1, "lathe layer should be added at index 0")
	var l := field.get_layer(0)
	_assert(l["source_resource"] is Spline2DResource, "default lathe layer should attach flask Spline2DResource")

	# Hollow interior at belly center should be outside (>0)
	var d_belly := field.evaluate_sdf_3d(Vector3(0.0, -0.10, 0.0))
	_assert(d_belly > 0.1, "hollow flask belly center should be empty (>0.1), got %f" % d_belly)

	# Solid wall near outer belly (r~0.36 at y=-0.22) should be inside (<0)
	var d_wall := field.evaluate_sdf_3d(Vector3(0.36, -0.22, 0.0))
	_assert(d_wall < 0.0, "hollow flask wall at (0.36, -0.22, 0) should be solid (<0), got %f" % d_wall)

	# Axial symmetry check: +X and -Z at same height/radius should match
	var d_wall_z := field.evaluate_sdf_3d(Vector3(0.0, -0.22, -0.36))
	_assert(absf(d_wall - d_wall_z) < 0.001, "lathed flask should be axially symmetric")

	# Solid bottom at (0, -0.45, 0)
	var d_bottom := field.evaluate_sdf_3d(Vector3(0.0, -0.45, 0.0))
	_assert(d_bottom < 0.0, "hollow flask bottom at (0, -0.45, 0) should be solid (<0), got %f" % d_bottom)

	# Open mouth above rim at (0, 0.50, 0)
	var d_mouth := field.evaluate_sdf_3d(Vector3(0.0, 0.50, 0.0))
	_assert(d_mouth > 0.02, "hollow flask mouth at (0, 0.50, 0) should be open (>0.02), got %f" % d_mouth)

	# Bake mesh should produce a valid watertight surface
	var mesh := field.bake_array_mesh(20)
	_assert(mesh != null and mesh.get_surface_count() > 0, "baked flask lathe mesh should have >= 1 surface")


func _test_solid_lathe_zero_axis_seam() -> void:
	var sp := Spline2DResource.new()
	sp.clear()
	sp.set_wrap(false)
	sp.set_default_curve_type(0) # CURVE_LINEAR
	sp.add_point(Vector2(0.0, -0.4))
	sp.add_point(Vector2(0.35, -0.4))
	sp.add_point(Vector2(0.35, 0.4))
	sp.add_point(Vector2(0.0, 0.4))

	var field := SDFFieldResource.new()
	var layer := SDFFieldResource.make_default_layer(SDFFieldResource.LAYER_SOURCE_SPLINE_LATHE, "Solid Cylinder")
	layer["source_resource"] = sp
	layer["lathe_closed"] = true
	layer["radius"] = 0.02 # small rounding
	field.add_layer(layer)

	var d_center := field.evaluate_sdf_3d(Vector3(0.0, 0.0, 0.0))
	_assert(d_center < -0.2, "solid mirrored lathe center should have deep negative SDF (<-0.2), got %f" % d_center)

	var d_outside := field.evaluate_sdf_3d(Vector3(0.6, 0.0, 0.0))
	_assert(d_outside > 0.15, "solid lathe outside point should be positive (>0.15), got %f" % d_outside)


func _test_fluted_lathe() -> void:
	var field := SDFFieldResource.new()
	var layer := SDFFieldResource.make_default_layer(SDFFieldResource.LAYER_SOURCE_SPLINE_LATHE, "Fluted Cauldron")
	layer["source_resource"] = SDFFieldResource.make_lathe_profile_preset("cauldron")
	layer["lathe_flute_count"] = 8
	layer["lathe_flute_depth"] = 0.03
	field.add_layer(layer)

	var r := 0.46
	var y := 0.0
	var d_crest := field.evaluate_sdf_3d(Vector3(r, y, 0.0))
	var ang := PI / 8.0
	var d_trough := field.evaluate_sdf_3d(Vector3(cos(ang) * r, y, sin(ang) * r))
	_assert(absf(d_crest - d_trough) > 0.005, "fluted lathe should differ between crest (%f) and trough (%f)" % [d_crest, d_trough])


func _test_spline3d_and_spline4d_variable_thickness() -> void:
	# Spline3D: (radius, height, wall_thickness)
	var sp3 := Spline3DResource.new()
	sp3.clear()
	sp3.set_wrap(false)
	sp3.set_default_curve_type(0) # CURVE_LINEAR
	sp3.add_point(Vector3(0.30, -0.4, 0.09))  # thick base wall
	sp3.add_point(Vector3(0.30,  0.4, 0.025)) # thin neck wall

	var f3 := SDFFieldResource.new()
	f3.compile_from_spline_lathe(sp3, false, 0.045, 0.0, 0, 0, 0.0, 0, 4, SDFFieldResource.COMBINE_UNION, 0.0)
	var d_thick_base := f3.evaluate_sdf_3d(Vector3(0.30, -0.4, 0.0))
	var d_thin_neck := f3.evaluate_sdf_3d(Vector3(0.30, 0.4, 0.0))
	_assert(d_thick_base < d_thin_neck - 0.04, "Spline3D lathe base (%f) should be thicker than neck (%f)" % [d_thick_base, d_thin_neck])

	# Spline4D: (radius, height, wall_thickness, extra_w)
	var sp4 := Spline4DResource.new()
	sp4.clear()
	sp4.set_wrap(false)
	sp4.set_default_curve_type(0) # CURVE_LINEAR
	sp4.add_point(Vector4(0.30, -0.4, 0.09, 1.0))
	sp4.add_point(Vector4(0.30,  0.4, 0.025, 0.2))

	var f4 := SDFFieldResource.new()
	f4.compile_from_spline_lathe(sp4, false, 0.045, 0.0, 0, 0, 0.0, 0, 4, SDFFieldResource.COMBINE_UNION, 0.0)
	var d4_base := f4.evaluate_sdf_3d(Vector3(0.30, -0.4, 0.0))
	var d4_neck := f4.evaluate_sdf_3d(Vector3(0.30, 0.4, 0.0))
	_assert(d4_base < d4_neck - 0.04, "Spline4D lathe base (%f) should be thicker than neck (%f)" % [d4_base, d4_neck])


func _test_live_source_reactivity_and_undo() -> void:
	var field := SDFFieldResource.new()
	var ur := IdeamUndoRedo.new()
	field.set_undo_redo(ur)

	var sp := SDFFieldResource.make_lathe_profile_preset("flask")
	var layer := SDFFieldResource.make_default_layer(SDFFieldResource.LAYER_SOURCE_SPLINE_LATHE, "Live Flask")
	layer["source_resource"] = sp
	field.add_layer(layer)

	var rev_before := field.get_revision()
	var d_before := field.evaluate_sdf_3d(Vector3(0.55, -0.22, 0.0))
	# Widen belly point outward -> field must auto-recompile via signal
	sp.set_point_position(2, Vector2(0.55, -0.22))
	var rev_after := field.get_revision()
	var d_after := field.evaluate_sdf_3d(Vector3(0.55, -0.22, 0.0))
	_assert(rev_after > rev_before, "mutating source Spline2DResource should bump SDFFieldResource revision")
	_assert(d_after < d_before - 0.05, "widening source Spline2DResource should move SDF wall outward (%f -> %f)" % [d_before, d_after])

	# Undo / redo adding the lathe layer
	_assert(field.get_layer_count() == 1, "layer count should be 1 before undo")
	ur.undo()
	_assert(field.get_layer_count() == 0, "undo should remove lathe layer")
	ur.redo()
	_assert(field.get_layer_count() == 1, "redo should restore lathe layer")


func _test_vector_spline_fit_and_png_export() -> void:
	var vg := VectorGraphicResource.new()
	vg.set_view_box(Rect2(0, 0, 16, 16))
	vg.bind_style_slot(0, Color(0.9, 0.4, 0.2, 1.0), 0, 0)

	# Large spline coordinates far outside [0..16] view box
	var sp := Spline2DResource.create_star(5, 100.0, 45.0, 0.0)
	_assert(vg.add_spline_2d_fitted(sp, 0, -1, 0.5, true, 6, true), "add_spline_2d_fitted should return true")
	_assert(vg.get_base_op_count() == 1, "fitted closed spline should add 1 polygon op")

	var out_path := "user://m2_6_test_vec.png"
	_assert(vg.export_png_file(out_path, Vector2i(64, 64)), "export_png_file should succeed")
	var loaded := Image.load_from_file(ProjectSettings.globalize_path(out_path))
	_assert(loaded != null and loaded.get_size() == Vector2i(64, 64), "exported PNG should reload at 64x64")

	var non_empty := 0
	for y in range(0, 64, 2):
		for x in range(0, 64, 2):
			if loaded.get_pixel(x, y).a > 0.1:
				non_empty += 1
	_assert(non_empty > 20, "exported fitted spline PNG should contain non-empty pixels (got %d)" % non_empty)
	DirAccess.remove_absolute(ProjectSettings.globalize_path(out_path))


func _test_paged_vector_pbr_export() -> void:
	var cache := PagedVectorTileCache.new()
	cache.configure_atlas(16, 2, 2, 4)

	var vg := VectorGraphicResource.new()
	vg.set_view_box(Rect2(0, 0, 16, 16))
	vg.bind_style_slot(0, Color(0.3, 0.65, 0.85, 1.0), 0, 0)
	vg.add_circle(Vector2(8, 8), 5.0, 0)
	_assert(cache.register_tile(0, vg), "register_tile should succeed")
	cache.rasterize_all_registered()

	var base_path := "user://m2_6_test_pbr"
	var res := cache.export_pbr_png_set(base_path)
	_assert(bool(res.get("ok", false)) == true, "export_pbr_png_set should succeed")
	_assert(int(res.get("width", 0)) == 32 and int(res.get("height", 0)) == 32, "atlas PBR export should be 32x32")

	for key in ["albedo_path", "normal_path", "roughness_path"]:
		var p := String(res.get(key, ""))
		var abs_p := ProjectSettings.globalize_path(p)
		_assert(FileAccess.file_exists(p), "exported PBR file should exist: " + p)
		var img := Image.load_from_file(abs_p)
		_assert(img != null and img.get_size() == Vector2i(32, 32), "reloaded PBR PNG should be 32x32: " + p)
		DirAccess.remove_absolute(abs_p)
	cache.release_gpu_resources()


func _test_save_picker_and_link_control() -> void:
	var picker := IdeamAssetPicker.new()
	root.add_child(picker)

	picker.configure_for_save_file("potion_icon", ".png", ".png", &"export_png", "res://textures")
	_assert(picker.get_selection_mode() == IdeamAssetPicker.SELECT_SAVE_FILE, "save picker should enter SELECT_SAVE_FILE mode")
	_assert(picker.resolve_save_path("res://textures", "flask") == "res://textures/flask.png", "resolve_save_path should append .png")
	_assert(picker.resolve_save_path("res://textures", "flask.png") == "res://textures/flask.png", "resolve_save_path should not duplicate .png")
	_assert(picker.resolve_save_path("user://exports", "") == "user://exports/potion_icon.png", "empty filename should fall back to default")

	picker.configure_for_save_file("tile_atlas", "", "_{albedo,normal,roughness}.png", &"export_pbr", "res://")
	_assert(picker.resolve_save_path("res://textures", "cobble.png") == "res://textures/cobble", "PBR base path mode should strip trailing .png")
	_assert(picker.resolve_save_path("user://", "moss") == "user://moss", "PBR base path mode should preserve user:// dir")

	picker.configure_for_save_file("impostor", ".res", ".res", &"save_res", "res://")
	_assert(picker.resolve_save_path("res://meshes", "cauldron_imp") == "res://meshes/cauldron_imp.res", "resolve_save_path should append .res")
	root.remove_child(picker)
	picker.free()

	var link_ctrl := IdeamResourceLinkControl.new()
	root.add_child(link_ctrl)
	link_ctrl.set_expected_class(&"SplineResource")
	link_ctrl.set_allowed_classes(PackedStringArray(["Spline2DResource", "Spline3DResource", "Spline4DResource"]))
	_assert(link_ctrl.get_allowed_classes().size() == 3, "link control should store 3 allowed spline classes")
	var sp := SDFFieldResource.make_lathe_profile_preset("cauldron")
	var link := IdeamResourceLink.from_resource(sp, &"SplineResource")
	link_ctrl.set_link(link)
	_assert(link_ctrl.get_link() != null and not link_ctrl.get_link().is_empty(), "link control should hold bound cauldron spline link")
	root.remove_child(link_ctrl)
	link_ctrl.free()


func _test_ui_controls_lifecycle() -> void:
	var sdf_ed := SDFFieldEditorControl.new()
	root.add_child(sdf_ed)
	var field := SDFFieldResource.new()
	field.add_primitive_layer(SDFFieldResource.LAYER_SOURCE_SPLINE_LATHE)
	sdf_ed.set_sdf_field(field)
	sdf_ed.refresh_view()
	root.remove_child(sdf_ed)
	sdf_ed.free()

	var vg_ed := VectorGraphicEditorControl.new()
	root.add_child(vg_ed)
	var vg := VectorGraphicResource.new()
	vg_ed.set_graphic(vg)
	vg_ed.refresh_view()
	root.remove_child(vg_ed)
	vg_ed.free()

	var atlas_ed := PagedVectorTileAtlasEditorControl.new()
	root.add_child(atlas_ed)
	var cache := PagedVectorTileCache.new()
	cache.configure_atlas(16, 2, 2, 4)
	atlas_ed.set_cache(cache)
	atlas_ed.refresh_view()
	cache.release_gpu_resources()
	root.remove_child(atlas_ed)
	atlas_ed.free()

	var imp_ed := OctahedralImpostorEditorControl.new()
	root.add_child(imp_ed)
	var atlas := OctahedralImpostorAtlas.new()
	imp_ed.set_atlas(atlas)
	imp_ed.refresh_view()
	root.remove_child(imp_ed)
	imp_ed.free()


func _init() -> void:
	_test_lathe_presets()
	_test_hollow_flask_lathe_and_mesh()
	_test_solid_lathe_zero_axis_seam()
	_test_fluted_lathe()
	_test_spline3d_and_spline4d_variable_thickness()
	_test_live_source_reactivity_and_undo()
	_test_vector_spline_fit_and_png_export()
	_test_paged_vector_pbr_export()
	_test_save_picker_and_link_control()
	_test_ui_controls_lifecycle()

	if _failures.is_empty():
		print("TEST_M2_6_PASS: All SDF spline lathe and vector-to-texture export checks passed!")
		quit(0)
	else:
		push_error("TEST_M2_6_FAIL: %d failures" % _failures.size())
		quit(1)
