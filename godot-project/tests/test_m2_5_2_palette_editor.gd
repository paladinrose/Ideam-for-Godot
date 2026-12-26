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


func _test_palette_helpers_and_presets() -> void:
	var pal := PaletteBudgetResource.new()
	for preset_id in range(4):
		pal.apply_starter_preset(preset_id)
		_assert(pal.get_swatch_count() >= 3, "preset %d should have >=3 swatches" % preset_id)
		var pcts := pal.get_swatch_percentages()
		var total := 0.0
		for p in pcts:
			total += p
		_assert_approx(total, 100.0, 0.05, "preset %d percentages must sum to 100" % preset_id)

	# Test Studio 70/20/10 preset specifically
	pal.apply_starter_preset(0)
	var p0 := pal.get_swatch_percentages()
	_assert_approx(p0[0], 70.0, 0.1, "Studio swatch 0 should be 70%")
	_assert_approx(p0[1], 20.0, 0.1, "Studio swatch 1 should be 20%")
	_assert_approx(p0[2], 10.0, 0.1, "Studio swatch 2 should be 10%")

	# set_swatch_weight_at
	_assert(pal.set_swatch_weight_at(0, 50.0), "set_swatch_weight_at should succeed")
	_assert(pal.set_swatch_weight_at(1, 30.0), "set_swatch_weight_at should succeed")
	_assert(pal.set_swatch_weight_at(2, 20.0), "set_swatch_weight_at should succeed")
	var p_mod := pal.get_swatch_percentages()
	_assert_approx(p_mod[0], 50.0, 0.1, "updated swatch 0 should be 50%")
	_assert_approx(p_mod[1], 30.0, 0.1, "updated swatch 1 should be 30%")

	# update_swatch_at (rename + color + tier + accent)
	var new_col := Color(0.2, 0.8, 0.4, 1.0)
	_assert(pal.update_swatch_at(2, &"Verdigris", new_col, 20.0, BudgetDistributionResource.FOCUS_FOCAL, true, 0.04, 0.07), "update_swatch_at should succeed")
	var sw: Array = pal.get_swatches()
	_assert(sw[2]["role"] == &"Verdigris", "update_swatch_at should update role name")
	_assert_approx(Color(sw[2]["color"]).g, 0.8, 0.001, "update_swatch_at should update color")
	var dist_names := pal.get_swatch_distribution().get_category_names()
	_assert(dist_names[2] == "Verdigris", "swatch_distribution category name should stay synced")


func _test_widgets_and_editor_control() -> void:
	var pal := PaletteBudgetResource.new()
	pal.apply_starter_preset(1) # Alchemist Workshop

	var bar := PaletteProportionBar.new()
	root.add_child(bar)
	bar.set_palette(pal)
	bar.set_selected_index(1)
	bar.set_squint_mode(true)
	_assert(bar.get_palette() == pal and bar.get_selected_index() == 1 and bar.is_squint_mode(), "PaletteProportionBar state mismatch")

	var slider := DualRangeGradientSlider.new()
	root.add_child(slider)
	slider.set_gradient_mode(DualRangeGradientSlider.GRADIENT_VALUE)
	slider.set_range_values(0.25, 0.80, false)
	_assert_approx(slider.get_min_value(), 0.25, 0.001, "slider min_value should be 0.25")
	_assert_approx(slider.get_max_value(), 0.80, 0.001, "slider max_value should be 0.80")

	var strip := PaletteClampPreviewStrip.new()
	root.add_child(strip)
	strip.set_palette(pal)
	strip.set_focus_tier(2)
	strip.set_squint_mode(true)
	_assert(strip.get_focus_tier() == 2 and strip.is_squint_mode(), "PaletteClampPreviewStrip state mismatch")

	var editor := PaletteBudgetEditorControl.new()
	root.add_child(editor)
	editor.set_palette(pal)
	_assert(editor.has_meta("ideam_ui_selector"), "PaletteBudgetEditorControl missing ui selector meta")
	_assert(editor.get_palette() == pal, "editor should hold bound palette")
	editor.set_active_focus_tier(BudgetDistributionResource.FOCUS_FOCAL)
	editor.set_squint_mode(true)
	_assert(editor.get_active_focus_tier() == 2 and editor.is_squint_mode(), "editor tier/squint state mismatch")

	# Verify live external update signal doesn't crash editor
	pal.set_tier_clamp(2, 0.1, 0.85, 0.15, 0.9, false, 1.05, 0.06)
	editor.refresh_view()

	editor.queue_free()
	strip.queue_free()
	slider.queue_free()
	bar.queue_free()


func _test_data_owned_undo_redo() -> void:
	var pal := PaletteBudgetResource.new()
	var ur := pal.get_undo_redo()
	_assert(ur != null, "PaletteBudgetResource.get_undo_redo() should return valid IdeamUndoRedo")

	pal.apply_starter_preset(0)
	_assert(pal.get_swatch_count() == 3, "preset 0 should have 3 swatches")

	# Preset application must be ONE atomic undo step
	pal.apply_starter_preset(1)
	_assert(pal.get_swatch_count() == 4, "preset 1 should have 4 swatches")
	_assert(ur.undo(), "single undo should revert preset 1")
	_assert(pal.get_swatch_count() == 3, "undo should restore preset 0 swatch count (3)")
	_assert(ur.redo(), "single redo should restore preset 1")
	_assert(pal.get_swatch_count() == 4, "redo should restore preset 1 swatch count (4)")

	# add_swatch & set_tier_clamp undo/redo
	pal.add_swatch(&"AccentTest", Color(0.9, 0.2, 0.4, 1.0), 10.0, BudgetDistributionResource.FOCUS_FOCAL, true)
	_assert(pal.get_swatch_count() == 5, "expected 5 swatches after add_swatch")
	_assert(ur.undo() and pal.get_swatch_count() == 4, "undo add_swatch should revert to 4 swatches")
	_assert(ur.redo() and pal.get_swatch_count() == 5, "redo add_swatch should restore 5 swatches")

	pal.set_tier_clamp(0, 0.1, 0.3, 0.2, 0.5, false, 1.0, 0.05)
	_assert(ur.undo(), "undo set_tier_clamp should succeed")
	_assert_approx(float(pal.get_tier_clamp(0)["max_saturation"]), 0.48, 0.01, "undo should restore preset 1 BG max_saturation")


func _init() -> void:
	_test_palette_helpers_and_presets()
	_test_widgets_and_editor_control()
	_test_data_owned_undo_redo()

	if _failures.is_empty():
		print("PASS: test_m2_5_2_palette_editor.gd (all assertions passed)")
		quit(0)
	else:
		print("FAIL: test_m2_5_2_palette_editor.gd (%d failures)" % _failures.size())
		quit(1)
