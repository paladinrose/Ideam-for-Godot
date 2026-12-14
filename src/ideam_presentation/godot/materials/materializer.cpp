#include "godot/materials/materializer.h"

#include "godot/images/image_buffer_bridge.h"

#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/orm_material3d.hpp>
#include <godot_cpp/classes/packed_scene.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/resource_saver.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/array.hpp>

#include <vector>

namespace ideam::godot_ext {

namespace {

constexpr const char *kAlbedoSuffixes[]    = {"_albedo", "_diffuse", "_basecolor", "_color", "_col", "_d"};
constexpr const char *kOrmSuffixes[]       = {"_orm"};
constexpr const char *kOcclusionSuffixes[] = {"_ao", "_occlusion", "_o"};
constexpr const char *kRoughnessSuffixes[] = {"_roughness", "_rough", "_r"};
constexpr const char *kMetallicSuffixes[]  = {"_metallic", "_metal", "_rfe", "_reflection", "_m"};
constexpr const char *kSpecularSuffixes[]  = {"_specular", "_spec", "_shine", "_sp", "_s"};
constexpr const char *kNormalSuffixes[]    = {"_normal", "_nrm", "_n"};
constexpr const char *kHeightSuffixes[]    = {"_height", "_parallax", "_h", "_p"};
constexpr const char *kEmissionSuffixes[]  = {"_emission", "_emissive", "_e"};
constexpr const char *kRefractionSuffixes[]= {"_refraction", "_rfa"};
constexpr const char *kMaskSuffixes[]      = {"_mask"};

struct SuffixTableRef {
    const char *const *items;
    int32_t count;
};

template <size_t N>
constexpr SuffixTableRef make_ref(const char *const (&p_arr)[N]) noexcept {
    return {p_arr, static_cast<int32_t>(N)};
}

[[nodiscard]] godot::String strip_known_pbr_suffix(const godot::String &p_stem) {
    static constexpr SuffixTableRef kAllTables[] = {
        make_ref(kAlbedoSuffixes),
        make_ref(kOrmSuffixes),
        make_ref(kOcclusionSuffixes),
        make_ref(kRoughnessSuffixes),
        make_ref(kMetallicSuffixes),
        make_ref(kSpecularSuffixes),
        make_ref(kNormalSuffixes),
        make_ref(kHeightSuffixes),
        make_ref(kEmissionSuffixes),
        make_ref(kRefractionSuffixes),
        make_ref(kMaskSuffixes),
    };

    const godot::String lower = p_stem.to_lower();
    for (const auto &tbl : kAllTables) {
        for (int32_t i = 0; i < tbl.count; ++i) {
            const godot::String suf(tbl.items[i]);
            if (lower.ends_with(suf) && p_stem.length() > suf.length()) {
                return p_stem.substr(0, p_stem.length() - suf.length());
            }
        }
    }
    return p_stem;
}

[[nodiscard]] godot::String join_res_path(const godot::String &p_dir, const godot::String &p_leaf) {
    if (p_dir.is_empty()) {
        return p_leaf;
    }
    return p_dir.path_join(p_leaf);
}

[[nodiscard]] godot::Ref<godot::Texture2D> load_texture_from_path(const godot::String &p_path) {
    if (p_path.is_empty()) {
        return {};
    }
    if (godot::ResourceLoader *rl = godot::ResourceLoader::get_singleton()) {
        if (rl->exists(p_path)) {
            godot::Ref<godot::Resource> res = rl->load(p_path);
            if (auto *tex = godot::Object::cast_to<godot::Texture2D>(res.ptr())) {
                return godot::Ref<godot::Texture2D>(tex);
            }
        }
    }
    if (godot::FileAccess::file_exists(p_path)) {
        const godot::Ref<godot::Image> img = godot::Image::load_from_file(p_path);
        if (img.is_valid() && !img->is_empty()) {
            return godot::ImageTexture::create_from_image(img);
        }
    }
    return {};
}

[[nodiscard]] godot::Ref<godot::Image> load_image_from_path(const godot::String &p_path) {
    const godot::Ref<godot::Texture2D> tex = load_texture_from_path(p_path);
    if (tex.is_valid()) {
        const godot::Ref<godot::Image> img = tex->get_image();
        if (img.is_valid() && !img->is_empty()) {
            return img;
        }
    }
    if (godot::FileAccess::file_exists(p_path)) {
        return godot::Image::load_from_file(p_path);
    }
    return {};
}

[[nodiscard]] godot::Ref<godot::Image> make_constant_1x1_rgba8(const godot::Color &p_color) {
    godot::Ref<godot::Image> img = godot::Image::create_empty(1, 1, false, godot::Image::FORMAT_RGBA8);
    if (img.is_valid()) {
        img->fill(p_color);
    }
    return img;
}

void ensure_dir_exists(const godot::String &p_res_or_abs_dir) {
    if (p_res_or_abs_dir.is_empty()) {
        return;
    }
    godot::String abs_dir = p_res_or_abs_dir;
    if (godot::ProjectSettings *ps = godot::ProjectSettings::get_singleton()) {
        abs_dir = ps->globalize_path(p_res_or_abs_dir);
    }
    if (!godot::DirAccess::dir_exists_absolute(abs_dir)) {
        godot::DirAccess::make_dir_recursive_absolute(abs_dir);
    }
}

void collect_files_recursive(
    const godot::String &p_dir,
    bool p_recursive,
    std::vector<godot::String> &r_files
) {
    const godot::Ref<godot::DirAccess> dir = godot::DirAccess::open(p_dir);
    if (dir.is_null()) {
        return;
    }

    const godot::PackedStringArray files = dir->get_files();
    for (int64_t i = 0; i < files.size(); ++i) {
        r_files.push_back(join_res_path(p_dir, files[i]));
    }

    if (p_recursive) {
        const godot::PackedStringArray subdirs = dir->get_directories();
        for (int64_t i = 0; i < subdirs.size(); ++i) {
            if (subdirs[i].begins_with(".")) {
                continue;
            }
            collect_files_recursive(join_res_path(p_dir, subdirs[i]), true, r_files);
        }
    }
}

void migrate_subtree_recursive(
    godot::Node *p_node,
    int32_t p_surface_index,
    bool p_replace_existing,
    int32_t &r_migrated_count
) {
    if (!p_node) {
        return;
    }
    if (auto *mesh = godot::Object::cast_to<godot::MeshInstance3D>(p_node)) {
        if (Materializer::migrate_material_override_to_surface(mesh, p_surface_index, p_replace_existing)) {
            ++r_migrated_count;
        }
    }
    const int32_t count = p_node->get_child_count();
    for (int32_t i = 0; i < count; ++i) {
        migrate_subtree_recursive(p_node->get_child(i), p_surface_index, p_replace_existing, r_migrated_count);
    }
}

} // namespace

void Materializer::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_combine_orm_textures", "enabled"), &Materializer::set_combine_orm_textures);
    ClassDB::bind_method(D_METHOD("get_combine_orm_textures"), &Materializer::get_combine_orm_textures);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "combine_orm_textures"), "set_combine_orm_textures", "get_combine_orm_textures");

    ClassDB::bind_method(
        D_METHOD("set_convert_specular_to_roughness", "enabled"),
        &Materializer::set_convert_specular_to_roughness
    );
    ClassDB::bind_method(
        D_METHOD("get_convert_specular_to_roughness"),
        &Materializer::get_convert_specular_to_roughness
    );
    ADD_PROPERTY(
        PropertyInfo(Variant::BOOL, "convert_specular_to_roughness"),
        "set_convert_specular_to_roughness",
        "get_convert_specular_to_roughness"
    );

    ClassDB::bind_method(D_METHOD("set_prefer_orm_material", "enabled"), &Materializer::set_prefer_orm_material);
    ClassDB::bind_method(D_METHOD("get_prefer_orm_material"), &Materializer::get_prefer_orm_material);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "prefer_orm_material"), "set_prefer_orm_material", "get_prefer_orm_material");

    ClassDB::bind_method(
        D_METHOD("set_overwrite_existing_materials", "enabled"),
        &Materializer::set_overwrite_existing_materials
    );
    ClassDB::bind_method(
        D_METHOD("get_overwrite_existing_materials"),
        &Materializer::get_overwrite_existing_materials
    );
    ADD_PROPERTY(
        PropertyInfo(Variant::BOOL, "overwrite_existing_materials"),
        "set_overwrite_existing_materials",
        "get_overwrite_existing_materials"
    );

    ClassDB::bind_method(
        D_METHOD("set_template_shader_material", "material"),
        &Materializer::set_template_shader_material
    );
    ClassDB::bind_method(D_METHOD("get_template_shader_material"), &Materializer::get_template_shader_material);
    ADD_PROPERTY(
        PropertyInfo(Variant::OBJECT, "template_shader_material", PROPERTY_HINT_RESOURCE_TYPE, "ShaderMaterial"),
        "set_template_shader_material",
        "get_template_shader_material"
    );

    ClassDB::bind_method(D_METHOD("set_texture_extensions", "extensions"), &Materializer::set_texture_extensions);
    ClassDB::bind_method(D_METHOD("get_texture_extensions"), &Materializer::get_texture_extensions);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "texture_extensions"), "set_texture_extensions", "get_texture_extensions");

    ClassDB::bind_method(
        D_METHOD("scan_texture_sets", "source_dir", "recursive"),
        &Materializer::scan_texture_sets,
        DEFVAL(true)
    );
    ClassDB::bind_method(D_METHOD("build_texture_set", "texture_path"), &Materializer::build_texture_set);

    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("pack_orm_image", "ao", "roughness", "metallic"),
        &Materializer::pack_orm_image
    );
    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("invert_specular_to_roughness_image", "specular"),
        &Materializer::invert_specular_to_roughness_image
    );

    ClassDB::bind_method(
        D_METHOD("build_material_from_texture_set", "texture_set", "orm_output_dir"),
        &Materializer::build_material_from_texture_set,
        DEFVAL("")
    );
    ClassDB::bind_method(
        D_METHOD("materialize_directory", "source_dir", "destination_dir", "recursive"),
        &Materializer::materialize_directory,
        DEFVAL(true)
    );
    ClassDB::bind_method(D_METHOD("ingest_manifest", "manifest"), &Materializer::ingest_manifest);

    ClassDB::bind_static_method(
        get_class_static(),
        D_METHOD("migrate_material_override_to_surface", "mesh", "surface_index", "replace_existing"),
        &Materializer::migrate_material_override_to_surface,
        DEFVAL(0),
        DEFVAL(false)
    );
    ClassDB::bind_method(
        D_METHOD("migrate_material_overrides_in_folder", "folder_path", "surface_index", "recursive", "replace_existing"),
        &Materializer::migrate_material_overrides_in_folder,
        DEFVAL(0),
        DEFVAL(true),
        DEFVAL(false)
    );
}

