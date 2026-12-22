extends SceneTree

var _failures: Array[String] = []


func _assert(cond: bool, msg: String) -> void:
	if not cond:
		_failures.append(msg)
		push_error("ASSERT FAILED: " + msg)


func _test_loomis_primitives_and_metamorphic() -> void:
	var scaffold := FormScaffoldResource.new()
	scaffold.call("set_archetype", FormScaffoldResource.SCAFFOLD_ARCHETYPE_BIPED_NORMAL)

	var f_base := SDFFieldResource.new()
	f_base.compile_from_form_scaffold(scaffold, 0.04)
	_assert(f_base.get_base_op_count() >= 10, "Loomis biped scaffold should emit >= 10 SDF ops, got %d" % f_base.get_base_op_count())
	var d_far := f_base.evaluate_sdf_3d(Vector3(10.0, 10.0, 10.0))
	_assert(d_far > 5.0 and is_finite(d_far), "Exterior SDF sample should be positive finite, got %f" % d_far)

	# Metamorphic phase evolution across hypertrophy, biomass graft, radial proliferation, chain extrusion, and branch eruption
	var meta := MetamorphicMutationResource.new()
	meta.add_rule("hypertrophy", "*", 1, 0.0, 1.0, 1.0, Vector3(0.0, 0.1, 0.0), Vector3.ZERO, Vector3(1.5, 1.3, 1.5), true)
	meta.add_rule("biomass", "*", 6, 0.1, 0.9, 1.0, Vector3(0.3, 0.2, 0.1), Vector3.ZERO, Vector3(1.2, 1.2, 1.2), true)
	meta.add_rule("radial", "*", 2, 0.2, 1.0, 1.0, Vector3(0.0, 0.2, 0.0), Vector3.ZERO, Vector3.ONE, true)
	meta.add_rule("chain", "*", 3, 0.1, 1.0, 1.0, Vector3(0.0, 0.4, 0.2), Vector3.ZERO, Vector3.ONE, true)
	meta.add_rule("branch", "*", 4, 0.2, 1.0, 1.0, Vector3(0.0, 0.5, 0.0), Vector3.ZERO, Vector3.ONE, true)

	var f_p0 := SDFFieldResource.new()
	f_p0.compile_from_metamorphic_scaffold(scaffold, meta, 0.0, 0.04)
	var f_p1 := SDFFieldResource.new()
	f_p1.compile_from_metamorphic_scaffold(scaffold, meta, 1.0, 0.04)
	_assert(f_p1.get_base_op_count() > f_p0.get_base_op_count(), "Metamorphic phase=1.0 should emit extra graft/eruption ops (%d vs %d)" % [f_p1.get_base_op_count(), f_p0.get_base_op_count()])

	var b0 := f_p0.get_bounds_3d()
	var b1 := f_p1.get_bounds_3d()
	_assert(b1.size.length() > b0.size.length() - 1e-4, "Metamorphic phase=1.0 bounds should expand or match baseline")


