extends SceneTree

const PACK_ANCHORS := {
	"ideam_foundation": {
		"extension": "res://addons/ideam_foundation/ideam_foundation.gdextension",
		"anchor_class": "MemoryManagerResource",
	},
	"ideam_spatial": {
		"extension": "res://addons/ideam_spatial/ideam_spatial.gdextension",
		"anchor_class": "AnimationRigBridge",
	},
	"ideam_presentation": {
		"extension": "res://addons/ideam_presentation/ideam_presentation.gdextension",
		"anchor_class": "AudioStreamManager",
	},
	"ideam_runtime_sim": {
		"extension": "res://addons/ideam_runtime_sim/ideam_runtime_sim.gdextension",
		"anchor_class": "PhysicsSimBridge",
	},
	"ideam_worldgen": {
		"extension": "res://addons/ideam_worldgen/ideam_worldgen.gdextension",
		"anchor_class": "ClimatologyAtmosphereResource",
	},
	"ideam_narrative_ai": {
		"extension": "res://addons/ideam_narrative_ai/ideam_narrative_ai.gdextension",
		"anchor_class": "AgentMindResource",
	},
}


func _init() -> void:
	var loaded_extensions: PackedStringArray = GDExtensionManager.get_loaded_extensions()
	var loaded_set := {}
	for ext_path in loaded_extensions:
		loaded_set[str(ext_path)] = true

	var results := {}
	var missing_packs: Array[String] = []
	var missing_classes: Array[String] = []

	for pack_name in PACK_ANCHORS.keys():
		var spec: Dictionary = PACK_ANCHORS[pack_name]
		var ext_path: String = spec["extension"]
		var anchor_class: String = spec["anchor_class"]
		var ext_loaded := loaded_set.has(ext_path) or GDExtensionManager.is_extension_loaded(ext_path)
		var class_ok := ClassDB.class_exists(anchor_class)
		results[pack_name] = {
			"extension_path": ext_path,
			"extension_loaded": ext_loaded,
			"anchor_class": anchor_class,
			"anchor_class_exists": class_ok,
		}
		if not ext_loaded:
			missing_packs.append(pack_name)
		if not class_ok:
			missing_classes.append("%s::%s" % [pack_name, anchor_class])

	var ideam_class_count := 0
	for cls in ClassDB.get_class_list():
		var s := str(cls)
		if s.begins_with("Ideam") or s.contains("DOD") or s.begins_with("Climatology") or s.begins_with("Geomorphology"):
			ideam_class_count += 1

	var ok := missing_packs.is_empty() and missing_classes.is_empty()
	var report := {
		"ok": ok,
		"loaded_extension_count": loaded_extensions.size(),
		"loaded_extensions": Array(loaded_extensions),
		"missing_packs": missing_packs,
		"missing_classes": missing_classes,
		"ideam_like_class_count": ideam_class_count,
		"packs": results,
	}
	print("IDEAM_SMOKE_CHECK_JSON: " + JSON.stringify(report))
	quit(0 if ok else 1)
