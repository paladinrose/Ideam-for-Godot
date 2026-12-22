extends SceneTree

var _failures: Array[String] = []


func _assert(cond: bool, msg: String) -> void:
	if not cond:
		_failures.append(msg)
		push_error("ASSERT FAILED: " + msg)


func _test_task_domains() -> void:
	_assert(IdeamTaskRegistry.get_ui_metadata_matrix(&"Primitives").size() == 2, "Primitives should expose 2 metadata logics (including RenderTierClassifier)")
	_assert(IdeamTaskRegistry.get_ui_transform_matrix(&"IdeamMesh").size() == 25, "IdeamMesh should expose 25 transform logics (including ImpostorAnglePack)")
	_assert(IdeamTaskRegistry.get_ui_transform_matrix(&"IdeamGeometry").size() == 14, "IdeamGeometry should expose 14 transform logics (including VectorTileDirtyEval + SDFDeltaCompact)")
	_assert(IdeamTaskRegistry.get_ui_query_matrix(&"IdeamPhysics").size() == 3, "IdeamPhysics should expose 3 query logics (including SDFColliderRebakeBudget)")


func _test_wave1_render_tier_classifier() -> void:
	var clf := RenderTierClassifier.new()
	clf.eye_left = Vector3(-0.032, 0.0, 0.0)
	clf.eye_right = Vector3(0.032, 0.0, 0.0)
	clf.focal_scale = 900.0
	clf.tier0_max_px = 24.0
	clf.tier1_max_px = 96.0
	clf.tier2_max_px = 280.0
	clf.hysteresis_ratio = 0.15
	clf.max_sdf_distance = 12.0

	var positions := PackedVector3Array([
		Vector3(0, 0, -120.0), # Far -> Tier 0 (15 px)
		Vector3(0, 0, -35.0),  # Mid -> Tier 1 (~51 px)
		Vector3(0, 0, -10.0),  # Near -> Tier 2 (~180 px)
		Vector3(0, 0, -3.0),   # Close -> Tier 3 (~600 px)
		Vector3(0, 0, -11.0),  # Dirty SDF within 12m -> forced Tier 3 + NEEDS_PHYSICS_REBAKE
		Vector3(0, 0, -76.0),  # Borderline (~23.7 px): prev=1 should stay 1 due to hysteresis!
	])
	var radii := PackedFloat32Array([1.0, 1.0, 1.0, 1.0, 0.5, 1.0])
	var flags := PackedInt32Array([
		0,
		0,
		RenderTierClassifier.FLAG_HERO_LIGHT_PRIORITY,
		0,
		RenderTierClassifier.FLAG_DIRTY_SDF_DELTA,
		0,
	])
	var prev := PackedByteArray([0, 1, 2, 3, 1, 1])

	var res := clf.classify_batch(positions, radii, flags, prev)
	var tiers: PackedByteArray = res["tiers"]
	var masks: PackedInt32Array = res["group_masks"]

	_assert(tiers[0] == RenderTierClassifier.TIER_IMPOSTOR_HLOD, "Far entity should be Tier 0, got %d" % tiers[0])
	_assert(tiers[1] == RenderTierClassifier.TIER_LOW_POLY, "Mid entity should be Tier 1, got %d" % tiers[1])
	_assert(tiers[2] == RenderTierClassifier.TIER_HIGH_POLY_VECTOR_TILE, "Near entity should be Tier 2, got %d" % tiers[2])
	_assert(tiers[3] == RenderTierClassifier.TIER_LIVE_SDF, "Close entity should be Tier 3, got %d" % tiers[3])
	_assert(tiers[4] == RenderTierClassifier.TIER_LIVE_SDF, "Dirty SDF within range should promote to Tier 3, got %d" % tiers[4])
	_assert((masks[4] & RenderTierClassifier.FLAG_NEEDS_PHYSICS_REBAKE) != 0, "DIRTY_SDF_DELTA must auto-set NEEDS_PHYSICS_REBAKE")
	_assert((masks[2] & RenderTierClassifier.FLAG_HERO_LIGHT_PRIORITY) != 0, "HERO_LIGHT_PRIORITY must propagate to group_masks")
	_assert(tiers[5] == RenderTierClassifier.TIER_LOW_POLY, "Hysteresis should hold borderline entity at Tier 1, got %d" % tiers[5])