func _test_blueprint_and_aperture_cutouts() -> void:
	# Explicit wall + arched ApertureCutoutPod test
	var f_wall := SDFFieldResource.new()
	f_wall.add_box_3d(Vector3(0.0, 1.5, 0.0), Vector3(3.0, 1.5, 0.2), 0)
	var d_solid := f_wall.evaluate_sdf_3d(Vector3(0.0, 1.0, 0.0))
	_assert(d_solid < -0.1, "Wall interior should be solid before aperture cutout, got %f" % d_solid)

	f_wall.subtract_aperture_cutout(
		Vector3(0.0, 1.0, 0.0),
		Vector3(0.5, 1.0, 0.4),
		0.4,
		0.5,
		Transform3D.IDENTITY,
		0
	)
	var d_hole := f_wall.evaluate_sdf_3d(Vector3(0.0, 1.0, 0.0))
	var d_jamb := f_wall.evaluate_sdf_3d(Vector3(2.0, 1.0, 0.0))
	_assert(d_hole > 0.05, "Arched aperture center should be hollow after cutout, got %f" % d_hole)
	_assert(d_jamb < -0.1, "Adjacent wall outside aperture should remain solid, got %f" % d_jamb)

	# BlueprintCore room with door, window, and archway
	var bp := BlueprintResource.new()
	bp.add_space_polygon("Hall", PackedVector2Array([
		Vector2(-3.0, -2.0),
		Vector2(3.0, -2.0),
		Vector2(3.0, 2.0),
		Vector2(-3.0, 2.0),
	]), 0x03010000, 0, 0.0, 3.0)
	bp.add_feature_symbol(BlueprintResource.SYMBOL_DOOR_SINGLE, Vector2(0.0, -2.0), 1.0, 2.1, 0.0, "D1")
	bp.add_feature_symbol(BlueprintResource.SYMBOL_ARCHWAY, Vector2(0.0, 2.0), 1.2, 2.2, 0.0, "A1")
	bp.rebuild_reactive_layers()

	var f_bp := SDFFieldResource.new()
	f_bp.compile_from_blueprint(bp, 0)
	_assert(f_bp.get_base_op_count() >= 6, "Blueprint with archway should emit walls + cutout ops, got %d" % f_bp.get_base_op_count())
	_assert(f_bp.evaluate_sdf_3d(Vector3(0.0, 1.0, -2.0)) > 0.0, "Blueprint door center should be carved open")
	_assert(f_bp.evaluate_sdf_3d(Vector3(0.0, 1.0, 2.0)) > 0.0, "Blueprint archway center should be carved open")


func _test_wallpaper_folds_and_theme_material_blend() -> void:
	var wt_p4m := WallpaperTilingResource.new()
	wt_p4m.call("set_wallpaper_group", WallpaperTilingResource.WALLPAPER_P4M)
	var f_p4m := SDFFieldResource.new()
	f_p4m.compile_from_wallpaper_tiling(wt_p4m, 0, 6, true)
	var t1: Vector2 = wt_p4m.get_translation_vector_t1()
	var t2: Vector2 = wt_p4m.get_translation_vector_t2()
	var d_a := f_p4m.evaluate_sdf_2d(0.18 * t1 + 0.07 * t2)
	var d_b := f_p4m.evaluate_sdf_2d(0.07 * t1 + 0.18 * t2)
	var d_c := f_p4m.evaluate_sdf_2d(0.82 * t1 + 0.93 * t2)
	_assert(absf(d_a - d_b) < 0.001, "P4M wallpaper fold should enforce diagonal mirror symmetry (%f vs %f)" % [d_a, d_b])
	_assert(absf(d_a - d_c) < 0.001, "P4M wallpaper fold should enforce 4-fold lattice symmetry (%f vs %f)" % [d_a, d_c])

	var wt_p6m := WallpaperTilingResource.new()
	wt_p6m.call("set_wallpaper_group", WallpaperTilingResource.WALLPAPER_P6M)
	var f_p6m := SDFFieldResource.new()
	f_p6m.compile_from_wallpaper_tiling(wt_p6m, 0, 6, true)
	var d_hex := f_p6m.evaluate_sdf_2d(Vector2(0.2, 0.1))
	_assert(is_finite(d_hex), "P6M wallpaper fold evaluation must be finite")

	# Theme3DResource / Style3DResource / PaletteBudgetResource binding + smooth-union blend
	var theme := Theme3DResource.new()
	var s0 := Style3DResource.new()
	s0.semantic_role_id = 0x01010000 # SEMANTIC_ROLE_SURFACE_WALL
	var m0 := StandardMaterial3D.new()
	m0.albedo_color = Color(1.0, 0.0, 0.0, 1.0)
	m0.roughness = 0.72
	m0.metallic = 0.1
	s0.material_override = m0
	theme.add_style_rule(s0)

	var pal := PaletteBudgetResource.new()
	pal.set_tier_clamp(BudgetDistributionResource.FOCUS_BACKGROUND, 0.0, 0.35, 0.15, 0.80, false)

	var shader := load("res://addons/ideam/shaders/sdf/ideam_sdf_raymarch_pbr.gdshader") as Shader
	var smat := ShaderMaterial.new()
	smat.shader = shader
	var bridge := SDFGpuBridge.new()
	_assert(bridge.bind_theme_3d_to_shader_material(smat, theme, pal, BudgetDistributionResource.FOCUS_BACKGROUND), "bind_theme_3d_to_shader_material failed")
	var bound_col: Color = smat.get_shader_parameter("style_color_0")
	_assert(bound_col.s <= 0.36, "Theme3D material color should obey PaletteBudget saturation clamp, got %f" % bound_col.s)
	var rough_lo: Vector4 = smat.get_shader_parameter("style_roughness")
	_assert(absf(rough_lo.x - 0.72) < 0.01, "Theme3D roughness should propagate to style_roughness.x")

	# Smooth-union fillet blend between style slot 0 and style slot 1
	var f_blend := SDFFieldResource.new()
	f_blend.add_sphere_3d(Vector3(-0.35, 0.0, 0.0), 0.5, 0, SDFFieldResource.COMBINE_UNION, 0.0)
	f_blend.add_sphere_3d(Vector3(0.35, 0.0, 0.0), 0.5, 1, SDFFieldResource.COMBINE_SMOOTH_UNION, 0.25)
	var mid_sample := f_blend.evaluate_sample_3d(Vector3(0.0, 0.0, 0.0))
	var blend_val := float(mid_sample["blend"])
	_assert(blend_val > 0.1 and blend_val < 0.9, "Smooth-union fillet midpoint should blend style slots (got %f)" % blend_val)


