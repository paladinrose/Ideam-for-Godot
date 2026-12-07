#include "godot/images/image_processing_asset_resource.h"

#include "godot/images/image_buffer_bridge.h"

#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>

#include <algorithm>

namespace ideam::godot_ext {

namespace {

godot::String normalize_export_format(const godot::String &p_fmt) {
    const godot::String lower = p_fmt.strip_edges().to_lower();
    if (lower == "exr" || lower == "webp" || lower == "png") {
        return lower;
    }
    return "png";
}

godot::Error save_image_formatted(
    const godot::Ref<godot::Image> &p_img,
    const godot::String &p_path,
    const godot::String &p_fmt
) {
    if (p_img.is_null() || p_img->is_empty() || p_path.is_empty()) {
        return godot::ERR_INVALID_DATA;
    }
    const godot::String fmt = normalize_export_format(p_fmt);
    if (fmt == "exr") {
        return p_img->save_exr(p_path, false);
    }

    // PNG and WebP require 8-bit integer pixel formats; duplicate before converting so caller image is untouched.
    godot::Ref<godot::Image> out = p_img;
    if (out->get_format() != godot::Image::FORMAT_RGBA8 && out->get_format() != godot::Image::FORMAT_RGB8) {
        out = p_img->duplicate();
        if (out.is_null() || out->is_empty()) {
            return godot::ERR_CANT_CREATE;
        }
        if (out->is_compressed()) {
            out->decompress();
        }
        out->convert(godot::Image::FORMAT_RGBA8);
    }
    if (fmt == "webp") {
        return out->save_webp(p_path, false, 0.9f);
    }
    return out->save_png(p_path);
}

godot::String join_export_path(const godot::String &p_dir, const godot::String &p_file) {
    return p_dir.path_join(p_file);
}

} // namespace

void ImageProcessingAssetResource::_bind_methods() {
    using namespace godot;

    ADD_GROUP("Image Asset", "");

    ClassDB::bind_method(D_METHOD("set_asset_name", "asset_name"), &ImageProcessingAssetResource::set_asset_name);
    ClassDB::bind_method(D_METHOD("get_asset_name"), &ImageProcessingAssetResource::get_asset_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "asset_name"), "set_asset_name", "get_asset_name");

