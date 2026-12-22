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


func _test_budget_distribution() -> void:
	var budget := BudgetDistributionResource.create_70_20_10_preset()
	_assert(budget != null, "create_70_20_10_preset() returned null")
	_assert(budget.get_category_count() == 3, "preset should have 3 categories")

	var pcts := budget.get_normalized_percentages()
	var pct_sum := 0.0
	for p in pcts:
		pct_sum += p
	_assert_approx(pct_sum, 100.0, 0.001, "normalized percentages must sum to 100")
	_assert_approx(pcts[0], 70.0, 0.001, "Baseline should be 70%")
	_assert_approx(pcts[1], 20.0, 0.001, "Variance should be 20%")
	_assert_approx(pcts[2], 10.0, 0.001, "Outlier should be 10%")

	var q10 := budget.compute_stratified_quotas(10, 42)
	_assert(q10[0] == 7 and q10[1] == 2 and q10[2] == 1, "stratified quota for 10 should be [7,2,1], got %s" % [str(q10)])

	var q100 := budget.compute_stratified_quotas(100, 42)
	_assert(q100[0] == 70 and q100[1] == 20 and q100[2] == 10, "stratified quota for 100 should be [70,20,10], got %s" % [str(q100)])

	var batch_a := budget.generate_stratified_batch(10, 12345, true)
	var batch_b := budget.generate_stratified_batch(10, 12345, true)
	_assert(batch_a == batch_b, "stratified batch must be deterministic for same seed")
	var counts := [0, 0, 0]
	for idx in batch_a:
		counts[idx] += 1
	_assert(counts == [7, 2, 1], "shuffled batch must preserve exact counts [7,2,1], got %s" % [str(counts)])

	var names := budget.generate_stratified_names(10, 12345, false)
	_assert(names.size() == 10 and names[0] == "Baseline" and names[9] == "Outlier", "unshuffled stratified names mismatch")

	# Test min/max quotas
	var constrained := BudgetDistributionResource.new()
	constrained.add_category(&"A", 90.0, BudgetDistributionResource.FOCUS_BACKGROUND, PackedStringArray(["a"]), 0, 5)
	constrained.add_category(&"B", 10.0, BudgetDistributionResource.FOCUS_SECONDARY, PackedStringArray(["b"]), 2, 10)
	var qc := constrained.compute_stratified_quotas(10, 7)
	_assert(qc[0] == 5 and qc[1] == 5, "min/max quota clamping expected [5,5], got %s" % [str(qc)])

	# Test weighted seeded sampling determinism and validity
	var s1 := budget.sample_index(999)
	var s2 := budget.sample_index(999)
	_assert(s1 == s2 and s1 >= 0 and s1 < 3, "weighted sample_index must be deterministic and in range")

	# Test .tres roundtrip
	var tmp_path := "user://test_m1_1_budget.tres"
	var save_err := ResourceSaver.save(budget, tmp_path)
	_assert(save_err == OK, "ResourceSaver.save failed for BudgetDistributionResource")
	var loaded := ResourceLoader.load(tmp_path) as BudgetDistributionResource
	_assert(loaded != null and loaded.get_category_count() == 3, "ResourceLoader.load failed for BudgetDistributionResource")
	_assert_approx(loaded.get_normalized_percentages()[0], 70.0, 0.001, "loaded preset Baseline should still be 70%")


