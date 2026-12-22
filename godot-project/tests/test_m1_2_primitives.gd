extends SceneTree

var _failures: Array[String] = []


func _assert(cond: bool, msg: String) -> void:
	if not cond:
		_failures.append(msg)
		push_error("ASSERT FAILED: " + msg)


func _test_elastic_cycle() -> void:
	var cyc := ElasticCycleResource.new()
	cyc.cycle_name = "Fruit Vendor Loop"
	cyc.interrupt_sensitivity = 0.6 # threshold = 0.4
	cyc.hook_duration = 0.5
	cyc.beat_min_duration = 0.5
	cyc.beat_max_duration = 2.0
	cyc.recover_duration = 1.0
	cyc.cooldown_duration = 1.5
	cyc.max_interrupts_before_escape = 3
	cyc.allow_beat_reinterrupt = true
	cyc.allow_recover_interrupt = false
	cyc.escape_hatch_tags = PackedStringArray(["bell_rang"])

	var log := {
		"phases": [],
		"interrupts": 0,
		"escapes": [],
		"recovered": 0,
	}
	cyc.phase_changed.connect(func(from_p: int, to_p: int) -> void:
		log["phases"].append([from_p, to_p])
	)
	cyc.interrupted.connect(func(_intensity: float, _count: int, _tag: StringName) -> void:
		log["interrupts"] += 1
	)
	cyc.escape_hatch_triggered.connect(func(reason: StringName) -> void:
		log["escapes"].append(String(reason))
	)
	cyc.cycle_recovered.connect(func(gen: int) -> void:
		log["recovered"] = gen
	)

	_assert(cyc.get_current_phase() == ElasticCycleResource.PHASE_AMBIENT, "should start in AMBIENT")
	_assert(not cyc.try_interrupt(0.2, &"whisper"), "intensity 0.2 should be below threshold 0.4")
	_assert(cyc.get_current_phase() == ElasticCycleResource.PHASE_AMBIENT, "rejected interrupt must keep AMBIENT")

	_assert(cyc.try_interrupt(0.8, &"splash"), "intensity 0.8 should interrupt AMBIENT")
	_assert(cyc.get_current_phase() == ElasticCycleResource.PHASE_HOOK, "should enter HOOK")
	_assert(log["interrupts"] == 1, "interrupted signal count should be 1")

	cyc.step(0.6)
	_assert(cyc.get_current_phase() == ElasticCycleResource.PHASE_ELASTIC_BEAT, "should advance to ELASTIC_BEAT")

	cyc.step(2.1)
	_assert(cyc.get_current_phase() == ElasticCycleResource.PHASE_RECOVER, "should advance to RECOVER")
	_assert(not cyc.try_interrupt(0.9, &"heckle"), "allow_recover_interrupt=false should reject in RECOVER")

	cyc.step(1.1)
	_assert(cyc.get_current_phase() == ElasticCycleResource.PHASE_AMBIENT, "should recover to AMBIENT")
	_assert(cyc.get_cycle_generation() == 1 and log["recovered"] == 1, "cycle_generation should increment to 1")
	_assert(cyc.is_in_cooldown(), "cooldown should be active after recovery")
	_assert(not cyc.try_interrupt(0.9, &"too_soon"), "cooldown should reject non-forced interrupt")

	# Wait out cooldown, then verify max_interrupts_before_escape escalation
	cyc.step(2.0)
	_assert(not cyc.is_in_cooldown(), "cooldown should expire")
	_assert(cyc.try_interrupt(0.7, &"poke_1"), "poke_1 accepted")
	_assert(cyc.try_interrupt(0.7, &"poke_2"), "poke_2 accepted")
	_assert(cyc.try_interrupt(0.7, &"poke_3"), "poke_3 triggers escape hatch")
	_assert(cyc.get_current_phase() == ElasticCycleResource.PHASE_RECOVER, "max interrupts must trip RECOVER")
	_assert(log["escapes"].has("poke_3"), "escape_hatch_triggered should carry stimulus reason")

	# Complete recovery and test tag-based escape hatch
	cyc.step(1.2)
	cyc.step(2.0)
	_assert(cyc.try_interrupt(0.9, &"joke"), "joke accepted")
	cyc.step(0.1, {"bell_rang": true})
	_assert(cyc.get_current_phase() == ElasticCycleResource.PHASE_RECOVER, "bell_rang tag should trigger escape")
	_assert(log["escapes"].has("bell_rang"), "escape reason should be bell_rang")

	# Test Callable escape predicate
	cyc.step(1.2)
	cyc.step(2.0)
	cyc.set_escape_hatch_predicate(func(ctx: Dictionary) -> bool:
		return bool(ctx.get("player_fled", false))
	)
	_assert(cyc.try_interrupt(0.9, &"shout"), "shout accepted")
	cyc.step(0.1, {"player_fled": true})
	_assert(cyc.get_current_phase() == ElasticCycleResource.PHASE_RECOVER, "predicate should trigger escape")

	# Test .tres save/reload roundtrip
	var tmp_path := "user://test_m1_2_elastic.tres"
	_assert(ResourceSaver.save(cyc, tmp_path) == OK, "ResourceSaver.save failed for ElasticCycleResource")
	var loaded := ResourceLoader.load(tmp_path) as ElasticCycleResource
	_assert(loaded != null and loaded.cycle_name == "Fruit Vendor Loop", "ResourceLoader.load failed for ElasticCycleResource")
	_assert(loaded.escape_hatch_tags.has("bell_rang"), "loaded escape_hatch_tags mismatch")