func _test_octahedral_impostors() -> void:
	var atlas := OctahedralImpostorAtlas.new()
	var d_in := Vector3(0.4, 0.8, -0.447).normalized()
	var uv := atlas.encode_direction_uv(d_in)
	var d_out := atlas.decode_uv_direction(uv)
	_assert(d_in.distance_to(d_out) < 0.02, "Octahedral encode/decode round-trip error too large: %f" % d_in.distance_to(d_out))

	var field := SDFFieldResource.new()
	field.add_sphere_3d(Vector3.ZERO, 0.8, 0)
	var ok := atlas.bake_from_sdf_field(field, 4, 16, true)
	_assert(ok, "OctahedralImpostorAtlas.bake_from_sdf_field failed")
	var alb := atlas.get_albedo_image()
	var nrm := atlas.get_normal_depth_image()
	_assert(alb != null and alb.get_width() == 64 and alb.get_height() == 64, "Baked albedo atlas size mismatch")
	_assert(nrm != null and nrm.get_width() == 64 and nrm.get_height() == 64, "Baked normal/depth atlas size mismatch")

	# Verify center of cell (0,0) hit the sphere (opaque alpha)
	var center_px := alb.get_pixel(8, 8)
	_assert(center_px.a > 0.9, "Impostor cell center should hit sphere (alpha > 0.9), got %f" % center_px.a)

	# Verify ImpostorAnglePackTransformLogic
	var angles := atlas.pack_instance_angles(PackedVector3Array([Vector3(0, 0, -10), Vector3(10, 0, 0)]), Vector3.ZERO)
	_assert(angles.size() == 2 and absf(angles[0].b - 0.25) < 0.001, "pack_instance_angles cell_scale mismatch")

	var mat := atlas.create_shader_material()
	_assert(mat != null and mat.shader != null, "ideam_octahedral_impostor.gdshader failed to load")


func _test_paged_vector_tile_cache() -> void:
	var cache := PagedVectorTileCache.new()
	_assert(cache.configure_atlas(16, 2, 2, 2), "configure_atlas failed")

	var pal_a := PaletteBudgetResource.new()
	pal_a.set_tier_clamp(BudgetDistributionResource.FOCUS_BACKGROUND, 0.0, 1.0, 0.0, 1.0, true)

	var vg0 := VectorGraphicResource.new()
	vg0.bind_style_slot(0, Color(0.9, 0.2, 0.2, 1.0), 0, BudgetDistributionResource.FOCUS_BACKGROUND, false)
	vg0.add_circle(Vector2(0.5, 0.5), 0.35, 0)

	var vg1 := VectorGraphicResource.new()
	vg1.bind_style_slot(0, Color(0.2, 0.9, 0.3, 1.0))
	vg1.add_rect(Vector2(0.5, 0.5), Vector2(0.3, 0.3), 0.05, 0)

	var vg2 := VectorGraphicResource.new()
	vg2.bind_style_slot(0, Color(0.2, 0.4, 0.9, 1.0))
	vg2.add_circle(Vector2(0.5, 0.5), 0.4, 0)

	var wt := WallpaperTilingResource.new()
	_assert(cache.register_tile(0, vg0, Rect2(0, 0, 1, 1), wt, true, 2.5, 0.5), "register_tile 0 failed")
	_assert(cache.register_tile(1, vg1, Rect2(0, 0, 1, 1), null, true, 2.0, 0.6), "register_tile 1 failed")
	_assert(cache.register_tile(2, vg2, Rect2(0, 0, 1, 1), null, true, 2.0, 0.6), "register_tile 2 failed")

	# Pin tile 0, load tile 1, then request tile 2 via SVT feedback -> tile 1 (unpinned LRU) must be evicted!
	_assert(cache.request_tile(0, true), "request_tile 0 (pinned) failed")
	_assert(cache.request_tile(1, false), "request_tile 1 failed")
	_assert(cache.submit_visibility_feedback(PackedInt32Array([2])) == 1, "submit_visibility_feedback tile 2 failed")

	var stats := cache.get_cache_stats()
	_assert(int(stats["resident_pages"]) == 2, "Resident pages must respect budget 2, got %d" % int(stats["resident_pages"]))
	_assert(int(stats["pinned_pages"]) == 1, "Pinned tile 0 must remain pinned, got %d" % int(stats["pinned_pages"]))
	_assert(int(stats["evict_count"]) >= 1, "Tile 1 should have been evicted")

	var rast := cache.step_dirty_rasterize(4)
	_assert(rast == 2, "Expected 2 dirty resident tiles rasterized, got %d" % rast)
	_assert(cache.get_albedo_atlas_texture() != null, "Albedo atlas texture null")
	_assert(cache.get_normal_atlas_texture() != null, "Normal atlas texture null")
	_assert(cache.get_roughness_atlas_texture() != null, "Roughness atlas texture null")

	# Live PaletteBudgetResource recolor marks resident pages dirty and re-rasterizes
	var pal_b := PaletteBudgetResource.new()
	pal_b.set_tier_clamp(BudgetDistributionResource.FOCUS_BACKGROUND, 0.0, 0.05, 0.2, 0.8, false)
	var recolored := cache.recolor_all_with_palette(pal_b, false)
	_assert(recolored == 3, "Expected 3 tiles updated by palette recolor, got %d" % recolored)
	_assert(cache.step_dirty_rasterize(4) == 2, "Expected resident tiles re-rasterized after recolor")

	cache.release_gpu_resources()


