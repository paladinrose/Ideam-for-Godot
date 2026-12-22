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


func _test_spatial_zones_and_solver() -> void:
	var solver := SpatialInterferenceSolver.new()

	var stage := SpatialZone.new()
	stage.zone_id = 1
	stage.shape = SpatialZone.SHAPE_SPHERE
	stage.channel_mask = SpatialZone.CHANNEL_EXCLUSION | SpatialZone.CHANNEL_ACOUSTIC
	stage.priority = 10
	stage.center = Vector3.ZERO
	stage.radius = 3.0
	stage.falloff_radius = 1.0
	solver.add_zone(stage)

	var quiet := SpatialZone.new()
	quiet.zone_id = 2
	quiet.shape = SpatialZone.SHAPE_BOX
	quiet.channel_mask = SpatialZone.CHANNEL_QUIET_ZONE
	quiet.center = Vector3(10.0, 0.0, 0.0)
	quiet.half_extents = Vector3(2.0, 2.0, 2.0)
	quiet.density_multiplier = 0.25
	quiet.contrast_multiplier = 0.5
	solver.add_zone(quiet)

	var blocker := SpatialZone.new()
	blocker.zone_id = 3
	blocker.shape = SpatialZone.SHAPE_BOX
	blocker.channel_mask = SpatialZone.CHANNEL_VISUAL
	blocker.center = Vector3(0.0, 1.0, -5.0)
	blocker.half_extents = Vector3(1.0, 2.0, 1.0)
	solver.add_zone(blocker)

	_assert(solver.get_zone_count() == 3, "solver should hold 3 zones")
	_assert(solver.is_point_reserved(Vector3(1, 0, 0), SpatialZone.CHANNEL_EXCLUSION, 5), "priority 5 should be blocked by priority 10 zone")
	_assert(not solver.is_point_reserved(Vector3(1, 0, 0), SpatialZone.CHANNEL_EXCLUSION, 20), "priority 20 should override priority 10 zone")
	_assert(solver.evaluate_interference(Vector3(0, 0, 0), SpatialZone.CHANNEL_ACOUSTIC) >= 0.99, "acoustic core interference should be 1.0")

	var mults := solver.evaluate_quiet_zone_multipliers(Vector3(10, 0, 0))
	_assert_approx(mults.x, 0.25, 0.001, "quiet zone density multiplier mismatch")
	_assert_approx(mults.y, 0.5, 0.001, "quiet zone contrast multiplier mismatch")
	var outside := solver.evaluate_quiet_zone_multipliers(Vector3(50, 0, 0))
	_assert_approx(outside.x, 1.0, 0.001, "outside quiet zone density should be 1.0")

	_assert(not solver.query_sightline_clear(Vector3(0, 1, 0), Vector3(0, 1, -10), SpatialZone.CHANNEL_VISUAL), "sightline through visual box should be blocked")
	_assert(solver.query_sightline_clear(Vector3(5, 1, 0), Vector3(5, 1, -10), SpatialZone.CHANNEL_VISUAL), "sightline bypassing box should be clear")

	var framed := solver.evaluate_aperture_framing(Vector3(0, 1, 5), Vector3(0, 1, 0), Vector3(0, 0, -1), 2.0, Vector3(0, 1, -10))
	_assert(bool(framed["framed"]) and float(framed["alignment_score"]) > 0.99, "centered aperture should report framed=true score~1.0")
	var unframed := solver.evaluate_aperture_framing(Vector3(0, 1, 5), Vector3(0, 1, 0), Vector3(0, 0, -1), 1.0, Vector3(10, 1, -10))
	_assert(not bool(unframed["framed"]), "off-axis target should report framed=false")


func _test_stratification() -> void:
	var strat := SpatialStratificationResource.new()
	strat.axis = SpatialStratificationResource.AXIS_Y
	strat.add_band(&"StreetLevel", 0.0, 4.0, 1.0, 1.0, BudgetDistributionResource.FOCUS_FOCAL, PackedStringArray(["high_flair"]), 85.0)
	strat.add_band(&"UpperStories", 4.0, 12.0, 0.85, 0.65, BudgetDistributionResource.FOCUS_BACKGROUND, PackedStringArray(["forced_perspective"]), 15.0)

	_assert(strat.get_band_count() == 2, "should have 2 stratification bands")
	_assert(strat.evaluate_band_role(Vector3(0, 2, 0)) == &"StreetLevel", "y=2 should be StreetLevel")
	_assert_approx(strat.evaluate_scale_factor(Vector3(0, 2, 0)), 1.0, 0.001, "ground floor scale should be 1.0")
	_assert_approx(strat.evaluate_scale_factor(Vector3(0, 8, 0)), 0.75, 0.001, "midpoint upper story scale should compress to 0.75")

	var radial := SpatialStratificationResource.new()
	radial.axis = SpatialStratificationResource.AXIS_RADIAL
	radial.add_band(&"Micro", 0.0, 3.0)
	radial.add_band(&"Meso", 3.0, 12.0)
	radial.add_band(&"Macro", 12.0, 100.0)
	_assert(radial.evaluate_band_role(Vector3(1, 0, 1)) == &"Micro", "close radial should be Micro")
	_assert(radial.evaluate_band_role(Vector3(6, 0, 0)) == &"Meso", "mid radial should be Meso")
	_assert(radial.evaluate_band_role(Vector3(30, 0, 0)) == &"Macro", "far radial should be Macro")


