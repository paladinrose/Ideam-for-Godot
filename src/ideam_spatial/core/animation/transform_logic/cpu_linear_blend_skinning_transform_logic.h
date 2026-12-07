#pragma once

#include "core/animation/transform_logic/animation_task_helpers.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/basis.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `CPULinearBlendSkinningTransformLogic<T>`
 *
 * Performs 4-influence CPU Linear Blend Skinning (LBS):
 *   `v_skinned[i] = sum_{j=0..3} w_{i,j} * (M_{bone[i,j]} * v_rest[i])`
 * where `M_b = G_b * B_b^-1` is pre-multiplied into `local_workspace` when
 * `inv_bind_pose_buffer_id` is supplied, and optionally skins rest normals.
 */
template <typename T = godot::Vector3>
struct alignas(64) CPULinearBlendSkinningTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::VECTOR3 | DataType::VECTOR3D;

    // --- Spatial & Kernel Contracts ---
    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 64;

    static constexpr std::string_view display_name = "CPU Linear Blend Skinning";
    static constexpr std::string_view ui_category  = "Animation";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t out_vertex_buffer_id    = INVALID_ID;
    uint32_t rest_vertex_buffer_id   = INVALID_ID;
    uint32_t bone_indices_buffer_id  = INVALID_ID;
    uint32_t bone_weights_buffer_id  = INVALID_ID;
    uint32_t global_pose_buffer_id   = INVALID_ID;
    uint32_t inv_bind_pose_buffer_id = INVALID_ID;
    uint32_t out_normal_buffer_id    = INVALID_ID;
    uint32_t rest_normal_buffer_id   = INVALID_ID;

    bool normalize_weights           = true;
    bool normalize_normals           = true;
    uint8_t reserved_padding[30]     = {0};

    [[nodiscard]] size_t get_transient_requirement(const TaskContextPOD &p_context) const noexcept {
        if (inv_bind_pose_buffer_id == INVALID_ID) {
            return 0u;
        }
        if (const GrantPartPOD *g_part = p_context.get_grant_part(global_pose_buffer_id)) {
            const size_t bone_count = g_part->capacity_bytes / sizeof(godot::Transform3D);
            if (bone_count > 0u) {
                return bone_count * sizeof(godot::Transform3D);
            }
        }
        return transient_workspace_bytes;
    }

    static godot::Array get_ui_properties() {
        godot::Array props;
        auto add_buf = [&](const char *p_name) {
            godot::Dictionary d;
            d["name"]        = p_name;
            d["type"]        = godot::Variant::INT;
            d["hint_string"] = "buffer_option";
            props.push_back(d);
        };
        add_buf("out_vertex_buffer_id");
        add_buf("rest_vertex_buffer_id");
        add_buf("bone_indices_buffer_id");
        add_buf("bone_weights_buffer_id");
        add_buf("global_pose_buffer_id");
        add_buf("inv_bind_pose_buffer_id");
        add_buf("out_normal_buffer_id");
        add_buf("rest_normal_buffer_id");

        auto add_bool = [&](const char *p_name) {
            godot::Dictionary d;
            d["name"] = p_name;
            d["type"] = godot::Variant::BOOL;
            d["hint"] = godot::PROPERTY_HINT_NONE;
            props.push_back(d);
        };
        add_bool("normalize_weights");
        add_bool("normalize_normals");
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return out_vertex_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("out_vertex_buffer_id")) {
            out_vertex_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["out_vertex_buffer_id"]));
        } else if (p_props.has("target_buffer_id") && out_vertex_buffer_id == INVALID_ID) {
            out_vertex_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("rest_vertex_buffer_id")) {
            rest_vertex_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["rest_vertex_buffer_id"]));
        }
        if (p_props.has("bone_indices_buffer_id")) {
            bone_indices_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["bone_indices_buffer_id"]));
        }
        if (p_props.has("bone_weights_buffer_id")) {
            bone_weights_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["bone_weights_buffer_id"]));
        }
        if (p_props.has("global_pose_buffer_id")) {
            global_pose_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["global_pose_buffer_id"]));
        }
        if (p_props.has("inv_bind_pose_buffer_id")) {
            inv_bind_pose_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["inv_bind_pose_buffer_id"]));
        }
        if (p_props.has("out_normal_buffer_id")) {
            out_normal_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["out_normal_buffer_id"]));
        }
        if (p_props.has("rest_normal_buffer_id")) {
            rest_normal_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["rest_normal_buffer_id"]));
        }
        if (p_props.has("normalize_weights")) {
            normalize_weights = static_cast<bool>(p_props["normalize_weights"]);
        }
        if (p_props.has("normalize_normals")) {
            normalize_normals = static_cast<bool>(p_props["normalize_normals"]);
        }
    }

    template <typename T_View, typename T_Strategy>
    #if defined(_MSC_VER)
        [[msvc::forceinline]]
    #else
        [[gnu::always_inline]]
    #endif
    void execute(const TaskContextPOD &p_context, T_View &p_out_view) const {
        if constexpr (std::is_same_v<T, godot::Vector3>) {
            const GrantPartPOD *out_part   = p_context.get_grant_part(out_vertex_buffer_id);
            const GrantPartPOD *bidx_part  = p_context.get_grant_part(bone_indices_buffer_id);
            const GrantPartPOD *bwgt_part  = p_context.get_grant_part(bone_weights_buffer_id);
            const GrantPartPOD *gpose_part = p_context.get_grant_part(global_pose_buffer_id);
            if (!out_part || !bidx_part || !bwgt_part || !gpose_part) {
                return;
            }
            if (!out_part->raw_base_ptr || !bidx_part->raw_base_ptr || !bwgt_part->raw_base_ptr || !gpose_part->raw_base_ptr) {
                return;
            }

            const GrantPartPOD *rvert_part = (rest_vertex_buffer_id != INVALID_ID && rest_vertex_buffer_id != out_vertex_buffer_id)
                ? p_context.get_grant_part(rest_vertex_buffer_id)
                : nullptr;
            const godot::Vector3 *IDEAM_RESTRICT rest_verts = (rvert_part && rvert_part->raw_base_ptr)
                ? reinterpret_cast<const godot::Vector3 *>(rvert_part->raw_base_ptr)
                : nullptr;

            const int64_t vert_cap  = static_cast<int64_t>(out_part->capacity_bytes / sizeof(godot::Vector3));
            const int64_t bidx_cap  = static_cast<int64_t>(bidx_part->capacity_bytes / (4 * sizeof(int32_t)));
            const int64_t bwgt_cap  = static_cast<int64_t>(bwgt_part->capacity_bytes / (4 * sizeof(float)));
            const int64_t max_verts = std::min({vert_cap, bidx_cap, bwgt_cap});
            if (max_verts <= 0) {
                return;
            }

            const int32_t *IDEAM_RESTRICT bone_indices = reinterpret_cast<const int32_t *>(bidx_part->raw_base_ptr);
            const float *IDEAM_RESTRICT bone_weights   = reinterpret_cast<const float *>(bwgt_part->raw_base_ptr);

            const godot::Transform3D *IDEAM_RESTRICT global_poses = reinterpret_cast<const godot::Transform3D *>(gpose_part->raw_base_ptr);
            int64_t bone_count = static_cast<int64_t>(gpose_part->capacity_bytes / sizeof(godot::Transform3D));
            if (bone_count <= 0) {
                return;
            }

            const godot::Transform3D *IDEAM_RESTRICT skin_palette = global_poses;
            if (inv_bind_pose_buffer_id != INVALID_ID) {
                if (const GrantPartPOD *ibind_part = p_context.get_grant_part(inv_bind_pose_buffer_id)) {
                    if (ibind_part->raw_base_ptr && p_context.local_workspace) {
                        const godot::Transform3D *IDEAM_RESTRICT inv_binds = reinterpret_cast<const godot::Transform3D *>(ibind_part->raw_base_ptr);
                        const int64_t ibind_count = static_cast<int64_t>(ibind_part->capacity_bytes / sizeof(godot::Transform3D));
                        bone_count = std::min(bone_count, ibind_count);

                        godot::Transform3D *IDEAM_RESTRICT palette_ws = reinterpret_cast<godot::Transform3D *>(p_context.local_workspace);
                        for (int64_t b = 0; b < bone_count; ++b) {
                            palette_ws[b] = global_poses[b] * inv_binds[b];
                        }
                        skin_palette = palette_ws;
                    }
                }
            }

            const GrantPartPOD *rnorm_part = (rest_normal_buffer_id != INVALID_ID) ? p_context.get_grant_part(rest_normal_buffer_id) : nullptr;
            const GrantPartPOD *onorm_part = (out_normal_buffer_id != INVALID_ID) ? p_context.get_grant_part(out_normal_buffer_id) : nullptr;
            const godot::Vector3 *IDEAM_RESTRICT rest_normals = (rnorm_part && rnorm_part->raw_base_ptr)
                ? reinterpret_cast<const godot::Vector3 *>(rnorm_part->raw_base_ptr)
                : nullptr;
            godot::Vector3 *IDEAM_RESTRICT out_normals = (onorm_part && onorm_part->raw_base_ptr)
                ? reinterpret_cast<godot::Vector3 *>(onorm_part->raw_base_ptr)
                : nullptr;
            const int64_t norm_cap = (rest_normals && out_normals)
                ? std::min<int64_t>(
                    static_cast<int64_t>(rnorm_part->capacity_bytes / sizeof(godot::Vector3)),
                    static_cast<int64_t>(onorm_part->capacity_bytes / sizeof(godot::Vector3))
                )
                : 0;

            auto skin_vertex = [&](int64_t p_i) noexcept {
                if (p_i < 0 || p_i >= max_verts) {
                    return;
                }

                const godot::Vector3 v_rest = rest_verts
                    ? rest_verts[p_i]
                    : animation::detail::read_view_1d<T>(p_out_view, p_i);
                const int64_t base4 = p_i * 4;

                const int32_t b0 = bone_indices[base4 + 0];
                const int32_t b1 = bone_indices[base4 + 1];
                const int32_t b2 = bone_indices[base4 + 2];
                const int32_t b3 = bone_indices[base4 + 3];

                float w0 = bone_weights[base4 + 0];
                float w1 = bone_weights[base4 + 1];
                float w2 = bone_weights[base4 + 2];
                float w3 = bone_weights[base4 + 3];

                const float w_sum = w0 + w1 + w2 + w3;
                if (w_sum <= 1e-6f) {
                    animation::detail::write_view_1d<T>(p_out_view, p_i, v_rest);
                    if (out_normals && p_i < norm_cap) {
                        out_normals[p_i] = rest_normals[p_i];
                    }
                    return;
                }
                if (normalize_weights && std::abs(w_sum - 1.0f) > 1e-5f) {
                    const float inv_sum = 1.0f / w_sum;
                    w0 *= inv_sum;
                    w1 *= inv_sum;
                    w2 *= inv_sum;
                    w3 *= inv_sum;
                }

                godot::Vector3 v_skinned(0.0f, 0.0f, 0.0f);
                if (w0 > 0.0f && b0 >= 0 && b0 < bone_count) v_skinned += skin_palette[b0].xform(v_rest) * w0;
                if (w1 > 0.0f && b1 >= 0 && b1 < bone_count) v_skinned += skin_palette[b1].xform(v_rest) * w1;
                if (w2 > 0.0f && b2 >= 0 && b2 < bone_count) v_skinned += skin_palette[b2].xform(v_rest) * w2;
                if (w3 > 0.0f && b3 >= 0 && b3 < bone_count) v_skinned += skin_palette[b3].xform(v_rest) * w3;

                animation::detail::write_view_1d<T>(p_out_view, p_i, v_skinned);

                if (out_normals && p_i < norm_cap) {
                    const godot::Vector3 n_rest = rest_normals[p_i];
                    godot::Vector3 n_skinned(0.0f, 0.0f, 0.0f);
                    if (w0 > 0.0f && b0 >= 0 && b0 < bone_count) n_skinned += skin_palette[b0].basis.xform(n_rest) * w0;
                    if (w1 > 0.0f && b1 >= 0 && b1 < bone_count) n_skinned += skin_palette[b1].basis.xform(n_rest) * w1;
                    if (w2 > 0.0f && b2 >= 0 && b2 < bone_count) n_skinned += skin_palette[b2].basis.xform(n_rest) * w2;
                    if (w3 > 0.0f && b3 >= 0 && b3 < bone_count) n_skinned += skin_palette[b3].basis.xform(n_rest) * w3;
                    if (normalize_normals) {
                        n_skinned = n_skinned.normalized();
                    }
                    out_normals[p_i] = n_skinned;
                }
            };

            out_part->selection.for_each_selected(
                max_verts,
                [&](int64_t p_start, int64_t p_count) noexcept {
                    const int64_t end = p_start + p_count;
                    for (int64_t i = p_start; i < end; ++i) {
                        skin_vertex(i);
                    }
                },
                [&](int64_t p_index) noexcept {
                    skin_vertex(p_index);
                }
            );
        }
    }
};

static_assert(sizeof(CPULinearBlendSkinningTransformLogic<>) == 64, "CPULinearBlendSkinningTransformLogic must be 64 bytes.");
static_assert(IsTransformLogic<CPULinearBlendSkinningTransformLogic<>>, "CPULinearBlendSkinningTransformLogic must satisfy IsTransformLogic.");

} // namespace ideam::core
