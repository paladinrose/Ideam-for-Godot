#include "godot/images/image_pipeline_step_resource.h"

#include "godot/images/image_buffer_bridge.h"

#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

void ImagePipelineStepResource::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_operation_type", "operation_type"), &ImagePipelineStepResource::set_operation_type);
    ClassDB::bind_method(D_METHOD("get_operation_type"), &ImagePipelineStepResource::get_operation_type);
    ADD_PROPERTY(
        PropertyInfo(
            Variant::INT,
            "operation_type",
            PROPERTY_HINT_ENUM,
            "Normal from Heightmap:0,Bilateral Denoise:1,Morphological Filter:2,Histogram Equalize:3,Seamless Tile Blend:4,Mipmap Downsample:5,Sobel Gradient:6,Extract Channel:7"
        ),
        "set_operation_type",
        "get_operation_type"
    );

    ClassDB::bind_method(D_METHOD("set_enabled", "enabled"), &ImagePipelineStepResource::set_enabled);
    ClassDB::bind_method(D_METHOD("is_enabled"), &ImagePipelineStepResource::is_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enabled"), "set_enabled", "is_enabled");

    ClassDB::bind_method(D_METHOD("set_step_name", "step_name"), &ImagePipelineStepResource::set_step_name);
    ClassDB::bind_method(D_METHOD("get_step_name"), &ImagePipelineStepResource::get_step_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "step_name"), "set_step_name", "get_step_name");

    ClassDB::bind_method(D_METHOD("set_parameters", "parameters"), &ImagePipelineStepResource::set_parameters);
    ClassDB::bind_method(D_METHOD("get_parameters"), &ImagePipelineStepResource::get_parameters);
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "parameters"), "set_parameters", "get_parameters");

    ClassDB::bind_method(D_METHOD("reset_default_parameters"), &ImagePipelineStepResource::reset_default_parameters);
    ClassDB::bind_method(D_METHOD("apply_to_image", "input"), &ImagePipelineStepResource::apply_to_image);

    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("get_operation_display_name", "operation_type"),
        &ImagePipelineStepResource::get_operation_display_name
    );
    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("get_default_parameters_for_operation", "operation_type"),
        &ImagePipelineStepResource::get_default_parameters_for_operation
    );

    BIND_ENUM_CONSTANT(OP_NORMAL_FROM_HEIGHTMAP);
    BIND_ENUM_CONSTANT(OP_BILATERAL_DENOISE);
    BIND_ENUM_CONSTANT(OP_MORPHOLOGICAL_FILTER);
    BIND_ENUM_CONSTANT(OP_HISTOGRAM_EQUALIZE);
    BIND_ENUM_CONSTANT(OP_SEAMLESS_TILE_BLEND);
    BIND_ENUM_CONSTANT(OP_MIPMAP_DOWNSAMPLE);
    BIND_ENUM_CONSTANT(OP_SOBEL_GRADIENT);
    BIND_ENUM_CONSTANT(OP_EXTRACT_CHANNEL);
}

ImagePipelineStepResource::ImagePipelineStepResource() {
    parameters_ = get_default_parameters_for_operation(operation_type_);
}

void ImagePipelineStepResource::set_operation_type(OperationType p_op) {
    if (operation_type_ == p_op) {
        return;
    }
    operation_type_ = p_op;
    parameters_     = get_default_parameters_for_operation(p_op);
    emit_changed();
}

void ImagePipelineStepResource::set_enabled(bool p_enabled) {
    if (enabled_ == p_enabled) {
        return;
    }
    enabled_ = p_enabled;
    emit_changed();
}

void ImagePipelineStepResource::set_step_name(const godot::String &p_name) {
    if (step_name_ == p_name) {
        return;
    }
    step_name_ = p_name;
    emit_changed();
}

godot::String ImagePipelineStepResource::get_step_name() const {
    if (!step_name_.is_empty()) {
        return step_name_;
    }
    return get_operation_display_name(operation_type_);
}

void ImagePipelineStepResource::set_parameters(const godot::Dictionary &p_params) {
    parameters_ = p_params;
    emit_changed();
}

void ImagePipelineStepResource::reset_default_parameters() {
    parameters_ = get_default_parameters_for_operation(operation_type_);
    emit_changed();
}