func _test_sdf_volume_node_transitions_and_baking() -> void:
	var field := SDFFieldResource.new()
	field.add_sphere_3d(Vector3.ZERO, 0.7, 0)

	var atlas := OctahedralImpostorAtlas.new()
	_assert(atlas.bake_from_sdf_field(field, 4, 16, true), "Impostor bake failed")

	var cache := PagedVectorTileCache.new()
	cache.configure_atlas(16, 2, 2, 2)
	var vg := VectorGraphicResource.new()
	vg.bind_style_slot(0, Color(0.85, 0.45, 0.25, 1.0))
	vg.add_circle(Vector2(0.5, 0.5), 0.35, 0)
	cache.register_tile(0, vg, Rect2(0, 0, 1, 1), null, true, 2.0, 0.5)

	var vol := SDFVolumeNode3D.new()
	root.add_child(vol)
	vol.render_mode = SDFVolumeNode3D.MODE_AUTO_TIER
	vol.sdf_field = field
	vol.impostor_atlas = atlas
	vol.vector_tile_cache = cache

	var mesh := vol.bake_array_mesh(14)
	_assert(mesh != null and mesh.get_surface_count() > 0, "SDFVolumeNode3D.bake_array_mesh produced empty mesh")

	var concave := vol.bake_collision_shape(false, 12)
	var convex := vol.bake_collision_shape(true, 12)
	_assert(concave is ConcavePolygonShape3D, "bake_collision_shape(false) should return ConcavePolygonShape3D")
	_assert(convex is ConvexPolygonShape3D, "bake_collision_shape(true) should return ConvexPolygonShape3D")

	vol.set_active_render_tier(0)
	_assert(vol.get_active_representation_name() == "IMPOSTOR", "Tier 0 should be IMPOSTOR")
	vol.set_active_render_tier(1)
	_assert(vol.get_active_representation_name() == "BAKED_MESH", "Tier 1 should be BAKED_MESH")
	_assert(vol.apply_paged_vector_tile(0), "apply_paged_vector_tile(0) failed")
	_assert(vol.get_active_representation_name() == "BAKED_MESH_VECTOR_TILE", "Tier 2 should be BAKED_MESH_VECTOR_TILE")

	# Auto-promote to LIVE_SDF on live CSG carve
	vol.carve_sphere(Vector3(0.0, 0.0, 0.0), 0.45, 0.04, 1)
	_assert(vol.get_active_representation_name() == "LIVE_SDF", "carve_sphere in MODE_AUTO_TIER must promote to LIVE_SDF")
	_assert((vol.get_entity_flags() & RenderTierClassifier.FLAG_DIRTY_SDF_DELTA) != 0, "carve_sphere must set DIRTY_SDF_DELTA")
	_assert((vol.get_entity_flags() & RenderTierClassifier.FLAG_NEEDS_PHYSICS_REBAKE) != 0, "carve_sphere must set NEEDS_PHYSICS_REBAKE")
	_assert(field.evaluate_sdf_3d(Vector3.ZERO) > 0.2, "Carved sphere center should now be empty (d > 0.2)")

	vol.transition_to_baked_mesh()
	_assert(vol.get_active_representation_name() == "BAKED_MESH", "transition_to_baked_mesh failed")

	vol.queue_free()
	cache.release_gpu_resources()


