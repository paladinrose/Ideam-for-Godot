extends SceneTree

var _failures: Array[String] = []


func _assert(cond: bool, msg: String) -> void:
	if not cond:
		_failures.append(msg)
		push_error("ASSERT FAILED: " + msg)


func _test_task_domains() -> void:
	_assert(IdeamTaskRegistry.get_ui_transform_matrix(&"Compute").size() == 5, "Compute domain should expose 5 transform logics")
	var geo_tx := IdeamTaskRegistry.get_ui_transform_matrix(&"IdeamGeometry")
	_assert(geo_tx.size() >= 12, "IdeamGeometry should expose at least 12 transform logics (including SDFBytecodeEval), got %d" % geo_tx.size())


func _test_sdf_base_and_delta_stream() -> void:
	var field := SDFFieldResource.new()
	field.add_box_3d(Vector3.ZERO, Vector3(1.0, 1.0, 1.0), 0, SDFFieldResource.COMBINE_UNION, 0.0)
	field.add_sphere_3d(Vector3(0.0, 0.8, 0.0), 0.55, 1, SDFFieldResource.COMBINE_SMOOTH_UNION, 0.15)
	var base_count := field.get_base_op_count()
	_assert(base_count == 3, "Expected 3 base ops (box, sphere, smooth_union), got %d" % base_count)
	_assert(field.get_delta_op_count() == 0, "Expected 0 initial delta ops")

	# Solid inside the box before delta carve
	var carve_pos := Vector3(0.0, 0.0, 0.65)
	var d_before := field.evaluate_sdf_3d(carve_pos)
	_assert(d_before < 0.0, "Point inside box should be negative before carve, got %f" % d_before)

	# Append O(1) per-instance carve sphere: base_op_count MUST remain immutable
	field.append_delta_carve_sphere(carve_pos, 0.45, 0.04, 2)
	_assert(field.get_base_op_count() == base_count, "Base op count must stay immutable after delta carve")
	_assert(field.get_delta_op_count() == 2, "Delta op count should be 2 (prim + combine)")

	var d_after := field.evaluate_sdf_3d(carve_pos)
	_assert(d_after > 0.0, "Point at carve center should flip positive (empty), got %f" % d_after)

	# Clear deltas restores exact original distance
	field.clear_deltas()
	var d_restored := field.evaluate_sdf_3d(carve_pos)
	_assert(absf(d_restored - d_before) < 0.0001, "clear_deltas() must restore exact base SDF")

	# SSBO byte layout: 32B header + 32B * op_count
	var ssbo := field.pack_instructions_ssbo()
	_assert(ssbo.size() == 32 + base_count * 32, "Expected instruction SSBO %d bytes, got %d" % [32 + base_count * 32, ssbo.size()])

	# Texture image packing: 2 RGBA32F texels per instruction
	var inst_img := field.build_instruction_texture_image()
	_assert(inst_img != null and inst_img.get_width() == base_count * 2, "Instruction image width should be 2 * ops")
	_assert(inst_img.get_format() == Image.FORMAT_RGBAF, "Instruction image format should be FORMAT_RGBAF")

	# Smooth blend sample metadata check
	var sample := field.evaluate_sample_3d(Vector3(0.0, 0.95, 0.0))
	_assert(sample.has("distance") and sample.has("style_a") and sample.has("style_b") and sample.has("blend"), "evaluate_sample_3d missing keys")

	# Normal gradient check
	var grad := field.evaluate_gradient_3d(Vector3(1.0, 0.0, 0.0))
	_assert(absf(grad.length() - 1.0) < 0.02, "Gradient normal must be unit length")

	# Bake 2D & 3D
	var grid_2d := field.bake_to_sdf_grid_2d(Vector2i(16, 16), Rect2(-2, -2, 4, 4))
	_assert(grid_2d != null and grid_2d.get_resolution() == Vector2i(16, 16), "bake_to_sdf_grid_2d failed")
	var vol_bytes := field.bake_3d_distance_field_bytes(Vector3i(8, 8, 8), AABB(Vector3(-1, -1, -1), Vector3(2, 2, 2)))
	_assert(vol_bytes.size() == 8 * 8 * 8 * 4, "3D baked float32 volume byte count mismatch")


