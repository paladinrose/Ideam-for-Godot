#pragma once

#include "export.h"
#include "core/memory/hardware_memory_profile.h"
#include "memory_buffer_pod.h"
#include "memory_grant_pod.h"
#include "memory_buffer_selection_pod.h"
#include "core/utilities/bitset_collision.h"

#include <godot_cpp/classes/rendering_device.hpp>
#include <vector>
#include <shared_mutex>
#include <mutex>
#include <atomic>
#include <span>
#include <concepts>
#include <new>

namespace ideam::core {

/**
 * FreeBlock
 * Represents a contiguous reclaimed slice inside the Master Block.
 * Kept sorted by offset and coalesced on every free/shrink so L1 scans run in nanoseconds.
 */
struct FreeBlock {
    size_t offset = 0; // Byte offset from master_block_ptr
    size_t size   = 0; // Byte length of the free slice
};

/**
 * GpuSyncCommand
 * Internal POD for the System Command Ring.
 */
struct GpuSyncCommand {
    uint32_t buffer_id;
    size_t offset;
    size_t size;
};

// C++20 Concept: Enforces that the passed type is exactly one of our secured Grant footprints.
template <typename T>
concept IsMemoryGrant = std::is_same_v<T, MemoryGrantPOD> || std::is_same_v<T, MemoryGrantHeavyPOD>;

/**
 * MemoryManagerDOD
 * Centralized authority for POD memory and GPU synchronization.
 * Manages a single contiguous block (The Master Block) with a Free-Block Sub-Allocator
 * and provides safe, versioned access to slices (MemoryBufferPOD).
 */
class IDEAM_FOUNDATION_API MemoryManagerDOD {
private:
    // --- Master Allocation ---
    uint8_t* master_block_ptr = nullptr;
    size_t master_capacity = 0;
    size_t master_used = 0;

    // --- Free-Block Sub-Allocator ---
    std::vector<FreeBlock> free_blocks; // Strictly sorted by offset; coalesced on every free
    uint64_t rebase_count = 0;
    float active_scale_factor = 1.0f;
    float headroom_ratio = 0.20f;       // Default 20% slack headroom for O(1) localized relocations

    // --- Transient Arena (Workspace Memory) ---
    uint8_t* transient_block_ptr = nullptr;
    size_t transient_capacity = 0;
    
    // Lock-free bump allocator offset. 
    // Atomic so multiple Tasks in a Wave can grab workspace simultaneously.
    std::atomic<size_t> transient_used{0};

    // --- Versioning ---
    // Incremented on every rebase/reallocation to invalidate pointers globally.
    uint64_t global_version = 0;

    // --- The "State Tables" (Data-Oriented Tables) ---
    // Flat vectors pre-reserved to prevent dynamic reallocation and pointer invalidation.
    std::vector<MemoryBufferPOD> buffers;
    std::vector<godot::RID> buffer_gpu_rids;
    std::vector<uint8_t> buffer_dirty_flags; // Bit 0: CPU Dirty, Bit 1: GPU Dirty
    std::vector<BufferScalingPolicy> buffer_scaling_policies; // Parallel smart-scaling metadata

    static constexpr size_t INVALID_PAGE_OFFSET = ~static_cast<size_t>(0);

    struct PagedBufferState {
        std::vector<size_t> page_offsets;      // Master-block byte offset per virtual page, or INVALID_PAGE_OFFSET if uncommitted
        std::vector<uint16_t> pin_counts;      // Per-page pin reference count (pinned pages cannot be evicted)
        std::vector<uint8_t> dirty_flags;      // Per-page dirty flag (1 = dirty, 0 = clean)
        std::vector<size_t> free_page_offsets; // Reusable physical page-frame offsets belonging to this buffer's pool
        uint32_t max_resident_pages = 0;       // 0 = unbounded
        uint32_t resident_count     = 0;
        uint64_t commit_count       = 0;
        uint64_t evict_count        = 0;
        bool configured             = false;
    };
    std::vector<PagedBufferState> paged_states;