    ClassDB::bind_method(D_METHOD("set_source_texture", "source_texture"), &ImageProcessingAssetResource::set_source_texture);
    ClassDB::bind_method(D_METHOD("get_source_texture"), &ImageProcessingAssetResource::get_source_texture);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "source_texture", PROPERTY_HINT_RESOURCE_TYPE, "Texture2D"),
        "set_source_texture",
        "get_source_texture"
    );

    ClassDB::bind_method(D_METHOD("set_source_image_path", "source_image_path"), &ImageProcessingAssetResource::set_source_image_path);
    ClassDB::bind_method(D_METHOD("get_source_image_path"), &ImageProcessingAssetResource::get_source_image_path);
    ADD_PROPERTY(
        PropertyInfo(Variant::STRING, "source_image_path", PROPERTY_HINT_FILE, "*.png,*.jpg,*.jpeg,*.webp,*.exr,*.hdr,*.tga"),
        "set_source_image_path",
        "get_source_image_path"
    );

    ClassDB::bind_method(D_METHOD("set_steps", "steps"), &ImageProcessingAssetResource::set_steps);
    ClassDB::bind_method(D_METHOD("get_steps"), &ImageProcessingAssetResource::get_steps);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "steps", PROPERTY_HINT_ARRAY_TYPE, "ImagePipelineStepResource"),
        "set_steps",
        "get_steps"
    );

    ADD_GROUP("Materializer Export", "");

    ClassDB::bind_method(D_METHOD("set_target_slot", "target_slot"), &ImageProcessingAssetResource::set_target_slot);
    ClassDB::bind_method(D_METHOD("get_target_slot"), &ImageProcessingAssetResource::get_target_slot);
    ADD_PROPERTY(
        PropertyInfo(
            Variant::INT,
            "target_slot",
            PROPERTY_HINT_ENUM,
            "Albedo:0,Normal:1,Height:2,Roughness:3,Metallic:4,AO:5,ORM:6,Mask:7"
        ),
        "set_target_slot",
        "get_target_slot"
    );

    ClassDB::bind_method(D_METHOD("set_material_set_name", "material_set_name"), &ImageProcessingAssetResource::set_material_set_name);
    ClassDB::bind_method(D_METHOD("get_material_set_name"), &ImageProcessingAssetResource::get_material_set_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "material_set_name"), "set_material_set_name", "get_material_set_name");

    ClassDB::bind_method(D_METHOD("set_export_directory", "export_directory"), &ImageProcessingAssetResource::set_export_directory);
    ClassDB::bind_method(D_METHOD("get_export_directory"), &ImageProcessingAssetResource::get_export_directory);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "export_directory", PROPERTY_HINT_DIR), "set_export_directory", "get_export_directory");

    ClassDB::bind_method(D_METHOD("set_export_format", "export_format"), &ImageProcessingAssetResource::set_export_format);
    ClassDB::bind_method(D_METHOD("get_export_format"), &ImageProcessingAssetResource::get_export_format);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "export_format", PROPERTY_HINT_ENUM, "png,exr,webp"), "set_export_format", "get_export_format");

    ClassDB::bind_method(D_METHOD("set_auto_generate_normal_map", "enabled"), &ImageProcessingAssetResource::set_auto_generate_normal_map);
    ClassDB::bind_method(D_METHOD("get_auto_generate_normal_map"), &ImageProcessingAssetResource::get_auto_generate_normal_map);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_generate_normal_map"), "set_auto_generate_normal_map", "get_auto_generate_normal_map");

    ClassDB::bind_method(D_METHOD("set_normal_bump_strength", "strength"), &ImageProcessingAssetResource::set_normal_bump_strength);
    ClassDB::bind_method(D_METHOD("get_normal_bump_strength"), &ImageProcessingAssetResource::get_normal_bump_strength);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "normal_bump_strength", PROPERTY_HINT_RANGE, "0.0,32.0,0.05"), "set_normal_bump_strength", "get_normal_bump_strength");

    ADD_GROUP("ORM Channel Sources", "");

    ClassDB::bind_method(D_METHOD("set_ao_source_texture", "texture"), &ImageProcessingAssetResource::set_ao_source_texture);
    ClassDB::bind_method(D_METHOD("get_ao_source_texture"), &ImageProcessingAssetResource::get_ao_source_texture);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "ao_source_texture", PROPERTY_HINT_RESOURCE_TYPE, "Texture2D"), "set_ao_source_texture", "get_ao_source_texture");

    ClassDB::bind_method(D_METHOD("set_roughness_source_texture", "texture"), &ImageProcessingAssetResource::set_roughness_source_texture);
    ClassDB::bind_method(D_METHOD("get_roughness_source_texture"), &ImageProcessingAssetResource::get_roughness_source_texture);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "roughness_source_texture", PROPERTY_HINT_RESOURCE_TYPE, "Texture2D"), "set_roughness_source_texture", "get_roughness_source_texture");

    ClassDB::bind_method(D_METHOD("set_metallic_source_texture", "texture"), &ImageProcessingAssetResource::set_metallic_source_texture);
    ClassDB::bind_method(D_METHOD("get_metallic_source_texture"), &ImageProcessingAssetResource::get_metallic_source_texture);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "metallic_source_texture", PROPERTY_HINT_RESOURCE_TYPE, "Texture2D"), "set_metallic_source_texture", "get_metallic_source_texture");

    ClassDB::bind_method(D_METHOD("add_step", "step"), &ImageProcessingAssetResource::add_step);
    ClassDB::bind_method(D_METHOD("remove_step", "index"), &ImageProcessingAssetResource::remove_step);
    ClassDB::bind_method(D_METHOD("move_step", "from_index", "to_index"), &ImageProcessingAssetResource::move_step);
    ClassDB::bind_method(D_METHOD("clear_steps"), &ImageProcessingAssetResource::clear_steps);
    ClassDB::bind_method(D_METHOD("resolve_source_image"), &ImageProcessingAssetResource::resolve_source_image);
    ClassDB::bind_method(D_METHOD("evaluate_pipeline"), &ImageProcessingAssetResource::evaluate_pipeline);
    ClassDB::bind_method(D_METHOD("build_orm_packed_image"), &ImageProcessingAssetResource::build_orm_packed_image);
    ClassDB::bind_method(D_METHOD("build_materializer_manifest", "dir_override"), &ImageProcessingAssetResource::build_materializer_manifest, DEFVAL(""));
    ClassDB::bind_method(D_METHOD("export_for_materializer", "dir_override"), &ImageProcessingAssetResource::export_for_materializer, DEFVAL(""));
    ClassDB::bind_static_method(get_class_static(), D_METHOD("get_slot_suffix", "slot"), &ImageProcessingAssetResource::get_slot_suffix);

    ClassDB::bind_method(D_METHOD("_on_step_changed"), &ImageProcessingAssetResource::_on_step_changed);

    ADD_SIGNAL(MethodInfo("pipeline_changed"));

    BIND_ENUM_CONSTANT(SLOT_ALBEDO);
    BIND_ENUM_CONSTANT(SLOT_NORMAL);
    BIND_ENUM_CONSTANT(SLOT_HEIGHT);
    BIND_ENUM_CONSTANT(SLOT_ROUGHNESS);
    BIND_ENUM_CONSTANT(SLOT_METALLIC);
    BIND_ENUM_CONSTANT(SLOT_AO);
    BIND_ENUM_CONSTANT(SLOT_ORM);
    BIND_ENUM_CONSTANT(SLOT_MASK);
}

