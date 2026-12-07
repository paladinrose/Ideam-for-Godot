#pragma once

/**
 * @file image_task_helpers.h
 * @brief Shared helper utilities for `ideam_spatial/core/images/` DOD task logics.
 *
 * Intentionally NOT named `*_logic.h` so `scripts/generate_registries.py` does not
 * scan it as a task logic header.
 */

#include "core/memory/memory_grant_pod.h"

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace ideam::core::images::detail {

/**
 * @brief Resolves a `godot::Image` from a `Variant` holding either a `Texture2D` or an `Image`.
 */
inline void resolve_image_from_variant(
    const godot::Variant &p_var,
    godot::Ref<godot::Image> &r_out
) noexcept {
    if (p_var.get_type() != godot::Variant::OBJECT) {
        return;
    }
    godot::Ref<godot::Texture2D> tex = p_var;
    if (tex.is_valid()) {
        r_out = tex->get_image();
    } else {
        r_out = p_var;
    }
}

/**
 * @brief Resolves the first matching image/texture property key into `r_out`.
 */
inline void resolve_image_property(
    const godot::Dictionary &p_props,
    const char *p_primary_key,
    const char *p_secondary_key,
    godot::Ref<godot::Image> &r_out
) noexcept {
    godot::Variant tex_var;
    if (p_primary_key && p_props.has(p_primary_key)) {
        tex_var = p_props[p_primary_key];
    } else if (p_secondary_key && p_props.has(p_secondary_key)) {
        tex_var = p_props[p_secondary_key];
    } else if (p_props.has("image")) {
        tex_var = p_props["image"];
    }
    resolve_image_from_variant(tex_var, r_out);
}

/**
 * @brief Configures `Spatial2DStrategy::stride_y` and 8-neighbor Moore `baked_offsets` on a stencil view.
 */
template <size_t KernelSize, typename T_View>
inline void configure_moore_stencil_2d(
    T_View &r_view,
    int32_t p_width,
    size_t p_stride
) noexcept {
    const int32_t safe_w = (p_width > 1) ? p_width : 1;
    if constexpr (requires { r_view.strategy.stride_y; }) {
        r_view.strategy.stride_y = static_cast<int64_t>(safe_w) * static_cast<int64_t>(p_stride);
    }
    if constexpr (requires { r_view.baked_offsets; } && KernelSize >= 8) {
        const intptr_t sx = static_cast<intptr_t>(p_stride);
        const intptr_t sy = static_cast<intptr_t>(safe_w) * sx;
        r_view.baked_offsets[0] = -sx - sy;
        r_view.baked_offsets[1] = -sy;
        r_view.baked_offsets[2] =  sx - sy;
        r_view.baked_offsets[3] = -sx;
        r_view.baked_offsets[4] =  sx;
        r_view.baked_offsets[5] = -sx + sy;
        r_view.baked_offsets[6] =  sy;
        r_view.baked_offsets[7] =  sx + sy;
    }
}

/**
 * @brief Returns a read-only pointer to `godot::Image` pixel bytes, using zero-copy `ptr()`
 *        when exposed or falling back to `r_fallback_storage = p_img->get_data()`.
 */
template <typename T_Img = godot::Image>
[[nodiscard]] inline const uint8_t *image_read_scoped_bytes(
    const godot::Ref<T_Img> &p_img,
    godot::PackedByteArray &r_fallback_storage
) {
    if (p_img.is_null() || p_img->is_empty()) {
        return nullptr;
    }
    if constexpr (requires(T_Img *img) { { img->ptr() } -> std::convertible_to<const uint8_t *>; }) {
        return p_img->ptr();
    } else {
        r_fallback_storage = p_img->get_data();
        return r_fallback_storage.ptr();
    }
}

/**
 * @brief Invokes `p_fn(uint8_t *dst_ptr, size_t byte_size)` against `godot::Image` pixel bytes,
 *        using zero-copy `ptrw()` when exposed or committing via `get_data()`/`set_data()`.
 */
template <typename Fn, typename T_Img = godot::Image>
inline void image_write_with_callback(
    const godot::Ref<T_Img> &p_img,
    Fn &&p_fn
) {
    if (p_img.is_null() || p_img->is_empty()) {
        return;
    }
    const size_t data_size = static_cast<size_t>(p_img->get_data_size());
    if (data_size == 0u) {
        return;
    }
    if constexpr (requires(T_Img *img) { { img->ptrw() } -> std::convertible_to<uint8_t *>; }) {
        uint8_t *dst = p_img->ptrw();
        if (dst) {
            p_fn(dst, data_size);
        }
    } else {
        godot::PackedByteArray data = p_img->get_data();
        if (!data.is_empty()) {
            p_fn(data.ptrw(), static_cast<size_t>(data.size()));
            p_img->set_data(
                p_img->get_width(),
                p_img->get_height(),
                p_img->has_mipmaps(),
                p_img->get_format(),
                data
            );
        }
    }
}

/**
 * @brief Reads a typed scalar/element from a 1D DOD view.
 */
template <typename T_Val, typename T_View>
#if defined(_MSC_VER)
    [[msvc::forceinline]]
#else
    [[gnu::always_inline]]
#endif
inline T_Val read_view_1d(const T_View &p_view, size_t p_index) noexcept {
    if constexpr (std::is_pointer_v<std::decay_t<decltype(p_view[p_index])>>) {
        return *reinterpret_cast<const T_Val *>(p_view[p_index]);
    } else if constexpr (requires { static_cast<T_Val>(p_view[p_index]); }) {
        return static_cast<T_Val>(p_view[p_index]);
    } else {
        return T_Val{};
    }
}

/**
 * @brief Writes a typed scalar/element into a 1D DOD view.
 */
template <typename T_View, typename T_Val>
#if defined(_MSC_VER)
    [[msvc::forceinline]]
#else
    [[gnu::always_inline]]
#endif
inline void write_view_1d(T_View &p_view, size_t p_index, T_Val p_val) noexcept {
    if constexpr (std::is_pointer_v<std::decay_t<decltype(p_view[p_index])>>) {
        *reinterpret_cast<T_Val *>(p_view[p_index]) = p_val;
    } else {
        p_view[p_index] = p_val;
    }
}

/**
 * @brief Reads a typed element from a 2D spatial DOD view.
 */
template <typename T_Val, typename T_View>
#if defined(_MSC_VER)
    [[msvc::forceinline]]
#else
    [[gnu::always_inline]]
#endif
inline T_Val read_view_2d(const T_View &p_view, int64_t p_x, int64_t p_y) noexcept {
    if constexpr (std::is_pointer_v<std::decay_t<decltype(p_view[p_x, p_y])>>) {
        return *reinterpret_cast<const T_Val *>(p_view[p_x, p_y]);
    } else if constexpr (requires { static_cast<T_Val>(p_view[p_x, p_y]); }) {
        return static_cast<T_Val>(p_view[p_x, p_y]);
    } else {
        return T_Val{};
    }
}

/**
 * @brief Writes a typed element into a 2D spatial DOD view.
 */
template <typename T_View, typename T_Val>
#if defined(_MSC_VER)
    [[msvc::forceinline]]
#else
    [[gnu::always_inline]]
#endif
inline void write_view_2d(T_View &p_view, int64_t p_x, int64_t p_y, T_Val p_val) noexcept {
    decltype(auto) target = p_view[p_x, p_y];
    if constexpr (std::is_pointer_v<std::decay_t<decltype(target)>>) {
        *reinterpret_cast<T_Val *>(target) = p_val;
    } else if constexpr (requires { target.store(p_val); }) {
        target.store(p_val);
    } else if constexpr (requires { target.write(); }) {
        static_cast<void>(target.write() = p_val);
    } else {
        static_cast<void>(target = p_val);
    }
}

} // namespace ideam::core::images::detail