Materializer::Materializer() {
    texture_extensions_.append("png");
    texture_extensions_.append("jpg");
    texture_extensions_.append("jpeg");
    texture_extensions_.append("webp");
    texture_extensions_.append("tga");
    texture_extensions_.append("bmp");
    texture_extensions_.append("exr");
}

void Materializer::set_combine_orm_textures(bool p_enabled) {
    combine_orm_textures_ = p_enabled;
}

void Materializer::set_convert_specular_to_roughness(bool p_enabled) {
    convert_specular_to_roughness_ = p_enabled;
}

void Materializer::set_prefer_orm_material(bool p_enabled) {
    prefer_orm_material_ = p_enabled;
}

void Materializer::set_overwrite_existing_materials(bool p_enabled) {
    overwrite_existing_materials_ = p_enabled;
}

void Materializer::set_template_shader_material(const godot::Ref<godot::ShaderMaterial> &p_material) {
    template_shader_material_ = p_material;
}

void Materializer::set_texture_extensions(const godot::PackedStringArray &p_extensions) {
    texture_extensions_ = p_extensions;
}

bool Materializer::_has_supported_extension(const godot::String &p_ext_lower) const {
    for (int64_t i = 0; i < texture_extensions_.size(); ++i) {
        if (texture_extensions_[i].to_lower() == p_ext_lower) {
            return true;
        }
    }
    return false;
}

