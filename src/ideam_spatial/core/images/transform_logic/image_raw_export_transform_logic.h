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

#include <algorithm>
#include <cstring>
#include <string_view>

namespace ideam::core {

/**
 * @brief `ImageRawExportTransformLogic`
 *
 * Bulk linear blit from a `MemoryBuffer` grant into a `godot::Image`.
 * Suitable for whole-frame copies where buffer layout matches image pixel format.
 */
struct alignas(64) ImageRawExportTransformLogic {
    using ValueType       = uint8_t;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<uint8_t, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::BYTE | DataType::ANY_NUMERIC | DataType::COLOR;

    // --- Spatial & Kernel Contracts ---
    static constexpr size_t dimensions           = 0;
    static constexpr bool requires_static_kernel = false;
    static constexpr size_t kernel_size          = 0;

    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Image Raw Export";
    static constexpr std::string_view ui_category  = "Image";

    // --- Configuration State ---
    uint32_t buffer_id = INVALID_ID;
    godot::Ref<godot::Image> target_image;

    static godot::Array get_ui_properties() {
        godot::Array props;

        godot::Dictionary buf_prop;
        buf_prop["name"]        = "buffer_id";
        buf_prop["type"]        = godot::Variant::INT;
        buf_prop["hint_string"] = "buffer_option";
        props.push_back(buf_prop);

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
        images::detail::resolve_image_property(p_props, "target_image", "target_texture", target_image);
    }

    template <typename T_View, typename T_Strategy>
    #if defined(_MSC_VER)
        [[msvc::forceinline]]
    #else
        [[gnu::always_inline]]
    #endif
    void execute(const TaskContextPOD &p_context, T_View &p_view) const {
        (void)p_view;
        if (!target_image.is_valid() || target_image->is_empty()) {
            return;
        }

        const GrantPartPOD *part = p_context.get_grant_part(buffer_id);
        if (!part || !part->raw_base_ptr) {
            return;
        }

        const size_t image_bytes = static_cast<size_t>(target_image->get_data_size());
        if (image_bytes == 0) {
            return;
        }

        size_t available_bytes = part->capacity_bytes;
        const uint8_t *src_ptr = part->raw_base_ptr;

        if (part->selection.mode == SelectionMode::RANGE && part->selection.element_count > 0) {
            src_ptr += (part->selection.start_index * part->element_stride);
            available_bytes = static_cast<size_t>(part->selection.element_count * part->element_stride);
        }

        const size_t copy_bytes = std::min(image_bytes, available_bytes);
        if (src_ptr && copy_bytes > 0) {
            images::detail::image_write_with_callback(target_image, [&](uint8_t *dst_ptr, size_t dst_bytes) {
                const size_t n = std::min(copy_bytes, dst_bytes);
                if (n > 0) {
                    std::memcpy(dst_ptr, src_ptr, n);
                }
            });
        }
    }
};

static_assert(sizeof(ImageRawExportTransformLogic) <= 64, "ImageRawExportTransformLogic exceeded cache line boundary.");
static_assert(IsTransformLogic<ImageRawExportTransformLogic>, "ImageRawExportTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core