func _test_svg_subset_io() -> void:
	var svg_xml := """<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16" width="16" height="16">
  <defs>
    <linearGradient id="g1"><stop offset="0%" stop-color="#3388FF"/><stop offset="100%" stop-color="#1144AA"/></linearGradient>
  </defs>
  <filter id="blur_skip"><feGaussianBlur stdDeviation="2"/></filter>
  <text x="1" y="14">IgnoreMe</text>
  <rect x="1" y="1" width="6" height="6" rx="1" fill="url(#g1)" stroke="#FFFFFF" stroke-width="0.5"/>
  <circle cx="11" cy="5" r="3" fill="#E05040"/>
  <ellipse cx="11" cy="12" rx="3" ry="2" fill="#40C070"/>
  <polygon points="1,10 5,10 3,15" fill="#F0C030"/>
  <path d="M 1 8 L 4 8 H 6 V 10 Q 8 12 6 14 C 5 15 3 15 2 14 A 2 2 0 0 1 1 12 Z" fill="#8866CC" stroke="#222222" stroke-width="0.5"/>
</svg>"""
	var vg := VectorGraphicResource.new()
	var rep := vg.import_svg_string(svg_xml)
	_assert(bool(rep["ok"]), "SVG subset import failed")
	_assert(int(rep["imported_ops"]) >= 8, "Expected >= 8 imported SVG ops, got %d" % int(rep["imported_ops"]))
	_assert(int(rep["skipped_elements"]) >= 2, "Expected filter+text skipped (>=2), got %d" % int(rep["skipped_elements"]))

	var img := vg.rasterize_to_image(Vector2i(32, 32))
	_assert(img != null and img.get_pixel(8, 8).a > 0.5, "Imported SVG rect interior should rasterize opaque")

	var exported := vg.export_svg_string(true, 1.0, false)
	_assert(exported.begins_with("<svg") and exported.contains("viewBox=\"0 0 16 16\""), "Exported SVG header/viewBox invalid")
	var vg2 := VectorGraphicResource.new()
	var rep2 := vg2.import_svg_string(exported)
	_assert(bool(rep2["ok"]) and vg2.get_base_op_count() == vg.get_base_op_count(), "SVG round-trip op count mismatch (%d vs %d)" % [vg2.get_base_op_count(), vg.get_base_op_count()])


func _test_icon_editor_16x16() -> void:
	var ed := VectorIconEditorControl.new()
	root.add_child(ed)
	_assert(ed.get_domain_tool_id() == &"VectorIconEditor16x16", "Unexpected DomainTool ID")
	ed.create_new_icon(16)

	var snapped := ed.snap_point(Vector2(3.4, 7.6))
	_assert(snapped == Vector2(3.0, 8.0), "snap_point(3.4, 7.6) should snap to (3, 8), got %s" % str(snapped))

	ed.add_snapped_rect(Vector2(1.2, 1.4), Vector2(14.8, 14.6), 1.0, 0, -1, 0.0)
	ed.add_snapped_circle(Vector2(8.1, 7.9), 3.6, 1, -1, 0.0)
	ed.add_snapped_polygon(PackedVector2Array([Vector2(4.2, 12.1), Vector2(11.8, 12.3), Vector2(8.0, 9.2)]), 2)
	ed.add_snapped_line(Vector2(2.3, 2.1), Vector2(13.7, 2.2), 3, 1.0)
	ed.add_snapped_quadratic_bezier(Vector2(2.0, 14.0), Vector2(8.0, 10.4), Vector2(14.0, 14.0), 3, 1.0)

	# Live PaletteBudgetResource color swap
	var pal := PaletteBudgetResource.new()
	pal.set_tier_clamp(BudgetDistributionResource.FOCUS_BACKGROUND, 0.0, 0.15, 0.2, 0.8, false)
	ed.palette_budget = pal
	var col_after := ed.vector_graphic.get_style_slot_color(0)
	_assert(col_after.s <= 0.16, "Icon editor palette swap should clamp slot 0 saturation, got %f" % col_after.s)

	var svg_out := ed.export_icon_svg_string()
	_assert(svg_out.contains("viewBox=\"0 0 16 16\"") and svg_out.contains("<circle") and svg_out.contains("<rect"), "Exported 16x16 icon SVG missing expected primitives")
	var out_path := "user://m2_3_test_icon_16x16.svg"
	_assert(ed.export_icon_svg_file(out_path), "export_icon_svg_file failed")
	_assert(FileAccess.file_exists(out_path), "Exported icon SVG file does not exist on disk")

	var preview := ed.render_preview_image(Vector2i(32, 32))
	_assert(preview != null and preview.get_width() == 32, "render_preview_image failed")
	ed.queue_free()