func _test_response_catalog() -> void:
	var schema := ParametricModifierSchema.new()
	schema.define_scalar_dial(&"tone_cartoon", 0.0, 0.0, 1.0)

	var dist := BudgetDistributionResource.new()
	dist.add_category(&"Common", 70.0)
	dist.add_category(&"Rare", 30.0)

	var mat := ConstraintMatrixResource.new()
	mat.define_axis(&"Role", PackedStringArray(["Vendor", "Guard"]))
	mat.set_cell_tag_gates(
		PackedStringArray(["Vendor"]),
		PackedStringArray(),
		PackedStringArray(),
		PackedStringArray(["arrest"]),
		false
	)

	var cat := ResponseCatalogResource.new()
	cat.catalog_name = "Town Lazzi"
	cat.modifier_schema = schema
	cat.category_distribution = dist
	cat.constraint_matrix = mat

	cat.add_response(
		&"vendor_scold",
		&"theft",
		&"merchant",
		ResponseCatalogResource.ACK_NO_BECAUSE,
		ResponseCatalogResource.REGISTER_GROUNDED,
		1.0,
		PackedStringArray(["complaint"]),
		{"tone_cartoon": Vector2(0.0, 6.0)},
		{"bark": "Hey! My turnips!"},
		&"Common"
	)
	cat.add_response(
		&"vendor_parade",
		&"theft",
		&"merchant",
		ResponseCatalogResource.ACK_YES_AND,
		ResponseCatalogResource.REGISTER_CARTOON,
		1.0,
		PackedStringArray(["slapstick"]),
		{"tone_cartoon": Vector2(1.0, 6.0)},
		{"bark": "Guards! Give this thief a medal!"},
		&"Common"
	)
	cat.add_response(
		&"guard_arrest",
		&"theft",
		&"merchant",
		ResponseCatalogResource.ACK_NO_BECAUSE,
		ResponseCatalogResource.REGISTER_GROUNDED,
		2.0,
		PackedStringArray(["arrest"]),
		{"tone_cartoon": Vector2(0.0, 2.0)},
		{"bark": "Stop right there!"},
		&"Common"
	)

	_assert(cat.get_response_count() == 3, "catalog should hold 3 entries")

	# Grounded dial favors vendor_scold; Vendor cell gate excludes guard_arrest
	var grounded_list := cat.score_candidates(&"theft", &"merchant", {"tone_cartoon": 0.0}, PackedStringArray(["Vendor"]))
	_assert(grounded_list.size() == 2, "ConstraintMatrix should exclude guard_arrest for Vendor, got %d" % grounded_list.size())
	_assert(grounded_list[0]["id"] == &"vendor_scold", "tone=0.0 should rank vendor_scold first")

	# Cartoon dial favors vendor_parade
	var cartoon_list := cat.score_candidates(&"theft", &"merchant", {"tone_cartoon": 1.0}, PackedStringArray(["Vendor"]))
	_assert(cartoon_list.size() == 2 and cartoon_list[0]["id"] == &"vendor_parade", "tone=1.0 should rank vendor_parade first")

	# Acknowledgment & register filters
	var ack_filtered := cat.score_candidates(
		&"theft", &"merchant", {"tone_cartoon": 0.5}, PackedStringArray(["Vendor"]),
		ResponseCatalogResource.ACK_YES_AND,
		ResponseCatalogResource.REGISTER_CARTOON,
		ResponseCatalogResource.REGISTER_CARTOON
	)
	_assert(ack_filtered.size() == 1 and ack_filtered[0]["id"] == &"vendor_parade", "ACK/register filter mismatch")

	# Deterministic selection
	var pick_a := cat.select_response_id(&"theft", &"merchant", {"tone_cartoon": 0.0}, 555, PackedStringArray(["Vendor"]))
	var pick_b := cat.select_response_id(&"theft", &"merchant", {"tone_cartoon": 0.0}, 555, PackedStringArray(["Vendor"]))
	_assert(pick_a == pick_b and pick_a != &"", "select_response_id must be deterministic and non-empty")

	# Check Guard cell allows guard_arrest
	var guard_list := cat.score_candidates(&"theft", &"merchant", {"tone_cartoon": 0.0}, PackedStringArray(["Guard"]))
	_assert(guard_list.size() == 3 and guard_list[0]["id"] == &"guard_arrest", "Guard cell should admit guard_arrest as top pick")


func _init() -> void:
	_test_elastic_cycle()
	_test_response_catalog()

	if _failures.is_empty():
		print("M1.2_TESTS_PASSED")
		quit(0)
	else:
		print("M1.2_TESTS_FAILED: %d failure(s)" % _failures.size())
		for f in _failures:
			print("  - " + f)
		quit(1)
