#include "godot/lighting/lightmap_swapper.h"

#include "core/compute/compute_common.h"
#include "godot/lighting/light_source_3d.h"

#include <godot_cpp/classes/light3d.hpp>
#include <godot_cpp/classes/lightmap_gi.hpp>
#include <godot_cpp/classes/rd_shader_file.hpp>
#include <godot_cpp/classes/rd_shader_spirv.hpp>
#include <godot_cpp/classes/rd_uniform.hpp>
#include <godot_cpp/classes/rendering_device.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/world_environment.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>

#include <algorithm>
#include <cstring>

namespace ideam::godot_ext {

void LightmapSwapper::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_lightmap_gi_path", "path"), &LightmapSwapper::set_lightmap_gi_path);
    ClassDB::bind_method(D_METHOD("get_lightmap_gi_path"), &LightmapSwapper::get_lightmap_gi_path);
    ADD_PROPERTY(
        PropertyInfo(Variant::NODE_PATH, "lightmap_gi_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "LightmapGI"),
        "set_lightmap_gi_path",
        "get_lightmap_gi_path"
    );

    ClassDB::bind_method(D_METHOD("set_world_environment_path", "path"), &LightmapSwapper::set_world_environment_path);
    ClassDB::bind_method(D_METHOD("get_world_environment_path"), &LightmapSwapper::get_world_environment_path);
    ADD_PROPERTY(
        PropertyInfo(Variant::NODE_PATH, "world_environment_path", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "WorldEnvironment"),
        "set_world_environment_path",
        "get_world_environment_path"
    );

    ClassDB::bind_method(D_METHOD("set_lightmap_states", "states"), &LightmapSwapper::set_lightmap_states);
    ClassDB::bind_method(D_METHOD("get_lightmap_states"), &LightmapSwapper::get_lightmap_states);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "lightmap_states", PROPERTY_HINT_ARRAY_TYPE, "LightmapGIData"),
        "set_lightmap_states",
        "get_lightmap_states"
    );

    ClassDB::bind_method(D_METHOD("set_state_names", "names"), &LightmapSwapper::set_state_names);
    ClassDB::bind_method(D_METHOD("get_state_names"), &LightmapSwapper::get_state_names);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "state_names"), "set_state_names", "get_state_names");

    ClassDB::bind_method(D_METHOD("set_state_environments", "environments"), &LightmapSwapper::set_state_environments);
    ClassDB::bind_method(D_METHOD("get_state_environments"), &LightmapSwapper::get_state_environments);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "state_environments", PROPERTY_HINT_ARRAY_TYPE, "Environment"),
        "set_state_environments",
        "get_state_environments"
    );

    ClassDB::bind_method(D_METHOD("set_state_light_masks", "masks"), &LightmapSwapper::set_state_light_masks);
    ClassDB::bind_method(D_METHOD("get_state_light_masks"), &LightmapSwapper::get_state_light_masks);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_INT64_ARRAY, "state_light_masks"), "set_state_light_masks", "get_state_light_masks");

    ClassDB::bind_method(D_METHOD("set_linked_light_paths", "paths"), &LightmapSwapper::set_linked_light_paths);
    ClassDB::bind_method(D_METHOD("get_linked_light_paths"), &LightmapSwapper::get_linked_light_paths);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "linked_light_paths", PROPERTY_HINT_ARRAY_TYPE, "NodePath"),
        "set_linked_light_paths",
        "get_linked_light_paths"
    );

    ClassDB::bind_method(D_METHOD("set_linked_light_source_paths", "paths"), &LightmapSwapper::set_linked_light_source_paths);
    ClassDB::bind_method(D_METHOD("get_linked_light_source_paths"), &LightmapSwapper::get_linked_light_source_paths);
    ADD_PROPERTY(
        PropertyInfo(Variant::ARRAY, "linked_light_source_paths", PROPERTY_HINT_ARRAY_TYPE, "NodePath"),
        "set_linked_light_source_paths",
        "get_linked_light_source_paths"
    );

    ClassDB::bind_method(D_METHOD("set_active_state_index", "index"), &LightmapSwapper::set_active_state_index);
    ClassDB::bind_method(D_METHOD("get_active_state_index"), &LightmapSwapper::get_active_state_index);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "active_state_index"), "set_active_state_index", "get_active_state_index");

    ClassDB::bind_method(D_METHOD("set_swap_threshold", "threshold"), &LightmapSwapper::set_swap_threshold);
    ClassDB::bind_method(D_METHOD("get_swap_threshold"), &LightmapSwapper::get_swap_threshold);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "swap_threshold", PROPERTY_HINT_RANGE, "0.05,0.95,0.01"), "set_swap_threshold", "get_swap_threshold");

    ClassDB::bind_method(D_METHOD("set_transition_energy_dip", "dip"), &LightmapSwapper::set_transition_energy_dip);
    ClassDB::bind_method(D_METHOD("get_transition_energy_dip"), &LightmapSwapper::get_transition_energy_dip);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "transition_energy_dip", PROPERTY_HINT_RANGE, "0.0,1.0,0.01"), "set_transition_energy_dip", "get_transition_energy_dip");

    ClassDB::bind_method(D_METHOD("set_auto_process", "enabled"), &LightmapSwapper::set_auto_process);
    ClassDB::bind_method(D_METHOD("get_auto_process"), &LightmapSwapper::get_auto_process);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_process"), "set_auto_process", "get_auto_process");

    ClassDB::bind_method(D_METHOD("set_active_state", "index"), &LightmapSwapper::set_active_state);
    ClassDB::bind_method(D_METHOD("set_active_state_by_name", "name"), &LightmapSwapper::set_active_state_by_name);
    ClassDB::bind_method(
        D_METHOD("transition_to_state", "target_index", "duration", "ease_mode"),
        &LightmapSwapper::transition_to_state,
        DEFVAL(1.0f),
        DEFVAL(static_cast<int32_t>(EASE_SMOOTHSTEP))
    );
    ClassDB::bind_method(
        D_METHOD("transition_to_state_by_name", "name", "duration", "ease_mode"),
        &LightmapSwapper::transition_to_state_by_name,
        DEFVAL(1.0f),
        DEFVAL(static_cast<int32_t>(EASE_SMOOTHSTEP))
    );
    ClassDB::bind_method(D_METHOD("cancel_transition"), &LightmapSwapper::cancel_transition);
    ClassDB::bind_method(D_METHOD("step_transition", "delta"), &LightmapSwapper::step_transition);
    ClassDB::bind_method(D_METHOD("get_state_count"), &LightmapSwapper::get_state_count);
    ClassDB::bind_method(D_METHOD("get_state_name", "index"), &LightmapSwapper::get_state_name);
    ClassDB::bind_method(D_METHOD("is_transitioning"), &LightmapSwapper::is_transitioning);
    ClassDB::bind_method(D_METHOD("get_transition_progress"), &LightmapSwapper::get_transition_progress);
    ClassDB::bind_method(
        D_METHOD("blend_lightmap_textures_rd", "tex_a", "tex_b", "tex_out", "weight", "texture_size"),
        &LightmapSwapper::blend_lightmap_textures_rd
    );

    BIND_ENUM_CONSTANT(EASE_LINEAR);
    BIND_ENUM_CONSTANT(EASE_SMOOTHSTEP);
    BIND_ENUM_CONSTANT(EASE_IN);
    BIND_ENUM_CONSTANT(EASE_OUT);
    BIND_ENUM_CONSTANT(EASE_IN_OUT);

    ADD_SIGNAL(MethodInfo(
        "state_changed",
        PropertyInfo(Variant::INT, "previous_index"),
        PropertyInfo(Variant::INT, "new_index")
    ));
    ADD_SIGNAL(MethodInfo(
        "transition_progress",
        PropertyInfo(Variant::INT, "from_index"),
        PropertyInfo(Variant::INT, "to_index"),
        PropertyInfo(Variant::FLOAT, "weight")
    ));
    ADD_SIGNAL(MethodInfo("transition_completed", PropertyInfo(Variant::INT, "state_index")));
}