    // Sparse Array Map: O(1) Cache-Friendly lookups. Index == buffer_id, Value == internal vector index.
    std::vector<uint32_t> id_to_index;

    // --- Shadow Buffer Mapping ---
    // Sparse Array Map: Index == Data Buffer ID, Value == Metadata Shadow Buffer ID
    std::vector<uint32_t> data_to_shadow_map;

    // --- Concurrency Tracking ---
    // Tracks active writers via bitset collision to prevent data races.
    std::vector<std::vector<uint64_t>> active_write_masks;
    
    // Tracks active availability (Anti-Grant). 1 = Unclaimed, 0 = Claimed.
    std::vector<std::vector<uint64_t>> global_unclaimed_masks;

    // --- Internal System Buffers ---
    uint32_t system_command_ring_id = 0xFFFFFFFF;

    // --- Hardware Profile ---
    HardwareMemoryProfilePOD hardware_profile_{};

    // --- Godot Integration ---
    godot::RenderingDevice* rd = nullptr;
    
    // --- Thread Safety ---
    // C++17 Read-Write Lock to allow extreme parallel read throughput on worker threads.
    mutable std::shared_mutex manager_rw_lock;
    // Fine-grained spinlock specifically for the GPU synchronization ring buffer.
    std::mutex command_ring_mutex;

    // Internal Helpers
    MemoryManagerDOD(const HardwareMemoryProfilePOD& p_profile, godot::RenderingDevice* p_rd);
    void _rebase_master_block_unlocked(size_t p_new_capacity);
    void _reallocate_master_block_exact_unlocked(size_t p_new_capacity);
    void _insert_free_block_unlocked(size_t p_offset, size_t p_size);
    bool _try_allocate_from_free_blocks_unlocked(size_t p_size_bytes, uint32_t p_alignment, size_t& r_out_offset);
    bool _try_allocate_slice_no_rebase_unlocked(size_t p_size_bytes, uint32_t p_alignment, size_t& r_out_offset);
    bool _allocate_paged_frame_unlocked(uint32_t p_buf_idx, uint32_t p_page_size, uint32_t p_alignment, size_t& r_out_offset);
    bool _free_buffer_unlocked(uint32_t p_id);
    bool _resize_buffer_unlocked(uint32_t p_id, size_t p_new_size_bytes);
    size_t _compact_step_unlocked(size_t p_max_bytes_budget);
    void _update_buffer_pointers();
    void _sync_buffer_to_vram(uint32_t p_index);
    void _initialize_system_buffers();
    void _resolve_selection_pointers(uint32_t p_data_buffer_id, MemoryBufferSelectionPOD& r_selection);
    [[nodiscard]] size_t _get_ring_available_read_bytes_unlocked(const MemoryBufferPOD& p_buf) const noexcept;
    bool _ring_push_unlocked_rw(uint32_t p_id, const void* p_data, size_t p_size);
    bool _ring_pop_unlocked_rw(uint32_t p_id, void* r_dest, size_t p_size);
    
    /**
     * _check_and_apply_selection_to_mask
     * Performs lock-free intersection checks for WRITE access and atomically updates 
     * both the active_write_mask and the global_unclaimed_mask.
     * @return true if a collision was detected (for p_add = true), false otherwise.
     */
    bool _check_and_apply_selection_to_mask(uint32_t p_buffer_id, const MemoryBufferSelectionPOD& p_selection, bool p_add);

    /**
     * _bake_grant_core
     * The internal DOD pointer resolution logic. Decoupled from the template to prevent header bloat.
     */
    bool _bake_grant_core(GrantPartPOD* r_parts, uint32_t max_parts, uint32_t& r_part_count, uint64_t& r_uniform_handle, std::span<const GrantPartPOD> p_requirements, bool p_needs_gpu);

    /**
     * _release_grant_core
     * Internal DOD release logic.
     */
    void _release_grant_core(GrantPartPOD* p_parts, uint32_t p_part_count, uint64_t& r_uniform_handle);

public:
    MemoryManagerDOD(size_t p_initial_capacity, size_t p_initial_transient = 0);
    explicit MemoryManagerDOD(const HardwareArenaOverrides &p_overrides, godot::RenderingDevice *p_rd = nullptr);
    [[nodiscard]] const HardwareMemoryProfilePOD &get_hardware_profile() const noexcept { return hardware_profile_; }
    ~MemoryManagerDOD();

