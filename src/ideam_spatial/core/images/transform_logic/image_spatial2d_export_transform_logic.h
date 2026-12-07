#pragma once

#include "core/images/image_common.h"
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
#include <godot_cpp/variant/rect2i.hpp>
#include <godot_cpp/variant/vector2i.hpp>

#include <algorithm>
#include <cstring>
#include <string_view>

namespace ideam::core {

/**
 * @brief `ImageSpatial2DExportTransformLogic<T, T_Strategy>`
 *
 * Pitch-aware strided blit from a 2D spatial `MemoryBuffer` into a `godot::Image`.
 * Supports halo-margin cropping, padding skips, and dirty sub-rect updates.
 */
template <typename T = uint8_t, typename T_Strategy = Spatial2DStrategy>
struct alignas(64) ImageSpatial2DExportTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS | ViewCapability::SPATIAL_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_SPATIAL;
    static constexpr DataType required_types              = DataType::ANY;

    // --- Spatial & Kernel Contracts ---
    static constexpr size_t dimensions           = 2;
    static constexpr bool requires_static_kernel = false;
    static constexpr size_t kernel_size          = 0;

    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Image Spatial 2D Export";
    static constexpr std::string_view ui_category  = "Image";

    // --- Configuration State ---
    uint32_t buffer_id      = INVALID_ID;
    int32_t buffer_width    = 0;
    int64_t buffer_stride_y = 0;

    godot::Rect2i src_rect;
    godot::Vector2i dst_origin;
    godot::Ref<godot::Image> target_image;

    static godot::Array get_ui_properties() {
        godot::Array props;

        godot::Dictionary buf_prop;
        buf_prop["name"]        = "buffer_id";
        buf_prop["type"]        = godot::Variant::INT;
        buf_prop["hint_string"] = "buffer_option";
        props.push_back(buf_prop);

        godot::Dictionary width_prop;
        width_prop["name"] = "buffer_width";
        width_prop["type"] = godot::Variant::INT;
        width_prop["hint"] = godot::PROPERTY_HINT_NONE;
        props.push_back(width_prop);

        godot::Dictionary stride_prop;
        stride_prop["name"] = "buffer_stride_y";
        stride_prop["type"] = godot::Variant::INT;
        stride_prop["hint"] = godot::PROPERTY_HINT_NONE;
        props.push_back(stride_prop);

        godot::Dictionary rect_prop;
        rect_prop["name"] = "src_rect";
        rect_prop["type"] = godot::Variant::RECT2I;
        rect_prop["hint"] = godot::PROPERTY_HINT_NONE;
        props.push_back(rect_prop);

        godot::Dictionary origin_prop;
        origin_prop["name"] = "dst_origin";
        origin_prop["type"] = godot::Variant::VECTOR2I;
        origin_prop["hint"] = godot::PROPERTY_HINT_NONE;
        props.push_back(origin_prop);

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
        if (p_props.has("buffer_width")) {
            buffer_width = static_cast<int32_t>(p_props["buffer_width"]);
        }
        if (p_props.has("buffer_stride_y")) {
            buffer_stride_y = static_cast<int64_t>(p_props["buffer_stride_y"]);
        }
        if (p_props.has("src_rect")) {
            src_rect = p_props["src_rect"];
        }
        if (p_props.has("dst_origin")) {
            dst_origin = p_props["dst_origin"];
        }
        images::detail::resolve_image_property(p_props, "target_image", "target_texture", target_image);
    }

    template <typename T_View>
    void configure_view(T_View &r_view, const TaskContextPOD &p_context, const GrantPartPOD *p_part) const noexcept {
        (void)p_context;
        if constexpr (requires { r_view.strategy.stride_y; }) {
            const size_t stride = (p_part && p_part->element_stride > 0) ? p_part->element_stride : sizeof(T);
            if (buffer_stride_y > 0) {
                r_view.strategy.stride_y = buffer_stride_y;
            } else if (buffer_width > 0) {
                r_view.strategy.stride_y = static_cast<int64_t>(buffer_width) * static_cast<int64_t>(stride);
            } else if (r_view.strategy.stride_y == 0 && src_rect.size.x > 0) {
                r_view.strategy.stride_y = static_cast<int64_t>(src_rect.position.x + src_rect.size.x) * static_cast<int64_t>(stride);
            }
        }
    }

    template <typename T_View, typename T_Strat>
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

        const size_t img_data_size = static_cast<size_t>(target_image->get_data_size());
        const size_t pixel_bytes   = img_data_size / (static_cast<size_t>(img_w) * static_cast<size_t>(img_h));
        if (pixel_bytes == 0) {
            return;
        }

        const ImageBlitRect2DPOD blit = clip_blit_rect_2d(
            src_rect.position.x, src_rect.position.y,
            dst_origin.x, dst_origin.y,
            src_rect.size.x, src_rect.size.y,
            buffer_width, 0,
            img_w, img_h
        );
        if (!blit.is_valid()) {
            return;
        }

        const int64_t img_pitch    = static_cast<int64_t>(img_w) * static_cast<int64_t>(pixel_bytes);
        const size_t bytes_to_copy = std::min(sizeof(T), pixel_bytes);
        const bool has_dense_mask  = (part->selection.mode == SelectionMode::DENSE && part->selection.data.bitset != nullptr);

        images::detail::image_write_with_callback(target_image, [&](uint8_t *dst_raw, size_t dst_bytes) {
            if (dst_bytes < static_cast<size_t>(img_h) * static_cast<size_t>(img_pitch)) {
                return;
            }
            for (int32_t r = 0; r < blit.height; ++r) {
                const int64_t cur_src_y = static_cast<int64_t>(blit.src_y) + r;
                const int64_t cur_dst_y = static_cast<int64_t>(blit.dst_y) + r;
                uint8_t *dst_row        = dst_raw + (cur_dst_y * img_pitch);

                for (int32_t c = 0; c < blit.width; ++c) {
                    const int64_t cur_src_x = static_cast<int64_t>(blit.src_x) + c;
                    const int64_t cur_dst_x = static_cast<int64_t>(blit.dst_x) + c;

                    if (has_dense_mask) {
                        int64_t flat_idx = 0;
                        if constexpr (requires { p_view.strategy.get_index_2d(cur_src_x, cur_src_y, part->element_stride); }) {
                            flat_idx = p_view.strategy.get_index_2d(cur_src_x, cur_src_y, part->element_stride);
                        }
                        if (!part->selection.is_selected(flat_idx)) {
                            continue;
                        }
                    }

                    const T val        = images::detail::read_view_2d<T>(p_view, cur_src_x, cur_src_y);
                    uint8_t *dst_pixel = dst_row + (cur_dst_x * static_cast<int64_t>(pixel_bytes));

                    if constexpr (sizeof(T) == 1) {
                        *dst_pixel = static_cast<uint8_t>(val);
                    } else if constexpr (sizeof(T) == sizeof(uint32_t)) {
                        if (pixel_bytes == sizeof(uint32_t)) {
                            *reinterpret_cast<uint32_t *>(dst_pixel) = *reinterpret_cast<const uint32_t *>(&val);
                        } else {
                            std::memcpy(dst_pixel, &val, bytes_to_copy);
                        }
                    } else {
                        std::memcpy(dst_pixel, &val, bytes_to_copy);
                    }
                }
            }
        });
    }
};

static_assert(sizeof(ImageSpatial2DExportTransformLogic<>) <= 64, "ImageSpatial2DExportTransformLogic exceeded cache line boundary.");
static_assert(IsTransformLogic<ImageSpatial2DExportTransformLogic<>>, "ImageSpatial2DExportTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core