func _test_tier3_cross_domain_wave_hooks() -> void:
	# 1. SDFDeltaCompactTransformLogic
	var f0 := SDFFieldResource.new()
	f0.add_box_3d(Vector3.ZERO, Vector3.ONE, 0)
	f0.append_delta_carve_sphere(Vector3(0, 0, 0.5), 0.3, 0.04, 1) # 2 delta ops
	var f1 := SDFFieldResource.new()
	f1.add_box_3d(Vector3.ZERO, Vector3.ONE, 0)
	f1.append_delta_carve_sphere(Vector3(0.5, 0, 0), 0.2, 0.04, 1) # NOT flagged dirty!

	var bridge := SDFGpuBridge.new()
	var comp := bridge.compact_dirty_delta_batch(
		[f0, f1],
		PackedInt32Array([RenderTierClassifier.FLAG_DIRTY_SDF_DELTA, 0])
	)
	_assert(int(comp["compacted_op_count"]) == 2, "Expected only dirty f0 (2 ops) compacted, got %d" % int(comp["compacted_op_count"]))
	_assert(PackedByteArray(comp["compacted_bytes"]).size() == 2 * 32, "Compacted SSBO bytes should be 64B")
	_assert((int(PackedInt32Array(comp["updated_group_masks"])[0]) & RenderTierClassifier.FLAG_DIRTY_SDF_DELTA) == 0, "DIRTY_SDF_DELTA should be cleared after compact")

	# 2. SDFColliderRebakeBudgetQueryLogic (rate-limited drain across 3 frames)
	var pos := PackedVector3Array([
		Vector3(0, 0, -50), # idx 0: far, NOT hero
		Vector3(0, 0, -30), # idx 1: far, HERO -> admitted frame 1!
		Vector3(0, 0, -5),  # idx 2: closest non-hero -> admitted frame 1!
		Vector3(0, 0, -10), # idx 3: admitted frame 2
		Vector3(0, 0, -15), # idx 4: admitted frame 2
	])
	var masks := PackedInt32Array([
		RenderTierClassifier.FLAG_NEEDS_PHYSICS_REBAKE,
		RenderTierClassifier.FLAG_NEEDS_PHYSICS_REBAKE | RenderTierClassifier.FLAG_HERO_LIGHT_PRIORITY,
		RenderTierClassifier.FLAG_NEEDS_PHYSICS_REBAKE,
		RenderTierClassifier.FLAG_NEEDS_PHYSICS_REBAKE,
		RenderTierClassifier.FLAG_NEEDS_PHYSICS_REBAKE,
	])
	var r1 := PhysicsSimBridge.evaluate_sdf_rebake_budget(pos, masks, Vector3.ZERO, 2, true)
	var a1: PackedInt32Array = r1["admitted_indices"]
	_assert(a1.size() == 2 and a1.has(1) and a1.has(2), "Frame 1 should admit hero idx 1 and closest idx 2, got %s" % [str(a1)])

	var r2 := PhysicsSimBridge.evaluate_sdf_rebake_budget(pos, r1["updated_group_masks"], Vector3.ZERO, 2, true)
	var a2: PackedInt32Array = r2["admitted_indices"]
	_assert(a2.size() == 2 and a2.has(3) and a2.has(4), "Frame 2 should admit idx 3 and 4, got %s" % [str(a2)])

	var r3 := PhysicsSimBridge.evaluate_sdf_rebake_budget(pos, r2["updated_group_masks"], Vector3.ZERO, 2, true)
	var a3: PackedInt32Array = r3["admitted_indices"]
	_assert(a3.size() == 1 and a3.has(0), "Frame 3 should drain final idx 0, got %s" % [str(a3)])

	# 3. HERO_LIGHT_PRIORITY integration into LightImportanceCull + LightStd430Pack
	var lpos := PackedVector3Array([
		Vector3(0, 0, -15.0), # dist^2=225, energy=0.5, range=4 -> imp = 8/225 = 0.0355 < 0.05 (culled without hero!)
		Vector3(0, 0, -15.0), # Same dim distant light WITH HERO_LIGHT_PRIORITY -> imp*4 = 0.142 >= 0.05 (survives!)
	])
	var len := PackedFloat32Array([0.5, 0.5])
	var lrng := PackedFloat32Array([4.0, 4.0])
	var lmasks := PackedInt32Array([0, RenderTierClassifier.FLAG_HERO_LIGHT_PRIORITY])
	var lres := DataOrientedLighting.evaluate_hero_light_wave(lpos, len, lrng, lmasks, Vector3.ZERO, 100.0, 0.05)
	var lsel: PackedInt32Array = lres["selected_indices"]
	_assert(lsel.size() == 1 and lsel[0] == 1, "Only HERO_LIGHT_PRIORITY light should survive cull, got %s" % [str(lsel)])
	_assert(int(lres["hero_packed_count"]) == 1, "Packed LightGpuStd430POD must set HERO_PRIORITY flag")
	_assert(PackedByteArray(lres["packed_ssbo_bytes"]).size() == 64, "1 packed LightGpuStd430POD should be 64 bytes")


func _init() -> void:
	_test_task_domains()
	_test_wave1_render_tier_classifier()
	_test_octahedral_impostors()
	_test_paged_vector_tile_cache()
	_test_tier3_cross_domain_wave_hooks()

	if _failures.is_empty():
		print("TEST_M2_2_MULTI_REP_LOD: ALL PASSED")
		quit(0)
	else:
		push_error("TEST_M2_2_MULTI_REP_LOD: %d FAILED" % _failures.size())
		quit(1)
