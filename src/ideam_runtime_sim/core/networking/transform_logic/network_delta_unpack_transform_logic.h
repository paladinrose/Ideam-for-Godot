#pragma once

#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_common.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/networking/networking_common.h"
#include "core/networking/networking_task_helpers.h"
#include "core/tasks/i_native_task.h"
#include "core/tasks/transform_logic/transform_logic_traits.h"
#include "core/utilities/hash_and_serialization.h"

#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <cstdint>
#include <span>
#include <string_view>

namespace ideam::core {

/**
 * @brief `NetworkDeltaUnpackTransformLogic<T, T_Strategy, T_View>`
 *
 * Validates header & optional CRC-32 from `input_byte_buffer_id`, dequantizes fields,
 * and writes unpacked values directly into `target_buffer_id`.
 */
template <
    typename T = godot::Vector3,
    typename T_Strategy = FlatStrategy,
    template <typename, typename> class T_View = SingleElementView
>
struct alignas(64) NetworkDeltaUnpackTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = T_Strategy;
    using DefaultView     = T_View<T, T_Strategy>;

    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::ANY_NUMERIC | DataType::GODOT_VECTOR_TYPES;

    static constexpr size_t dimensions                = 0;
    static constexpr bool requires_static_kernel      = false;
    static constexpr size_t kernel_size               = 0;
    static constexpr size_t transient_workspace_bytes = 0;

    static constexpr std::string_view display_name = "Network Quantized Delta Unpack";
    static constexpr std::string_view ui_category  = "Networking/Wire";

    // --- Configuration State (Strictly 64-Byte Cache-Aligned) ---
    uint32_t target_buffer_id     = INVALID_ID;
    uint32_t input_byte_buffer_id = INVALID_ID;
    float min_value               = -1000.0f;
    float max_value               = 1000.0f;
    uint8_t quantization_mode     = static_cast<uint8_t>(WireQuantizationMode::QUANTIZED_U16);
    bool verify_crc32             = true;
    uint8_t reserved_padding[46]  = {0};

    static godot::Array get_ui_properties() {
        godot::Array props;
        auto add_buf = [&](const char *p_name) {
            godot::Dictionary d;
            d["name"]        = p_name;
            d["type"]        = godot::Variant::INT;
            d["hint_string"] = "buffer_option";
            props.push_back(d);
        };
        add_buf("target_buffer_id");
        add_buf("input_byte_buffer_id");

        auto add_prop = [&](const char *p_name, godot::Variant::Type p_type, const godot::Variant &p_def,
                            int p_hint = 0, const char *p_hint_str = "") {
            godot::Dictionary d;
            d["name"]        = p_name;
            d["type"]        = static_cast<int>(p_type);
            d["default"]     = p_def;
            d["hint"]        = p_hint;
            d["hint_string"] = p_hint_str;
            props.push_back(d);
        };
        add_prop("quantization_mode", godot::Variant::INT, 2, 2,
                 "Raw IEEE LE,Quantized U8,Quantized U16,Quantized U32,Half Float 16");
        add_prop("min_value", godot::Variant::FLOAT, -1000.0f);
        add_prop("max_value", godot::Variant::FLOAT, 1000.0f);
        add_prop("verify_crc32", godot::Variant::BOOL, true);
        return props;
    }

    [[nodiscard]] inline uint32_t get_target_buffer_id() const noexcept {
        return target_buffer_id;
    }