    void set_rendering_device(godot::RenderingDevice* p_rd) { rd = p_rd; }

    // --- Buffer Lifecycle ---
    uint32_t create_buffer(BufferLayoutType p_layout, size_t p_size_bytes, uint32_t p_alignment = 64);
    uint32_t create_shadowed_buffer(BufferLayoutType p_layout, size_t p_size_bytes, int64_t p_max_elements, SelectionMode p_selection_mode);
    bool free_buffer(uint32_t p_id);
    bool resize_buffer(uint32_t p_id, size_t p_new_size_bytes);
    void configure_buffer_columns(uint32_t p_id, const std::vector<ColumnMetadata>& p_columns);
    void configure_tiled_soa(uint32_t p_id, uint32_t p_elements_per_tile);

    /**
     * @brief Configures a buffer as a SPARSE_SET with an explicit entity-ID universe size.
     * @param p_id Target buffer ID.
     * @param p_sparse_universe_size Number of entity IDs in the sparse lookup table.
     */
    void configure_sparse_set(uint32_t p_id, uint32_t p_sparse_universe_size);

    /**
     * @brief Configures a buffer as PAGED with optional sparse virtual-page backing.
     * @param p_id Target buffer ID.
     * @param p_page_size_bytes Power-of-two page size in bytes.
     * @param p_virtual_page_count Total virtual page count (0 derives from initial capacity).
     * @param p_commit_all When true, commits all initial pages immediately (legacy behavior);
     *                     when false, places pre-allocated frames into the buffer's free-page pool.
     */
    void configure_paged(uint32_t p_id, uint32_t p_page_size_bytes, uint32_t p_virtual_page_count = 0, bool p_commit_all = true);
    bool expand_paged_buffer(uint32_t p_id, size_t p_new_size_bytes);

    /**
     * @brief Sets the maximum number of resident physical pages allowed for a PAGED buffer (0 = unbounded).
     * @param p_id Target PAGED buffer ID.
     * @param p_max_resident_pages Resident page cap.
     */
    void configure_paged_pool(uint32_t p_id, uint32_t p_max_resident_pages);

    /**
     * @brief Commits a physical page frame for virtual page `p_page_index` (no-op if already resident).
     * @param p_id Target PAGED buffer ID.
     * @param p_page_index Virtual page index.
     * @param p_zero_init Whether to zero-initialize newly committed frames.
     * @return Host pointer to the committed page, or nullptr on failure/pool-exhaustion.
     */
    [[nodiscard]] uint8_t* commit_page(uint32_t p_id, uint32_t p_page_index, bool p_zero_init = true);

    /**
     * @brief Evicts a resident virtual page, returning its physical frame to the pool or free-block list.
     * @param p_id Target PAGED buffer ID.
     * @param p_page_index Virtual page index.
     * @param p_allow_dirty When false, refuses to evict pages marked dirty.
     * @return true if the page was evicted, false if not resident, pinned, or dirty without override.
     */
    bool evict_page(uint32_t p_id, uint32_t p_page_index, bool p_allow_dirty = false);

    /**
     * @brief Increments the pin reference count on a resident page so it cannot be evicted.
     */
    bool pin_page(uint32_t p_id, uint32_t p_page_index);

    /**
     * @brief Decrements the pin reference count on a page.
     */
    bool unpin_page(uint32_t p_id, uint32_t p_page_index);

    /**
     * @brief Marks or clears the dirty flag for a virtual page.
     */
    void mark_page_dirty(uint32_t p_id, uint32_t p_page_index, bool p_dirty = true);

    /**
     * @brief Returns true if the virtual page is marked dirty.
     */
    [[nodiscard]] bool is_page_dirty(uint32_t p_id, uint32_t p_page_index) const;