func _test_four_domain_emitters() -> void:
	# 1. Geometry (Polygon2DResource)
	var poly := Polygon2DResource.new()
	poly.set_vertices(PackedVector2Array([Vector2(-1, -1), Vector2(1, -1), Vector2(1, 1), Vector2(-1, 1)]))
	var f_poly := SDFFieldResource.new()
	f_poly.compile_from_polygon_2d(poly, 0.0, 0)
	_assert(f_poly.evaluate_sdf_2d(Vector2.ZERO) < 0.0, "Polygon2D SDF center should be inside")
	_assert(f_poly.evaluate_sdf_2d(Vector2(2.0, 0.0)) > 0.0, "Polygon2D SDF far point should be outside")

	# 2. Splines (Spline2DResource, Spline3DResource, CSGSplineNode3D)
	var sp2 := Spline2DResource.new()
	sp2.setup_from_vertices(PackedVector2Array([Vector2(-1, -1), Vector2(1, -1), Vector2(1, 1), Vector2(-1, 1)]), true)
	var f_sp2 := SDFFieldResource.new()
	f_sp2.compile_from_spline_2d(sp2, 0.05, true, 0, 4)
	_assert(f_sp2.get_base_op_count() >= 1 and f_sp2.evaluate_sdf_2d(Vector2.ZERO) < 0.0, "Spline2D SDF compile failed (ops=%d, d=%f, pts=%d)" % [f_sp2.get_base_op_count(), f_sp2.evaluate_sdf_2d(Vector2.ZERO), sp2.get_smoothed_points(4).size()])

	var sp3 := Spline3DResource.new()
	sp3.add_point(Vector3(-1, 0, 0))
	sp3.add_point(Vector3(1, 0, 0))
	var f_sp3 := SDFFieldResource.new()
	f_sp3.compile_from_spline_3d(sp3, 0.2, 0, 4, 0.02)
	_assert(f_sp3.evaluate_sdf_3d(Vector3.ZERO) < 0.0, "Spline3D tube SDF origin should be inside")

	var csg_root := CSGSplineNode3D.new()
	csg_root.spline_3d_resource = sp3
	csg_root.tube_radius = 0.25
	var f_csg := SDFFieldResource.new()
	f_csg.compile_from_csg_spline_node(csg_root, 1)
	_assert(f_csg.get_base_op_count() >= 1 and f_csg.evaluate_sdf_3d(Vector3.ZERO) < 0.0, "CSGSplineNode3D SDF compile failed")
	csg_root.free()

	# 3. Tiles (WallpaperTilingResource)
	var wt := WallpaperTilingResource.new()
	var f_tile := SDFFieldResource.new()
	f_tile.compile_from_wallpaper_tiling(wt, 0, 4, true)
	_assert(f_tile.get_base_op_count() >= 3, "WallpaperTilingResource SDF compile should emit fold + poly + pop")

	# 4. Design (FormScaffoldResource & BlueprintResource)
	var scaffold := FormScaffoldResource.new()
	scaffold.call("set_archetype", FormScaffoldResource.SCAFFOLD_ARCHETYPE_BIPED_NORMAL)
	var f_scaf := SDFFieldResource.new()
	f_scaf.compile_from_form_scaffold(scaffold, 0.04)
	_assert(f_scaf.get_base_op_count() >= 10, "FormScaffoldResource SDF compile should emit Loomis primitives")

	var bp := BlueprintResource.new()
	bp.populate_sample_room()
	bp.rebuild_reactive_layers()
	var f_bp := SDFFieldResource.new()
	f_bp.compile_from_blueprint(bp, 0)
	_assert(f_bp.get_base_op_count() >= 4, "BlueprintResource SDF compile should emit walls & aperture cutouts")


