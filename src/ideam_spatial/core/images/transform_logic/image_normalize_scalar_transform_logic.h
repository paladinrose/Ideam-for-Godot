#pragma once

#include "core/images/transform_logic/image_task_helpers.h"
#include "core/memory/memory_buffer_pod.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/variant/color.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace ideam::core {

/**
 * @brief `ImageNormalizeScalarTransformLogic<T_Scalar, T_Pixel>`
 *
 * Normalizes continuous scalar values from `[min_value, max_value]` to `[0.0, 1.0]` and
 * writes them as grayscale or colored representations into a `godot::Image`.
 */
template <typename T_Scalar = float, typename T_Pixel = uint8_t>
struct alignas(64) ImageNormalizeScalarTransformLogic {
    static_assert(std::is_trivially_copyable_v<T_Pixel>, "T_Pixel must be trivially copyable for raw blitting.");

    using ValueType       = T_Scalar;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T_Scalar, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::FLOAT32 | DataType::FLOAT64 | DataType::INT32;

    // --- Spatial & Kernel Contracts ---
    static constexpr size_t dimensions           = 0;
    static constexpr bool requires_static_kernel = false;
    static constexpr size_t kernel_size          = 0;

    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Image Normalize Scalar";
    static constexpr std::string_view ui_category  = "Image";

    // --- Configuration State (64-byte Cache-Aligned) ---
    uint32_t buffer_id           = INVALID_ID;
    float min_value              = 0.0f;
    float max_value              = 1.0f;
    bool invert                  = false;
    uint8_t reserved_internal[3] = {0};

    godot::Ref<godot::Image> target_image;

    uint8_t reserved_padding[40] = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;

        godot::Dictionary buf_prop;
        buf_prop["name"]        = "buffer_id";
        buf_prop["type"]        = godot::Variant::INT;
        buf_prop["hint_string"] = "buffer_option";
        props.push_back(buf_prop);

        godot::Dictionary min_prop;
        min_prop["name"] = "min_value";
        min_prop["type"] = godot::Variant::FLOAT;
        min_prop["hint"] = godot::PROPERTY_HINT_NONE;
        props.push_back(min_prop);

        godot::Dictionary max_prop;
        max_prop["name"] = "max_value";
        max_prop["type"] = godot::Variant::FLOAT;
        max_prop["hint"] = godot::PROPERTY_HINT_NONE;
        props.push_back(max_prop);

        godot::Dictionary inv_prop;
        inv_prop["name"] = "invert";
        inv_prop["type"] = godot::Variant::BOOL;
        inv_prop["hint"] = godot::PROPERTY_HINT_NONE;
        props.push_back(inv_prop);

