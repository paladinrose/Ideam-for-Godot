#include "godot/primitives/render_tier_classifier.h"

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_grant_pod.h"
#include "core/tasks/metadata_logic/render_tier_classifier_metadata_logic.h"

#include <godot_cpp/core/class_db.hpp>

#include <algorithm>
#include <vector>

namespace ideam::godot_ext {

void RenderTierClassifier::_bind_methods() {
    using namespace godot;

    BIND_CONSTANT(TIER_IMPOSTOR_HLOD);
    BIND_CONSTANT(TIER_LOW_POLY);
    BIND_CONSTANT(TIER_HIGH_POLY_VECTOR_TILE);
    BIND_CONSTANT(TIER_LIVE_SDF);

    BIND_CONSTANT(FLAG_DIRTY_SDF_DELTA);
    BIND_CONSTANT(FLAG_DIRTY_VECTOR_SURFACE);
    BIND_CONSTANT(FLAG_NEEDS_PHYSICS_REBAKE);
    BIND_CONSTANT(FLAG_HERO_LIGHT_PRIORITY);
    BIND_CONSTANT(FLAG_FORCE_LIVE_SDF);
    BIND_CONSTANT(FLAG_HAS_ACTIVE_DAMAGE);

    ClassDB::bind_method(D_METHOD("set_eye_left", "pos"), &RenderTierClassifier::set_eye_left);
    ClassDB::bind_method(D_METHOD("get_eye_left"), &RenderTierClassifier::get_eye_left);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "eye_left"), "set_eye_left", "get_eye_left");

    ClassDB::bind_method(D_METHOD("set_eye_right", "pos"), &RenderTierClassifier::set_eye_right);
    ClassDB::bind_method(D_METHOD("get_eye_right"), &RenderTierClassifier::get_eye_right);
    ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "eye_right"), "set_eye_right", "get_eye_right");

    ClassDB::bind_method(D_METHOD("set_focal_scale", "val"), &RenderTierClassifier::set_focal_scale);
    ClassDB::bind_method(D_METHOD("get_focal_scale"), &RenderTierClassifier::get_focal_scale);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "focal_scale"), "set_focal_scale", "get_focal_scale");

    ClassDB::bind_method(D_METHOD("set_tier0_max_px", "val"), &RenderTierClassifier::set_tier0_max_px);
    ClassDB::bind_method(D_METHOD("get_tier0_max_px"), &RenderTierClassifier::get_tier0_max_px);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "tier0_max_px"), "set_tier0_max_px", "get_tier0_max_px");

    ClassDB::bind_method(D_METHOD("set_tier1_max_px", "val"), &RenderTierClassifier::set_tier1_max_px);
    ClassDB::bind_method(D_METHOD("get_tier1_max_px"), &RenderTierClassifier::get_tier1_max_px);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "tier1_max_px"), "set_tier1_max_px", "get_tier1_max_px");

    ClassDB::bind_method(D_METHOD("set_tier2_max_px", "val"), &RenderTierClassifier::set_tier2_max_px);
    ClassDB::bind_method(D_METHOD("get_tier2_max_px"), &RenderTierClassifier::get_tier2_max_px);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "tier2_max_px"), "set_tier2_max_px", "get_tier2_max_px");

    ClassDB::bind_method(D_METHOD("set_hysteresis_ratio", "val"), &RenderTierClassifier::set_hysteresis_ratio);
    ClassDB::bind_method(D_METHOD("get_hysteresis_ratio"), &RenderTierClassifier::get_hysteresis_ratio);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "hysteresis_ratio"), "set_hysteresis_ratio", "get_hysteresis_ratio");

    ClassDB::bind_method(D_METHOD("set_max_sdf_distance", "val"), &RenderTierClassifier::set_max_sdf_distance);
    ClassDB::bind_method(D_METHOD("get_max_sdf_distance"), &RenderTierClassifier::get_max_sdf_distance);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "max_sdf_distance"), "set_max_sdf_distance", "get_max_sdf_distance");

    ClassDB::bind_method(
        D_METHOD("classify_batch", "positions", "radii", "state_flags", "prev_tiers"),
        &RenderTierClassifier::classify_batch,
        DEFVAL(PackedInt32Array()),
        DEFVAL(PackedByteArray())
    );
}