ImageProcessingAssetResource::~ImageProcessingAssetResource() {
    _disconnect_steps();
}

void ImageProcessingAssetResource::_connect_steps() {
    const godot::Callable cb(this, "_on_step_changed");
    for (int64_t i = 0; i < steps_.size(); ++i) {
        godot::Ref<ImagePipelineStepResource> s = steps_[i];
        if (s.is_valid() && !s->is_connected("changed", cb)) {
            s->connect("changed", cb);
        }
    }
}

void ImageProcessingAssetResource::_disconnect_steps() {
    const godot::Callable cb(this, "_on_step_changed");
    for (int64_t i = 0; i < steps_.size(); ++i) {
        godot::Ref<ImagePipelineStepResource> s = steps_[i];
        if (s.is_valid() && s->is_connected("changed", cb)) {
            s->disconnect("changed", cb);
        }
    }
}

void ImageProcessingAssetResource::_notify_pipeline_changed() {
    emit_changed();
    emit_signal("pipeline_changed");
}

void ImageProcessingAssetResource::_on_step_changed() {
    _notify_pipeline_changed();
}

void ImageProcessingAssetResource::set_asset_name(const godot::String &p_name) {
    if (asset_name_ == p_name) return;
    asset_name_ = p_name;
    emit_changed();
}

void ImageProcessingAssetResource::set_source_texture(const godot::Ref<godot::Texture2D> &p_texture) {
    if (source_texture_ == p_texture) return;
    source_texture_ = p_texture;
    _notify_pipeline_changed();
}

void ImageProcessingAssetResource::set_source_image_path(const godot::String &p_path) {
    if (source_image_path_ == p_path) return;
    source_image_path_ = p_path;
    _notify_pipeline_changed();
}

void ImageProcessingAssetResource::set_steps(const godot::TypedArray<ImagePipelineStepResource> &p_steps) {
    _disconnect_steps();
    steps_ = p_steps;
    _connect_steps();
    _notify_pipeline_changed();
}

void ImageProcessingAssetResource::set_target_slot(PbrChannelSlot p_slot) {
    if (target_slot_ == p_slot) return;
    target_slot_ = p_slot;
    _notify_pipeline_changed();
}

void ImageProcessingAssetResource::set_material_set_name(const godot::String &p_name) {
    if (material_set_name_ == p_name) return;
    material_set_name_ = p_name;
    emit_changed();
}

void ImageProcessingAssetResource::set_export_directory(const godot::String &p_dir) {
    if (export_directory_ == p_dir) return;
    export_directory_ = p_dir;
    emit_changed();
}

void ImageProcessingAssetResource::set_export_format(const godot::String &p_fmt) {
    const godot::String norm = normalize_export_format(p_fmt);
    if (export_format_ == norm) return;
    export_format_ = norm;
    emit_changed();
}

void ImageProcessingAssetResource::set_auto_generate_normal_map(bool p_enabled) {
    if (auto_generate_normal_map_ == p_enabled) return;
    auto_generate_normal_map_ = p_enabled;
    _notify_pipeline_changed();
}

void ImageProcessingAssetResource::set_normal_bump_strength(float p_strength) {
    const float clamped = std::clamp(p_strength, 0.0f, 32.0f);
    if (normal_bump_strength_ == clamped) return;
    normal_bump_strength_ = clamped;
    _notify_pipeline_changed();
}

