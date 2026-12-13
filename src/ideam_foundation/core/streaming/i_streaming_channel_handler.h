#pragma once

/**
 * @file i_streaming_channel_handler.h
 * @brief Abstract cross-DLL interface for domain-specific streaming channel handlers.
 *
 * @note Implementations may live in sibling Tier 2 packs (`ideam_worldgen`, `ideam_runtime_sim`,
 *       `ideam_presentation`) and register themselves via `ToolRegistry` service hooks using
 *       the `STREAMING_HANDLER_SERVICE_PREFIX` convention.
 */

#include "streaming_contract_types.h"

#include <cstdint>
#include <span>
#include <vector>

namespace ideam::core {

class MemoryManagerDOD;

/**
 * @brief Domain-specific consumer of streaming kernel requests for a registered channel type.
 */
class IStreamingChannelHandler {
public:
    virtual ~IStreamingChannelHandler() = default;

    /**
     * @brief Returns the 32-bit FNV-1a hash identifying the channel type handled by this instance.
     */
    [[nodiscard]] virtual uint32_t get_channel_type_hash() const noexcept = 0;

    /**
     * @brief Returns a human-readable static handler identifier for diagnostics and tooling.
     */
    [[nodiscard]] virtual const char* get_handler_name() const noexcept = 0;

    /**
     * @brief Called when the streaming kernel attaches a channel matching this handler's type hash.
     * @param p_desc Channel descriptor snapshot.
     * @param p_memory Owning DOD memory manager for buffer/page allocation.
     */
    virtual void on_channel_attached(const StreamingChannelDescPOD& p_desc, MemoryManagerDOD& p_memory) = 0;

    /**
     * @brief Called when a previously attached channel is detached or destroyed.
     * @param p_channel_id Detached channel identifier.
     */
    virtual void on_channel_detached(uint32_t p_channel_id) = 0;

    /**
     * @brief Executes a batch of kernel requests for `p_channel_id` and emits completions.
     * @param p_channel_id Target channel identifier.
     * @param p_requests Read-only span of requests for this tick.
     * @param r_completions Output vector to append completion receipts to.
     * @param p_memory Owning DOD memory manager.
     */
    virtual void process_requests(
        uint32_t p_channel_id,
        std::span<const StreamingRequestPOD> p_requests,
        std::vector<StreamingCompletionPOD>& r_completions,
        MemoryManagerDOD& p_memory
    ) = 0;

    /**
     * @brief Optional per-frame synchronization hook invoked on the main thread after requests.
     * @param p_channel_id Target channel identifier.
     * @param p_memory Owning DOD memory manager.
     */
    virtual void on_frame_render_sync(uint32_t p_channel_id, MemoryManagerDOD& p_memory) {
        (void)p_channel_id;
        (void)p_memory;
    }
};

} // namespace ideam::core