LightmapSwapper::~LightmapSwapper() {
    _release_rd_pipeline();
}

void LightmapSwapper::_ready() {
    is_ready_ = true;
    if (get_state_count() > 0) {
        active_state_index_ = std::clamp<int32_t>(active_state_index_, 0, get_state_count() - 1);
        _apply_state_immediate(active_state_index_, false);
    }
}

void LightmapSwapper::_exit_tree() {
    _release_rd_pipeline();
}

void LightmapSwapper::_process(double p_delta) {
    if (auto_process_ && transitioning_) {
        step_transition(static_cast<float>(p_delta));
    }
}

void LightmapSwapper::_release_rd_pipeline() noexcept {
    godot::RenderingServer *rs = godot::RenderingServer::get_singleton();
    godot::RenderingDevice *rd = rs ? rs->get_rendering_device() : nullptr;
    if (rd) {
        if (rd_blend_pipeline_.is_valid()) {
            rd->free_rid(rd_blend_pipeline_);
        }
        if (rd_blend_shader_.is_valid()) {
            rd->free_rid(rd_blend_shader_);
        }
    }
    rd_blend_pipeline_ = godot::RID();
    rd_blend_shader_   = godot::RID();
}

bool LightmapSwapper::_ensure_rd_pipeline() {
    if (rd_blend_pipeline_.is_valid() && rd_blend_shader_.is_valid()) {
        return true;
    }
    godot::RenderingServer *rs = godot::RenderingServer::get_singleton();
    godot::RenderingDevice *rd = rs ? rs->get_rendering_device() : nullptr;
    godot::ResourceLoader *rl  = godot::ResourceLoader::get_singleton();
    if (!rd || !rl) {
        return false;
    }

    const godot::Ref<godot::RDShaderFile> shader_file = rl->load(BLEND_SHADER_PATH);
    if (!shader_file.is_valid()) {
        return false;
    }
    const godot::Ref<godot::RDShaderSPIRV> spirv = shader_file->get_spirv();
    if (!spirv.is_valid()) {
        return false;
    }

    rd_blend_shader_ = rd->shader_create_from_spirv(spirv);
    if (!rd_blend_shader_.is_valid()) {
        return false;
    }
    rd_blend_pipeline_ = rd->compute_pipeline_create(rd_blend_shader_);
    if (!rd_blend_pipeline_.is_valid()) {
        rd->free_rid(rd_blend_shader_);
        rd_blend_shader_ = godot::RID();
        return false;
    }
    return true;
}