void ImageProcessingAssetResource::set_ao_source_texture(const godot::Ref<godot::Texture2D> &p_texture) {
    if (ao_source_texture_ == p_texture) return;
    ao_source_texture_ = p_texture;
    _notify_pipeline_changed();
}

void ImageProcessingAssetResource::set_roughness_source_texture(const godot::Ref<godot::Texture2D> &p_texture) {
    if (roughness_source_texture_ == p_texture) return;
    roughness_source_texture_ = p_texture;
    _notify_pipeline_changed();
}

void ImageProcessingAssetResource::set_metallic_source_texture(const godot::Ref<godot::Texture2D> &p_texture) {
    if (metallic_source_texture_ == p_texture) return;
    metallic_source_texture_ = p_texture;
    _notify_pipeline_changed();
}

int64_t ImageProcessingAssetResource::add_step(const godot::Ref<ImagePipelineStepResource> &p_step) {
    if (p_step.is_null()) {
        return -1;
    }
    const int64_t idx = steps_.size();
    steps_.append(p_step);
    const godot::Callable cb(this, "_on_step_changed");
    if (!p_step->is_connected("changed", cb)) {
        p_step->connect("changed", cb);
    }
    _notify_pipeline_changed();
    return idx;
}

bool ImageProcessingAssetResource::remove_step(int64_t p_index) {
    if (p_index < 0 || p_index >= steps_.size()) {
        return false;
    }
    godot::Ref<ImagePipelineStepResource> s = steps_[p_index];
    const godot::Callable cb(this, "_on_step_changed");
    if (s.is_valid() && s->is_connected("changed", cb)) {
        s->disconnect("changed", cb);
    }
    steps_.remove_at(p_index);
    _notify_pipeline_changed();
    return true;
}

bool ImageProcessingAssetResource::move_step(int64_t p_from_index, int64_t p_to_index) {
    const int64_t count = steps_.size();
    if (p_from_index < 0 || p_from_index >= count || p_to_index < 0 || p_to_index >= count || p_from_index == p_to_index) {
        return false;
    }
    godot::Variant item = steps_[p_from_index];
    steps_.remove_at(p_from_index);
    steps_.insert(p_to_index, item);
    _notify_pipeline_changed();
    return true;
}

void ImageProcessingAssetResource::clear_steps() {
    if (steps_.is_empty()) return;
    _disconnect_steps();
    steps_.clear();
    _notify_pipeline_changed();
}

godot::Ref<godot::Image> ImageProcessingAssetResource::resolve_source_image() const {
    if (source_texture_.is_valid()) {
        godot::Ref<godot::Image> img = source_texture_->get_image();
        if (img.is_valid() && !img->is_empty()) {
            return img;
        }
    }
    if (!source_image_path_.is_empty()) {
        godot::Ref<godot::Image> loaded = godot::Image::load_from_file(source_image_path_);
        if (loaded.is_valid() && !loaded->is_empty()) {
            return loaded;
        }
    }
    return {};
}

godot::Ref<godot::Image> ImageProcessingAssetResource::evaluate_pipeline() const {
    godot::Ref<godot::Image> current = resolve_source_image();
    if (current.is_null() || current->is_empty()) {
        return {};
    }

    for (int64_t i = 0; i < steps_.size(); ++i) {
        godot::Ref<ImagePipelineStepResource> step = steps_[i];
        if (step.is_valid() && step->is_enabled()) {
            godot::Ref<godot::Image> next = step->apply_to_image(current);
            if (next.is_valid() && !next->is_empty()) {
                current = next;
            }
        }
    }
    return current;
}

godot::Ref<godot::Image> ImageProcessingAssetResource::build_orm_packed_image() const {
    godot::Ref<godot::Image> ao_img  = ao_source_texture_.is_valid() ? ao_source_texture_->get_image() : godot::Ref<godot::Image>();
    godot::Ref<godot::Image> rgh_img = roughness_source_texture_.is_valid() ? roughness_source_texture_->get_image() : godot::Ref<godot::Image>();
    godot::Ref<godot::Image> mtl_img = metallic_source_texture_.is_valid() ? metallic_source_texture_->get_image() : godot::Ref<godot::Image>();
    if ((ao_img.is_null() || ao_img->is_empty()) &&
        (rgh_img.is_null() || rgh_img->is_empty()) &&
        (mtl_img.is_null() || mtl_img->is_empty())) {
        return {};
    }
    return ImageBufferBridge::pack_rgba_channels(ao_img, rgh_img, mtl_img, godot::Ref<godot::Image>());
}

