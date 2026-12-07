#pragma once

/**
 * @file task_graph_node_helpers.h
 * @brief Shared DRY UI dropdown population and matrix guardrail helpers for `TaskGraphNode` subclasses.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include <godot_cpp/classes/option_button.hpp>

namespace ideam::godot_ext::task_ui_helpers {

inline void populate_query_op_dropdown(godot::OptionButton* p_op_dropdown) {
    if (!p_op_dropdown) {
        return;
    }
    p_op_dropdown->add_item("CULL (Synchronous)", 0);
    p_op_dropdown->add_item("ADD (Deferred Wave)", 1);
}

inline void populate_view_dropdown(godot::OptionButton* p_view_dropdown) {
    if (!p_view_dropdown) {
        return;
    }
    static constexpr const char* kViewLabels[] = {
        "Single Element",
        "Multi Element",
        "Sparse Set",
        "Paged",
        "Ring",
        "Stencil",
        "Atomic",
        "Swap",
        "Static Stencil",
        "Bridge",
        "AOSOA Tight AVX2",
        "AOSOA Tight AVX512",
        "AOSOA STD430 AVX2",
        "AOSOA STD430 AVX512",
        "AOSOA STD140 AVX2",
        "AOSOA STD140 AVX512"
    };
    for (int i = 0; i < static_cast<int>(sizeof(kViewLabels) / sizeof(kViewLabels[0])); ++i) {
        p_view_dropdown->add_item(kViewLabels[i], i);
    }
}

inline void populate_strategy_dropdown(godot::OptionButton* p_strategy_dropdown) {
    if (!p_strategy_dropdown) {
        return;
    }
    static constexpr const char* kStrategyLabels[] = {
        "Flat",
        "SoA",
        "AoS",
        "Spatial 2D",
        "Spatial 3D",
        "Spatial 4D",
        "Tiled SoA",
        "Ring",
        "Paged"
    };
    for (int i = 0; i < static_cast<int>(sizeof(kStrategyLabels) / sizeof(kStrategyLabels[0])); ++i) {
        p_strategy_dropdown->add_item(kStrategyLabels[i], i);
    }
}

inline void populate_type_dropdown(godot::OptionButton* p_type_dropdown) {
    if (!p_type_dropdown) {
        return;
    }
    static constexpr const char* kTypeLabels[] = {
        "BOOL",
        "BYTE",
        "INT32",
        "INT64",
        "FLOAT32",
        "FLOAT64",
        "VECTOR2",
        "VECTOR3",
        "VECTOR4",
        "VECTOR2I",
        "VECTOR3I",
        "VECTOR4I",
        "VECTOR2D",
        "VECTOR3D",
        "VECTOR4D",
        "COLOR",
        "CUSTOM"
    };
    for (int i = 0; i < static_cast<int>(sizeof(kTypeLabels) / sizeof(kTypeLabels[0])); ++i) {
        p_type_dropdown->add_item(kTypeLabels[i], i);
    }
}

} // namespace ideam::godot_ext::task_ui_helpers

#endif // TOOLS_ENABLED