godot::String Materializer::_find_map_for_suffixes(
    const godot::String &p_dir,
    const godot::String &p_base_stem,
    const char *const *p_suffixes,
    int32_t p_suffix_count
) const {
    for (int32_t si = 0; si < p_suffix_count; ++si) {
        const godot::String candidate_stem = p_base_stem + godot::String(p_suffixes[si]);
        for (int64_t ei = 0; ei < texture_extensions_.size(); ++ei) {
            const godot::String path = join_res_path(
                p_dir,
                godot::vformat("%s.%s", candidate_stem, texture_extensions_[ei])
            );
            if (godot::ResourceLoader::get_singleton()->exists(path) || godot::FileAccess::file_exists(path)) {
                return path;
            }
        }
    }
    return {};
}

godot::Dictionary Materializer::build_texture_set(const godot::String &p_texture_path) const {
    godot::Dictionary out;
    if (p_texture_path.is_empty()) {
        return out;
    }

    const godot::String dir      = p_texture_path.get_base_dir();
    const godot::String ext      = p_texture_path.get_extension().to_lower();
    const godot::String raw_stem = p_texture_path.get_file().get_basename();
    if (!_has_supported_extension(ext)) {
        return out;
    }

    const godot::String base_stem = strip_known_pbr_suffix(raw_stem);
    godot::String path_base = dir.trim_prefix("res://");
    if (path_base == dir) {
        path_base = "";
    }

    out["dir"]       = dir;
    out["path_base"] = path_base;
    out["base_name"] = base_stem;
    out["extension"] = ext;

    // Resolve primary albedo: prefer bare <base_stem>.<ext>, else <base_stem>_albedo.<ext>, else input path if bare.
    godot::String albedo_path;
    for (int64_t ei = 0; ei < texture_extensions_.size(); ++ei) {
        const godot::String bare = join_res_path(
            dir,
            godot::vformat("%s.%s", base_stem, texture_extensions_[ei])
        );
        if (godot::ResourceLoader::get_singleton()->exists(bare) || godot::FileAccess::file_exists(bare)) {
            albedo_path = bare;
            break;
        }
    }
    if (albedo_path.is_empty()) {
        albedo_path = _find_map_for_suffixes(dir, base_stem, kAlbedoSuffixes, static_cast<int32_t>(std::size(kAlbedoSuffixes)));
    }
    if (!albedo_path.is_empty()) {
        out["albedo"] = albedo_path;
        out["path"]   = albedo_path;
    }

    auto record = [&](const char *p_key, const char *const *p_sufs, int32_t p_cnt) {
        const godot::String found = _find_map_for_suffixes(dir, base_stem, p_sufs, p_cnt);
        if (!found.is_empty()) {
            out[p_key] = found;
        }
    };

    record("orm", kOrmSuffixes, static_cast<int32_t>(std::size(kOrmSuffixes)));
    record("ambient_occlusion", kOcclusionSuffixes, static_cast<int32_t>(std::size(kOcclusionSuffixes)));
    record("roughness", kRoughnessSuffixes, static_cast<int32_t>(std::size(kRoughnessSuffixes)));
    record("metallic", kMetallicSuffixes, static_cast<int32_t>(std::size(kMetallicSuffixes)));
    record("specular", kSpecularSuffixes, static_cast<int32_t>(std::size(kSpecularSuffixes)));
    record("normal", kNormalSuffixes, static_cast<int32_t>(std::size(kNormalSuffixes)));
    record("height", kHeightSuffixes, static_cast<int32_t>(std::size(kHeightSuffixes)));
    record("emission", kEmissionSuffixes, static_cast<int32_t>(std::size(kEmissionSuffixes)));
    record("refraction", kRefractionSuffixes, static_cast<int32_t>(std::size(kRefractionSuffixes)));
    record("mask", kMaskSuffixes, static_cast<int32_t>(std::size(kMaskSuffixes)));

    return out;
}