func _test_m2_done_gate_wave_pipeline() -> void:
	var t0 := Time.get_ticks_usec()

	var clf := RenderTierClassifier.new()
	clf.eye_left = Vector3(-0.032, 1.6, 0.0)
	clf.eye_right = Vector3(0.032, 1.6, 0.0)
	var positions := PackedVector3Array([
		Vector3(0, 1, -120.0),
		Vector3(0, 1, -35.0),
		Vector3(0, 1, -8.0),
		Vector3(0, 1, -2.5),
	])
	var radii := PackedFloat32Array([1.0, 1.0, 1.0, 1.0])
	var flags := PackedInt32Array([0, 0, RenderTierClassifier.FLAG_HERO_LIGHT_PRIORITY, RenderTierClassifier.FLAG_DIRTY_SDF_DELTA])
	var prev := PackedByteArray([0, 1, 2, 3])
	var tier_res := clf.classify_batch(positions, radii, flags, prev)
	var masks: PackedInt32Array = tier_res["group_masks"]

	var f_hero := SDFFieldResource.new()
	f_hero.add_sphere_3d(Vector3.ZERO, 0.8, 0)
	f_hero.append_delta_carve_sphere(Vector3(0.0, 0.0, 0.5), 0.25, 0.04, 1)

	var bridge := SDFGpuBridge.new()
	var comp := bridge.compact_dirty_delta_batch([f_hero], PackedInt32Array([masks[3]]))
	_assert(int(comp["compacted_op_count"]) == 2, "Wave delta compact should compact hero carve")

	var rebake := PhysicsSimBridge.evaluate_sdf_rebake_budget(positions, masks, clf.eye_left, 2, true)
	var admitted: PackedInt32Array = rebake["admitted_indices"]
	_assert(admitted.size() >= 1, "Wave physics budget should rebake dirty hero entity")

	var hero_wave := DataOrientedLighting.evaluate_hero_light_wave(
		positions,
		PackedFloat32Array([1.0, 1.0, 2.0, 1.5]),
		PackedFloat32Array([8.0, 8.0, 12.0, 10.0]),
		masks,
		clf.eye_left,
		100.0,
		0.05
	)
	_assert(hero_wave.has("selected_indices"), "Wave hero light evaluation returned invalid dictionary")

	var elapsed_ms := float(Time.get_ticks_usec() - t0) / 1000.0
	print("M2_DONE_GATE_WAVE_MS=%.3f" % elapsed_ms)
	_assert(elapsed_ms < 11.0, "M2 Done Gate wave exceeded 11ms VR frame budget: %.3f ms" % elapsed_ms)


func _init() -> void:
	_test_loomis_primitives_and_metamorphic()
	_test_blueprint_and_aperture_cutouts()
	_test_wallpaper_folds_and_theme_material_blend()
	_test_sdf_volume_node_transitions_and_baking()
	_test_svg_subset_io()
	_test_icon_editor_16x16()
	_test_m2_done_gate_wave_pipeline()

	if _failures.is_empty():
		print("TEST_M2_3_EMITTERS_SVG_ICON_EDITOR: ALL PASSED")
		quit(0)
	else:
		push_error("TEST_M2_3_EMITTERS_SVG_ICON_EDITOR: %d FAILED" % _failures.size())
		quit(1)
