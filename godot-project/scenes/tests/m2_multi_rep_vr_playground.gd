extends Node3D

## M2 Done Gate Live Multi-Representation VR Playground Scene Controller.
## Displays all 4 representation tiers side-by-side:
##   - Tier 0: Octahedral Impostor HLOD
##   - Tier 1: Baked Marching Tetrahedra ArrayMesh
##   - Tier 2: Baked Mesh + Paged Vector Fabric/Stain Atlas
##   - Tier 3: Live SDF Raymarch with append-only CSG Carve & Theme3D fillet blending

@export var auto_demo_palette_swap: bool = false

var _tier_nodes: Array[SDFVolumeNode3D] = []
var _palette: PaletteBudgetResource
var _tile_cache: PagedVectorTileCache
var _icon_editor: VectorIconEditorControl


func _ready() -> void:
	_palette = PaletteBudgetResource.new()
	_palette.set_tier_clamp(BudgetDistributionResource.FOCUS_BACKGROUND, 0.0, 0.55, 0.12, 0.88, false)

	var theme := Theme3DResource.new()
	var wall_style := Style3DResource.new()
	wall_style.semantic_role_id = 0x01010000
	var wall_mat := StandardMaterial3D.new()
	wall_mat.albedo_color = Color(0.84, 0.78, 0.70, 1.0)
	wall_mat.roughness = 0.62
	wall_style.material_override = wall_mat
	theme.add_style_rule(wall_style)

	# Build shared SDF field (rounded stone monolith smooth-unioned with secondary rib)
	var base_field := SDFFieldResource.new()
	base_field.add_rounded_box_3d(Vector3.ZERO, Vector3(0.55, 0.85, 0.45), 0.12, 0, SDFFieldResource.COMBINE_UNION, 0.0)
	base_field.add_sphere_3d(Vector3(0.32, 0.25, 0.25), 0.40, 1, SDFFieldResource.COMBINE_SMOOTH_UNION, 0.18)

	# Shared Octahedral Impostor Atlas
	var atlas := OctahedralImpostorAtlas.new()
	atlas.bake_from_sdf_field(base_field, 4, 32, true)

	# Shared Paged Vector Tile Cache (fabric/stain decal)
	_tile_cache = PagedVectorTileCache.new()
	_tile_cache.configure_atlas(64, 2, 2, 4)
	var vg := VectorGraphicResource.new()
	vg.palette_budget = _palette
	vg.bind_style_slot(0, Color(0.76, 0.68, 0.54, 1.0), 0, BudgetDistributionResource.FOCUS_BACKGROUND, false)
	vg.bind_style_slot(1, Color(0.28, 0.52, 0.78, 1.0), 1, BudgetDistributionResource.FOCUS_HERO_OUTLIER, true)
	vg.add_rect(Vector2(0.5, 0.5), Vector2(0.45, 0.45), 0.05, 0)
	vg.add_circle(Vector2(0.5, 0.5), 0.25, 1)
	vg.append_surface_mark_splash(Vector2(0.35, 0.35), 0.12, 777, 1, 0.85)
	_tile_cache.register_tile(0, vg, Rect2(0, 0, 1, 1), null, true, 2.0, 0.58)
	_tile_cache.request_tile(0, true)
	_tile_cache.step_dirty_rasterize(2)

	var offsets := [-4.5, -1.5, 1.5, 4.5]
	var labels := ["Tier0_Impostor", "Tier1_BakedMesh", "Tier2_VectorTile", "Tier3_LiveSDF_Carved"]

	for i in range(4):
		var node := SDFVolumeNode3D.new()
		node.name = labels[i]
		node.position = Vector3(offsets[i], 0.9, 0.0)
		node.theme_3d = theme
		node.palette_budget = _palette
		node.impostor_atlas = atlas
		node.vector_tile_cache = _tile_cache

		if i == 3:
			var carved := SDFFieldResource.new()
			carved.add_rounded_box_3d(Vector3.ZERO, Vector3(0.55, 0.85, 0.45), 0.12, 0, SDFFieldResource.COMBINE_UNION, 0.0)
			carved.add_sphere_3d(Vector3(0.32, 0.25, 0.25), 0.40, 1, SDFFieldResource.COMBINE_SMOOTH_UNION, 0.18)
			node.sdf_field = carved
			node.render_mode = SDFVolumeNode3D.MODE_AUTO_TIER
			node.carve_sphere(Vector3(-0.25, 0.15, 0.35), 0.32, 0.05, 2)
		else:
			node.sdf_field = base_field
			node.set_active_render_tier(i)
			if i == 2:
				node.apply_paged_vector_tile(0)

		add_child(node)
		_tier_nodes.append(node)

	# Keep a lightweight 16x16 icon editor instance handy for live SVG export testing
	_icon_editor = VectorIconEditorControl.new()
	_icon_editor.create_new_icon(16)
	_icon_editor.palette_budget = _palette
	_icon_editor.add_snapped_rect(Vector2(2, 2), Vector2(14, 14), 1.0, 1)
	_icon_editor.add_snapped_circle(Vector2(8, 8), 3.0, 0)

	print("M2_MULTI_REP_VR_PLAYGROUND: READY (%d tiers active)" % _tier_nodes.size())


func swap_palette_saturation(max_sat: float) -> void:
	_palette.set_tier_clamp(BudgetDistributionResource.FOCUS_BACKGROUND, 0.0, max_sat, 0.12, 0.88, false)
	_tile_cache.recolor_all_with_palette(_palette, false)
	_tile_cache.step_dirty_rasterize(4)
	for node in _tier_nodes:
		node.refresh_representation()


func _exit_tree() -> void:
	if _tile_cache != null:
		_tile_cache.release_gpu_resources()
	if _icon_editor != null:
		_icon_editor.queue_free()