godot::Dictionary ImageProcessingAssetResource::build_materializer_manifest(const godot::String &p_dir_override) const {
    const godot::String dir = p_dir_override.is_empty()
        ? (export_directory_.is_empty() ? godot::String("res://textures") : export_directory_)
        : p_dir_override;
    const godot::String set_name = material_set_name_.is_empty() ? godot::String("material_01") : material_set_name_;
    const godot::String fmt      = normalize_export_format(export_format_);
    const godot::String suffix   = get_slot_suffix(target_slot_);

    godot::Dictionary maps;
    maps[suffix] = join_export_path(dir, godot::vformat("%s_%s.%s", set_name, suffix, fmt));
    if (auto_generate_normal_map_ && target_slot_ != SLOT_NORMAL) {
        maps["normal"] = join_export_path(dir, godot::vformat("%s_normal.%s", set_name, fmt));
    }
    if (ao_source_texture_.is_valid() || roughness_source_texture_.is_valid() || metallic_source_texture_.is_valid()) {
        maps["orm"] = join_export_path(dir, godot::vformat("%s_orm.%s", set_name, fmt));
    }

    godot::Dictionary manifest;
    manifest["material_set_name"] = set_name;
    manifest["export_directory"]  = dir;
    manifest["export_format"]     = fmt;
    manifest["primary_slot"]      = suffix;
    manifest["maps"]              = maps;
    return manifest;
}

godot::Dictionary ImageProcessingAssetResource::export_for_materializer(const godot::String &p_dir_override) const {
    godot::Dictionary manifest = build_materializer_manifest(p_dir_override);
    godot::PackedStringArray saved_files;
    manifest["success"]     = false;
    manifest["saved_files"] = saved_files;

    const godot::Ref<godot::Image> primary = evaluate_pipeline();
    if (primary.is_null() || primary->is_empty()) {
        return manifest;
    }

    const godot::String dir = manifest["export_directory"];
    const godot::String fmt = manifest["export_format"];
    if (godot::ProjectSettings *ps = godot::ProjectSettings::get_singleton()) {
        godot::DirAccess::make_dir_recursive_absolute(ps->globalize_path(dir));
    }

    const godot::Dictionary maps = manifest["maps"];
    const godot::String primary_slot = manifest["primary_slot"];
    const godot::String primary_path = maps[primary_slot];
    if (save_image_formatted(primary, primary_path, fmt) != godot::OK) {
        return manifest;
    }
    saved_files.append(primary_path);

    if (maps.has("normal") && primary_slot != "normal") {
        const godot::Ref<godot::Image> normal_img = ImageBufferBridge::generate_normal_map(
            primary, normal_bump_strength_, 0, true, false
        );
        if (normal_img.is_valid() && !normal_img->is_empty()) {
            const godot::String normal_path = maps["normal"];
            if (save_image_formatted(normal_img, normal_path, fmt) == godot::OK) {
                saved_files.append(normal_path);
            }
        }
    }

    if (maps.has("orm")) {
        const godot::Ref<godot::Image> orm_img = build_orm_packed_image();
        if (orm_img.is_valid() && !orm_img->is_empty()) {
            const godot::String orm_path = maps["orm"];
            if (save_image_formatted(orm_img, orm_path, fmt) == godot::OK) {
                saved_files.append(orm_path);
            }
        }
    }

    manifest["saved_files"] = saved_files;
    manifest["success"]     = !saved_files.is_empty();
    return manifest;
}

godot::String ImageProcessingAssetResource::get_slot_suffix(PbrChannelSlot p_slot) {
    switch (p_slot) {
        case SLOT_ALBEDO:    return "albedo";
        case SLOT_NORMAL:    return "normal";
        case SLOT_HEIGHT:    return "height";
        case SLOT_ROUGHNESS: return "roughness";
        case SLOT_METALLIC:  return "metallic";
        case SLOT_AO:        return "ao";
        case SLOT_ORM:       return "orm";
        case SLOT_MASK:      return "mask";
        default:             return "albedo";
    }
}

} // namespace ideam::godot_ext
