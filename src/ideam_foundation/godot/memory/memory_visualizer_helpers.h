#pragma once

/**
 * @file memory_visualizer_helpers.h
 * @brief Shared theme color, type badge, and canvas-drawing helpers for editor memory visualizers.
 *
 * Consolidates DataType color/badge/label mappings, diagonal crosshatch shading, and cubic
 * Bezier link rendering across `FlatVisualizer`, `AoSVisualizer`, `SoAVisualizer`,
 * `TiledSoAVisualizer`, `SparseSetVisualizer`, `RingVisualizer`, and `MemoryPageGrid`.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); draw calls must run on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "core/memory/memory_common.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector2.hpp>

namespace ideam::godot_ext::memory_viz {

/**
 * @brief Resolves a theme-aware accent color for `p_type`, falling back to canonical palette hues.
 * @param p_ctrl Control used for `MemoryBufferTheme` theme color lookups (may be `nullptr`).
 * @param p_type Column `core::DataType`.
 */
[[nodiscard]] inline godot::Color get_data_type_color(
        const godot::Control* p_ctrl,
        ideam::core::DataType p_type) {
    using DataType = ideam::core::DataType;

    auto lookup = [p_ctrl](const char* p_theme_key, const godot::Color& p_fallback) -> godot::Color {
        if (p_ctrl != nullptr && p_ctrl->has_theme_color(p_theme_key, "MemoryBufferTheme")) {
            return p_ctrl->get_theme_color(p_theme_key, "MemoryBufferTheme");
        }
        return p_fallback;
    };

    switch (p_type) {
        case DataType::BOOL:
            return lookup("type_bool", godot::Color(0.96f, 0.62f, 0.04f));
        case DataType::BYTE:
            return lookup("type_byte", godot::Color(0.47f, 0.44f, 0.42f));
        case DataType::INT32:
            return lookup("type_int32", godot::Color(0.06f, 0.72f, 0.51f));
        case DataType::INT64:
            return lookup("type_int64", godot::Color(0.02f, 0.47f, 0.34f));
        case DataType::FLOAT32:
            return lookup("type_float32", godot::Color(0.05f, 0.65f, 0.91f));
        case DataType::FLOAT64:
            return lookup("type_float64", godot::Color(0.11f, 0.31f, 0.85f));
        case DataType::VECTOR2:
        case DataType::VECTOR3:
        case DataType::VECTOR4:
            return lookup("type_vec_float", godot::Color(0.02f, 0.71f, 0.83f));
        case DataType::VECTOR2I:
        case DataType::VECTOR3I:
        case DataType::VECTOR4I:
            return lookup("type_vec_int", godot::Color(0.08f, 0.72f, 0.65f));
        case DataType::VECTOR2D:
        case DataType::VECTOR3D:
        case DataType::VECTOR4D:
            return lookup("type_vec_double", godot::Color(0.26f, 0.22f, 0.79f));
        case DataType::COLOR:
            return lookup("type_color", godot::Color(0.85f, 0.27f, 0.94f));
        case DataType::CUSTOM:
            return lookup("type_custom", godot::Color(0.55f, 0.36f, 0.96f));
        default:
            return godot::Color(0.35f, 0.35f, 0.38f);
    }
}

/**
 * @brief Returns a compact bracketed badge string (e.g. `[F4]`, `[V3F]`) for `p_type`.
 */
[[nodiscard]] inline godot::String get_data_type_badge(ideam::core::DataType p_type) {
    using DataType = ideam::core::DataType;
    switch (p_type) {
        case DataType::BOOL:     return "[B1]";
        case DataType::BYTE:     return "[U1]";
        case DataType::INT32:    return "[I4]";
        case DataType::INT64:    return "[I8]";
        case DataType::FLOAT32:  return "[F4]";
        case DataType::FLOAT64:  return "[F8]";
        case DataType::VECTOR2:  return "[V2F]";
        case DataType::VECTOR3:  return "[V3F]";
        case DataType::VECTOR4:  return "[V4F]";
        case DataType::VECTOR2I: return "[V2I]";
        case DataType::VECTOR3I: return "[V3I]";
        case DataType::VECTOR4I: return "[V4I]";
        case DataType::VECTOR2D: return "[V2D]";
        case DataType::VECTOR3D: return "[V3D]";
        case DataType::VECTOR4D: return "[V4D]";
        case DataType::COLOR:    return "[C4]";
        case DataType::CUSTOM:   return "[C?]";
        default:                 return "[?]";
    }
}

/**
 * @brief Returns the canonical uppercase type identifier for `p_type`.
 */
