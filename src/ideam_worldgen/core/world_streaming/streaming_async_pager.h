#pragma once

/**
 * @file streaming_async_pager.h
 * @brief Dedicated background I/O worker thread executing `IStreamingPagerBackend` load/save jobs
 *        with off-thread staging buffers (Option A threading model).
 *
 * @note Compiled under `pure_core_env` with zero `godot_cpp` includes.
 */

#include "export.h"
#include "core/streaming/i_streaming_pager_backend.h"
#include "core/streaming/streaming_contract_types.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <span>
#include <thread>
#include <unordered_map>
#include <vector>

namespace ideam::core {

enum class StreamingPagerJobKind : uint8_t {
    LOAD = 0,
    SAVE = 1
};

/**
 * @brief Completed async pager job returned to the main thread for DOD `commit_page`/`evict_page`.
 */
struct CompletedPagerJob {
    StreamingRequestPOD request{};
    StreamingPagerJobKind kind     = StreamingPagerJobKind::LOAD;
    std::vector<uint8_t> payload_bytes;
    uint32_t bytes_transferred     = 0u;
    StreamingStatusCode status     = StreamingStatusCode::OK;
};

/**
 * @brief Dedicated worker thread executing page loads and dirty-page evictions off the main thread.
 */
class IDEAM_WORLDGEN_API StreamingAsyncPager {
private:
    struct PendingJob {
        StreamingRequestPOD request{};
        StreamingPagerJobKind kind = StreamingPagerJobKind::LOAD;
        uint32_t page_size_bytes   = 65536u;
        std::vector<uint8_t> payload_bytes;
    };

    size_t max_queue_depth_ = 256u;
    std::atomic<bool> running_{false};
    std::thread worker_;

    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::deque<PendingJob> pending_jobs_;
    std::vector<CompletedPagerJob> completed_jobs_;
    std::unordered_map<uint32_t, std::shared_ptr<IStreamingPagerBackend>> backends_;

    void _worker_loop();

public:
    explicit StreamingAsyncPager(size_t p_max_queue_depth = 256u);
    ~StreamingAsyncPager();

    StreamingAsyncPager(const StreamingAsyncPager&) = delete;
    StreamingAsyncPager& operator=(const StreamingAsyncPager&) = delete;

    /** @brief Starts the dedicated background I/O worker thread (no-op if already running). */
    void start();

    /** @brief Drains/stops the background I/O worker thread and joins it safely. */
    void stop();

    /** @brief Returns true when the worker thread is active. */
    [[nodiscard]] bool is_running() const noexcept { return running_.load(std::memory_order_acquire); }

    /** @brief Associates a thread-safe `IStreamingPagerBackend` with `p_channel_id`. */
    void attach_backend(uint32_t p_channel_id, std::shared_ptr<IStreamingPagerBackend> p_backend);

    /** @brief Detaches any pager backend registered for `p_channel_id`. */
    void detach_backend(uint32_t p_channel_id);

    /** @brief Submits an asynchronous page load job for `p_request`. */
    bool submit_load_job(const StreamingRequestPOD& p_request, uint32_t p_page_size_bytes);

    /** @brief Submits an asynchronous dirty-page save job for `p_request` with staged bytes. */
    bool submit_save_job(const StreamingRequestPOD& p_request, std::span<const uint8_t> p_dirty_bytes);

    /** @brief Moves all completed jobs to `r_out` for main-thread `commit_page`/`evict_page`. */
    void drain_completed_jobs(std::vector<CompletedPagerJob>& r_out);

    /** @brief Returns the number of queued I/O jobs awaiting execution. */
    [[nodiscard]] size_t get_pending_job_count() const;
};

} // namespace ideam::core
