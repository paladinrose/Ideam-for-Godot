#pragma once

/**
 * @file task_domain_registration_helpers.h
 * @brief Shared ADR 0003 UI matrix & runtime task factory helpers for `ideam_narrative_ai` domains.
 */

#include "core/memory/views/aosoa_view.h"
#include "core/memory/views/atomic_view.h"
#include "core/memory/views/bridge_view.h"
#include "core/memory/views/ring_view.h"
#include "core/memory/views/sparse_set_view.h"
#include "core/memory/views/static_stencil_view.h"
#include "core/memory/views/stencil_view.h"
#include "core/memory/views/swap_view.h"
#include "core/memory/views/view_traits.h"
#include "core/tasks/metadata_task.h"
#include "core/tasks/query_task.h"
#include "core/tasks/registration/ideam_task_registry.h"
#include "core/tasks/transform_task.h"

#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/variant/packed_int64_array.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>
#include <type_traits>
#include <utility>

namespace ideam::godot_ext::detail {

[[nodiscard]] inline godot::String to_gd_string(std::string_view p_sv) {
    return godot::String::utf8(p_sv.data(), static_cast<int>(p_sv.size()));
}

template <typename T_Logic>
[[nodiscard]] inline uint32_t resolve_default_view_id() noexcept {
    using V     = typename T_Logic::DefaultView;
    using Val   = typename T_Logic::ValueType;
    using Strat = typename T_Logic::DefaultStrategy;
    if constexpr (core::ViewTraits<V>::is_static_stencil) {
        return static_cast<uint32_t>(core::MemoryView::StaticStencilView);
    } else if constexpr (std::is_same_v<V, core::BridgeView<Val, Val, 1, Strat>> ||
                         std::is_same_v<V, core::BridgeView<Val, Val, Strat::dimensions, Strat>>) {
        return static_cast<uint32_t>(core::MemoryView::BridgeView);
    } else if constexpr (std::is_same_v<V, core::SwapView<Val, Strat>>) {
        return static_cast<uint32_t>(core::MemoryView::SwapView);
    } else if constexpr (std::is_same_v<V, core::RingView<Val, Strat>>) {
        return static_cast<uint32_t>(core::MemoryView::RingView);
    } else if constexpr (std::is_same_v<V, core::SparseSetView<Val, Strat>>) {
        return static_cast<uint32_t>(core::MemoryView::SparseSetView);
    } else if constexpr (std::is_same_v<V, core::AtomicView<Val, Strat>>) {
        return static_cast<uint32_t>(core::MemoryView::AtomicView);
    } else if constexpr (std::is_same_v<V, core::AOSOAView<Val, 8, Strat>>) {
        return static_cast<uint32_t>(core::MemoryView::AOSOA_Tight_AVX2);
    } else if constexpr (std::is_same_v<V, core::StencilView<Val, Strat>>) {
        return static_cast<uint32_t>(core::MemoryView::StencilView);
    } else {
        return static_cast<uint32_t>(core::MemoryView::SingleElementView);
    }
}

template <typename T_Logic>
[[nodiscard]] inline godot::PackedInt64Array collect_compatible_strategies() {
    using namespace core;
    godot::PackedInt64Array out;
    using Strat = typename T_Logic::DefaultStrategy;

    if constexpr (std::is_same_v<Strat, Spatial2DStrategy>) {
        out.push_back(static_cast<int64_t>(MemoryStrategy::Spatial2DStrategy));
    } else if constexpr (std::is_same_v<Strat, Spatial3DStrategy>) {
        out.push_back(static_cast<int64_t>(MemoryStrategy::Spatial3DStrategy));
    } else if constexpr (std::is_same_v<Strat, Spatial4DStrategy>) {
        out.push_back(static_cast<int64_t>(MemoryStrategy::Spatial4DStrategy));
    } else {
        const BufferLayoutType req = T_Logic::required_layouts;
        if ((req & BufferLayoutType::FLAT) != BufferLayoutType::NONE) {
            out.push_back(static_cast<int64_t>(MemoryStrategy::FlatStrategy));
        }
        if ((req & BufferLayoutType::SOA) != BufferLayoutType::NONE) {
            out.push_back(static_cast<int64_t>(MemoryStrategy::SoAStrategy));
        }
        if ((req & BufferLayoutType::AOS) != BufferLayoutType::NONE) {
            out.push_back(static_cast<int64_t>(MemoryStrategy::AoSStrategy));
        }
        if ((req & BufferLayoutType::TILED_SOA) != BufferLayoutType::NONE) {
            out.push_back(static_cast<int64_t>(MemoryStrategy::TiledSoAStrategy));
        }
        if ((req & BufferLayoutType::RING) != BufferLayoutType::NONE) {
            out.push_back(static_cast<int64_t>(MemoryStrategy::RingStrategy));
        }
        if ((req & BufferLayoutType::PAGED) != BufferLayoutType::NONE) {
            out.push_back(static_cast<int64_t>(MemoryStrategy::PagedStrategy));
        }
        if (out.is_empty()) {
            out.push_back(static_cast<int64_t>(MemoryStrategy::FlatStrategy));
        }
    }
    return out;
}

template <typename T_Logic>
[[nodiscard]] inline godot::PackedInt64Array collect_compatible_types() {
    using namespace core;
    struct TypePair {
        DataType mask;
        MemoryTypes id;
    };
    static constexpr std::array<TypePair, 13> kCanonical = {{
        {DataType::BOOL,     MemoryTypes::BOOL},
        {DataType::BYTE,     MemoryTypes::BYTE},
        {DataType::INT32,    MemoryTypes::INT32},
        {DataType::INT64,    MemoryTypes::INT64},
        {DataType::FLOAT32,  MemoryTypes::FLOAT32},
        {DataType::FLOAT64,  MemoryTypes::FLOAT64},
        {DataType::VECTOR2,  MemoryTypes::VECTOR2},
        {DataType::VECTOR2D, MemoryTypes::VECTOR2D},
        {DataType::VECTOR3,  MemoryTypes::VECTOR3},
        {DataType::VECTOR3D, MemoryTypes::VECTOR3D},
        {DataType::VECTOR4,  MemoryTypes::VECTOR4},
        {DataType::VECTOR4D, MemoryTypes::VECTOR4D},
        {DataType::COLOR,    MemoryTypes::COLOR},
    }};

    godot::PackedInt64Array out;
    for (const TypePair &tp : kCanonical) {
        if ((T_Logic::required_types & tp.mask) != DataType::NONE) {
            out.push_back(static_cast<int64_t>(tp.id));
        }
    }
    if (out.is_empty()) {
        out.push_back(static_cast<int64_t>(MemoryTypes::INT32));
    }
    return out;
}

template <typename T_Logic>
[[nodiscard]] inline godot::PackedInt64Array build_valid_combinations_3d() {
    godot::PackedInt64Array combos;
    const uint32_t v_id = resolve_default_view_id<T_Logic>();
    const godot::PackedInt64Array strategies = collect_compatible_strategies<T_Logic>();
    const godot::PackedInt64Array types      = collect_compatible_types<T_Logic>();

    for (int64_t si = 0; si < strategies.size(); ++si) {
        const uint32_t s_id = static_cast<uint32_t>(strategies[si]);
        for (int64_t ti = 0; ti < types.size(); ++ti) {
            const uint32_t t_id = static_cast<uint32_t>(types[ti]);
            combos.push_back(static_cast<int64_t>(core::TaskMatrixStrides::flat_index_3d(v_id, s_id, t_id)));
        }
    }
    return combos;
}

template <typename T_Logic>
[[nodiscard]] inline godot::PackedInt64Array build_valid_combinations_4d() {
    godot::PackedInt64Array combos;
    const uint32_t v_id = resolve_default_view_id<T_Logic>();
    const godot::PackedInt64Array strategies = collect_compatible_strategies<T_Logic>();
    const godot::PackedInt64Array types      = collect_compatible_types<T_Logic>();

    auto append_for_op = [&](uint32_t p_op_id) {
        for (int64_t si = 0; si < strategies.size(); ++si) {
            const uint32_t s_id = static_cast<uint32_t>(strategies[si]);
            for (int64_t ti = 0; ti < types.size(); ++ti) {
                const uint32_t t_id = static_cast<uint32_t>(types[ti]);
                combos.push_back(static_cast<int64_t>(core::TaskMatrixStrides::flat_index_4d(p_op_id, v_id, s_id, t_id)));
            }
        }
    };

    if constexpr (T_Logic::supports_cull) {
        append_for_op(static_cast<uint32_t>(core::QueryOp::CULL));
    }
    if constexpr (T_Logic::supports_addition) {
        append_for_op(static_cast<uint32_t>(core::QueryOp::ADD));
    }
    return combos;
}

template <typename T_Logic, bool IsQuery = false>
inline void populate_logic_ui_entry(godot::Dictionary &r_out, uint32_t p_logic_id) {
    godot::Dictionary def;
    def["name"]       = to_gd_string(T_Logic::display_name);
    def["category"]   = to_gd_string(core::LogicCategoryExtractor<T_Logic>::value);
    def["properties"] = T_Logic::get_ui_properties();
    if constexpr (IsQuery) {
        def["valid_combinations"] = build_valid_combinations_4d<T_Logic>();
    } else {
        def["valid_combinations"] = build_valid_combinations_3d<T_Logic>();
    }
    r_out[godot::String::num_int64(static_cast<int64_t>(p_logic_id))] = def;
}

template <core::IsTransformLogic T_Logic>
[[nodiscard]] inline std::unique_ptr<core::INativeTask> make_transform_task() {
    return std::make_unique<core::TransformTask<T_Logic>>();
}

template <core::IsMetadataLogic T_Logic>
[[nodiscard]] inline std::unique_ptr<core::INativeTask> make_metadata_task() {
    return std::make_unique<core::MetadataTask<T_Logic>>();
}

template <core::IsQueryLogic T_Logic>
[[nodiscard]] inline std::unique_ptr<core::INativeTask> make_query_task(uint32_t p_op_id) {
    if (p_op_id == static_cast<uint32_t>(core::QueryOp::ADD)) {
        if constexpr (T_Logic::supports_addition) {
            return std::make_unique<core::QueryTask<T_Logic, core::QueryOp::ADD>>();
        }
    }
    if constexpr (T_Logic::supports_cull) {
        return std::make_unique<core::QueryTask<T_Logic, core::QueryOp::CULL>>();
    } else if constexpr (T_Logic::supports_addition) {
        return std::make_unique<core::QueryTask<T_Logic, core::QueryOp::ADD>>();
    }
    return nullptr;
}

inline void register_narrative_ai_task_domain(
    const char *p_domain_name,
    const char *p_menu_prefix,
    const char *p_manifest_path,
    int p_manifest_version,
    void (*p_generate_query_ui)(godot::Dictionary &),
    void (*p_generate_transform_ui)(godot::Dictionary &),
    void (*p_generate_metadata_ui)(godot::Dictionary &),
    core::TransformDomainFactory p_create_transform,
    core::QueryDomainFactory p_create_query,
    core::MetadataDomainFactory p_create_metadata
) {
    auto *registry = core::IdeamTaskRegistry::get_singleton();
    if (!registry) {
        return;
    }

    core::TaskDomainPack pack;
    pack.domain_name               = godot::StringName(p_domain_name);
    pack.ui_menu_prefix            = godot::String(p_menu_prefix);
    pack.manifest_path             = godot::String(p_manifest_path);
    pack.expected_manifest_version = p_manifest_version;
    pack.is_core                   = false;
    pack.is_active_in_editor       = true;
    pack.generate_query_ui         = p_generate_query_ui;
    pack.generate_transform_ui     = p_generate_transform_ui;
    pack.generate_metadata_ui      = p_generate_metadata_ui;
    pack.create_transform          = std::move(p_create_transform);
    pack.create_query              = std::move(p_create_query);
    pack.create_metadata           = std::move(p_create_metadata);

    if (!godot::FileAccess::file_exists(pack.manifest_path)) {
        pack.manifest.instantiate();
        godot::Dictionary query_matrix;
        godot::Dictionary transform_matrix;
        godot::Dictionary metadata_matrix;
        if (p_generate_query_ui) p_generate_query_ui(query_matrix);
        if (p_generate_transform_ui) p_generate_transform_ui(transform_matrix);
        if (p_generate_metadata_ui) p_generate_metadata_ui(metadata_matrix);

        pack.manifest->set_plugin_domain(pack.domain_name);
        pack.manifest->set_query_matrix(query_matrix);
        pack.manifest->set_transform_matrix(transform_matrix);
        pack.manifest->set_metadata_matrix(metadata_matrix);
        pack.manifest->set_manifest_version(p_manifest_version);
    }

    registry->register_domain_pack(pack);
}

inline void unregister_narrative_ai_task_domain(const char *p_domain_name) {
    auto *registry = core::IdeamTaskRegistry::get_singleton();
    if (!registry) {
        return;
    }
    const godot::StringName domain(p_domain_name);
    registry->register_transform_domain(domain, nullptr);
    registry->register_query_domain(domain, nullptr);
    registry->register_metadata_domain(domain, nullptr);
    registry->set_domain_pack_active(domain, false);
}

} // namespace ideam::godot_ext::detail
