#include "core/world_streaming/streaming_pager_backends.h"

#include "core/utilities/seed_stream.h"

#include <algorithm>
#include <cstring>

namespace ideam::core {

// ============================================================================
// DiskStreamingPagerBackend
// ============================================================================

DiskStreamingPagerBackend::DiskStreamingPagerBackend(std::string p_file_path, uint32_t p_page_size_bytes)
    : file_path_(std::move(p_file_path))
    , page_size_bytes_(std::max<uint32_t>(4096u, p_page_size_bytes)) {
}

DiskStreamingPagerBackend::~DiskStreamingPagerBackend() {
    std::lock_guard<std::mutex> lock(io_mutex_);
    if (stream_.is_open()) {
        stream_.flush();
        stream_.close();
    }
}

bool DiskStreamingPagerBackend::_ensure_open_unlocked() {
    if (initialized_ && stream_.is_open()) {
        return true;
    }
    if (file_path_.empty()) {
        return false;
    }

    stream_.open(file_path_, std::ios::in | std::ios::out | std::ios::binary);
    if (!stream_.is_open()) {
        std::ofstream creator(file_path_, std::ios::out | std::ios::binary | std::ios::trunc);
        if (!creator.is_open()) {
            return false;
        }
        const char header[16] = {'I', 'D', 'M', 'P', 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
        creator.write(header, sizeof(header));
        creator.flush();
        creator.close();

        stream_.open(file_path_, std::ios::in | std::ios::out | std::ios::binary);
        if (!stream_.is_open()) {
            return false;
        }
        next_write_offset_ = 16ULL;
    } else {
        stream_.seekg(0, std::ios::end);
        const std::streampos end_pos = stream_.tellg();
        next_write_offset_ = (end_pos > 16) ? static_cast<uint64_t>(end_pos) : 16ULL;
    }

    initialized_ = true;
    return true;
}

bool DiskStreamingPagerBackend::load_page(
    uint32_t p_channel_id,
    uint64_t p_cell_id,
    uint32_t p_page_index,
    uint8_t p_tier,
    std::span<uint8_t> r_dst_bytes,
    uint32_t& r_bytes_written
) {
    (void)p_tier;
    r_bytes_written = 0u;
    if (r_dst_bytes.empty()) {
        return false;
    }

    std::lock_guard<std::mutex> lock(io_mutex_);
    if (!_ensure_open_unlocked()) {
        std::fill(r_dst_bytes.begin(), r_dst_bytes.end(), 0u);
        return false;
    }

    const PageKey key{p_channel_id, p_cell_id, p_page_index};
    auto it = index_map_.find(key);
    if (it == index_map_.end()) {
        // Unpersisted page: return zero-initialized blank page cleanly
        std::fill(r_dst_bytes.begin(), r_dst_bytes.end(), 0u);
        r_bytes_written = static_cast<uint32_t>(r_dst_bytes.size());
        return true;
    }

    const uint32_t to_read = static_cast<uint32_t>(std::min<size_t>(r_dst_bytes.size(), it->second.byte_size));
    stream_.clear();
    stream_.seekg(static_cast<std::streamoff>(it->second.file_offset), std::ios::beg);
    stream_.read(reinterpret_cast<char*>(r_dst_bytes.data()), static_cast<std::streamsize>(to_read));
    if (!stream_) {
        stream_.clear();
        return false;
    }
    if (to_read < r_dst_bytes.size()) {
        std::fill(r_dst_bytes.begin() + static_cast<std::ptrdiff_t>(to_read), r_dst_bytes.end(), 0u);
    }
    r_bytes_written = to_read;
    return true;
}

bool DiskStreamingPagerBackend::save_page(
    uint32_t p_channel_id,
    uint64_t p_cell_id,
    uint32_t p_page_index,
    std::span<const uint8_t> p_src_bytes
) {
    if (p_src_bytes.empty()) {
        return false;
    }

    std::lock_guard<std::mutex> lock(io_mutex_);
    if (!_ensure_open_unlocked()) {
        return false;
    }

    const PageKey key{p_channel_id, p_cell_id, p_page_index};
    auto it = index_map_.find(key);
    uint64_t write_off = next_write_offset_;
    if (it != index_map_.end() && it->second.byte_size >= p_src_bytes.size()) {
        write_off = it->second.file_offset;
    } else {
        const uint64_t aligned_block = std::max<uint64_t>(page_size_bytes_, p_src_bytes.size());
        next_write_offset_ += aligned_block;
    }

    stream_.clear();
    stream_.seekp(static_cast<std::streamoff>(write_off), std::ios::beg);
    stream_.write(reinterpret_cast<const char*>(p_src_bytes.data()), static_cast<std::streamsize>(p_src_bytes.size()));
    stream_.flush();
    if (!stream_) {
        stream_.clear();
        return false;
    }

    index_map_[key] = DiskSlotRecord{write_off, static_cast<uint32_t>(p_src_bytes.size())};
    return true;
}

// ============================================================================
// ProceduralStreamingPagerBackend
// ============================================================================

ProceduralStreamingPagerBackend::ProceduralStreamingPagerBackend(uint64_t p_master_seed, GeneratorFn p_generator)
    : master_seed_(p_master_seed)
    , generator_fn_(std::move(p_generator)) {
}

bool ProceduralStreamingPagerBackend::load_page(
    uint32_t p_channel_id,
    uint64_t p_cell_id,
    uint32_t p_page_index,
    uint8_t p_tier,
    std::span<uint8_t> r_dst_bytes,
    uint32_t& r_bytes_written
) {
    r_bytes_written = 0u;
    if (r_dst_bytes.empty()) {
        return false;
    }

    if (generator_fn_) {
        return generator_fn_(p_channel_id, p_cell_id, p_page_index, p_tier, r_dst_bytes, r_bytes_written);
    }

    const uint64_t salt = (static_cast<uint64_t>(p_channel_id) << 40u) ^
                          (static_cast<uint64_t>(p_page_index) << 8u) ^
                          static_cast<uint64_t>(p_tier);
    SeedStreamPOD stream = SeedStreamPOD(master_seed_ ^ p_cell_id).fork(salt);

    size_t offset = 0u;
    while (offset + sizeof(uint64_t) <= r_dst_bytes.size()) {
        const uint64_t word = stream.next_u64();
        std::memcpy(r_dst_bytes.data() + offset, &word, sizeof(uint64_t));
        offset += sizeof(uint64_t);
    }
    if (offset < r_dst_bytes.size()) {
        const uint64_t tail = stream.next_u64();
        std::memcpy(r_dst_bytes.data() + offset, &tail, r_dst_bytes.size() - offset);
    }

    r_bytes_written = static_cast<uint32_t>(r_dst_bytes.size());
    return true;
}

// ============================================================================
// MemoryCacheStreamingPagerBackend
// ============================================================================

MemoryCacheStreamingPagerBackend::MemoryCacheStreamingPagerBackend(size_t p_max_cached_pages)
    : max_cached_pages_(std::max<size_t>(1u, p_max_cached_pages)) {
}

bool MemoryCacheStreamingPagerBackend::load_page(
    uint32_t p_channel_id,
    uint64_t p_cell_id,
    uint32_t p_page_index,
    uint8_t p_tier,
    std::span<uint8_t> r_dst_bytes,
    uint32_t& r_bytes_written
) {
    (void)p_tier;
    r_bytes_written = 0u;
    if (r_dst_bytes.empty()) {
        return false;
    }

    std::lock_guard<std::mutex> lock(cache_mutex_);
    const CacheKey key{p_channel_id, p_cell_id, p_page_index};
    auto it = entries_.find(key);
    if (it == entries_.end()) {
        std::fill(r_dst_bytes.begin(), r_dst_bytes.end(), 0u);
        r_bytes_written = static_cast<uint32_t>(r_dst_bytes.size());
        return true;
    }

    lru_order_.splice(lru_order_.begin(), lru_order_, it->second.lru_it);
    const size_t copy_len = std::min(r_dst_bytes.size(), it->second.bytes.size());
    if (copy_len > 0u) {
        std::memcpy(r_dst_bytes.data(), it->second.bytes.data(), copy_len);
    }
    if (copy_len < r_dst_bytes.size()) {
        std::fill(r_dst_bytes.begin() + static_cast<std::ptrdiff_t>(copy_len), r_dst_bytes.end(), 0u);
    }
    r_bytes_written = static_cast<uint32_t>(copy_len);
    return true;
}

bool MemoryCacheStreamingPagerBackend::save_page(
    uint32_t p_channel_id,
    uint64_t p_cell_id,
    uint32_t p_page_index,
    std::span<const uint8_t> p_src_bytes
) {
    if (p_src_bytes.empty()) {
        return false;
    }

    std::lock_guard<std::mutex> lock(cache_mutex_);
    const CacheKey key{p_channel_id, p_cell_id, p_page_index};
    auto it = entries_.find(key);
    if (it != entries_.end()) {
        it->second.bytes.assign(p_src_bytes.begin(), p_src_bytes.end());
        lru_order_.splice(lru_order_.begin(), lru_order_, it->second.lru_it);
        return true;
    }

    if (entries_.size() >= max_cached_pages_ && !lru_order_.empty()) {
        const CacheKey victim = lru_order_.back();
        lru_order_.pop_back();
        entries_.erase(victim);
    }

    lru_order_.push_front(key);
    CacheEntry entry;
    entry.bytes.assign(p_src_bytes.begin(), p_src_bytes.end());
    entry.lru_it = lru_order_.begin();
    entries_.emplace(key, std::move(entry));
    return true;
}

} // namespace ideam::core