    /**
     * @brief Returns true if the virtual page currently has a committed physical frame.
     */
    [[nodiscard]] bool is_page_resident(uint32_t p_id, uint32_t p_page_index) const;

    /**
     * @brief Returns the host pointer to a resident virtual page, or nullptr if uncommitted.
     */
    [[nodiscard]] uint8_t* get_page_ptr(uint32_t p_id, uint32_t p_page_index) const;

    /**
     * @brief Returns the number of currently resident physical pages in a PAGED buffer.
     */
    [[nodiscard]] uint32_t get_paged_resident_page_count(uint32_t p_id) const;

    /**
     * @brief Collects indices of all currently dirty virtual pages in a PAGED buffer.
     */
    void get_paged_dirty_pages(uint32_t p_id, std::vector<uint32_t>& r_out_pages) const;

    /**
     * @brief Returns a residency, pin, dirty, and pool telemetry snapshot for a PAGED buffer.
     */
    [[nodiscard]] PagedBufferStats get_paged_stats(uint32_t p_id) const;

    // --- Incremental Compaction & Adaptive Memory-Budget Scaling ---
    /**
     * compact_step
     * Slides 1+ movable buffers toward lower offsets up to p_max_bytes_budget per frame
     * using std::memmove, updating only moved buffers' version counters (no global rebase).
     * @return Total bytes moved during this step.
     */
    size_t compact_step(size_t p_max_bytes_budget);

    /**
     * shrink_master_block_to_fit
     * Compacts live buffers toward offset 0 and reallocates the Master Block down to
     * master_used * (1 + headroom_ratio), returning freed physical RAM to the OS/VR runtime.
     */
    bool shrink_master_block_to_fit(float p_headroom_ratio = -1.0f);

    void set_headroom_ratio(float p_ratio) noexcept {
        headroom_ratio = (p_ratio < 0.0f) ? 0.0f : (p_ratio > 1.0f ? 1.0f : p_ratio);
    }
    [[nodiscard]] float get_headroom_ratio() const noexcept { return headroom_ratio; }
    [[nodiscard]] float get_active_scale_factor() const noexcept { return active_scale_factor; }

    void configure_buffer_scaling(uint32_t p_id, const BufferScalingPolicy& p_policy);
    [[nodiscard]] BufferScalingPolicy get_buffer_scaling(uint32_t p_id) const;

    /**
     * apply_memory_scale
     * Scales all non-FIXED_CRITICAL buffers relative to their baseline_bytes using
     * resize_buffer() (zero-memcpy Case A shrinks when scaling down for VR/low-RAM modes).
     * Optionally compacts and shrinks the Master Block to return RAM to the OS.
     */
    uint32_t apply_memory_scale(float p_scale_factor, bool p_shrink_master_block = false);

    /**
     * apply_memory_budget_bytes
     * Solves for the scale factor that fits all buffers within p_target_master_bytes
     * (respecting FIXED_CRITICAL floors and min_bytes) and applies it.
     */
    uint32_t apply_memory_budget_bytes(size_t p_target_master_bytes, bool p_shrink_master_block = true);

    // --- Sub-Allocator Telemetry (Feeds Phase 4 MemoryRibbon / MemoryProfiler & VR Watchdogs) ---
    [[nodiscard]] std::vector<FreeBlock> get_free_blocks() const;
    [[nodiscard]] MemoryBudgetStats get_budget_stats() const;
    [[nodiscard]] uint64_t get_rebase_count() const noexcept { return rebase_count; }

    // --- Transient Allocator ---
    /**
     * allocate_transient
     * Thread-safe, lock-free bump allocation from the Transient Arena.
     * Guaranteed to be available only until the next `reset_transient()` call.
     */
    void* allocate_transient(size_t p_size_bytes, size_t p_alignment = 64);

    /**
     * reset_transient
     * Flushes the entire transient workspace. Costs exactly 1 CPU cycle.
     */
    void reset_transient();
    
    /**
     * ensure_transient_capacity
     * Resizes the transient block if the required graph maximum exceeds it.
     * ONLY call this during topology compilation/sync, NEVER during the hot frame loop.
     */
    void ensure_transient_capacity(size_t p_required_capacity);