godot::TypedArray<godot::Dictionary> Materializer::scan_texture_sets(
    const godot::String &p_source_dir,
    bool p_recursive
) const {
    godot::TypedArray<godot::Dictionary> sets;
    if (p_source_dir.is_empty()) {
        return sets;
    }

    std::vector<godot::String> all_files;
    collect_files_recursive(p_source_dir, p_recursive, all_files);

    godot::Dictionary seen_keys;
    for (const godot::String &fpath : all_files) {
        const godot::String ext = fpath.get_extension().to_lower();
        if (!_has_supported_extension(ext)) {
            continue;
        }

        const godot::String dir      = fpath.get_base_dir();
        const godot::String stem     = strip_known_pbr_suffix(fpath.get_file().get_basename());
        const godot::String set_key  = join_res_path(dir, stem);
        if (seen_keys.has(set_key)) {
            continue;
        }
        seen_keys[set_key] = true;

        const godot::Dictionary tex_set = build_texture_set(fpath);
        if (!tex_set.is_empty()) {
            sets.append(tex_set);
        }
    }
    return sets;
}

godot::Ref<godot::Image> Materializer::pack_orm_image(
    const godot::Ref<godot::Image> &p_ao,
    const godot::Ref<godot::Image> &p_roughness,
    const godot::Ref<godot::Image> &p_metallic
) {
    const bool has_ao  = p_ao.is_valid() && !p_ao->is_empty();
    const bool has_rgh = p_roughness.is_valid() && !p_roughness->is_empty();
    const bool has_mtl = p_metallic.is_valid() && !p_metallic->is_empty();
    if (!has_ao && !has_rgh && !has_mtl) {
        return {};
    }

    // Neutral ORM defaults: AO=1.0, Roughness=1.0, Metallic=0.0.
    const godot::Ref<godot::Image> white_1x1 = make_constant_1x1_rgba8(godot::Color(1.0f, 1.0f, 1.0f, 1.0f));
    const godot::Ref<godot::Image> ao_in     = has_ao ? p_ao : white_1x1;
    const godot::Ref<godot::Image> rgh_in    = has_rgh ? p_roughness : white_1x1;

    godot::Ref<godot::Image> packed = ImageBufferBridge::pack_rgba_channels(
        ao_in,
        rgh_in,
        p_metallic,
        godot::Ref<godot::Image>()
    );
    if (packed.is_valid()) {
        packed->convert(godot::Image::FORMAT_RGBA8);
    }
    return packed;
}