void LightmapSwapper::_apply_state_immediate(int32_t p_index, bool p_emit_signal) {
    const int32_t count = get_state_count();
    if (count <= 0 || p_index < 0 || p_index >= count) {
        return;
    }

    const int32_t prev = active_state_index_;
    active_state_index_ = p_index;

    if (is_inside_tree()) {
        if (!lightmap_gi_path_.is_empty() && p_index < lightmap_states_.size()) {
            if (auto *lgi = godot::Object::cast_to<godot::LightmapGI>(get_node_or_null(lightmap_gi_path_))) {
                godot::Ref<godot::LightmapGIData> data = lightmap_states_[p_index];
                lgi->set_light_data(data);
            }
        }

        if (!world_environment_path_.is_empty() && p_index < state_environments_.size()) {
            if (auto *we = godot::Object::cast_to<godot::WorldEnvironment>(get_node_or_null(world_environment_path_))) {
                godot::Ref<godot::Environment> env = state_environments_[p_index];
                if (env.is_valid()) {
                    we->set_environment(env);
                }
            }
        }

        const bool has_mask = (p_index < state_light_masks_.size()) && (state_light_masks_[p_index] != 0);
        const uint64_t mask = has_mask ? static_cast<uint64_t>(state_light_masks_[p_index]) : ~0ULL;

        for (int64_t i = 0; i < linked_light_paths_.size(); ++i) {
            const godot::NodePath lp = linked_light_paths_[i];
            if (lp.is_empty()) {
                continue;
            }
            if (auto *lt = godot::Object::cast_to<godot::Light3D>(get_node_or_null(lp))) {
                const bool on = !has_mask || ((i < 64) && ((mask & (1ULL << static_cast<uint64_t>(i))) != 0ULL));
                lt->set_visible(on);
            }
        }

        for (int64_t i = 0; i < linked_light_source_paths_.size(); ++i) {
            const godot::NodePath sp = linked_light_source_paths_[i];
            if (sp.is_empty()) {
                continue;
            }
            if (auto *src = godot::Object::cast_to<LightSource3D>(get_node_or_null(sp))) {
                const bool on = !has_mask || ((i < 64) && ((mask & (1ULL << static_cast<uint64_t>(i))) != 0ULL));
                src->set_is_lit(on);
            }
        }
    }

    if (p_emit_signal && prev != p_index) {
        emit_signal("state_changed", prev, p_index);
    }
}

void LightmapSwapper::_apply_transition_dip(float p_dip_factor) {
    if (!is_inside_tree()) {
        return;
    }
    const float mult = std::max(0.05f, 1.0f - std::clamp(transition_energy_dip_, 0.0f, 0.95f) * p_dip_factor);
    for (int64_t i = 0; i < linked_light_source_paths_.size(); ++i) {
        const godot::NodePath sp = linked_light_source_paths_[i];
        if (sp.is_empty()) {
            continue;
        }
        if (auto *src = godot::Object::cast_to<LightSource3D>(get_node_or_null(sp))) {
            if (p_dip_factor > 1e-4f) {
                src->apply_budget_override(mult, true, src->get_is_lit());
            } else {
                src->reset_budget_override();
            }
        }
    }
}

