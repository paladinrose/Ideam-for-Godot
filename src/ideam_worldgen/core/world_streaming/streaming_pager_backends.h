#pragma once

/**
 * @file streaming_pager_backends.h
 * @brief Built-in pure C++26 `IStreamingPagerBackend` implementations (Disk, Procedural, MemoryCache).
 *
 * Compiled under `pure_core_env` with zero `godot_cpp` includes; thread-safe for off-thread
 * invocation by `StreamingAsyncPager`.
 */

#include "export.h"
#include "core/streaming/i_streaming_pager_backend.h"

#include <cstdint>
#include <fstream>
#include <functional>
#include <list>
#include <mutex>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace ideam::core {

/**
 * @brief Disk-backed persistent virtual-page store writing fixed-size blocks to a binary archive file.
 */
class IDEAM_WORLDGEN_API DiskStreamingPagerBackend final : public IStreamingPagerBackend {
private:
    struct PageKey {
        uint32_t channel_id = 0u;
        uint64_t cell_id    = 0ULL;
        uint32_t page_index = 0u;

        bool operator==(const PageKey& p_other) const noexcept = default;
    };

    struct PageKeyHash {
        [[nodiscard]] size_t operator()(const PageKey& p_k) const noexcept {
            size_t h = static_cast<size_t>(p_k.channel_id) * 0x9E3779B97F4A7C15ULL;
            h ^= static_cast<size_t>(p_k.cell_id) + 0x9E3779B97F4A7C15ULL + (h << 6u) + (h >> 2u);
            h ^= static_cast<size_t>(p_k.page_index) + 0x9E3779B97F4A7C15ULL + (h << 6u) + (h >> 2u);
            return h;
        }
    };

    struct DiskSlotRecord {
        uint64_t file_offset = 0ULL;
        uint32_t byte_size   = 0u;
    };

    std::string file_path_;
    uint32_t page_size_bytes_ = 65536u;
    uint64_t next_write_offset_ = 16ULL;
    bool initialized_ = false;
    mutable std::mutex io_mutex_;
    std::fstream stream_;
    std::unordered_map<PageKey, DiskSlotRecord, PageKeyHash> index_map_;

    bool _ensure_open_unlocked();

public:
    DiskStreamingPagerBackend(std::string p_file_path, uint32_t p_page_size_bytes = 65536u);
    ~DiskStreamingPagerBackend() override;

    [[nodiscard]] const char* get_backend_name() const noexcept override { return "DiskStreamingPagerBackend"; }
    [[nodiscard]] bool supports_persistence() const noexcept override { return true; }

    [[nodiscard]] bool load_page(
        uint32_t p_channel_id,
        uint64_t p_cell_id,
        uint32_t p_page_index,
        uint8_t p_tier,
        std::span<uint8_t> r_dst_bytes,
        uint32_t& r_bytes_written
    ) override;

    [[nodiscard]] bool save_page(
        uint32_t p_channel_id,
        uint64_t p_cell_id,
        uint32_t p_page_index,
        std::span<const uint8_t> p_src_bytes
    ) override;
};

/**
 * @brief Deterministic procedural page generator backed by `SeedStreamPOD` or an optional user callback.
 */
class IDEAM_WORLDGEN_API ProceduralStreamingPagerBackend final : public IStreamingPagerBackend {
public:
    using GeneratorFn = std::function<bool(
        uint32_t p_channel_id,
        uint64_t p_cell_id,
        uint32_t p_page_index,
        uint8_t p_tier,
        std::span<uint8_t> r_dst_bytes,
        uint32_t& r_bytes_written
    )>;

private:
    uint64_t master_seed_ = 1337ULL;
    GeneratorFn generator_fn_;

public:
    explicit ProceduralStreamingPagerBackend(uint64_t p_master_seed = 1337ULL, GeneratorFn p_generator = {});
    ~ProceduralStreamingPagerBackend() override = default;

    [[nodiscard]] const char* get_backend_name() const noexcept override { return "ProceduralStreamingPagerBackend"; }
    [[nodiscard]] bool supports_persistence() const noexcept override { return false; }

    [[nodiscard]] bool load_page(
        uint32_t p_channel_id,
        uint64_t p_cell_id,
        uint32_t p_page_index,
        uint8_t p_tier,
        std::span<uint8_t> r_dst_bytes,
        uint32_t& r_bytes_written
    ) override;
};

/**
 * @brief Thread-safe LRU-bounded in-RAM warm page cache backend with persistence semantics.
 */
class IDEAM_WORLDGEN_API MemoryCacheStreamingPagerBackend final : public IStreamingPagerBackend {
private:
    struct CacheKey {
        uint32_t channel_id = 0u;
        uint64_t cell_id    = 0ULL;
        uint32_t page_index = 0u;

        bool operator==(const CacheKey& p_other) const noexcept = default;
    };

    struct CacheKeyHash {
        [[nodiscard]] size_t operator()(const CacheKey& p_k) const noexcept {
            size_t h = static_cast<size_t>(p_k.channel_id) * 0x9E3779B97F4A7C15ULL;
            h ^= static_cast<size_t>(p_k.cell_id) + 0x9E3779B97F4A7C15ULL + (h << 6u) + (h >> 2u);
            h ^= static_cast<size_t>(p_k.page_index) + 0x9E3779B97F4A7C15ULL + (h << 6u) + (h >> 2u);
            return h;
        }
    };

    struct CacheEntry {
        std::vector<uint8_t> bytes;
        std::list<CacheKey>::iterator lru_it;
    };

    size_t max_cached_pages_ = 512u;
    mutable std::mutex cache_mutex_;
    std::list<CacheKey> lru_order_;
    std::unordered_map<CacheKey, CacheEntry, CacheKeyHash> entries_;

public:
    explicit MemoryCacheStreamingPagerBackend(size_t p_max_cached_pages = 512u);
    ~MemoryCacheStreamingPagerBackend() override = default;

    [[nodiscard]] const char* get_backend_name() const noexcept override { return "MemoryCacheStreamingPagerBackend"; }
    [[nodiscard]] bool supports_persistence() const noexcept override { return true; }

    [[nodiscard]] bool load_page(
        uint32_t p_channel_id,
        uint64_t p_cell_id,
        uint32_t p_page_index,
        uint8_t p_tier,
        std::span<uint8_t> r_dst_bytes,
        uint32_t& r_bytes_written
    ) override;

    [[nodiscard]] bool save_page(
        uint32_t p_channel_id,
        uint64_t p_cell_id,
        uint32_t p_page_index,
        std::span<const uint8_t> p_src_bytes
    ) override;
};

} // namespace ideam::core
