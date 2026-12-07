#include "godot/images/image_processor_smart_tool.h"

#include "godot/images/image_pipeline_step_resource.h"
#include "godot/tools/tool_registry.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace ideam::godot_ext {

void ImageProcessorSmartTool::_bind_methods() {
    using namespace godot;

    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("create_default_profile"),
        &ImageProcessorSmartTool::create_default_profile
    );
    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("get_builtin_preset_names"),
        &ImageProcessorSmartTool::get_builtin_preset_names
    );

    ClassDB::bind_method(
        D_METHOD("apply_preset_to_asset", "asset", "preset_name", "context"),
        &ImageProcessorSmartTool::apply_preset_to_asset,
        DEFVAL(Ref<ToolContext>())
    );
    ClassDB::bind_method(
        D_METHOD("export_asset_to_materializer", "asset", "context"),
        &ImageProcessorSmartTool::export_asset_to_materializer,
        DEFVAL(Ref<ToolContext>())
    );
}

ImageProcessorSmartTool::ImageProcessorSmartTool() {
    set_tool_id(godot::StringName(TOOL_ID));
    set_default_profile(create_default_profile());
}

godot::Ref<SmartToolProfile> ImageProcessorSmartTool::create_default_profile() {
    godot::Ref<SmartToolProfile> profile;
    profile.instantiate();
    profile->set_tool_id(godot::StringName(TOOL_ID));
    profile->set_profile_name("Default Image Processor");
    profile->set_help_topic_id(godot::StringName("IdeamImages"));

    godot::Dictionary prefs;
    prefs["default_export_directory"] = godot::String("res://textures");
    prefs["default_export_format"]    = godot::String("png");
    prefs["default_normal_kernel"]    = static_cast<int64_t>(0);
    prefs["default_bump_strength"]    = 4.0;
    prefs["default_seamless_margin"]  = 0.2;
    prefs["default_auto_normal"]      = true;
    prefs["default_tile_preview"]     = false;
    profile->set_preferences(prefs);

    godot::PackedStringArray tags;
    tags.append("images");
    tags.append("textures");
    tags.append("pbr");
    tags.append("materializer");
    tags.append("smart_tool");
    profile->set_semantic_tags(tags);

    const godot::PackedStringArray presets = get_builtin_preset_names();
    for (int64_t i = 0; i < presets.size(); ++i) {
        profile->add_asset_to_bank("presets", presets[i]);
    }
    return profile;
}

godot::PackedStringArray ImageProcessorSmartTool::get_builtin_preset_names() {
    godot::PackedStringArray out;
    out.append("PBR Height -> Seamless + Normal");
    out.append("Albedo Denoise + CLAHE");
    out.append("Mask Morphology Clean");
    out.append("Mipmap Lanczos Half-Res");
    return out;
}