godot::Ref<godot::Image> Materializer::invert_specular_to_roughness_image(const godot::Ref<godot::Image> &p_specular) {
    std::vector<core::PixelRGBA32FPOD> pixels;
    int32_t w = 0;
    int32_t h = 0;
    if (!ImageBufferBridge::image_to_rgba32f(p_specular, pixels, w, h)) {
        return {};
    }
    for (core::PixelRGBA32FPOD &px : pixels) {
        px.r = 1.0f - px.r;
        px.g = 1.0f - px.g;
        px.b = 1.0f - px.b;
    }
    godot::Ref<godot::Image> out = ImageBufferBridge::rgba32f_to_image(pixels.data(), w, h);
    if (out.is_valid()) {
        out->convert(godot::Image::FORMAT_RGBA8);
    }
    return out;
}

godot::Ref<godot::Material> Materializer::build_material_from_texture_set(
    const godot::Dictionary &p_texture_set,
    const godot::String &p_orm_output_dir
) const {
    if (p_texture_set.is_empty()) {
        return {};
    }

    const godot::String base_name = p_texture_set.get("base_name", "material");
    const godot::String dir       = p_texture_set.get("dir", "");

    const godot::String albedo_path    = p_texture_set.get("albedo", p_texture_set.get("path", ""));
    const godot::String orm_path       = p_texture_set.get("orm", "");
    const godot::String ao_path        = p_texture_set.get("ambient_occlusion", p_texture_set.get("ao", ""));
    godot::String roughness_path       = p_texture_set.get("roughness", "");
    const godot::String metallic_path  = p_texture_set.get("metallic", "");
    const godot::String specular_path  = p_texture_set.get("specular", "");
    const godot::String normal_path    = p_texture_set.get("normal", "");
    const godot::String height_path    = p_texture_set.get("height", "");
    const godot::String emission_path  = p_texture_set.get("emission", "");
    const godot::String refraction_path= p_texture_set.get("refraction", "");

    godot::Ref<godot::Texture2D> albedo_tex     = load_texture_from_path(albedo_path);
    godot::Ref<godot::Texture2D> orm_tex        = load_texture_from_path(orm_path);
    godot::Ref<godot::Texture2D> ao_tex         = load_texture_from_path(ao_path);
    godot::Ref<godot::Texture2D> roughness_tex  = load_texture_from_path(roughness_path);
    godot::Ref<godot::Texture2D> metallic_tex   = load_texture_from_path(metallic_path);
    godot::Ref<godot::Texture2D> normal_tex     = load_texture_from_path(normal_path);
    godot::Ref<godot::Texture2D> height_tex     = load_texture_from_path(height_path);
    godot::Ref<godot::Texture2D> emission_tex   = load_texture_from_path(emission_path);
    godot::Ref<godot::Texture2D> refraction_tex = load_texture_from_path(refraction_path);

    if (roughness_tex.is_null() && convert_specular_to_roughness_ && !specular_path.is_empty()) {
        const godot::Ref<godot::Image> spec_img = load_image_from_path(specular_path);
        const godot::Ref<godot::Image> rgh_img  = invert_specular_to_roughness_image(spec_img);
        if (rgh_img.is_valid()) {
            const godot::String out_dir = p_orm_output_dir.is_empty() ? dir : p_orm_output_dir;
            if (!out_dir.is_empty()) {
                ensure_dir_exists(out_dir);
                const godot::String rgh_file = join_res_path(out_dir, godot::vformat("%s_roughness.png", base_name));
                rgh_img->save_png(rgh_file);
                roughness_path = rgh_file;
            }
            roughness_tex = godot::ImageTexture::create_from_image(rgh_img);
        }
    }

    if (template_shader_material_.is_valid()) {
        godot::Ref<godot::ShaderMaterial> sm = template_shader_material_->duplicate();
        if (sm.is_valid()) {
            if (albedo_tex.is_valid()) sm->set_shader_parameter("albedo_texture", albedo_tex);
            if (orm_tex.is_valid()) sm->set_shader_parameter("orm_texture", orm_tex);
            if (ao_tex.is_valid()) sm->set_shader_parameter("ao_texture", ao_tex);
            if (roughness_tex.is_valid()) sm->set_shader_parameter("roughness_texture", roughness_tex);
            if (metallic_tex.is_valid()) sm->set_shader_parameter("metallic_texture", metallic_tex);
            if (normal_tex.is_valid()) sm->set_shader_parameter("normal_texture", normal_tex);
            if (height_tex.is_valid()) sm->set_shader_parameter("heightmap_texture", height_tex);
            if (emission_tex.is_valid()) sm->set_shader_parameter("emission_texture", emission_tex);
            if (refraction_tex.is_valid()) sm->set_shader_parameter("refraction_texture", refraction_tex);
        }
        return sm;
    }

    if (orm_tex.is_null() && combine_orm_textures_ &&
        (ao_tex.is_valid() || roughness_tex.is_valid() || metallic_tex.is_valid())) {
        const godot::Ref<godot::Image> ao_img  = ao_tex.is_valid() ? ao_tex->get_image() : godot::Ref<godot::Image>();
        const godot::Ref<godot::Image> rgh_img = roughness_tex.is_valid() ? roughness_tex->get_image() : godot::Ref<godot::Image>();
        const godot::Ref<godot::Image> mtl_img = metallic_tex.is_valid() ? metallic_tex->get_image() : godot::Ref<godot::Image>();
        const godot::Ref<godot::Image> packed  = pack_orm_image(ao_img, rgh_img, mtl_img);
        if (packed.is_valid()) {
            const godot::String out_dir = p_orm_output_dir.is_empty() ? dir : p_orm_output_dir;
            if (!out_dir.is_empty()) {
                ensure_dir_exists(out_dir);
                const godot::String orm_file = join_res_path(out_dir, godot::vformat("%s_orm.png", base_name));
                packed->save_png(orm_file);
                orm_tex = load_texture_from_path(orm_file);
            }
            if (orm_tex.is_null()) {
                orm_tex = godot::ImageTexture::create_from_image(packed);
            }
        }
    }

    godot::Ref<godot::BaseMaterial3D> mat;
    if (prefer_orm_material_ && orm_tex.is_valid()) {
        godot::Ref<godot::ORMMaterial3D> orm_mat;
        orm_mat.instantiate();
        orm_mat->set("orm_texture", orm_tex);
        mat = orm_mat;
    } else {
        godot::Ref<godot::StandardMaterial3D> std_mat;
        std_mat.instantiate();
        if (roughness_tex.is_valid()) {
            std_mat->set("roughness_texture", roughness_tex);
        }
        if (ao_tex.is_valid()) {
            std_mat->set("ao_enabled", true);
            std_mat->set("ao_texture", ao_tex);
        }
        if (metallic_tex.is_valid()) {
            std_mat->set("metallic_texture", metallic_tex);
        }
        mat = std_mat;
    }

    if (albedo_tex.is_valid()) {
        mat->set("albedo_texture", albedo_tex);
    }
    if (normal_tex.is_valid()) {
        mat->set("normal_enabled", true);
        mat->set("normal_texture", normal_tex);
    }
    if (height_tex.is_valid()) {
        mat->set("heightmap_enabled", true);
        mat->set("heightmap_texture", height_tex);
    }
    if (emission_tex.is_valid()) {
        mat->set("emission_enabled", true);
        mat->set("emission_texture", emission_tex);
    }
    if (refraction_tex.is_valid()) {
        mat->set("refraction_enabled", true);
        mat->set("refraction_texture", refraction_tex);
    }
    return mat;
}