    /**
     * get_transient_mark
     * Returns the current offset of the lock-free bump allocator.
     */
    [[nodiscard]] inline size_t get_transient_mark() const noexcept {
        return transient_used.load(std::memory_order_relaxed);
    }

    /**
     * restore_transient_mark
     * Rolls back the allocator to a previous state (used for hierarchical graph execution).
     */
    inline void restore_transient_mark(size_t p_mark) noexcept {
        transient_used.store(p_mark, std::memory_order_release);
    }
    
    // --- Ring Operations ---
    bool ring_push(uint32_t p_id, const void* p_data, size_t p_size);
    bool ring_pop(uint32_t p_id, void* r_dest, size_t p_size);

    // --- Topological & Semantic Queries ---
    [[nodiscard]] bool buffer_contains_id(uint32_t p_buffer_id, uint32_t p_entity_id) const;
    [[nodiscard]] int32_t get_dense_index(uint32_t p_buffer_id, uint32_t p_entity_id) const;
    [[nodiscard]] bool buffer_has_column(uint32_t p_buffer_id, uint32_t p_column_id) const;
    [[nodiscard]] bool buffer_has_data_type(uint32_t p_buffer_id, DataType p_type) const;
    [[nodiscard]] int32_t get_column_offset(uint32_t p_buffer_id, uint32_t p_column_id) const;
    [[nodiscard]] size_t get_ring_available_read_bytes(uint32_t p_buffer_id) const;
    [[nodiscard]] size_t get_ring_available_write_bytes(uint32_t p_buffer_id) const;
    [[nodiscard]] bool is_ring_full(uint32_t p_buffer_id) const;
    [[nodiscard]] bool is_ring_empty(uint32_t p_buffer_id) const;
    [[nodiscard]] uint32_t get_paged_allocated_page_count(uint32_t p_buffer_id) const;
    [[nodiscard]] bool is_page_allocated_for_index(uint32_t p_buffer_id, size_t p_flat_index) const;
    [[nodiscard]] uint32_t get_tile_count(uint32_t p_buffer_id) const;
    [[nodiscard]] uint32_t get_elements_per_tile(uint32_t p_buffer_id) const;

    // --- Grant & Synchronization ---
    template <IsMemoryGrant TGrant>
    bool bake_grant(TGrant& r_grant, std::span<const GrantPartPOD> p_requirements, bool p_needs_gpu = false) {
        constexpr uint32_t max_parts = sizeof(r_grant.parts) / sizeof(GrantPartPOD);
        if (p_requirements.size() > max_parts) return false;

        r_grant.active = false;
        r_grant.part_count = 0;
        
        if (_bake_grant_core(r_grant.parts, max_parts, r_grant.part_count, r_grant.uniform_set_handle, p_requirements, p_needs_gpu)) {
            r_grant.manager_version_at_issue = global_version;
            r_grant.global_manager_version_ptr = &global_version;
            r_grant.active = true;
            return true;
        }
        return false;
    }
    
    template <IsMemoryGrant TGrant>
    void release_grant(TGrant& r_grant) {
        if (!r_grant.active) return;
        _release_grant_core(r_grant.parts, r_grant.part_count, r_grant.uniform_set_handle);
        r_grant.active = false;
    }

    void populate_inverse_selection(uint32_t p_buffer_id, MemoryBufferSelectionPOD& r_selection);
    void flush_gpu_updates();

    // --- System Logic ---
    void rebase_master_block(size_t p_new_capacity);
    
    [[nodiscard]] const uint64_t* get_global_version_ptr() const { return &global_version; }
    [[nodiscard]] MemoryBufferPOD* get_buffer(uint32_t p_id);
    [[nodiscard]] const MemoryBufferPOD* get_buffer(uint32_t p_id) const;
    [[nodiscard]] godot::RenderingDevice* get_rendering_device() const { return rd; }

    // --- Diagnostics ---
    [[nodiscard]] godot::String get_allocation_report() const;
};

} // namespace ideam::core