func _test_vector_graphic_and_palette() -> void:
	var pal := PaletteBudgetResource.new()
	pal.set_tier_clamp(BudgetDistributionResource.FOCUS_BACKGROUND, 0.0, 0.4, 0.2, 0.75, false)

	var vg := VectorGraphicResource.new()
	vg.view_box = Rect2(0.0, 0.0, 1.0, 1.0)
	vg.palette_budget = pal
	vg.bind_style_slot(0, Color(1.0, 0.0, 0.0, 1.0), 99, BudgetDistributionResource.FOCUS_BACKGROUND, false)
	vg.bind_style_slot(1, Color(0.1, 0.9, 0.2, 1.0), 99, BudgetDistributionResource.FOCUS_HERO_OUTLIER, true)
	vg.resolve_palette_slots(false)

	var clamped_bg := vg.get_style_slot_color(0)
	_assert(clamped_bg.s <= 0.41, "Background style slot should obey PaletteBudget saturation clamp, got %f" % clamped_bg.s)

	vg.add_circle(Vector2(0.5, 0.5), 0.25, 0, -1, 0.0)
	vg.add_cubic_bezier(Vector2(0.1, 0.1), Vector2(0.3, 0.8), Vector2(0.7, 0.2), Vector2(0.9, 0.9), 0, 0.03)
	vg.add_arc(Vector2(0.5, 0.5), 0.35, 0.0, 3.14159, 0, 0.02)

	var base_ops := vg.get_base_op_count()
	_assert(base_ops == 3, "Expected 3 base vector ops, got %d" % base_ops)

	var center_before := vg.sample_color(Vector2(0.5, 0.5), 0.002)
	_assert(center_before.a > 0.9, "Base circle center should be opaque")

	# Append surface-mark splash overlay (must keep base_ops immutable)
	vg.append_surface_mark_splash(Vector2(0.5, 0.5), 0.12, 12345, 1, 1.0)
	vg.append_surface_mark_scratch(Vector2(0.05, 0.05), Vector2(0.95, 0.05), 0.02, 1, 1.0)
	_assert(vg.get_base_op_count() == base_ops, "Surface marks must not modify immutable base_op_count")
	_assert(vg.get_overlay_op_count() >= 5, "Splash + scratch should append overlay ops")

	var center_after := vg.sample_color(Vector2(0.5, 0.5), 0.002)
	_assert(center_after.g > center_before.g + 0.3, "Green splash overlay should tint center pixel")

	# Verify SSBO layout: 32B header + 64B * (base + overlay)
	var ops_ssbo := vg.pack_ops_ssbo()
	var expected_bytes := 32 + (vg.get_base_op_count() + vg.get_overlay_op_count()) * 64
	_assert(ops_ssbo.size() == expected_bytes, "Vector ops SSBO expected %d bytes, got %d" % [expected_bytes, ops_ssbo.size()])
	var styles_ssbo := vg.pack_style_slots_ssbo()
	_assert(styles_ssbo.size() == 2 * 32, "Vector style slots SSBO expected 64 bytes, got %d" % styles_ssbo.size())

	# Rasterize & compile to SDF field
	var img := vg.rasterize_to_image(Vector2i(32, 32))
	_assert(img != null and img.get_width() == 32 and img.get_height() == 32, "rasterize_to_image failed")
	var f_vg := SDFFieldResource.new()
	f_vg.compile_from_vector_graphic(vg)
	_assert(f_vg.get_base_op_count() > 0, "compile_from_vector_graphic produced empty stream")


func _test_gpu_bridge_and_shaders() -> void:
	var sdf_shader := load("res://addons/ideam/shaders/sdf/ideam_sdf_raymarch_pbr.gdshader") as Shader
	_assert(sdf_shader != null, "Failed to load ideam_sdf_raymarch_pbr.gdshader")
	var vec_shader := load("res://addons/ideam/shaders/sdf/ideam_vector_2d.gdshader") as Shader
	_assert(vec_shader != null, "Failed to load ideam_vector_2d.gdshader")

	var field := SDFFieldResource.new()
	field.add_sphere_3d(Vector3.ZERO, 0.75, 0)
	var weathering := SurfaceAccumulationProfile.create_gravity_weathering_preset()
	var pal := PaletteBudgetResource.new()
	var bridge := SDFGpuBridge.new()

	var mat := ShaderMaterial.new()
	mat.shader = sdf_shader
	var ok := bridge.bind_sdf_to_shader_material(mat, field, weathering, pal, BudgetDistributionResource.FOCUS_BACKGROUND)
	_assert(ok, "SDFGpuBridge.bind_sdf_to_shader_material returned false")
	_assert(mat.get_shader_parameter("sdf_base_op_count") == 1, "Shader param sdf_base_op_count mismatch")
	_assert(mat.get_shader_parameter("sdf_inst_tex") != null, "Shader param sdf_inst_tex should be bound (RD or fallback ImageTexture)")

	var vg := VectorGraphicResource.new()
	vg.bind_style_slot(0, Color(0.8, 0.3, 0.2, 1.0))
	vg.add_circle(Vector2(0.5, 0.5), 0.3, 0)
	var vtex := bridge.sync_vector_graphic_texture_2d(vg, Vector2i(32, 32))
	_assert(vtex != null, "sync_vector_graphic_texture_2d returned null")

	bridge.release_gpu_resources()


func _init() -> void:
	_test_task_domains()
	_test_sdf_base_and_delta_stream()
	_test_four_domain_emitters()
	_test_vector_graphic_and_palette()
	_test_gpu_bridge_and_shaders()

	if _failures.is_empty():
		print("TEST_M2_1_SDF_VECTOR_IR: ALL PASSED")
		quit(0)
	else:
		push_error("TEST_M2_1_SDF_VECTOR_IR: %d FAILED" % _failures.size())
		quit(1)