void LightmapSwapper::set_lightmap_gi_path(const godot::NodePath &p_path) {
    lightmap_gi_path_ = p_path;
}

void LightmapSwapper::set_world_environment_path(const godot::NodePath &p_path) {
    world_environment_path_ = p_path;
}

void LightmapSwapper::set_lightmap_states(const godot::TypedArray<godot::LightmapGIData> &p_states) {
    lightmap_states_ = p_states;
}

void LightmapSwapper::set_state_names(const godot::PackedStringArray &p_names) {
    state_names_ = p_names;
}

void LightmapSwapper::set_state_environments(const godot::TypedArray<godot::Environment> &p_envs) {
    state_environments_ = p_envs;
}

void LightmapSwapper::set_state_light_masks(const godot::PackedInt64Array &p_masks) {
    state_light_masks_ = p_masks;
}

void LightmapSwapper::set_linked_light_paths(const godot::TypedArray<godot::NodePath> &p_paths) {
    linked_light_paths_ = p_paths;
}

void LightmapSwapper::set_linked_light_source_paths(const godot::TypedArray<godot::NodePath> &p_paths) {
    linked_light_source_paths_ = p_paths;
}

void LightmapSwapper::set_active_state_index(int32_t p_index) {
    if (is_ready_) {
        (void)set_active_state(p_index);
    } else {
        active_state_index_ = std::max<int32_t>(0, p_index);
    }
}

void LightmapSwapper::set_swap_threshold(float p_threshold) {
    swap_threshold_ = std::clamp(p_threshold, 0.05f, 0.95f);
}

void LightmapSwapper::set_transition_energy_dip(float p_dip) {
    transition_energy_dip_ = std::clamp(p_dip, 0.0f, 1.0f);
}

void LightmapSwapper::set_auto_process(bool p_enabled) {
    auto_process_ = p_enabled;
}

bool LightmapSwapper::set_active_state(int32_t p_index) {
    const int32_t count = get_state_count();
    if (count <= 0 || p_index < 0 || p_index >= count) {
        return false;
    }
    transitioning_ = false;
    _apply_transition_dip(0.0f);
    _apply_state_immediate(p_index, true);
    return true;
}

bool LightmapSwapper::set_active_state_by_name(const godot::StringName &p_name) {
    const godot::String target(p_name);
    for (int64_t i = 0; i < state_names_.size(); ++i) {
        if (state_names_[i] == target) {
            return set_active_state(static_cast<int32_t>(i));
        }
    }
    return false;
}

bool LightmapSwapper::transition_to_state(int32_t p_target_index, float p_duration, int32_t p_ease_mode) {
    const int32_t count = get_state_count();
    if (count <= 0 || p_target_index < 0 || p_target_index >= count) {
        return false;
    }
    if (p_duration <= 1e-4f || p_target_index == active_state_index_) {
        return set_active_state(p_target_index);
    }
    from_state_index_      = active_state_index_;
    target_state_index_    = p_target_index;
    transition_elapsed_    = 0.0f;
    transition_duration_   = p_duration;
    transition_ease_       = std::clamp(p_ease_mode, static_cast<int32_t>(EASE_LINEAR), static_cast<int32_t>(EASE_IN_OUT));
    swapped_mid_transition_ = false;
    transitioning_         = true;
    return true;
}

bool LightmapSwapper::transition_to_state_by_name(const godot::StringName &p_name, float p_duration, int32_t p_ease_mode) {
    const godot::String target(p_name);
    for (int64_t i = 0; i < state_names_.size(); ++i) {
        if (state_names_[i] == target) {
            return transition_to_state(static_cast<int32_t>(i), p_duration, p_ease_mode);
        }
    }
    return false;
}

void LightmapSwapper::cancel_transition() {
    if (!transitioning_) {
        return;
    }
    transitioning_ = false;
    _apply_transition_dip(0.0f);
}

