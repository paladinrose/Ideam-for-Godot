#pragma once

/**
 * @file i_streaming_pager_backend.h
 * @brief Abstract cross-DLL interface for virtual-page backing stores (disk, procedural, in-RAM).
 *
 * @note Methods on `IStreamingPagerBackend` are invoked from the dedicated async I/O worker
 *       thread. Implementations MUST be thread-safe and MUST NEVER touch the Godot SceneTree.
 */

#include "streaming_contract_types.h"

#include <cstdint>
#include <span>

namespace ideam::core {

/**
 * @brief Backing-store interface used to populate and persist PAGED streaming buffers off-thread.
 */
class IStreamingPagerBackend {
public:
    virtual ~IStreamingPagerBackend() = default;

    /**
     * @brief Returns a human-readable static backend identifier for diagnostics and telemetry.
     */
    [[nodiscard]] virtual const char* get_backend_name() const noexcept = 0;

    /**
     * @brief Returns true if this backend persists dirty pages on eviction/flush (`save_page`).
     */
    [[nodiscard]] virtual bool supports_persistence() const noexcept = 0;

    /**
     * @brief Populates `r_dst_bytes` for a virtual page from backing storage or procedural seed.
     * @param p_channel_id Channel owning the page.
     * @param p_cell_id Logical cell key associated with the page.
     * @param p_page_index Virtual page index within the channel's PAGED buffer.
     * @param p_tier Target detail tier requested by the kernel.
     * @param r_dst_bytes Destination byte span (sized to `page_size_bytes`).
     * @param r_bytes_written Receives the number of meaningful bytes written into `r_dst_bytes`.
     * @return true on success, false if load failed or cell data could not be produced.
     */
    [[nodiscard]] virtual bool load_page(
        uint32_t p_channel_id,
        uint64_t p_cell_id,
        uint32_t p_page_index,
        uint8_t p_tier,
        std::span<uint8_t> r_dst_bytes,
        uint32_t& r_bytes_written
    ) = 0;

    /**
     * @brief Persists dirty page bytes back to backing storage on eviction or explicit flush.
     * @param p_channel_id Channel owning the page.
     * @param p_cell_id Logical cell key associated with the page.
     * @param p_page_index Virtual page index within the channel's PAGED buffer.
     * @param p_src_bytes Read-only byte span of the dirty page contents.
     * @return true on success, false if unsupported or write failed.
     */
    [[nodiscard]] virtual bool save_page(
        uint32_t p_channel_id,
        uint64_t p_cell_id,
        uint32_t p_page_index,
        std::span<const uint8_t> p_src_bytes
    ) {
        (void)p_channel_id;
        (void)p_cell_id;
        (void)p_page_index;
        (void)p_src_bytes;
        return false;
    }
};

} // namespace ideam::core
