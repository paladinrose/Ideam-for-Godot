extends SceneTree

var _failures: Array[String] = []


func _assert(cond: bool, msg: String) -> void:
	if not cond:
		_failures.append(msg)
		push_error("ASSERT FAILED: " + msg)


func _test_task_registry_domain() -> void:
	var qm := IdeamTaskRegistry.get_ui_query_matrix(&"Primitives")
	var tm := IdeamTaskRegistry.get_ui_transform_matrix(&"Primitives")
	var mm := IdeamTaskRegistry.get_ui_metadata_matrix(&"Primitives")
	_assert(qm.size() == 1, "Primitives should expose 1 query logic, got %d" % qm.size())
	_assert(tm.size() == 3, "Primitives should expose 3 transform logics, got %d" % tm.size())
	_assert(mm.size() == 1, "Primitives should expose 1 metadata logic, got %d" % mm.size())


func _test_tier1_controls() -> void:
	var budget := BudgetDistributionResource.create_70_20_10_preset()
	var c1 := PrimitiveBudgetInspectorControl.new()
	c1.target_resource = budget
	_assert(c1.has_meta("ideam_ui_selector"), "PrimitiveBudgetInspectorControl missing ui selector meta")
	_assert(c1.get_summary_text().contains("70.0%"), "budget inspector summary should display 70.0%")
	c1.free()

	var schema := ParametricModifierSchema.new()
	schema.define_scalar_dial(&"tone_cartoon", 0.0, 0.5, 1.0)
	var c2 := PrimitiveConstraintInspectorControl.new()
	c2.target_resource = schema
	_assert(c2.has_meta("ideam_help_topic_id"), "PrimitiveConstraintInspectorControl missing help topic meta")
	_assert(c2.get_summary_text().contains("tone_cartoon"), "constraint inspector summary should list dial")
	c2.free()

	var cyc := ElasticCycleResource.new()
	cyc.cycle_name = "TestCycle"
	var c3 := PrimitiveStagingInspectorControl.new()
	c3.target_resource = cyc
	_assert(c3.get_summary_text().contains("sensitivity="), "staging inspector summary should show sensitivity")
	c3.free()


func _test_tier3_smart_tools() -> void:
	var budget := BudgetDistributionResource.create_70_20_10_preset()
	var sampler := BudgetQuotaSamplerSmartTool.new()
	var batch := sampler.sample_batch(budget, 10, 42)
	var counts := [0, 0, 0]
	for idx in batch:
		counts[idx] += 1
	_assert(counts == [7, 2, 1], "BudgetQuotaSamplerSmartTool default stratified batch should be [7,2,1], got %s" % [str(counts)])

	# Verify ToolContext workflow override precedence
	var ctx := ToolContext.new()
	var wf_override := SmartToolProfile.new()
	wf_override.set_preference("force_bypass", true)
	ctx.push_preference_override(&"PaletteCohesionSmartTool", wf_override)

	var pal := PaletteBudgetResource.new()
	var coh := PaletteCohesionSmartTool.new()
	var vivid := Color(1.0, 0.0, 0.0)
	var clamped := coh.clamp_palette_batch(pal, PackedColorArray([vivid]), BudgetDistributionResource.FOCUS_BACKGROUND)
	var overridden := coh.clamp_palette_batch(pal, PackedColorArray([vivid]), BudgetDistributionResource.FOCUS_BACKGROUND, ctx)
	_assert(clamped[0].s <= 0.451, "without override palette smart tool should clamp saturation")
	_assert(overridden[0].s >= 0.999, "with ToolContext override force_bypass should preserve saturation")

	var solver := SpatialInterferenceSolver.new()
	var qz := SpatialZone.new()
	qz.zone_id = 1
	qz.channel_mask = SpatialZone.CHANNEL_QUIET_ZONE
	qz.radius = 5.0
	qz.density_multiplier = 0.3
	solver.add_zone(qz)
	var placer := SpatialPlacementSmartTool.new()
	var pres := placer.evaluate_placement(Vector3.ZERO, solver)
	_assert(absf(float(pres["density_multiplier"]) - 0.3) < 0.001, "SpatialPlacementSmartTool quiet zone multiplier mismatch")

	var cyc := ElasticCycleResource.new()
	cyc.interrupt_sensitivity = 0.8
	var cat := ResponseCatalogResource.new()
	cat.add_response(&"laugh", &"joke", &"", ResponseCatalogResource.ACK_YES_AND, ResponseCatalogResource.REGISTER_CARTOON, 1.0)
	var dir := StagedClusterDirectorSmartTool.new()
	var dres := dir.tick_and_respond(cyc, cat, 0.1, 0.9, &"joke")
	_assert(bool(dres["interrupted"]) and dres["response"]["id"] == &"laugh", "StagedClusterDirectorSmartTool failed")


func _test_project_tools_contributions() -> void:
	var eng := ProjectScaffoldEngine.new()
	var bp := eng.discover_active_blueprint("user://m1_4_dry_run")
	_assert(bp != null, "discover_active_blueprint() returned null")
	var plan := eng.compile_plan(bp)
	var resources: Array = plan.get("resources", [])
	var scripts: Array = plan.get("scripts", [])
	var scenes: Array = plan.get("scenes", [])

	var found_master_palette := false
	var found_default_responses := false
	for r in resources:
		var rname := String(r.resource_name)
		if rname == "MasterPalette":
			found_master_palette = true
			_assert(r.properties.get("swatch_distribution", "") == "@ref:MasterBudget", "MasterPalette should @ref:MasterBudget")
		elif rname == "DefaultResponses":
			found_default_responses = true
	_assert(found_master_palette and found_default_responses, "IdeamPrimitives constraint resources missing from compiled plan")

	var found_cycle_script := false
	for s in scripts:
		if String(s.base_class) == "ElasticCycleResource":
			found_cycle_script = true
	_assert(found_cycle_script, "ElasticCycleResource starter script missing from compiled plan")

	var found_staging_scene := false
	for sc in scenes:
		if String(sc.scene_name) == "StarterStagedCluster":
			found_staging_scene = true
	_assert(found_staging_scene, "StarterStagedCluster scene missing from compiled plan")

	var val := eng.validate_blueprint(bp, true)
	_assert(int(val.get("error_count", 1)) == 0, "dry-run blueprint validation had errors: %s" % [str(val.get("diagnostics", []))])


func _init() -> void:
	_test_task_registry_domain()
	_test_tier1_controls()
	_test_tier3_smart_tools()
	_test_project_tools_contributions()

	if _failures.is_empty():
		print("M1.4_TESTS_PASSED")
		quit(0)
	else:
		print("M1.4_TESTS_FAILED: %d failure(s)" % _failures.size())
		for f in _failures:
			print("  - " + f)
		quit(1)