godot::Ref<godot::Image> ImagePipelineStepResource::apply_to_image(const godot::Ref<godot::Image> &p_input) const {
    if (p_input.is_null() || p_input->is_empty() || !enabled_) {
        return p_input;
    }

    const godot::Dictionary defaults = get_default_parameters_for_operation(operation_type_);
    auto get_param = [&](const char *p_key) -> godot::Variant {
        if (parameters_.has(p_key)) {
            return parameters_[p_key];
        }
        return defaults.get(p_key, godot::Variant());
    };

    switch (operation_type_) {
        case OP_NORMAL_FROM_HEIGHTMAP:
            return ImageBufferBridge::generate_normal_map(
                p_input,
                static_cast<float>(get_param("bump_strength")),
                static_cast<int64_t>(get_param("kernel_mode")),
                static_cast<bool>(get_param("wrap_seamless")),
                static_cast<bool>(get_param("invert_green_y"))
            );
        case OP_BILATERAL_DENOISE:
            return ImageBufferBridge::bilateral_denoise(
                p_input,
                static_cast<int64_t>(get_param("kernel_radius")),
                static_cast<float>(get_param("sigma_spatial")),
                static_cast<float>(get_param("sigma_range"))
            );
        case OP_MORPHOLOGICAL_FILTER:
            return ImageBufferBridge::morphological_filter(
                p_input,
                static_cast<int64_t>(get_param("operation_mode")),
                static_cast<int64_t>(get_param("structuring_shape")),
                static_cast<int64_t>(get_param("radius"))
            );
        case OP_HISTOGRAM_EQUALIZE:
            return ImageBufferBridge::histogram_equalize(
                p_input,
                static_cast<float>(get_param("blend_factor")),
                static_cast<float>(get_param("clahe_clip_limit"))
            );
        case OP_SEAMLESS_TILE_BLEND:
            return ImageBufferBridge::seamless_tile_blend(
                p_input,
                static_cast<float>(get_param("blend_margin_ratio")),
                static_cast<bool>(get_param("variance_preserving"))
            );
        case OP_MIPMAP_DOWNSAMPLE:
            return ImageBufferBridge::downsample_mipmap(
                p_input,
                static_cast<int64_t>(get_param("filter_mode"))
            );
        case OP_SOBEL_GRADIENT:
            return ImageBufferBridge::compute_sobel_gradient_map(p_input);
        case OP_EXTRACT_CHANNEL:
            return ImageBufferBridge::extract_channel(
                p_input,
                static_cast<int64_t>(get_param("channel"))
            );
        default:
            return p_input;
    }
}

godot::String ImagePipelineStepResource::get_operation_display_name(OperationType p_op) {
    switch (p_op) {
        case OP_NORMAL_FROM_HEIGHTMAP: return "Normal from Heightmap";
        case OP_BILATERAL_DENOISE:     return "Bilateral Denoise";
        case OP_MORPHOLOGICAL_FILTER:  return "Morphological Filter";
        case OP_HISTOGRAM_EQUALIZE:    return "Histogram Equalize";
        case OP_SEAMLESS_TILE_BLEND:   return "Seamless Tile Blend";
        case OP_MIPMAP_DOWNSAMPLE:     return "Mipmap Downsample";
        case OP_SOBEL_GRADIENT:        return "Sobel Gradient";
        case OP_EXTRACT_CHANNEL:       return "Extract Channel";
        default:                       return "Image Step";
    }
}

godot::Dictionary ImagePipelineStepResource::get_default_parameters_for_operation(OperationType p_op) {
    godot::Dictionary d;
    switch (p_op) {
        case OP_NORMAL_FROM_HEIGHTMAP:
            d["bump_strength"]  = 4.0;
            d["kernel_mode"]    = static_cast<int64_t>(0);
            d["wrap_seamless"]  = true;
            d["invert_green_y"] = false;
            break;
        case OP_BILATERAL_DENOISE:
            d["kernel_radius"] = static_cast<int64_t>(2);
            d["sigma_spatial"] = 2.0;
            d["sigma_range"]   = 0.12;
            break;
        case OP_MORPHOLOGICAL_FILTER:
            d["operation_mode"]    = static_cast<int64_t>(0);
            d["structuring_shape"] = static_cast<int64_t>(2);
            d["radius"]            = static_cast<int64_t>(1);
            break;
        case OP_HISTOGRAM_EQUALIZE:
            d["blend_factor"]     = 1.0;
            d["clahe_clip_limit"] = 0.0;
            break;
        case OP_SEAMLESS_TILE_BLEND:
            d["blend_margin_ratio"]  = 0.2;
            d["variance_preserving"] = false;
            break;
        case OP_MIPMAP_DOWNSAMPLE:
            d["filter_mode"] = static_cast<int64_t>(0);
            break;
        case OP_SOBEL_GRADIENT:
            break;
        case OP_EXTRACT_CHANNEL:
            d["channel"] = static_cast<int64_t>(0);
            break;
        default:
            break;
    }
    return d;
}

} // namespace ideam::godot_ext