func _test_constraint_matrix() -> void:
	var mat := ConstraintMatrixResource.new()
	mat.matrix_name = "Town Demographics"
	mat.define_axis(&"Tier", PackedStringArray(["Laborer", "Merchant", "Civic"]))
	mat.define_axis(&"LifeStage", PackedStringArray(["Youth", "Adult", "Elder"]))
	_assert(mat.get_axis_count() == 2, "matrix should have 2 axes")

	var coords := PackedStringArray(["Laborer", "Adult"])
	_assert(mat.make_cell_key(coords) == "Laborer|Adult", "cell key format mismatch")

	# Undefined cell is unconstrained
	_assert(mat.evaluate_tags(coords, PackedStringArray(["anything"])), "undefined cell should admit by default")

	mat.set_cell_tag_gates(
		coords,
		PackedStringArray(["workwear"]),
		PackedStringArray(["workwear", "coarse", "patched"]),
		PackedStringArray(["silk", "royal"]),
		true
	)
	_assert(mat.evaluate_tags(coords, PackedStringArray(["workwear", "coarse"])), "valid strict admitted candidate should pass")
	_assert(not mat.evaluate_tags(coords, PackedStringArray(["coarse"])), "missing required tag should fail")
	_assert(not mat.evaluate_tags(coords, PackedStringArray(["workwear", "silk"])), "rejected tag should fail")
	_assert(not mat.evaluate_tags(coords, PackedStringArray(["workwear", "experimental"])), "non-admitted tag should fail in strict mode")

	mat.set_cell_parameter_envelope(coords, &"saturation", 0.1, 0.35, 0.55)
	_assert(mat.has_parameter_envelope(coords, &"saturation"), "envelope should exist")
	var env := mat.get_parameter_envelope(coords, &"saturation")
	_assert_approx(env.x, 0.1, 0.001, "envelope min mismatch")
	_assert_approx(env.y, 0.35, 0.001, "envelope default mismatch")
	_assert_approx(env.z, 0.55, 0.001, "envelope max mismatch")
	_assert_approx(mat.clamp_parameter(coords, &"saturation", 0.99), 0.55, 0.001, "clamp high failed")
	_assert_approx(mat.clamp_parameter(coords, &"saturation", -0.5), 0.1, 0.001, "clamp low failed")

	var sp1 := mat.sample_parameter(coords, &"saturation", 77)
	var sp2 := mat.sample_parameter(coords, &"saturation", 77)
	_assert_approx(sp1, sp2, 0.00001, "sample_parameter must be deterministic")
	_assert(sp1 >= 0.1 and sp1 <= 0.55, "sampled parameter must stay inside envelope")

	# 3-axis lookup check
	mat.define_axis(&"Era", PackedStringArray(["Old", "New"]))
	var c3 := PackedStringArray(["Civic", "Elder", "Old"])
	mat.set_cell_parameter_envelope(c3, &"wear", 0.2, 0.4, 0.8)
	_assert(mat.get_axis_count() == 3 and mat.has_cell(c3), "3-axis cell lookup failed")


func _test_parametric_modifier_schema() -> void:
	var schema := ParametricModifierSchema.new()
	schema.schema_name = "Cultural Tells"
	schema.define_bool_flag(&"coat_fastened", true, ParametricModifierSchema.SCOPE_PROJECT_GLOBAL)
	schema.define_scalar_dial(&"tone_cartoon", 0.0, 0.25, 1.0, 0.1, ParametricModifierSchema.SCOPE_PROJECT_GLOBAL)
	schema.define_int_dial(&"wear_tier", 0, 1, 4, ParametricModifierSchema.SCOPE_LOCAL_OVERRIDE)
	_assert(schema.get_field_count() == 3, "schema should have 3 fields")

	var coerced := schema.validate_and_coerce({
		"coat_fastened": false,
		"tone_cartoon": 0.74,
		"wear_tier": 99
	})
	_assert(coerced["coat_fastened"] == false, "bool coercion failed")
	_assert_approx(float(coerced["tone_cartoon"]), 0.7, 0.001, "stepped scalar coercion failed")
	_assert(int(coerced["wear_tier"]) == 4, "int upper clamp failed")

	var defaults := schema.build_default_dictionary()
	var merged := schema.merge_overrides(defaults, {"tone_cartoon": 0.9})
	_assert(merged["coat_fastened"] == true, "merge should preserve base bool")
	_assert_approx(float(merged["tone_cartoon"]), 0.9, 0.001, "merge should apply local override")
	_assert(int(merged["wear_tier"]) == 1, "merge should preserve default int")

	var norm_vec := schema.get_normalized_dial_vector(merged)
	_assert(norm_vec.size() == 3, "normalized dial vector size mismatch")
	_assert_approx(norm_vec[0], 1.0, 0.001, "bool true should normalize to 1.0")
	_assert_approx(norm_vec[1], 0.9, 0.001, "scalar 0.9 should normalize to 0.9")
	_assert_approx(norm_vec[2], 0.25, 0.001, "int 1 in [0,4] should normalize to 0.25")


