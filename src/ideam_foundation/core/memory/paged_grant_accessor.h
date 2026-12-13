#pragma once

/**
 * @file paged_grant_accessor.h
 * @brief Typed, null-safe accessor helpers for PAGED memory grants.
 *
 * @note For BufferLayoutType::PAGED, GrantPartPOD::raw_base_ptr points to the uint8_t**
 *       page table rather than a flat element array. Downstream packs must use
 *       make_paged_view() / try_read_paged_element() / try_write_paged_element() instead
 *       of casting GrantPartPOD::raw_base_ptr directly to T*.
 */

#include "memory_buffer_pod.h"
#include "memory_grant_pod.h"
#include "memory_manager_dod.h"
#include "views/paged_view.h"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace ideam::core {

/**
 * @brief Returns true if `p_part` references a live BufferLayoutType::PAGED buffer in `p_manager`.
 * @param p_part Grant part descriptor to inspect.
 * @param p_manager Owning MemoryManagerDOD instance.
 * @return true when the target buffer exists and uses BufferLayoutType::PAGED.
 */
[[nodiscard]] inline bool is_paged_grant_part(
    const GrantPartPOD& p_part,
    const MemoryManagerDOD& p_manager
) noexcept {
    if (p_part.buffer_id == INVALID_ID) {
        return false;
    }
    const MemoryBufferPOD* buf = p_manager.get_buffer(p_part.buffer_id);
    return buf != nullptr && buf->layout_type == BufferLayoutType::PAGED;
}

/**
 * @brief Derives a validated PagedView<T, Strategy> from an active MemoryGrantPOD part.
 * @tparam T Element type stored in the paged buffer.
 * @tparam Strategy Memory addressing strategy (defaults to FlatStrategy).
 * @param p_grant Active MemoryGrantPOD containing the paged buffer claim.
 * @param p_part_index Index into `p_grant.parts`.
 * @param p_manager Owning MemoryManagerDOD used to validate layout and page-size metadata.
 * @return A bound PagedView on success, or an invalid/default PagedView on mismatch.
 */
template <typename T, IsMemoryStrategy Strategy = FlatStrategy>
[[nodiscard]] inline PagedView<T, Strategy> make_paged_view(
    const MemoryGrantPOD& p_grant,
    uint32_t p_part_index,
    const MemoryManagerDOD& p_manager
) noexcept {
    PagedView<T, Strategy> view{};
    if (!p_grant.active || p_part_index >= p_grant.part_count) {
        return view;
    }

    const GrantPartPOD& part = p_grant.parts[p_part_index];
    const MemoryBufferPOD* buf = p_manager.get_buffer(part.buffer_id);
    if (!buf || buf->layout_type != BufferLayoutType::PAGED) {
        return view;
    }

    const uint32_t page_size = buf->extra.paged.page_size_bytes;
    if (page_size == 0 || !std::has_single_bit(page_size) || !buf->extra.paged.table_ptr) {
        return view;
    }

    view.grant = &p_grant;
    view.grant_part_index = p_part_index;
    view.page_table = buf->extra.paged.table_ptr;
    view.page_shift = static_cast<uint32_t>(std::countr_zero(page_size));
    view.page_mask = page_size - 1u;
    view.baked_buffer_version = part.buffer_version_at_issue;
    view.baked_manager_version = p_grant.global_manager_version_ptr
        ? static_cast<uint32_t>(*p_grant.global_manager_version_ptr)
        : 0u;
    return view;
}

/**
 * @brief Safely reads an element from a PagedView if the view is valid and the target virtual page is resident.
 * @tparam T Trivially-copyable or assignable element type.
 * @param p_view Bound PagedView to read from.
 * @param p_flat_index Flat element index within the paged buffer.
 * @param r_out Destination receiving the element copy on success.
 * @return true if the element's page is resident and copied into `r_out`, false otherwise.
 */
template <typename T>
[[nodiscard]] inline bool try_read_paged_element(
    const PagedView<T, FlatStrategy>& p_view,
    size_t p_flat_index,
    T& r_out
) noexcept {
    if (!p_view.is_valid()) {
        return false;
    }
    const T* elem = p_view.try_get(p_flat_index);
    if (!elem) {
        return false;
    }
    r_out = *elem;
    return true;
}

/**
 * @brief Safely writes an element into a PagedView if the view is valid and the target virtual page is resident.
 * @tparam T Element type.
 * @param p_view Bound PagedView to write into.
 * @param p_flat_index Flat element index within the paged buffer.
 * @param p_value Value to store into the resident page.
 * @return true if the element's page is resident and written, false otherwise.
 */
template <typename T>
[[nodiscard]] inline bool try_write_paged_element(
    const PagedView<T, FlatStrategy>& p_view,
    size_t p_flat_index,
    const T& p_value
) noexcept {
    if (!p_view.is_valid()) {
        return false;
    }
    T* elem = p_view.try_get(p_flat_index);
    if (!elem) {
        return false;
    }
    *elem = p_value;
    return true;
}

} // namespace ideam::core