[[nodiscard]] inline godot::String get_data_type_name(ideam::core::DataType p_type) {
    using DataType = ideam::core::DataType;
    switch (p_type) {
        case DataType::BOOL:     return "BOOL";
        case DataType::BYTE:     return "BYTE";
        case DataType::INT32:    return "INT32";
        case DataType::INT64:    return "INT64";
        case DataType::FLOAT32:  return "FLOAT32";
        case DataType::FLOAT64:  return "FLOAT64";
        case DataType::VECTOR2:  return "VECTOR2";
        case DataType::VECTOR3:  return "VECTOR3";
        case DataType::VECTOR4:  return "VECTOR4";
        case DataType::VECTOR2I: return "VECTOR2I";
        case DataType::VECTOR3I: return "VECTOR3I";
        case DataType::VECTOR4I: return "VECTOR4I";
        case DataType::VECTOR2D: return "VECTOR2D";
        case DataType::VECTOR3D: return "VECTOR3D";
        case DataType::VECTOR4D: return "VECTOR4D";
        case DataType::COLOR:    return "COLOR";
        case DataType::CUSTOM:   return "CUSTOM";
        default:                 return "UNKNOWN";
    }
}

/**
 * @brief Returns the canonical display label for a `core::BufferAlignmentMode`.
 */
[[nodiscard]] inline godot::String get_alignment_mode_name(ideam::core::BufferAlignmentMode p_mode) {
    using BufferAlignmentMode = ideam::core::BufferAlignmentMode;
    switch (p_mode) {
        case BufferAlignmentMode::TIGHT:  return "TIGHT";
        case BufferAlignmentMode::STD430: return "STD430";
        case BufferAlignmentMode::STD140: return "STD140";
        default:                          return "CUSTOM";
    }
}

/**
 * @brief Draws diagonal crosshatching inside `p_rect` onto `p_ctrl`.
 * @param p_ctrl Target control currently processing `NOTIFICATION_DRAW`.
 * @param p_rect Clip rectangle in local control coordinates.
 * @param p_line_color Hatch stroke color.
 * @param p_spacing Diagonal spacing in pixels.
 * @param p_bidirectional When `true`, draws both `/` and `\` diagonals; when `false`, only `/` diagonals.
 */
inline void draw_crosshatch(
        godot::Control* p_ctrl,
        const godot::Rect2& p_rect,
        const godot::Color& p_line_color,
        float p_spacing = 6.0f,
        bool p_bidirectional = true) {
    if (p_ctrl == nullptr || p_rect.size.x <= 0.0f || p_rect.size.y <= 0.0f || p_spacing <= 0.0f) {
        return;
    }

    const float w = p_rect.size.x;
    const float h = p_rect.size.y;

    for (float d = -h; d < w; d += p_spacing) {
        const float t_min = godot::Math::max(0.0f, -d);
        const float t_max = godot::Math::min(h, w - d);
        if (t_min < t_max) {
            const godot::Vector2 p1(p_rect.position.x + d + t_min, p_rect.position.y + t_min);
            const godot::Vector2 p2(p_rect.position.x + d + t_max, p_rect.position.y + t_max);
            p_ctrl->draw_line(p1, p2, p_line_color, 1.0f);
        }
    }

    if (!p_bidirectional) {
        return;
    }

    for (float d = -h; d < w; d += p_spacing) {
        const float t_min = godot::Math::max(0.0f, -d);
        const float t_max = godot::Math::min(h, w - d);
        if (t_min < t_max) {
            const godot::Vector2 p1(p_rect.position.x + d + t_min, p_rect.position.y + h - t_min);
            const godot::Vector2 p2(p_rect.position.x + d + t_max, p_rect.position.y + h - t_max);
            p_ctrl->draw_line(p1, p2, p_line_color, 1.0f);
        }
    }
}

/**
 * @brief Draws a vertical S-curve cubic Bezier connector between two tier anchors.
 */
inline void draw_bezier_link(
        godot::Control* p_ctrl,
        const godot::Vector2& p_start,
        const godot::Vector2& p_end,
        const godot::Color& p_color,
        float p_width = 2.0f) {
    if (p_ctrl == nullptr) {
        return;
    }

    const float mid_y = (p_start.y + p_end.y) * 0.5f;
    const godot::Vector2 cp1(p_start.x, mid_y);
    const godot::Vector2 cp2(p_end.x, mid_y);

    constexpr int SEGMENTS = 24;
    godot::Vector2 prev = p_start;

    for (int i = 1; i <= SEGMENTS; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(SEGMENTS);
        const float u = 1.0f - t;
        const godot::Vector2 pt =
                (u * u * u * p_start) +
                (3.0f * u * u * t * cp1) +
                (3.0f * u * t * t * cp2) +
                (t * t * t * p_end);
        p_ctrl->draw_line(prev, pt, p_color, p_width, true);
        prev = pt;
    }
}

} // namespace ideam::godot_ext::memory_viz

#endif // TOOLS_ENABLED
