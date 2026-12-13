#include "core/world_streaming/streaming_async_pager.h"

#include <algorithm>
#include <utility>

namespace ideam::core {

StreamingAsyncPager::StreamingAsyncPager(size_t p_max_queue_depth)
    : max_queue_depth_(std::max<size_t>(16u, p_max_queue_depth)) {
}

StreamingAsyncPager::~StreamingAsyncPager() {
    stop();
}

void StreamingAsyncPager::start() {
    bool expected = false;
    if (!running_.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
        return;
    }
    worker_ = std::thread(&StreamingAsyncPager::_worker_loop, this);
}

void StreamingAsyncPager::stop() {
    bool expected = true;
    if (!running_.compare_exchange_strong(expected, false, std::memory_order_acq_rel)) {
        return;
    }
    cv_.notify_all();
    if (worker_.joinable()) {
        worker_.join();
    }
}

void StreamingAsyncPager::attach_backend(uint32_t p_channel_id, std::shared_ptr<IStreamingPagerBackend> p_backend) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (p_backend) {
        backends_[p_channel_id] = std::move(p_backend);
    } else {
        backends_.erase(p_channel_id);
    }
}

void StreamingAsyncPager::detach_backend(uint32_t p_channel_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    backends_.erase(p_channel_id);
}

bool StreamingAsyncPager::submit_load_job(const StreamingRequestPOD& p_request, uint32_t p_page_size_bytes) {
    if (!running_.load(std::memory_order_acquire)) {
        start();
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (pending_jobs_.size() >= max_queue_depth_) {
        return false;
    }
    PendingJob job{};
    job.request = p_request;
    job.kind = StreamingPagerJobKind::LOAD;
    job.page_size_bytes = std::max<uint32_t>(4096u, p_page_size_bytes);
    pending_jobs_.push_back(std::move(job));
    cv_.notify_one();
    return true;
}

bool StreamingAsyncPager::submit_save_job(const StreamingRequestPOD& p_request, std::span<const uint8_t> p_dirty_bytes) {
    if (!running_.load(std::memory_order_acquire)) {
        start();
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (pending_jobs_.size() >= max_queue_depth_) {
        return false;
    }
    PendingJob job{};
    job.request = p_request;
    job.kind = StreamingPagerJobKind::SAVE;
    job.page_size_bytes = static_cast<uint32_t>(p_dirty_bytes.size());
    job.payload_bytes.assign(p_dirty_bytes.begin(), p_dirty_bytes.end());
    pending_jobs_.push_back(std::move(job));
    cv_.notify_one();
    return true;
}

void StreamingAsyncPager::drain_completed_jobs(std::vector<CompletedPagerJob>& r_out) {
    r_out.clear();
    std::lock_guard<std::mutex> lock(mutex_);
    if (!completed_jobs_.empty()) {
        r_out.swap(completed_jobs_);
    }
}

size_t StreamingAsyncPager::get_pending_job_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return pending_jobs_.size();
}

void StreamingAsyncPager::_worker_loop() {
    while (true) {
        PendingJob job{};
        std::shared_ptr<IStreamingPagerBackend> backend;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [this]() {
                return !pending_jobs_.empty() || !running_.load(std::memory_order_acquire);
            });

            if (!running_.load(std::memory_order_acquire) && pending_jobs_.empty()) {
                break;
            }

            job = std::move(pending_jobs_.front());
            pending_jobs_.pop_front();

            auto it = backends_.find(job.request.channel_id);
            if (it != backends_.end()) {
                backend = it->second;
            }
        }

        CompletedPagerJob done{};
        done.request = job.request;
        done.kind = job.kind;

        if (!backend) {
            if (job.kind == StreamingPagerJobKind::LOAD) {
                done.payload_bytes.assign(job.page_size_bytes, 0u);
                done.bytes_transferred = job.page_size_bytes;
                done.status = StreamingStatusCode::OK;
            } else {
                done.bytes_transferred = static_cast<uint32_t>(job.payload_bytes.size());
                done.status = StreamingStatusCode::OK;
            }
        } else if (job.kind == StreamingPagerJobKind::LOAD) {
            done.payload_bytes.resize(job.page_size_bytes, 0u);
            uint32_t written = 0u;
            const bool ok = backend->load_page(
                job.request.channel_id,
                job.request.cell_id,
                job.request.page_or_tile_index,
                job.request.to_tier,
                std::span<uint8_t>(done.payload_bytes),
                written
            );
            done.bytes_transferred = written;
            done.status = ok ? StreamingStatusCode::OK : StreamingStatusCode::FAILED;
        } else {
            const bool ok = backend->supports_persistence()
                ? backend->save_page(
                    job.request.channel_id,
                    job.request.cell_id,
                    job.request.page_or_tile_index,
                    std::span<const uint8_t>(job.payload_bytes)
                )
                : true;
            done.bytes_transferred = static_cast<uint32_t>(job.payload_bytes.size());
            done.status = ok ? StreamingStatusCode::OK : StreamingStatusCode::FAILED;
        }

        {
            std::lock_guard<std::mutex> lock(mutex_);
            completed_jobs_.push_back(std::move(done));
        }
    }
}

} // namespace ideam::core