        godot::Dictionary img_prop;
        img_prop["name"]        = "target_image";
        img_prop["type"]        = godot::Variant::OBJECT;
        img_prop["hint"]        = godot::PROPERTY_HINT_RESOURCE_TYPE;
        img_prop["hint_string"] = "Texture2D";
        props.push_back(img_prop);

        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("buffer_id")) {
            buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["buffer_id"]));
        }
        if (p_props.has("min_value")) {
            min_value = static_cast<float>(p_props["min_value"]);
        }
        if (p_props.has("max_value")) {
            max_value = static_cast<float>(p_props["max_value"]);
        }
        if (p_props.has("invert")) {
            invert = static_cast<bool>(p_props["invert"]);
        }
        images::detail::resolve_image_property(p_props, "target_image", "target_texture", target_image);
    }

    template <typename T_View, typename T_Strategy>
    #if defined(_MSC_VER)
        [[msvc::forceinline]]
    #else
        [[gnu::always_inline]]
    #endif
    void execute(const TaskContextPOD &p_context, T_View &p_view) const {
        if (!target_image.is_valid() || target_image->is_empty()) {
            return;
        }

        const GrantPartPOD *part = p_context.get_grant_part(buffer_id);
        if (!part || !part->raw_base_ptr) {
            return;
        }

        const int32_t img_w = target_image->get_width();
        const int32_t img_h = target_image->get_height();
        if (img_w <= 0 || img_h <= 0) {
            return;
        }

        const size_t pixel_count = static_cast<size_t>(img_w) * static_cast<size_t>(img_h);
        const size_t img_bytes   = static_cast<size_t>(target_image->get_data_size());
        if (img_bytes < pixel_count * sizeof(T_Pixel)) {
            return;
        }

        const float diff     = max_value - min_value;
        const float inv_diff = (std::abs(diff) > 1e-7f) ? (1.0f / diff) : 0.0f;

        auto map_scalar = [this, inv_diff](T_Scalar val) noexcept -> T_Pixel {
            float norm = (static_cast<float>(val) - min_value) * inv_diff;
            norm       = std::clamp(norm, 0.0f, 1.0f);
            if (invert) {
                norm = 1.0f - norm;
            }

            if constexpr (std::is_same_v<T_Pixel, uint8_t>) {
                return static_cast<uint8_t>(norm * 255.0f + 0.5f);
            } else if constexpr (std::is_same_v<T_Pixel, float>) {
                return norm;
            } else if constexpr (std::is_same_v<T_Pixel, uint32_t>) {
                const uint32_t b = static_cast<uint32_t>(norm * 255.0f + 0.5f);
                return b | (b << 8) | (b << 16) | 0xFF000000u;
            } else if constexpr (std::is_same_v<T_Pixel, godot::Color>) {
                return godot::Color(norm, norm, norm, 1.0f);
            } else {
                return static_cast<T_Pixel>(norm * 255.0f + 0.5f);
            }
        };

        size_t available_elements = part->capacity_bytes / sizeof(T_Scalar);
        if (part->selection.mode == SelectionMode::RANGE && part->selection.element_count > 0) {
            available_elements = static_cast<size_t>(part->selection.element_count);
        }

        const size_t count = std::min(pixel_count, available_elements);

        images::detail::image_write_with_callback(target_image, [&](uint8_t *dst_raw, size_t dst_bytes) {
            if (dst_bytes < pixel_count * sizeof(T_Pixel)) {
                return;
            }
            T_Pixel *dst_pixels = reinterpret_cast<T_Pixel *>(dst_raw);
            if (part->selection.mode == SelectionMode::SPARSE && part->selection.data.indices) {
                const int64_t sel_count = static_cast<int64_t>(std::min(static_cast<size_t>(part->selection.element_count), count));
                for (int64_t k = 0; k < sel_count; ++k) {
                    const int64_t idx = part->selection.data.indices[k];
                    if (idx >= 0 && static_cast<size_t>(idx) < pixel_count) {
                        dst_pixels[idx] = map_scalar(images::detail::read_view_1d<T_Scalar>(p_view, static_cast<size_t>(k)));
                    }
                }
            } else if (part->selection.mode == SelectionMode::DENSE && part->selection.data.bitset) {
                const uint64_t *bitset = part->selection.data.bitset;
                for (size_t i = 0; i < count; ++i) {
                    if (bitset[i >> 6] & (1ULL << (i & 63))) {
                        dst_pixels[i] = map_scalar(images::detail::read_view_1d<T_Scalar>(p_view, i));
                    }
                }
            } else if (part->selection.mode == SelectionMode::RANGE) {
                const size_t start      = static_cast<size_t>(part->selection.start_index);
                const size_t dst_offset = (start + count <= pixel_count) ? start : 0;
                for (size_t k = 0; k < count; ++k) {
                    dst_pixels[dst_offset + k] = map_scalar(images::detail::read_view_1d<T_Scalar>(p_view, k));
                }
            } else {
                for (size_t i = 0; i < count; ++i) {
                    dst_pixels[i] = map_scalar(images::detail::read_view_1d<T_Scalar>(p_view, i));
                }
            }
        });
    }
};

static_assert(sizeof(ImageNormalizeScalarTransformLogic<>) == 64, "ImageNormalizeScalarTransformLogic must be exactly 64 bytes!");
static_assert(IsTransformLogic<ImageNormalizeScalarTransformLogic<>>, "ImageNormalizeScalarTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core