void LightmapSwapper::step_transition(float p_delta) {
    if (!transitioning_) {
        return;
    }

    transition_elapsed_ += std::max(0.0f, p_delta);
    const float t_norm = std::clamp(transition_elapsed_ / std::max(1e-4f, transition_duration_), 0.0f, 1.0f);
    const float weight = core::evaluate_lighting_ease(
        t_norm,
        static_cast<core::LightmapTransitionEase>(transition_ease_)
    );

    if (!swapped_mid_transition_ && weight >= swap_threshold_) {
        swapped_mid_transition_ = true;
        _apply_state_immediate(target_state_index_, true);
    }

    // Bell-shaped energy dip peaking at weight == 0.5 and smoothly returning to 1.0.
    const float dip_curve = std::sin(weight * core::kLightingPi);
    _apply_transition_dip(dip_curve);
    emit_signal("transition_progress", from_state_index_, target_state_index_, weight);

    if (t_norm >= 1.0f) {
        if (!swapped_mid_transition_) {
            _apply_state_immediate(target_state_index_, true);
        }
        transitioning_ = false;
        _apply_transition_dip(0.0f);
        emit_signal("transition_completed", target_state_index_);
    }
}

int32_t LightmapSwapper::get_state_count() const {
    return static_cast<int32_t>(std::max<int64_t>(lightmap_states_.size(), state_names_.size()));
}

godot::String LightmapSwapper::get_state_name(int32_t p_index) const {
    if (p_index >= 0 && p_index < state_names_.size()) {
        return state_names_[p_index];
    }
    if (p_index >= 0 && p_index < get_state_count()) {
        return godot::vformat("State %d", p_index);
    }
    return godot::String();
}

float LightmapSwapper::get_transition_progress() const noexcept {
    if (!transitioning_ || transition_duration_ <= 1e-4f) {
        return 0.0f;
    }
    return std::clamp(transition_elapsed_ / transition_duration_, 0.0f, 1.0f);
}

bool LightmapSwapper::blend_lightmap_textures_rd(
    const godot::RID &p_tex_a,
    const godot::RID &p_tex_b,
    const godot::RID &p_tex_out,
    float p_weight,
    const godot::Vector2i &p_texture_size
) {
    if (!p_tex_a.is_valid() || !p_tex_b.is_valid() || !p_tex_out.is_valid() ||
        p_texture_size.x <= 0 || p_texture_size.y <= 0) {
        return false;
    }
    if (!_ensure_rd_pipeline()) {
        return false;
    }
    godot::RenderingServer *rs = godot::RenderingServer::get_singleton();
    godot::RenderingDevice *rd = rs ? rs->get_rendering_device() : nullptr;
    if (!rd) {
        return false;
    }

    auto make_image_uniform = [](int32_t p_binding, const godot::RID &p_rid) {
        godot::Ref<godot::RDUniform> u;
        u.instantiate();
        u->set_uniform_type(godot::RenderingDevice::UNIFORM_TYPE_IMAGE);
        u->set_binding(p_binding);
        u->add_id(p_rid);
        return u;
    };

    godot::TypedArray<godot::RDUniform> uniforms;
    uniforms.push_back(make_image_uniform(0, p_tex_a));
    uniforms.push_back(make_image_uniform(1, p_tex_b));
    uniforms.push_back(make_image_uniform(2, p_tex_out));

    const godot::RID uset = rd->uniform_set_create(uniforms, rd_blend_shader_, 0);
    if (!uset.is_valid()) {
        return false;
    }

    struct alignas(16) BlendPushConstant {
        float weight;
        uint32_t width;
        uint32_t height;
        uint32_t pad;
    } pc{
        std::clamp(p_weight, 0.0f, 1.0f),
        static_cast<uint32_t>(p_texture_size.x),
        static_cast<uint32_t>(p_texture_size.y),
        0u
    };

    godot::PackedByteArray pc_bytes;
    pc_bytes.resize(sizeof(BlendPushConstant));
    std::memcpy(pc_bytes.ptrw(), &pc, sizeof(BlendPushConstant));

    const uint32_t gx = core::compute::dispatch_groups_1d(static_cast<uint32_t>(p_texture_size.x), 8u);
    const uint32_t gy = core::compute::dispatch_groups_1d(static_cast<uint32_t>(p_texture_size.y), 8u);

    const int64_t cl = rd->compute_list_begin();
    rd->compute_list_bind_compute_pipeline(cl, rd_blend_pipeline_);
    rd->compute_list_bind_uniform_set(cl, uset, 0);
    rd->compute_list_set_push_constant(cl, pc_bytes, static_cast<uint32_t>(pc_bytes.size()));
    rd->compute_list_dispatch(cl, gx, gy, 1u);
    rd->compute_list_end();

    rd->free_rid(uset);
    return true;
}

} // namespace ideam::godot_ext
