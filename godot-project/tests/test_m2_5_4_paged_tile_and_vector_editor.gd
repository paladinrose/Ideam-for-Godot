extends SceneTree

var _failures: Array[String] = []


func _assert(cond: bool, msg: String) -> void:
	if not cond:
		_failures.append(msg)
		push_error("ASSERT FAILED: " + msg)


func _test_paged_vector_tile_resource() -> void:
	var cache := PagedVectorTileCache.new()
	_assert(cache is Resource, "PagedVectorTileCache must inherit Resource so it is editor-creatable")
	cache.tile_size_px = 32
	cache.atlas_cols = 2
	cache.atlas_rows = 2
	cache.max_resident_pages = 3
	_assert(cache.get_tile_size_px() == 32 and cache.get_atlas_cols() == 2 and cache.get_atlas_rows() == 2, "atlas config property setters failed")

	var pal := PaletteBudgetResource.new()
	pal.apply_starter_preset(1)
	cache.palette_budget = pal
	_assert(cache.get_palette_budget() == pal, "palette_budget setter failed")

	var editor := PagedVectorTileAtlasEditorControl.new()
	root.add_child(editor)
	editor.set_cache(cache)
	var tid := editor.add_starter_tile()
	_assert(tid == 0, "first starter tile should have id 0, got %d" % tid)
	_assert(cache.get_tile_entries().size() == 1, "tile_entries should record registered starter tile")

	var info := cache.get_slot_info(0)
	_assert(bool(info["occupied"]) == true and bool(info["resident"]) == true, "slot 0 should be occupied and resident after add_starter_tile")
	_assert(cache.get_albedo_atlas_texture() != null, "albedo atlas texture should exist")

	# Verify rebuild_from_entries preserves registered tiles across reload path
	var saved_entries := cache.get_tile_entries()
	cache.set_tile_entries(saved_entries)
	_assert(cache.rasterize_all_registered() >= 1, "rasterize_all_registered should rasterize rebuilt tile")

	_assert(cache.unregister_tile(0), "unregister_tile(0) should succeed")
	_assert(cache.get_tile_entries().size() == 0, "tile_entries should be empty after unregister")

	editor.queue_free()


func _test_vector_graphic_studio() -> void:
	var vg := VectorGraphicResource.new()
	vg.view_box = Rect2(0, 0, 16, 16)
	vg.bind_style_slot(0, Color(0.85, 0.35, 0.25, 1.0), 0, 0)
	vg.add_rect(Vector2(8, 8), Vector2(5, 5), 1.0, 0)
	vg.append_surface_mark_splash(Vector2(8, 8), 2.0, 7, 0, 0.8)

	var summaries := vg.get_op_summaries()
	_assert(summaries.size() >= 2, "get_op_summaries should include base + overlay ops, got %d" % summaries.size())
	_assert(bool(summaries[0]["is_overlay"]) == false and String(summaries[0]["type_name"]) == "Rect", "first op summary should be base Rect")
	_assert(bool(summaries[summaries.size() - 1]["is_overlay"]) == true, "last op summary should be overlay mark")

	var studio := VectorGraphicEditorControl.new()
	root.add_child(studio)
	studio.set_graphic(vg)
	_assert(studio.has_meta("ideam_ui_selector"), "VectorGraphicEditorControl missing ui selector meta")
	var canvas := studio.get_canvas()
	_assert(canvas != null, "studio should expose embedded VectorIconEditorControl canvas")
	canvas.set_active_tool(VectorIconEditorControl.TOOL_EYEDROPPER)
	_assert(canvas.get_active_tool() == VectorIconEditorControl.TOOL_EYEDROPPER, "TOOL_EYEDROPPER should be selectable")
	canvas.set_active_tool(VectorIconEditorControl.TOOL_SELECT)
	_assert(canvas.get_active_tool() == VectorIconEditorControl.TOOL_SELECT, "TOOL_SELECT should be selectable")

	studio.queue_free()


func _init() -> void:
	_test_paged_vector_tile_resource()
	_test_vector_graphic_studio()

	if _failures.is_empty():
		print("PASS: test_m2_5_4_paged_tile_and_vector_editor.gd (all assertions passed)")
		quit(0)
	else:
		print("FAIL: test_m2_5_4_paged_tile_and_vector_editor.gd (%d failures)" % _failures.size())
		quit(1)