godot::Dictionary Materializer::materialize_directory(
    const godot::String &p_source_dir,
    const godot::String &p_destination_dir,
    bool p_recursive
) const {
    godot::Dictionary summary;
    godot::PackedStringArray saved_paths;
    godot::PackedStringArray errors;
    int32_t created_count    = 0;
    int32_t packed_orm_count = 0;

    if (p_source_dir.is_empty() || p_destination_dir.is_empty()) {
        errors.append("Source and destination directories must be non-empty.");
        summary["success"]          = false;
        summary["created_count"]    = 0;
        summary["packed_orm_count"] = 0;
        summary["saved_paths"]      = saved_paths;
        summary["errors"]           = errors;
        return summary;
    }

    const godot::TypedArray<godot::Dictionary> sets = scan_texture_sets(p_source_dir, p_recursive);
    const godot::String src_root_base               = p_source_dir.trim_prefix("res://");

    for (int64_t i = 0; i < sets.size(); ++i) {
        const godot::Dictionary tex_set = sets[i];
        const godot::String base_name   = tex_set.get("base_name", "material");
        const godot::String path_base   = tex_set.get("path_base", "");

        godot::String rel_sub = path_base;
        if (!src_root_base.is_empty() && rel_sub.begins_with(src_root_base)) {
            rel_sub = rel_sub.trim_prefix(src_root_base).trim_prefix("/");
        }
        const godot::String out_dir = rel_sub.is_empty() ? p_destination_dir : join_res_path(p_destination_dir, rel_sub);
        ensure_dir_exists(out_dir);

        const godot::String mat_path = join_res_path(out_dir, godot::vformat("%s.tres", base_name));
        if (!overwrite_existing_materials_ && godot::FileAccess::file_exists(mat_path)) {
            continue;
        }

        const bool had_orm = tex_set.has("orm");
        const godot::Ref<godot::Material> mat = build_material_from_texture_set(tex_set, out_dir);
        if (mat.is_null()) {
            errors.append(godot::vformat("Failed to construct material for '%s'.", base_name));
            continue;
        }
        if (!had_orm && godot::Object::cast_to<godot::ORMMaterial3D>(mat.ptr()) != nullptr) {
            ++packed_orm_count;
        }

        const godot::Error err = godot::ResourceSaver::get_singleton()->save(mat, mat_path);
        if (err == godot::OK) {
            ++created_count;
            saved_paths.append(mat_path);
        } else {
            errors.append(godot::vformat("Failed to save '%s' (error %d).", mat_path, static_cast<int32_t>(err)));
        }
    }

    summary["success"]          = errors.is_empty();
    summary["scanned_sets"]     = sets.size();
    summary["created_count"]    = created_count;
    summary["packed_orm_count"] = packed_orm_count;
    summary["saved_paths"]      = saved_paths;
    summary["errors"]           = errors;
    return summary;
}