void RenderTierClassifier::set_focal_scale(float p_val) noexcept { focal_scale_ = std::max(1.0f, p_val); }
void RenderTierClassifier::set_tier0_max_px(float p_val) noexcept { tier0_max_px_ = std::max(1.0f, p_val); }
void RenderTierClassifier::set_tier1_max_px(float p_val) noexcept { tier1_max_px_ = std::max(2.0f, p_val); }
void RenderTierClassifier::set_tier2_max_px(float p_val) noexcept { tier2_max_px_ = std::max(3.0f, p_val); }
void RenderTierClassifier::set_hysteresis_ratio(float p_val) noexcept { hysteresis_ratio_ = std::clamp(p_val, 0.0f, 0.45f); }
void RenderTierClassifier::set_max_sdf_distance(float p_val) noexcept { max_sdf_distance_ = std::max(0.1f, p_val); }

godot::Dictionary RenderTierClassifier::classify_batch(
    const godot::PackedVector3Array &p_positions,
    const godot::PackedFloat32Array &p_radii,
    const godot::PackedInt32Array &p_state_flags,
    const godot::PackedByteArray &p_prev_tiers
) const {
    using namespace ideam::core;

    const int64_t count = p_positions.size();
    godot::PackedByteArray out_tiers;
    godot::PackedInt32Array out_masks;
    out_tiers.resize(count);
    out_masks.resize(count);

    godot::Dictionary result;
    if (count <= 0) {
        result["tiers"] = out_tiers;
        result["group_masks"] = out_masks;
        return result;
    }

    std::vector<RenderTierEntityInputPOD> inputs(static_cast<size_t>(count));
    std::vector<uint8_t> lod_buf(static_cast<size_t>(count), 0u);
    std::vector<uint32_t> mask_buf(static_cast<size_t>(count), 0u);

    for (int64_t i = 0; i < count; ++i) {
        const godot::Vector3 p = p_positions[i];
        RenderTierEntityInputPOD &in = inputs[static_cast<size_t>(i)];
        in.position[0]      = p.x;
        in.position[1]      = p.y;
        in.position[2]      = p.z;
        in.bounding_radius  = (i < p_radii.size()) ? p_radii[i] : 1.0f;
        in.state_flags      = (i < p_state_flags.size()) ? static_cast<uint32_t>(p_state_flags[i]) : 0u;
        in.prev_tier        = (i < p_prev_tiers.size()) ? p_prev_tiers[i] : static_cast<uint8_t>(RenderTier::TIER_1_LOW_POLY);
        in.max_sdf_distance = max_sdf_distance_;
    }

    MemoryGrantPOD grant{};
    grant.parts[0].buffer_id      = 2u;
    grant.parts[0].raw_base_ptr   = reinterpret_cast<uint8_t *>(inputs.data());
    grant.parts[0].capacity_bytes = static_cast<uint32_t>(inputs.size() * sizeof(RenderTierEntityInputPOD));
    grant.parts[0].element_stride = sizeof(RenderTierEntityInputPOD);
    grant.parts[0].access_mode    = BufferAccessMode::READ;
    grant.parts[0].is_contiguous  = true;
    grant.part_count              = 1u;
    grant.active                  = true;

    TaskContextPOD ctx{};
    ctx.grant = &grant;

    MemoryBufferSelectionPOD sel{};
    sel.target_buffer_id = 1u;
    sel.mode             = SelectionMode::RANGE;
    sel.start_index      = 0;
    sel.element_count    = count;
    sel.capacity         = count;
    sel.lod_levels       = lod_buf.data();
    sel.group_masks      = mask_buf.data();

    const godot::Vector3 mid = (eye_left_ + eye_right_) * 0.5f;
    RenderTierClassifierMetadataLogic<> logic;
    logic.target_buffer_id       = 1u;
    logic.entity_input_buffer_id = 2u;
    logic.eye_x                  = mid.x;
    logic.eye_y                  = mid.y;
    logic.eye_z                  = mid.z;
    logic.ipd_half               = eye_left_.distance_to(eye_right_) * 0.5f;
    logic.focal_scale            = focal_scale_;
    logic.tier0_max_px           = tier0_max_px_;
    logic.tier1_max_px           = tier1_max_px_;
    logic.tier2_max_px           = tier2_max_px_;
    logic.hysteresis_ratio       = hysteresis_ratio_;
    logic.max_sdf_distance       = max_sdf_distance_;

    SingleElementView<godot::Vector3, FlatStrategy> dummy_view{};
    logic.execute<decltype(dummy_view), FlatStrategy>(sel, ctx, dummy_view);

    for (int64_t i = 0; i < count; ++i) {
        out_tiers.set(i, lod_buf[static_cast<size_t>(i)]);
        out_masks.set(i, static_cast<int32_t>(mask_buf[static_cast<size_t>(i)]));
    }

    result["tiers"]       = out_tiers;
    result["group_masks"] = out_masks;
    return result;
}

} // namespace ideam::godot_ext