bool ImageProcessorSmartTool::apply_preset_to_asset(
    const godot::Ref<ImageProcessingAssetResource> &p_asset,
    const godot::String &p_preset_name,
    const godot::Ref<ToolContext> &p_context
) const {
    if (p_asset.is_null()) {
        return false;
    }

    const godot::Ref<SmartToolProfile> profile = resolve_effective_profile(p_context);
    auto pref_or = [&](const char *p_key, const godot::Variant &p_fallback) -> godot::Variant {
        if (profile.is_valid()) {
            return profile->get_preference(p_key, p_fallback);
        }
        return p_fallback;
    };

    auto make_step = [](ImagePipelineStepResource::OperationType p_op, const godot::Dictionary &p_params) {
        godot::Ref<ImagePipelineStepResource> s;
        s.instantiate();
        s->set_operation_type(p_op);
        s->set_parameters(p_params);
        return s;
    };

    if (p_preset_name == "PBR Height -> Seamless + Normal") {
        p_asset->clear_steps();
        p_asset->set_target_slot(ImageProcessingAssetResource::SLOT_HEIGHT);
        p_asset->set_auto_generate_normal_map(static_cast<bool>(pref_or("default_auto_normal", true)));
        p_asset->set_normal_bump_strength(static_cast<float>(pref_or("default_bump_strength", 4.0)));

        godot::Dictionary tile_p = ImagePipelineStepResource::get_default_parameters_for_operation(
            ImagePipelineStepResource::OP_SEAMLESS_TILE_BLEND
        );
        tile_p["blend_margin_ratio"] = static_cast<double>(pref_or("default_seamless_margin", 0.2));
        p_asset->add_step(make_step(ImagePipelineStepResource::OP_SEAMLESS_TILE_BLEND, tile_p));

        godot::Dictionary nrm_p = ImagePipelineStepResource::get_default_parameters_for_operation(
            ImagePipelineStepResource::OP_NORMAL_FROM_HEIGHTMAP
        );
        nrm_p["bump_strength"] = static_cast<double>(pref_or("default_bump_strength", 4.0));
        nrm_p["kernel_mode"]   = static_cast<int64_t>(pref_or("default_normal_kernel", static_cast<int64_t>(0)));
        p_asset->add_step(make_step(ImagePipelineStepResource::OP_NORMAL_FROM_HEIGHTMAP, nrm_p));
        return true;
    }

    if (p_preset_name == "Albedo Denoise + CLAHE") {
        p_asset->clear_steps();
        p_asset->set_target_slot(ImageProcessingAssetResource::SLOT_ALBEDO);

        godot::Dictionary denoise_p = ImagePipelineStepResource::get_default_parameters_for_operation(
            ImagePipelineStepResource::OP_BILATERAL_DENOISE
        );
        p_asset->add_step(make_step(ImagePipelineStepResource::OP_BILATERAL_DENOISE, denoise_p));

        godot::Dictionary eq_p = ImagePipelineStepResource::get_default_parameters_for_operation(
            ImagePipelineStepResource::OP_HISTOGRAM_EQUALIZE
        );
        eq_p["blend_factor"]     = 0.55;
        eq_p["clahe_clip_limit"] = 2.5;
        p_asset->add_step(make_step(ImagePipelineStepResource::OP_HISTOGRAM_EQUALIZE, eq_p));
        return true;
    }

    if (p_preset_name == "Mask Morphology Clean") {
        p_asset->clear_steps();
        p_asset->set_target_slot(ImageProcessingAssetResource::SLOT_MASK);

        godot::Dictionary open_p = ImagePipelineStepResource::get_default_parameters_for_operation(
            ImagePipelineStepResource::OP_MORPHOLOGICAL_FILTER
        );
        open_p["operation_mode"] = static_cast<int64_t>(2); // Open
        p_asset->add_step(make_step(ImagePipelineStepResource::OP_MORPHOLOGICAL_FILTER, open_p));

        godot::Dictionary close_p = ImagePipelineStepResource::get_default_parameters_for_operation(
            ImagePipelineStepResource::OP_MORPHOLOGICAL_FILTER
        );
        close_p["operation_mode"] = static_cast<int64_t>(3); // Close
        p_asset->add_step(make_step(ImagePipelineStepResource::OP_MORPHOLOGICAL_FILTER, close_p));
        return true;
    }

    if (p_preset_name == "Mipmap Lanczos Half-Res") {
        p_asset->clear_steps();

        godot::Dictionary mip_p = ImagePipelineStepResource::get_default_parameters_for_operation(
            ImagePipelineStepResource::OP_MIPMAP_DOWNSAMPLE
        );
        mip_p["filter_mode"] = static_cast<int64_t>(1); // Lanczos-2
        p_asset->add_step(make_step(ImagePipelineStepResource::OP_MIPMAP_DOWNSAMPLE, mip_p));
        return true;
    }

    return false;
}

godot::Dictionary ImageProcessorSmartTool::export_asset_to_materializer(
    const godot::Ref<ImageProcessingAssetResource> &p_asset,
    const godot::Ref<ToolContext> &p_context
) const {
    if (p_asset.is_null()) {
        godot::Dictionary empty;
        empty["success"] = false;
        return empty;
    }

    godot::String dir_override;
    if (p_asset->get_export_directory().is_empty()) {
        const godot::Ref<SmartToolProfile> profile = resolve_effective_profile(p_context);
        if (profile.is_valid()) {
            dir_override = godot::String(profile->get_preference("default_export_directory", godot::String("res://textures")));
        }
    }

    const godot::Dictionary result = p_asset->export_for_materializer(dir_override);
    if (static_cast<bool>(result.get("success", false))) {
        ToolRegistry::get_singleton().invoke_service(
            godot::StringName(MATERIALIZER_INGEST_SERVICE_ID),
            godot::StringName("ingest_manifest"),
            result
        );
    }
    return result;
}

} // namespace ideam::godot_ext