    void apply_properties(const godot::Dictionary &p_props) noexcept {
        if (p_props.has("target_buffer_id")) {
            target_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["target_buffer_id"]));
        }
        if (p_props.has("input_byte_buffer_id")) {
            input_byte_buffer_id = static_cast<uint32_t>(static_cast<int64_t>(p_props["input_byte_buffer_id"]));
        }
        if (p_props.has("quantization_mode")) {
            quantization_mode = static_cast<uint8_t>(std::clamp<int32_t>(static_cast<int32_t>(p_props["quantization_mode"]), 0, 9));
        }
        if (p_props.has("min_value")) {
            min_value = static_cast<float>(p_props["min_value"]);
        }
        if (p_props.has("max_value")) {
            max_value = static_cast<float>(p_props["max_value"]);
        }
        if (p_props.has("verify_crc32")) {
            verify_crc32 = static_cast<bool>(p_props["verify_crc32"]);
        }
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute_range(
        const TaskContextPOD &p_ctx,
        T_ActiveView &p_view,
        int64_t p_start,
        int64_t p_count
    ) const {
        (void)p_start;
        (void)p_count;
        execute<T_ActiveView, T_ActiveStrategy>(p_ctx, p_view);
    }

    template <typename T_ActiveView, typename T_ActiveStrategy>
    inline void execute(const TaskContextPOD &p_ctx, T_ActiveView &p_view) const {
        (void)p_view;
        if constexpr (!std::is_pointer_v<T> && !std::is_same_v<T, bool>) {
            const GrantPartPOD *dst_part = networking::detail::resolve_primary_grant_part(p_ctx, target_buffer_id);
            const GrantPartPOD *in_part  = p_ctx.get_grant_part(input_byte_buffer_id);
            if (!dst_part || !dst_part->raw_base_ptr || !in_part || !in_part->raw_base_ptr) {
                return;
            }
            if (in_part->capacity_bytes < NETWORK_WIRE_HEADER_BYTES) {
                return;
            }

            std::span<const uint8_t> in_span(in_part->raw_base_ptr, in_part->capacity_bytes);
            NetworkPacketHeaderPOD hdr{};
            BinaryPodReader hr(in_span.first(NETWORK_WIRE_HEADER_BYTES));
            if (!read_packet_header(hr, hdr) || hdr.magic != NETWORK_WIRE_MAGIC) {
                return;
            }
            const bool has_crc = (hdr.flags & NET_PKT_HAS_CRC32) != 0u;
            const size_t body_end = NETWORK_WIRE_HEADER_BYTES + static_cast<size_t>(hdr.payload_bytes);
            if (body_end + (has_crc ? 4u : 0u) > in_span.size()) {
                return;
            }
            if (verify_crc32 && has_crc) {
                uint32_t wire_crc = 0u;
                BinaryPodReader cr(in_span.subspan(body_end, 4u));
                if (!cr.read_scalar<uint32_t>(wire_crc) || wire_crc != crc32_ieee(in_span.first(body_end))) {
                    return;
                }
            }

            BitStreamReader bs(in_span.subspan(NETWORK_WIRE_HEADER_BYTES, hdr.payload_bytes));
            const uint32_t dst_stride = std::max<uint32_t>(static_cast<uint32_t>(sizeof(ValueType)), dst_part->element_stride);
            const int64_t dst_cap     = static_cast<int64_t>(dst_part->capacity_bytes / dst_stride);
            const auto qmode          = static_cast<WireQuantizationMode>(quantization_mode);

            auto unpack_float = [&](float &r_f) -> bool {
                uint64_t bits = 0ULL;
                if (qmode == WireQuantizationMode::QUANTIZED_U8) {
                    if (!bs.read_bits(8u, bits)) return false;
                    r_f = dequantize_float_unsigned(static_cast<uint32_t>(bits), min_value, max_value, 8u);
                    return true;
                }
                if (qmode == WireQuantizationMode::QUANTIZED_U16) {
                    if (!bs.read_bits(16u, bits)) return false;
                    r_f = dequantize_float_unsigned(static_cast<uint32_t>(bits), min_value, max_value, 16u);
                    return true;
                }
                if (qmode == WireQuantizationMode::HALF_FLOAT_16) {
                    if (!bs.read_bits(16u, bits)) return false;
                    r_f = half16_to_float32(static_cast<uint16_t>(bits));
                    return true;
                }
                return bs.read_float32(r_f);
            };

            for (uint16_t ei = 0u; ei < hdr.entity_count; ++ei) {
                uint64_t idx_u64 = 0ULL;
                if (!bs.read_bits(32u, idx_u64)) {
                    break;
                }
                ValueType val{};
                bool ok = true;
                if constexpr (std::is_same_v<ValueType, float>) {
                    ok = unpack_float(val);
                } else if constexpr (std::is_same_v<ValueType, double>) {
                    ok = bs.read_float64(val);
                } else if constexpr (std::is_same_v<ValueType, godot::Vector2>) {
                    float x = 0.0f, y = 0.0f;
                    ok = unpack_float(x) && unpack_float(y);
                    val = godot::Vector2(x, y);
                } else if constexpr (std::is_same_v<ValueType, godot::Vector3>) {
                    float x = 0.0f, y = 0.0f, z = 0.0f;
                    ok = unpack_float(x) && unpack_float(y) && unpack_float(z);
                    val = godot::Vector3(x, y, z);
                } else if constexpr (std::is_same_v<ValueType, godot::Vector4>) {
                    float x = 0.0f, y = 0.0f, z = 0.0f, w = 0.0f;
                    ok = unpack_float(x) && unpack_float(y) && unpack_float(z) && unpack_float(w);
                    val = godot::Vector4(x, y, z, w);
                } else if constexpr (std::is_same_v<ValueType, int32_t>) {
                    int64_t tmp = 0;
                    ok = bs.read_zigzag_i64(tmp);
                    val = static_cast<int32_t>(tmp);
                } else {
                    uint64_t tmp = 0ULL;
                    ok = bs.read_varint_u64(tmp);
                    val = static_cast<ValueType>(tmp);
                }
                if (!ok) {
                    break;
                }
                if (idx_u64 < static_cast<uint64_t>(dst_cap)) {
                    *reinterpret_cast<ValueType *>(dst_part->raw_base_ptr + static_cast<size_t>(idx_u64) * dst_stride) = val;
                }
            }
        }
    }
};

static_assert(sizeof(NetworkDeltaUnpackTransformLogic<>) == 64, "NetworkDeltaUnpackTransformLogic must be 64 bytes!");
static_assert(IsTransformLogic<NetworkDeltaUnpackTransformLogic<>>, "NetworkDeltaUnpackTransformLogic must satisfy IsTransformLogic!");

} // namespace ideam::core