func _test_palette_budget() -> void:
	var pal := PaletteBudgetResource.new()
	pal.palette_name = "Town Square Palette"
	pal.add_swatch(&"Stone", Color(0.5, 0.48, 0.45), 70.0, BudgetDistributionResource.FOCUS_BACKGROUND)
	pal.add_swatch(&"Terracotta", Color(0.7, 0.35, 0.22), 20.0, BudgetDistributionResource.FOCUS_SECONDARY)
	pal.add_swatch(&"CobaltAccent", Color(0.1, 0.4, 1.0), 10.0, BudgetDistributionResource.FOCUS_HERO_OUTLIER, true)
	_assert(pal.get_swatch_count() == 3, "palette should have 3 swatches")
	_assert(pal.swatch_distribution != null and pal.swatch_distribution.get_category_count() == 3, "embedded BudgetDistributionResource should stay synced")

	var vivid := Color(1.0, 0.0, 0.0, 0.75)
	var bg_clamped := pal.clamp_color(vivid, BudgetDistributionResource.FOCUS_BACKGROUND, false)
	_assert(bg_clamped.s <= 0.4501, "background clamp must cap saturation <= 0.45, got %f" % bg_clamped.s)
	_assert(bg_clamped.v <= 0.7201, "background clamp must cap value <= 0.72, got %f" % bg_clamped.v)
	_assert_approx(bg_clamped.a, 0.75, 0.001, "clamp_color must preserve alpha")

	var hero_bypass := pal.clamp_color(vivid, BudgetDistributionResource.FOCUS_HERO_OUTLIER, false)
	_assert_approx(hero_bypass.r, 1.0, 0.001, "FOCUS_HERO_OUTLIER should bypass clamp by default")
	_assert_approx(hero_bypass.s, 1.0, 0.001, "FOCUS_HERO_OUTLIER saturation must stay 1.0")

	var forced := pal.clamp_color(vivid, BudgetDistributionResource.FOCUS_BACKGROUND, true)
	_assert_approx(forced.r, 1.0, 0.001, "force_bypass must leave color untouched")

	var batch := pal.clamp_colors(PackedColorArray([vivid, Color(0.0, 1.0, 0.0)]), BudgetDistributionResource.FOCUS_BACKGROUND, false)
	_assert(batch.size() == 2, "clamp_colors batch size mismatch")
	_assert_approx(batch[0].r, bg_clamped.r, 0.001, "clamp_colors[0] must match clamp_color")

	var sampled := pal.sample_color_batch(10, 4242, BudgetDistributionResource.FOCUS_BACKGROUND, true, false)
	_assert(sampled.size() == 10, "sample_color_batch size mismatch")
	for c in sampled:
		_assert(c.s <= 0.451 and c.v <= 0.721, "sampled background batch color exceeded clamp envelope: s=%f v=%f" % [c.s, c.v])


func _init() -> void:
	_test_budget_distribution()
	_test_constraint_matrix()
	_test_parametric_modifier_schema()
	_test_palette_budget()

	if _failures.is_empty():
		print("M1.1_TESTS_PASSED")
		quit(0)
	else:
		print("M1.1_TESTS_FAILED: %d failure(s)" % _failures.size())
		for f in _failures:
			print("  - " + f)
		quit(1)