godot::Dictionary Materializer::ingest_manifest(const godot::Dictionary &p_manifest) const {
    godot::Dictionary out;
    godot::PackedStringArray errors;
    out["success"]       = false;
    out["material_path"] = "";
    out["material"]      = godot::Variant();

    if (p_manifest.is_empty() || !p_manifest.has("maps")) {
        errors.append("Manifest missing 'maps' dictionary.");
        out["errors"] = errors;
        return out;
    }

    const godot::String set_name = p_manifest.get("material_set_name", "material_01");
    const godot::String exp_dir  = p_manifest.get("export_directory", "res://textures");
    const godot::Dictionary maps = p_manifest.get("maps", godot::Dictionary());

    godot::Dictionary tex_set;
    tex_set["base_name"] = set_name;
    tex_set["dir"]       = exp_dir;

    const godot::Array map_keys = maps.keys();
    for (int64_t i = 0; i < map_keys.size(); ++i) {
        const godot::String k = map_keys[i];
        const godot::String v = maps[map_keys[i]];
        if (k == "ao") {
            tex_set["ambient_occlusion"] = v;
        } else {
            tex_set[k] = v;
        }
    }

    // Also pull in any sibling maps already exported in exp_dir for set_name.
    const godot::String probe = join_res_path(
        exp_dir,
        godot::vformat("%s_albedo.%s", set_name, godot::String(p_manifest.get("export_format", "png")))
    );
    const godot::Dictionary scanned = build_texture_set(probe);
    const godot::Array scanned_keys = scanned.keys();
    for (int64_t i = 0; i < scanned_keys.size(); ++i) {
        if (!tex_set.has(scanned_keys[i])) {
            tex_set[scanned_keys[i]] = scanned[scanned_keys[i]];
        }
    }

    ensure_dir_exists(exp_dir);
    const godot::Ref<godot::Material> mat = build_material_from_texture_set(tex_set, exp_dir);
    if (mat.is_null()) {
        errors.append(godot::vformat("Could not build material for manifest '%s'.", set_name));
        out["errors"] = errors;
        return out;
    }

    const godot::String mat_path = join_res_path(exp_dir, godot::vformat("%s.tres", set_name));
    const godot::Error err       = godot::ResourceSaver::get_singleton()->save(mat, mat_path);
    if (err != godot::OK) {
        errors.append(godot::vformat("Failed to save materialized asset '%s' (error %d).", mat_path, static_cast<int32_t>(err)));
        out["errors"] = errors;
        return out;
    }

    out["success"]       = true;
    out["material_path"] = mat_path;
    out["material"]      = mat;
    out["errors"]        = errors;
    return out;
}