func _test_perturbation() -> void:
	var solver := SpatialInterferenceSolver.new()
	var excl := SpatialZone.new()
	excl.zone_id = 99
	excl.center = Vector3(0, 0, 0)
	excl.radius = 2.0
	excl.channel_mask = SpatialZone.CHANNEL_EXCLUSION
	solver.add_zone(excl)

	var pert := PerturbationProfileResource.new()
	pert.position_jitter = Vector3(1.5, 0.0, 1.5)
	pert.rotation_jitter_deg = Vector3(0.0, 15.0, 0.0)
	pert.uniform_scale_jitter = 0.1
	pert.max_attempts = 8

	var res_a := pert.sample_perturbation(Vector3(5, 0, 0), 1234, solver)
	var res_b := pert.sample_perturbation(Vector3(5, 0, 0), 1234, solver)
	_assert(bool(res_a["accepted"]), "clear point perturbation should be accepted")
	_assert(res_a["delta_position"] == res_b["delta_position"], "perturbation must be deterministic")

	# Base position deep inside exclusion zone should reject offsets and fall back to zero delta
	var blocked := pert.sample_perturbation(Vector3(0, 0, 0), 1234, solver)
	_assert(not bool(blocked["accepted"]), "center of exclusion zone should fail acceptance")
	_assert(blocked["delta_position"] == Vector3.ZERO, "rejected perturbation should fall back to zero position delta")


func _test_surface_accumulation() -> void:
	var prof := SurfaceAccumulationProfile.create_gravity_weathering_preset()
	_assert(prof.get_layer_count() == 2, "gravity preset should have 2 layers")
	var rain_top := prof.evaluate_layer_mask(0, Vector3.UP, 5.0)
	var rain_bottom := prof.evaluate_layer_mask(0, Vector3.DOWN, 5.0)
	_assert(rain_top > rain_bottom + 0.5, "top-down rain must accumulate more on upward normals")

	var grime_low := prof.evaluate_layer_mask(1, Vector3.RIGHT, 0.05)
	var grime_high := prof.evaluate_layer_mask(1, Vector3.RIGHT, 3.0)
	_assert(grime_low > grime_high + 0.5, "bottom-up grime must accumulate more near contact height 0")


func _test_staged_cluster() -> void:
	var res := StagedClusterResource.create_causal_three_beat_preset()
	_assert(res.get_phase_count() == 3, "three-beat preset should have 3 phases")

	var payload_res := BudgetDistributionResource.create_70_20_10_preset()
	var link := IdeamResourceLink.from_resource(payload_res, &"BudgetDistributionResource")
	res.add_phase(&"Trigger", &"TriggerSocket", link, true, 0.2, PackedStringArray(["gag"]))

	var node := StagedClusterNode3D.new()
	node.position = Vector3(4, 0, 2)
	var s0 := Socket3D.new()
	s0.name = "SetupSocket"
	var s1 := Socket3D.new()
	s1.name = "TriggerSocket"
	var s2 := Socket3D.new()
	s2.name = "AftermathSocket"
	node.add_child(s0)
	node.add_child(s1)
	node.add_child(s2)

	var state := {"completed": false, "changes": 0}
	node.cluster_completed.connect(func() -> void: state["completed"] = true)
	node.phase_changed.connect(func(_a: int, _b: int, _n: StringName) -> void: state["changes"] += 1)

	node.cluster_resource = res
	_assert(node.get_active_phase_name() == &"Setup", "initial phase should be Setup")
	_assert(s0.visible and not s1.visible and not s2.visible, "only SetupSocket should be visible initially")

	_assert(node.advance_phase(), "advance to Trigger should return true")
	_assert(node.get_active_phase_name() == &"Trigger", "phase should be Trigger")
	_assert(not s0.visible and s1.visible and not s2.visible, "only TriggerSocket should be visible")
	_assert(node.get_phase_payload(1) == payload_res, "IdeamResourceLink payload resolution failed")

	_assert(node.advance_phase(), "advance to Aftermath should return true")
	_assert(not node.advance_phase(false) and bool(state["completed"]), "advancing past final phase should emit cluster_completed")

	var world_zone := node.get_world_spatial_zone()
	_assert(world_zone != null and world_zone.center.is_equal_approx(Vector3(4, 0, 2)), "world spatial zone offset mismatch")

	node.free()


func _init() -> void:
	_test_spatial_zones_and_solver()
	_test_stratification()
	_test_perturbation()
	_test_surface_accumulation()
	_test_staged_cluster()

	if _failures.is_empty():
		print("M1.3_TESTS_PASSED")
		quit(0)
	else:
		print("M1.3_TESTS_FAILED: %d failure(s)" % _failures.size())
		for f in _failures:
			print("  - " + f)
		quit(1)