bool Materializer::migrate_material_override_to_surface(
    godot::MeshInstance3D *p_mesh,
    int32_t p_surface_index,
    bool p_replace_existing
) {
    if (!p_mesh) {
        return false;
    }
    const godot::Ref<godot::Material> ovr = p_mesh->get_material_override();
    if (ovr.is_null()) {
        return false;
    }
    if (p_surface_index < 0 || p_surface_index >= p_mesh->get_surface_override_material_count()) {
        return false;
    }
    if (!p_replace_existing && p_mesh->get_surface_override_material(p_surface_index).is_valid()) {
        return false;
    }
    p_mesh->set_surface_override_material(p_surface_index, ovr);
    p_mesh->set_material_override(godot::Ref<godot::Material>());
    return true;
}

godot::Dictionary Materializer::migrate_material_overrides_in_folder(
    const godot::String &p_folder_path,
    int32_t p_surface_index,
    bool p_recursive,
    bool p_replace_existing
) const {
    godot::Dictionary summary;
    godot::PackedStringArray errors;
    int32_t processed_scenes = 0;
    int32_t migrated_meshes  = 0;

    if (p_folder_path.is_empty()) {
        errors.append("Folder path must be non-empty.");
        summary["success"]          = false;
        summary["processed_scenes"] = 0;
        summary["migrated_meshes"]  = 0;
        summary["errors"]           = errors;
        return summary;
    }

    std::vector<godot::String> files;
    collect_files_recursive(p_folder_path, p_recursive, files);

    for (const godot::String &fpath : files) {
        const godot::String ext = fpath.get_extension().to_lower();
        if (ext != "tscn" && ext != "scn") {
            continue;
        }
        const godot::Ref<godot::Resource> res = godot::ResourceLoader::get_singleton()->load(fpath);
        const godot::Ref<godot::PackedScene> scene(godot::Object::cast_to<godot::PackedScene>(res.ptr()));
        if (scene.is_null()) {
            continue;
        }

        godot::Node *inst = scene->instantiate();
        if (!inst) {
            continue;
        }

        int32_t local_migrated = 0;
        migrate_subtree_recursive(inst, p_surface_index, p_replace_existing, local_migrated);
        ++processed_scenes;

        if (local_migrated > 0) {
            godot::Ref<godot::PackedScene> repacked;
            repacked.instantiate();
            const godot::Error pack_err = repacked->pack(inst);
            if (pack_err == godot::OK) {
                const godot::Error save_err = godot::ResourceSaver::get_singleton()->save(repacked, fpath);
                if (save_err == godot::OK) {
                    migrated_meshes += local_migrated;
                } else {
                    errors.append(godot::vformat("Failed saving '%s' (error %d).", fpath, static_cast<int32_t>(save_err)));
                }
            } else {
                errors.append(godot::vformat("Failed packing '%s' (error %d).", fpath, static_cast<int32_t>(pack_err)));
            }
        }
        memdelete(inst);
    }

    summary["success"]          = errors.is_empty();
    summary["processed_scenes"] = processed_scenes;
    summary["migrated_meshes"]  = migrated_meshes;
    summary["errors"]           = errors;
    return summary;
}

} // namespace ideam::godot_ext
