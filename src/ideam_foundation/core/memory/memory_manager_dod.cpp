#include "memory_manager_dod.h"
#include "selection_utils.h"

#include <godot_cpp/classes/rd_uniform.hpp>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>

namespace ideam::core {

#ifdef __cpp_lib_hardware_interference_size
    constexpr size_t CACHE_LINE_SIZE = std::hardware_destructive_interference_size;
#else
    constexpr size_t CACHE_LINE_SIZE = 64; 
#endif

MemoryManagerDOD::MemoryManagerDOD(size_t p_initial_capacity, size_t p_initial_transient) 
    : master_capacity(p_initial_capacity), transient_capacity(p_initial_transient) {
        
#if defined(_MSC_VER)
    master_block_ptr = static_cast<uint8_t*>(_aligned_malloc(master_capacity, CACHE_LINE_SIZE));
#else
    master_block_ptr = static_cast<uint8_t*>(std::aligned_alloc(CACHE_LINE_SIZE, master_capacity));
#endif

    if (master_capacity > 0 && master_block_ptr) {
        std::memset(master_block_ptr, 0, master_capacity);
    }

    if (transient_capacity > 0) {
#if defined(_MSC_VER)
        transient_block_ptr = static_cast<uint8_t*>(_aligned_malloc(transient_capacity, CACHE_LINE_SIZE));
#else
        transient_block_ptr = static_cast<uint8_t*>(std::aligned_alloc(CACHE_LINE_SIZE, transient_capacity));
#endif
        if (transient_block_ptr) {
            std::memset(transient_block_ptr, 0, transient_capacity);
        }
    }

    buffers.reserve(1024);
    buffer_gpu_rids.reserve(1024);
    buffer_dirty_flags.reserve(1024);
    buffer_scaling_policies.reserve(1024);
    paged_states.reserve(1024);
    free_blocks.reserve(256);
    id_to_index.reserve(1024);
    data_to_shadow_map.reserve(1024);
    active_write_masks.reserve(1024);
    global_unclaimed_masks.reserve(1024);

    _initialize_system_buffers();
}

MemoryManagerDOD::MemoryManagerDOD(const HardwareMemoryProfilePOD& p_profile, godot::RenderingDevice* p_rd)
    : MemoryManagerDOD(
            static_cast<size_t>(p_profile.recommended_master_bytes),
            static_cast<size_t>(p_profile.recommended_transient_bytes)) {
    hardware_profile_ = p_profile;
    rd                = p_rd;
}

MemoryManagerDOD::MemoryManagerDOD(const HardwareArenaOverrides &p_overrides, godot::RenderingDevice *p_rd)
    : MemoryManagerDOD(query_host_hardware_profile(p_overrides, p_rd), p_rd) {
}

MemoryManagerDOD::~MemoryManagerDOD() {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock); 
    
    if (rd) {
        for (auto& rid : buffer_gpu_rids) {
            if (rid.is_valid()) rd->free_rid(rid);
        }
    }
    
    if (master_block_ptr) {
#if defined(_MSC_VER)
        _aligned_free(master_block_ptr);
#else
        std::free(master_block_ptr);
#endif
    }

    if (transient_block_ptr) {
#if defined(_MSC_VER)
        _aligned_free(transient_block_ptr);
#else
        std::free(transient_block_ptr);
#endif
    }

    for (auto& buf : buffers) {
        if (buf.layout_type == BufferLayoutType::PAGED && buf.extra.paged.table_ptr) {
            std::free(buf.extra.paged.table_ptr);
        }
    }
}

void MemoryManagerDOD::_initialize_system_buffers() {
    system_command_ring_id = create_buffer(BufferLayoutType::RING, 1024 * 1024, 64);
}

void* MemoryManagerDOD::allocate_transient(size_t p_size_bytes, size_t p_alignment) {
    if (p_size_bytes == 0) return nullptr;

    size_t current_offset = transient_used.load(std::memory_order_relaxed);
    size_t aligned_offset;
    size_t new_offset;

    // Lock-free Compare-And-Swap (CAS) Loop
    do {
        aligned_offset = MemoryUtilities::align_to(current_offset, p_alignment);
        new_offset = aligned_offset + p_size_bytes;
        
        if (new_offset > transient_capacity) {
            // Out of transient memory! The graph failed to pre-calculate its maximum bounds.
            return nullptr; 
        }
    } while (!transient_used.compare_exchange_weak(
                current_offset, 
                new_offset, 
                std::memory_order_acq_rel, 
                std::memory_order_relaxed));

    return transient_block_ptr + aligned_offset;
}

void MemoryManagerDOD::reset_transient() {
    // Zero overhead flush. We do NOT memset the data to 0. 
    transient_used.store(0, std::memory_order_release);
}

void MemoryManagerDOD::ensure_transient_capacity(size_t p_required_capacity) {
    if (p_required_capacity <= transient_capacity) return;
    
    // Single-threaded during topology re-bakes
#if defined(_MSC_VER)
    uint8_t* new_block = static_cast<uint8_t*>(_aligned_malloc(p_required_capacity, CACHE_LINE_SIZE));
#else
    uint8_t* new_block = static_cast<uint8_t*>(std::aligned_alloc(CACHE_LINE_SIZE, p_required_capacity));
#endif

    if (transient_block_ptr) {
#if defined(_MSC_VER)
        _aligned_free(transient_block_ptr);
#else
        std::free(transient_block_ptr);
#endif
    }

    transient_block_ptr = new_block;
    transient_capacity = p_required_capacity;
    transient_used.store(0, std::memory_order_relaxed);
}

void MemoryManagerDOD::_insert_free_block_unlocked(size_t p_offset, size_t p_size) {
    if (p_size == 0) return;

    auto it = std::lower_bound(
        free_blocks.begin(),
        free_blocks.end(),
        p_offset,
        [](const FreeBlock& a, size_t off) { return a.offset < off; }
    );
    it = free_blocks.insert(it, FreeBlock{ p_offset, p_size });

    // Coalesce with previous neighbor
    if (it != free_blocks.begin()) {
        auto prev = std::prev(it);
        if (prev->offset + prev->size == it->offset) {
            prev->size += it->size;
            it = free_blocks.erase(it);
            it = prev;
        }
    }

    // Coalesce with next neighbor
    auto next = std::next(it);
    if (next != free_blocks.end() && it->offset + it->size == next->offset) {
        it->size += next->size;
        free_blocks.erase(next);
    }

    // Tail trim: automatically reclaim contiguous tail headroom into master_used
    while (!free_blocks.empty() && free_blocks.back().offset + free_blocks.back().size == master_used) {
        master_used -= free_blocks.back().size;
        free_blocks.pop_back();
    }
}

bool MemoryManagerDOD::_try_allocate_from_free_blocks_unlocked(size_t p_size_bytes, uint32_t p_alignment, size_t& r_out_offset) {
    if (free_blocks.empty() || p_size_bytes == 0) return false;

    const size_t align = (p_alignment > 0) ? p_alignment : 64;
    size_t best_idx = free_blocks.size();
    size_t best_size = std::numeric_limits<size_t>::max();
    size_t best_aligned_offset = 0;

    for (size_t i = 0; i < free_blocks.size(); ++i) {
        const FreeBlock& fb = free_blocks[i];
        const size_t aligned_off = MemoryUtilities::align_to(fb.offset, align);
        const size_t fb_end = fb.offset + fb.size;
        if (aligned_off <= fb_end && p_size_bytes <= (fb_end - aligned_off)) {
            if (fb.size < best_size) {
                best_size = fb.size;
                best_idx = i;
                best_aligned_offset = aligned_off;
            }
        }
    }

    if (best_idx == free_blocks.size()) return false;

    const FreeBlock chosen = free_blocks[best_idx];
    free_blocks.erase(free_blocks.begin() + static_cast<ptrdiff_t>(best_idx));

    const size_t lead_gap = best_aligned_offset - chosen.offset;
    const size_t tail_start = best_aligned_offset + p_size_bytes;
    const size_t tail_rem = (chosen.offset + chosen.size) - tail_start;

    if (lead_gap > 0) {
        _insert_free_block_unlocked(chosen.offset, lead_gap);
    }
    if (tail_rem > 0) {
        _insert_free_block_unlocked(tail_start, tail_rem);
    }

    std::memset(master_block_ptr + best_aligned_offset, 0, p_size_bytes);
    r_out_offset = best_aligned_offset;
    return true;
}

bool MemoryManagerDOD::_try_allocate_slice_no_rebase_unlocked(size_t p_size_bytes, uint32_t p_alignment, size_t& r_out_offset) {
    // 1. Best-fit scan over reclaimed free_blocks
    if (_try_allocate_from_free_blocks_unlocked(p_size_bytes, p_alignment, r_out_offset)) {
        return true;
    }

    // 2. Bump into dedicated tail slack headroom without rebasing
    const size_t align = (p_alignment > 0) ? p_alignment : 64;
    const size_t aligned_off = MemoryUtilities::align_to(master_used, align);
    if (aligned_off + p_size_bytes <= master_capacity) {
        const size_t pad = aligned_off - master_used;
        if (pad > 0) {
            _insert_free_block_unlocked(master_used, pad);
        }
        master_used = aligned_off + p_size_bytes;
        std::memset(master_block_ptr + aligned_off, 0, p_size_bytes);
        r_out_offset = aligned_off;
        return true;
    }
    return false;
}

uint32_t MemoryManagerDOD::create_buffer(BufferLayoutType p_layout, size_t p_size_bytes, uint32_t p_alignment) {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock);

    const uint32_t align = (p_alignment > 0) ? p_alignment : 64;
    size_t alloc_offset = 0;

    if (!_try_allocate_slice_no_rebase_unlocked(p_size_bytes, align, alloc_offset)) {
        const size_t aligned_tail = MemoryUtilities::align_to(master_used, align);
        const size_t needed = aligned_tail + p_size_bytes;
        const size_t with_headroom = needed + static_cast<size_t>(static_cast<double>(needed) * headroom_ratio);
        const size_t new_cap = std::max(master_capacity * 2, MemoryUtilities::align_to(with_headroom, 4096));
        _rebase_master_block_unlocked(new_cap);

        const bool ok = _try_allocate_slice_no_rebase_unlocked(p_size_bytes, align, alloc_offset);
        assert(ok && "Allocation must succeed immediately after master block rebase!");
        (void)ok;
    }

    uint32_t id = static_cast<uint32_t>(buffers.size()) + 1;

    MemoryBufferPOD buf{};
    buf.buffer_id = id;
    buf.version = 1;
    buf.layout_type = p_layout;
    buf.master_block_ptr = master_block_ptr;
    buf.memory_offset = alloc_offset;
    buf.capacity_bytes = p_size_bytes;
    buf.alignment_requirement = align;
    buf.lifecycle = BufferLifecycleState::IDLE;

    if (p_layout == BufferLayoutType::RING) {
        buf.extra.ring.head_offset = 0;
        buf.extra.ring.tail_offset = 0;
        buf.extra.ring.is_full = false;
    }

    uint32_t internal_idx = static_cast<uint32_t>(buffers.size());
    buffers.push_back(buf);
    buffer_gpu_rids.push_back(godot::RID());
    buffer_dirty_flags.push_back(0);
    buffer_scaling_policies.push_back(BufferScalingPolicy{
        MemoryScalingTier::FIXED_CRITICAL,
        128,
        0,
        align,
        p_size_bytes,
        p_size_bytes,
        0
    });
    paged_states.emplace_back();
    
    if (id >= id_to_index.size()) id_to_index.resize(id + 1, 0xFFFFFFFF);
    id_to_index[id] = internal_idx;
    
    if (id >= active_write_masks.size()) {
        active_write_masks.resize(id + 1);
        global_unclaimed_masks.resize(id + 1);
    }

    return id;
}

bool MemoryManagerDOD::_free_buffer_unlocked(uint32_t p_id) {
    if (p_id == INVALID_ID || p_id == system_command_ring_id) return false;
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return false;

    const uint32_t idx = id_to_index[p_id];
    MemoryBufferPOD& buf = buffers[idx];

    if (rd && buffer_gpu_rids[idx].is_valid()) {
        rd->free_rid(buffer_gpu_rids[idx]);
        buffer_gpu_rids[idx] = godot::RID();
    }

    if (buf.layout_type == BufferLayoutType::PAGED) {
        PagedBufferState& ps = paged_states[idx];
        const size_t page_size = buf.extra.paged.page_size_bytes;
        if (ps.configured && page_size > 0) {
            for (size_t off : ps.page_offsets) {
                if (off != INVALID_PAGE_OFFSET) {
                    _insert_free_block_unlocked(off, page_size);
                }
            }
            for (size_t off : ps.free_page_offsets) {
                if (off != INVALID_PAGE_OFFSET) {
                    _insert_free_block_unlocked(off, page_size);
                }
            }
        } else if (buf.capacity_bytes > 0) {
            _insert_free_block_unlocked(buf.memory_offset, buf.capacity_bytes);
        }
        if (buf.extra.paged.table_ptr) {
            std::free(buf.extra.paged.table_ptr);
            buf.extra.paged.table_ptr = nullptr;
            buf.extra.paged.page_count = 0;
        }
        ps = PagedBufferState{};

        id_to_index[p_id] = INVALID_ID;
        buf.capacity_bytes = 0;
        buf.used_bytes = 0;
        buf.lifecycle = BufferLifecycleState::IDLE;
        buf.version++;
        buffer_dirty_flags[idx] = 0;
    } else {
        const size_t freed_offset = buf.memory_offset;
        const size_t freed_size = buf.capacity_bytes;

        id_to_index[p_id] = INVALID_ID;
        buf.capacity_bytes = 0;
        buf.used_bytes = 0;
        buf.lifecycle = BufferLifecycleState::IDLE;
        buf.version++;
        buffer_dirty_flags[idx] = 0;

        _insert_free_block_unlocked(freed_offset, freed_size);
    }

    if (p_id < data_to_shadow_map.size() && data_to_shadow_map[p_id] != INVALID_ID) {
        const uint32_t shadow_id = data_to_shadow_map[p_id];
        data_to_shadow_map[p_id] = INVALID_ID;
        _free_buffer_unlocked(shadow_id);
    }

    return true;
}

bool MemoryManagerDOD::free_buffer(uint32_t p_id) {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock);
    return _free_buffer_unlocked(p_id);
}

bool MemoryManagerDOD::_resize_buffer_unlocked(uint32_t p_id, size_t p_new_size_bytes) {
    if (p_id == INVALID_ID || p_id == system_command_ring_id) return false;
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return false;

    const uint32_t idx = id_to_index[p_id];
    MemoryBufferPOD& buf = buffers[idx];
    if (buf.lifecycle == BufferLifecycleState::LOCKED) return false;
    if (buf.layout_type == BufferLayoutType::PAGED) return false;
    if (p_new_size_bytes == buf.capacity_bytes) return true;
    if (p_new_size_bytes == 0) return _free_buffer_unlocked(p_id);

    auto invalidate_gpu_rid = [&]() {
        if (rd && buffer_gpu_rids[idx].is_valid()) {
            rd->free_rid(buffer_gpu_rids[idx]);
            buffer_gpu_rids[idx] = godot::RID();
        }
        buffer_dirty_flags[idx] |= 0x1;
    };

    auto update_element_bounds = [&](MemoryBufferPOD& r_buf) {
        if (r_buf.used_bytes > r_buf.capacity_bytes) {
            r_buf.used_bytes = r_buf.capacity_bytes;
        }
        if (r_buf.element_stride > 0) {
            r_buf.max_elements = static_cast<int64_t>(r_buf.capacity_bytes / r_buf.element_stride);
            if (r_buf.current_count > r_buf.max_elements) {
                r_buf.current_count = r_buf.max_elements;
            }
        }
    };

    const size_t old_offset = buf.memory_offset;
    const size_t old_cap = buf.capacity_bytes;

    // --- Case A: Shrink (Zero memcpy, zero global invalidation) ---
    if (p_new_size_bytes < old_cap) {
        const size_t reclaimed = old_cap - p_new_size_bytes;
        buf.capacity_bytes = p_new_size_bytes;
        update_element_bounds(buf);
        _insert_free_block_unlocked(old_offset + p_new_size_bytes, reclaimed);
        invalidate_gpu_rid();
        buf.version++;
        return true;
    }

    const size_t extra = p_new_size_bytes - old_cap;
    const size_t buf_end = old_offset + old_cap;

    // --- Case B: In-Place Grow (Zero memcpy, zero global invalidation) ---
    if (buf_end == master_used && master_used + extra <= master_capacity) {
        std::memset(master_block_ptr + buf_end, 0, extra);
        master_used += extra;
        buf.capacity_bytes = p_new_size_bytes;
        update_element_bounds(buf);
        invalidate_gpu_rid();
        buf.version++;
        return true;
    }

    for (size_t i = 0; i < free_blocks.size(); ++i) {
        if (free_blocks[i].offset == buf_end && free_blocks[i].size >= extra) {
            if (free_blocks[i].size == extra) {
                free_blocks.erase(free_blocks.begin() + static_cast<ptrdiff_t>(i));
            } else {
                free_blocks[i].offset += extra;
                free_blocks[i].size -= extra;
            }
            std::memset(master_block_ptr + buf_end, 0, extra);
            buf.capacity_bytes = p_new_size_bytes;
            update_element_bounds(buf);
            invalidate_gpu_rid();
            buf.version++;
            return true;
        }
    }

    // --- Case C: Localized Relocate (Best-fit free_blocks or slack headroom, NO global rebase) ---
    const uint32_t align = (buf.alignment_requirement > 0) ? static_cast<uint32_t>(buf.alignment_requirement) : 64;
    size_t new_offset = 0;
    if (_try_allocate_slice_no_rebase_unlocked(p_new_size_bytes, align, new_offset)) {
        std::memcpy(master_block_ptr + new_offset, master_block_ptr + old_offset, old_cap);
        _insert_free_block_unlocked(old_offset, old_cap);
        buf.memory_offset = new_offset;
        buf.capacity_bytes = p_new_size_bytes;
        update_element_bounds(buf);
        invalidate_gpu_rid();
        buf.version++;
        return true;
    }

    // --- Case D: Global Rebase Fallback ---
    const size_t aligned_tail = MemoryUtilities::align_to(master_used, align);
    const size_t needed = aligned_tail + p_new_size_bytes;
    const size_t with_headroom = needed + static_cast<size_t>(static_cast<double>(needed) * headroom_ratio);
    const size_t new_cap = std::max(master_capacity * 2, MemoryUtilities::align_to(with_headroom, 4096));
    _rebase_master_block_unlocked(new_cap);

    MemoryBufferPOD& rebased_buf = buffers[idx];
    const bool ok = _try_allocate_slice_no_rebase_unlocked(p_new_size_bytes, align, new_offset);
    if (!ok) return false;

    std::memcpy(master_block_ptr + new_offset, master_block_ptr + old_offset, old_cap);
    _insert_free_block_unlocked(old_offset, old_cap);
    rebased_buf.memory_offset = new_offset;
    rebased_buf.capacity_bytes = p_new_size_bytes;
    update_element_bounds(rebased_buf);
    invalidate_gpu_rid();
    rebased_buf.version++;
    return true;
}

bool MemoryManagerDOD::resize_buffer(uint32_t p_id, size_t p_new_size_bytes) {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock);
    return _resize_buffer_unlocked(p_id, p_new_size_bytes);
}

size_t MemoryManagerDOD::_compact_step_unlocked(size_t p_max_bytes_budget) {
    if (free_blocks.empty() || p_max_bytes_budget == 0) return 0;

    size_t bytes_moved = 0;

    while (!free_blocks.empty() && bytes_moved < p_max_bytes_budget) {
        const FreeBlock fb = free_blocks.front();
        const size_t fb_end = fb.offset + fb.size;

        // Find the live, movable buffer sitting immediately after fb
        uint32_t best_buf_idx = INVALID_ID;
        size_t best_buf_offset = std::numeric_limits<size_t>::max();

        for (uint32_t i = 0; i < buffers.size(); ++i) {
            const MemoryBufferPOD& b = buffers[i];
            if (b.buffer_id >= id_to_index.size() || id_to_index[b.buffer_id] != i) continue;
            if (b.capacity_bytes == 0 || b.lifecycle == BufferLifecycleState::LOCKED) continue;
            if (b.layout_type == BufferLayoutType::PAGED) continue;
            if (b.memory_offset >= fb_end && b.memory_offset < best_buf_offset) {
                best_buf_offset = b.memory_offset;
                best_buf_idx = i;
            }
        }

        if (best_buf_idx == INVALID_ID) break;

        MemoryBufferPOD& b = buffers[best_buf_idx];
        const size_t align = (b.alignment_requirement > 0) ? b.alignment_requirement : 64;
        const size_t dst_offset = MemoryUtilities::align_to(fb.offset, align);

        if (dst_offset >= b.memory_offset) {
            // Alignment prevents sliding into this gap; stop compaction step cleanly
            break;
        }
        if (bytes_moved > 0 && b.capacity_bytes > (p_max_bytes_budget - bytes_moved)) {
            break;
        }

        const size_t old_offset = b.memory_offset;
        const size_t cap = b.capacity_bytes;

        // Remove the leading free block before shifting and re-inserting vacated space
        free_blocks.erase(free_blocks.begin());
        const size_t lead_gap = dst_offset - fb.offset;
        if (lead_gap > 0) {
            _insert_free_block_unlocked(fb.offset, lead_gap);
        }

        std::memmove(master_block_ptr + dst_offset, master_block_ptr + old_offset, cap);
        b.memory_offset = dst_offset;
        b.version++;
        buffer_dirty_flags[best_buf_idx] |= 0x1;

        // Reclaim the vacated range between end of moved buffer and old end
        const size_t new_end = dst_offset + cap;
        const size_t old_end = old_offset + cap;
        if (old_end > new_end) {
            // Note: fb_end <= old_offset, so [fb_end, old_offset) may be other buffers or gaps;
            // only [std::max(new_end, old_offset), old_end) + any unused tail of fb is guaranteed free.
            if (new_end < fb_end) {
                _insert_free_block_unlocked(new_end, fb_end - new_end);
                _insert_free_block_unlocked(old_offset, cap);
            } else {
                const size_t reclaimed_start = std::max(new_end, old_offset);
                _insert_free_block_unlocked(reclaimed_start, old_end - reclaimed_start);
            }
        }

        bytes_moved += cap;
    }

    return bytes_moved;
}

size_t MemoryManagerDOD::compact_step(size_t p_max_bytes_budget) {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock);
    return _compact_step_unlocked(p_max_bytes_budget);
}

void MemoryManagerDOD::_reallocate_master_block_exact_unlocked(size_t p_new_capacity) {
    if (p_new_capacity < master_used || p_new_capacity == master_capacity) return;

#if defined(_MSC_VER)
    uint8_t* new_block = static_cast<uint8_t*>(_aligned_malloc(p_new_capacity, CACHE_LINE_SIZE));
#else
    uint8_t* new_block = static_cast<uint8_t*>(std::aligned_alloc(CACHE_LINE_SIZE, p_new_capacity));
#endif
    if (!new_block) return;

    if (master_block_ptr && master_used > 0) {
        std::memcpy(new_block, master_block_ptr, master_used);
    }
    if (p_new_capacity > master_used) {
        std::memset(new_block + master_used, 0, p_new_capacity - master_used);
    }

    if (master_block_ptr) {
#if defined(_MSC_VER)
        _aligned_free(master_block_ptr);
#else
        std::free(master_block_ptr);
#endif
    }

    master_block_ptr = new_block;
    master_capacity = p_new_capacity;
    global_version++;
    rebase_count++;

    for (uint32_t i = 0; i < buffers.size(); ++i) {
        MemoryBufferPOD& buf = buffers[i];
        if (buf.buffer_id >= id_to_index.size() || id_to_index[buf.buffer_id] != i) continue;

        buf.master_block_ptr = master_block_ptr;
        buf.version++;

        if (buf.layout_type == BufferLayoutType::PAGED && buf.extra.paged.table_ptr) {
            const PagedBufferState& ps = paged_states[i];
            if (ps.configured && ps.page_offsets.size() == buf.extra.paged.page_count) {
                for (uint32_t p = 0; p < buf.extra.paged.page_count; ++p) {
                    const size_t off = ps.page_offsets[p];
                    buf.extra.paged.table_ptr[p] = (off != INVALID_PAGE_OFFSET) ? (master_block_ptr + off) : nullptr;
                }
            } else {
                uint8_t* buffer_start = buf.master_block_ptr + buf.memory_offset;
                for (uint32_t p = 0; p < buf.extra.paged.page_count; ++p) {
                    buf.extra.paged.table_ptr[p] = buffer_start + (static_cast<size_t>(p) * buf.extra.paged.page_size_bytes);
                }
            }
        }

        buffer_dirty_flags[i] |= 0x1;
    }
}

bool MemoryManagerDOD::shrink_master_block_to_fit(float p_headroom_ratio) {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock);

    // Slide all movable buffers down to pack free space to the tail
    _compact_step_unlocked(std::numeric_limits<size_t>::max());

    const float ratio = (p_headroom_ratio >= 0.0f) ? p_headroom_ratio : headroom_ratio;
    const size_t padded = master_used + static_cast<size_t>(static_cast<double>(master_used) * ratio);
    const size_t target_cap = MemoryUtilities::align_to(std::max<size_t>(4096, padded), 4096);

    if (target_cap >= master_capacity) return false;

    _reallocate_master_block_exact_unlocked(target_cap);
    return true;
}

void MemoryManagerDOD::configure_buffer_scaling(uint32_t p_id, const BufferScalingPolicy& p_policy) {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return;
    const uint32_t idx = id_to_index[p_id];
    BufferScalingPolicy policy = p_policy;
    if (policy.baseline_bytes == 0) {
        policy.baseline_bytes = buffers[idx].capacity_bytes;
    }
    if (policy.element_granularity_bytes == 0) {
        policy.element_granularity_bytes = (buffers[idx].element_stride > 0)
            ? buffers[idx].element_stride
            : static_cast<uint32_t>(buffers[idx].alignment_requirement);
    }
    buffer_scaling_policies[idx] = policy;
}

BufferScalingPolicy MemoryManagerDOD::get_buffer_scaling(uint32_t p_id) const {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return BufferScalingPolicy{};
    return buffer_scaling_policies[id_to_index[p_id]];
}

uint32_t MemoryManagerDOD::apply_memory_scale(float p_scale_factor, bool p_shrink_master_block) {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock);

    const float clamped_scale = std::clamp(p_scale_factor, 0.05f, 4.0f);
    active_scale_factor = clamped_scale;
    uint32_t resized_count = 0;

    for (uint32_t i = 0; i < buffers.size(); ++i) {
        const MemoryBufferPOD& buf = buffers[i];
        if (buf.buffer_id == system_command_ring_id) continue;
        if (buf.buffer_id >= id_to_index.size() || id_to_index[buf.buffer_id] != i) continue;

        const BufferScalingPolicy& pol = buffer_scaling_policies[i];
        if (pol.tier == MemoryScalingTier::FIXED_CRITICAL) continue;

        const size_t baseline = (pol.baseline_bytes > 0) ? pol.baseline_bytes : buf.capacity_bytes;
        double effective_scale = static_cast<double>(clamped_scale);
        if (pol.tier == MemoryScalingTier::SCALABLE_SQUARE) {
            effective_scale = effective_scale * effective_scale;
        } else if (pol.tier == MemoryScalingTier::TRANSIENT_EVICTABLE && clamped_scale < 0.75f) {
            effective_scale = 0.0; // Snap down to min_bytes under heavy pressure (e.g., VR mode)
        }

        size_t target = static_cast<size_t>(std::llround(static_cast<double>(baseline) * effective_scale));
        const size_t gran = (pol.element_granularity_bytes > 0) ? pol.element_granularity_bytes : 64;
        target = MemoryUtilities::align_to(target, gran);

        if (pol.min_bytes > 0 && target < pol.min_bytes) target = pol.min_bytes;
        if (pol.max_bytes > 0 && target > pol.max_bytes) target = pol.max_bytes;
        if (target == 0) target = gran;

        if (target != buf.capacity_bytes) {
            if (_resize_buffer_unlocked(buf.buffer_id, target)) {
                resized_count++;
            }
        }
    }

    if (p_shrink_master_block) {
        _compact_step_unlocked(std::numeric_limits<size_t>::max());
        const size_t padded = master_used + static_cast<size_t>(static_cast<double>(master_used) * headroom_ratio);
        const size_t target_cap = MemoryUtilities::align_to(std::max<size_t>(4096, padded), 4096);
        if (target_cap < master_capacity) {
            _reallocate_master_block_exact_unlocked(target_cap);
        }
    }

    return resized_count;
}

uint32_t MemoryManagerDOD::apply_memory_budget_bytes(size_t p_target_master_bytes, bool p_shrink_master_block) {
    float solved_scale = 1.0f;
    {
        std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
        size_t fixed_bytes = 0;
        size_t scalable_baseline = 0;

        for (uint32_t i = 0; i < buffers.size(); ++i) {
            const MemoryBufferPOD& buf = buffers[i];
            if (buf.buffer_id >= id_to_index.size() || id_to_index[buf.buffer_id] != i) continue;
            const BufferScalingPolicy& pol = buffer_scaling_policies[i];
            const size_t base = (pol.baseline_bytes > 0) ? pol.baseline_bytes : buf.capacity_bytes;

            if (pol.tier == MemoryScalingTier::FIXED_CRITICAL) {
                fixed_bytes += base;
            } else {
                scalable_baseline += base;
            }
        }

        // Reserve headroom inside target budget
        const size_t usable_budget = static_cast<size_t>(static_cast<double>(p_target_master_bytes) / (1.0 + headroom_ratio));
        if (scalable_baseline > 0) {
            if (usable_budget <= fixed_bytes) {
                solved_scale = 0.05f;
            } else {
                solved_scale = static_cast<float>(static_cast<double>(usable_budget - fixed_bytes) / static_cast<double>(scalable_baseline));
            }
        }
    }

    return apply_memory_scale(solved_scale, p_shrink_master_block);
}

std::vector<FreeBlock> MemoryManagerDOD::get_free_blocks() const {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    return free_blocks;
}

MemoryBudgetStats MemoryManagerDOD::get_budget_stats() const {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    MemoryBudgetStats stats{};
    stats.master_capacity = master_capacity;
    stats.master_used = master_used;
    stats.free_block_count = static_cast<uint32_t>(free_blocks.size());
    stats.rebase_count = rebase_count;
    stats.active_scale_factor = active_scale_factor;
    stats.headroom_ratio = headroom_ratio;

    for (const auto& fb : free_blocks) {
        stats.total_free_bytes += fb.size;
        if (fb.size > stats.largest_free_block) {
            stats.largest_free_block = fb.size;
        }
    }

    for (uint32_t i = 0; i < buffers.size(); ++i) {
        if (buffers[i].buffer_id < id_to_index.size() && id_to_index[buffers[i].buffer_id] == i) {
            stats.active_buffer_count++;
        }
    }

    stats.fragmentation_ratio = (master_capacity > 0)
        ? static_cast<float>(static_cast<double>(stats.total_free_bytes) / static_cast<double>(master_capacity))
        : 0.0f;
    return stats;
}

uint32_t MemoryManagerDOD::create_shadowed_buffer(BufferLayoutType p_layout, size_t p_size_bytes, int64_t p_max_elements, SelectionMode p_selection_mode) {
    uint32_t data_id = create_buffer(p_layout, p_size_bytes, 64);
    if (data_id == 0xFFFFFFFF) return 0xFFFFFFFF;

    size_t selection_data_size = (p_selection_mode == SelectionMode::DENSE) ? 
        ((p_max_elements + 63) / 64) * sizeof(uint64_t) : p_max_elements * sizeof(int64_t);

    size_t meta_soa_size = (p_max_elements * sizeof(uint32_t)) + // group_masks
                       (p_max_elements * sizeof(int64_t)) +  // partition_ids
                       (p_max_elements * sizeof(uint8_t));   // lod_levels
    
    uint32_t shadow_id = create_buffer(BufferLayoutType::FLAT, selection_data_size + meta_soa_size + 256, 64);
    if (shadow_id != 0xFFFFFFFF) {
        std::unique_lock<std::shared_mutex> lock(manager_rw_lock);
        
        if (data_id >= data_to_shadow_map.size()) data_to_shadow_map.resize(data_id + 1, 0xFFFFFFFF);
        data_to_shadow_map[data_id] = shadow_id;
        
        buffers[id_to_index[shadow_id]].max_elements = p_max_elements;
        buffers[id_to_index[data_id]].max_elements = p_max_elements;

        size_t bitset_word_count = (p_max_elements + 63) / 64;
        active_write_masks[data_id].resize(bitset_word_count, 0);
        
        // Anti-Grant bitset is fundamentally fully available upon allocation
        global_unclaimed_masks[data_id].resize(bitset_word_count, ~0ULL);
    }
    return data_id;
}

void MemoryManagerDOD::_resolve_selection_pointers(uint32_t p_data_buffer_id, MemoryBufferSelectionPOD& r_selection) {
    if (p_data_buffer_id >= data_to_shadow_map.size() || data_to_shadow_map[p_data_buffer_id] == 0xFFFFFFFF) return;

    MemoryBufferPOD& d_buf = buffers[id_to_index[p_data_buffer_id]];
    r_selection.target_buffer_id = p_data_buffer_id;
    if (r_selection.capacity == 0 && d_buf.max_elements > 0) {
        r_selection.capacity = d_buf.max_elements;
    }
    r_selection.manager_version = global_version;

    MemoryBufferPOD& s_buf = buffers[id_to_index[data_to_shadow_map[p_data_buffer_id]]];
    uint8_t* base = s_buf.master_block_ptr + s_buf.memory_offset;
    int64_t count = s_buf.max_elements;

    const size_t selection_size = (r_selection.mode == SelectionMode::DENSE)
        ? MemoryUtilities::align_to(((static_cast<size_t>(count) + 63u) / 64u) * sizeof(uint64_t), 8u)
        : static_cast<size_t>(count) * sizeof(int64_t);

    if (r_selection.mode == SelectionMode::DENSE) r_selection.data.bitset = reinterpret_cast<uint64_t*>(base);
    else r_selection.data.indices = reinterpret_cast<int64_t*>(base);

    // SoA offsets compacted with 8-byte alignment before int64_t partition_ids
    r_selection.group_masks   = reinterpret_cast<uint32_t*>(base + selection_size);
    const size_t group_end    = MemoryUtilities::align_to(selection_size + (static_cast<size_t>(count) * sizeof(uint32_t)), 8u);
    r_selection.partition_ids = reinterpret_cast<int64_t*>(base + group_end);
    r_selection.lod_levels    = reinterpret_cast<uint8_t*>(base + group_end + (static_cast<size_t>(count) * sizeof(int64_t)));
    
    // Bind the unified anti-grant mask directly for O(1) query acceleration
    if (p_data_buffer_id < global_unclaimed_masks.size()) {
        r_selection.unclaimed_mask = global_unclaimed_masks[p_data_buffer_id].data();
    }

    r_selection.target_buffer_id = p_data_buffer_id;
    r_selection.capacity = count;
    r_selection.manager_version = global_version;
}

bool MemoryManagerDOD::_check_and_apply_selection_to_mask(uint32_t p_buffer_id, const MemoryBufferSelectionPOD& p_selection, bool p_add) {
    if (p_buffer_id >= active_write_masks.size() || active_write_masks[p_buffer_id].empty() ||
        p_buffer_id >= global_unclaimed_masks.size() || global_unclaimed_masks[p_buffer_id].empty()) {
        return false; // Non-shadowed buffer: no per-element write mask tracking
    }

    uint64_t* write_mask = active_write_masks[p_buffer_id].data();
    uint64_t* unclaimed_mask = global_unclaimed_masks[p_buffer_id].data();
    const size_t mask_words = active_write_masks[p_buffer_id].size();

    if (p_selection.mode == SelectionMode::DENSE && p_selection.data.bitset) {
        const size_t words = std::min<size_t>((static_cast<size_t>(p_selection.capacity) + 63u) / 64u, mask_words);
        for (size_t i = 0; i < words; ++i) {
            uint64_t target_bits = p_selection.data.bitset[i];
            if (target_bits == 0) continue;

            std::atomic_ref<uint64_t> atomic_write(write_mask[i]);
            std::atomic_ref<uint64_t> atomic_unclaimed(unclaimed_mask[i]);

            if (p_add) {
                uint64_t expected = atomic_write.load(std::memory_order_relaxed);
                bool collided = false;
                do {
                    if (expected & target_bits) {
                        collided = true;
                        break;
                    }
                } while (!atomic_write.compare_exchange_weak(expected, expected | target_bits, std::memory_order_acquire, std::memory_order_relaxed));

                if (collided) {
                    // Roll back words 0..i-1 so partial mutations never leak
                    for (size_t r = 0; r < i; ++r) {
                        uint64_t rollback_bits = p_selection.data.bitset[r];
                        if (rollback_bits == 0) continue;
                        std::atomic_ref<uint64_t>(write_mask[r]).fetch_and(~rollback_bits, std::memory_order_release);
                        std::atomic_ref<uint64_t>(unclaimed_mask[r]).fetch_or(rollback_bits, std::memory_order_release);
                    }
                    return true;
                }

                // Cede availability atomicity
                atomic_unclaimed.fetch_and(~target_bits, std::memory_order_release);
            } else {
                atomic_write.fetch_and(~target_bits, std::memory_order_release);
                // Restore availability atomicity
                atomic_unclaimed.fetch_or(target_bits, std::memory_order_release);
            }
        }
    } else if (p_selection.mode == SelectionMode::SPARSE && p_selection.data.indices) {
        if (p_add) {
            for (int64_t i = 0; i < p_selection.element_count; ++i) {
                int64_t idx = p_selection.data.indices[i];
                if (idx < 0) continue;
                const size_t word_idx = static_cast<size_t>(idx) >> 6u;
                if (word_idx >= mask_words) continue;
                std::atomic_ref<uint64_t> atomic_write(write_mask[word_idx]);
                if (atomic_write.load(std::memory_order_relaxed) & (1ULL << (idx & 63))) return true;
            }
        }
        for (int64_t i = 0; i < p_selection.element_count; ++i) {
            int64_t idx = p_selection.data.indices[i];
            if (idx < 0) continue;
            const size_t word_idx = static_cast<size_t>(idx) >> 6u;
            if (word_idx >= mask_words) continue;
            std::atomic_ref<uint64_t> atomic_write(write_mask[word_idx]);
            std::atomic_ref<uint64_t> atomic_unclaimed(unclaimed_mask[word_idx]);

            if (p_add) {
                atomic_write.fetch_or(1ULL << (idx & 63), std::memory_order_release);
                atomic_unclaimed.fetch_and(~(1ULL << (idx & 63)), std::memory_order_release);
            } else {
                atomic_write.fetch_and(~(1ULL << (idx & 63)), std::memory_order_release);
                atomic_unclaimed.fetch_or(1ULL << (idx & 63), std::memory_order_release);
            }
        }
    }
    return false;
}

void MemoryManagerDOD::configure_tiled_soa(uint32_t p_id, uint32_t p_elements_per_tile) {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_id >= id_to_index.size() || id_to_index[p_id] == 0xFFFFFFFF) return;

    MemoryBufferPOD& buf = buffers[id_to_index[p_id]];
    buf.layout_type = BufferLayoutType::TILED_SOA;
    buf.extra.tiled.elements_per_tile = p_elements_per_tile;
    buf.version++;
}

void MemoryManagerDOD::configure_sparse_set(uint32_t p_id, uint32_t p_sparse_universe_size) {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return;

    MemoryBufferPOD& buf = buffers[id_to_index[p_id]];
    const uint32_t universe = (p_sparse_universe_size > 0)
        ? p_sparse_universe_size
        : static_cast<uint32_t>(std::max<int64_t>(0, buf.max_elements));
    const uint32_t dense_off = static_cast<uint32_t>(MemoryUtilities::align_to(static_cast<size_t>(universe) * sizeof(uint32_t), 64));
    const size_t max_elems = static_cast<size_t>(std::max<int64_t>(0, buf.max_elements));
    const uint32_t data_off = static_cast<uint32_t>(MemoryUtilities::align_to(static_cast<size_t>(dense_off) + (max_elems * sizeof(uint32_t)), 64));

    buf.layout_type = BufferLayoutType::SPARSE_SET;
    buf.extra.sparse_set.sparse_universe_size = universe;
    buf.extra.sparse_set.dense_offset_bytes = dense_off;
    buf.extra.sparse_set.data_offset_bytes = data_off;

    if (buf.master_block_ptr && buf.capacity_bytes >= sizeof(uint32_t)) {
        const size_t max_entries = std::min<size_t>(universe, buf.capacity_bytes / sizeof(uint32_t));
        uint32_t* sparse_arr = reinterpret_cast<uint32_t*>(buf.master_block_ptr + buf.memory_offset);
        std::fill_n(sparse_arr, max_entries, INVALID_ID);
    }

    buf.version++;
}

bool MemoryManagerDOD::_allocate_paged_frame_unlocked(uint32_t p_buf_idx, uint32_t p_page_size, uint32_t p_alignment, size_t& r_out_offset) {
    PagedBufferState& ps = paged_states[p_buf_idx];
    if (!ps.free_page_offsets.empty()) {
        r_out_offset = ps.free_page_offsets.back();
        ps.free_page_offsets.pop_back();
        return true;
    }

    const uint32_t align = (p_alignment > 0) ? p_alignment : 64u;
    if (_try_allocate_slice_no_rebase_unlocked(p_page_size, align, r_out_offset)) {
        return true;
    }

    const size_t aligned_tail = MemoryUtilities::align_to(master_used, align);
    const size_t needed = aligned_tail + p_page_size;
    const size_t with_headroom = needed + static_cast<size_t>(static_cast<double>(needed) * headroom_ratio);
    const size_t new_cap = std::max(master_capacity * 2, MemoryUtilities::align_to(with_headroom, 4096));
    _rebase_master_block_unlocked(new_cap);

    return _try_allocate_slice_no_rebase_unlocked(p_page_size, align, r_out_offset);
}

void MemoryManagerDOD::configure_paged(uint32_t p_id, uint32_t p_page_size_bytes, uint32_t p_virtual_page_count, bool p_commit_all) {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return;
    if (p_page_size_bytes == 0) return;

    const uint32_t idx = id_to_index[p_id];

    // Clean up prior PAGED configuration if re-configuring an existing paged buffer
    if (buffers[idx].layout_type == BufferLayoutType::PAGED) {
        PagedBufferState& old_ps = paged_states[idx];
        const size_t old_psize = buffers[idx].extra.paged.page_size_bytes;
        if (old_ps.configured && old_psize > 0) {
            for (size_t off : old_ps.page_offsets) {
                if (off != INVALID_PAGE_OFFSET) {
                    _insert_free_block_unlocked(off, old_psize);
                }
            }
            for (size_t off : old_ps.free_page_offsets) {
                if (off != INVALID_PAGE_OFFSET) {
                    _insert_free_block_unlocked(off, old_psize);
                }
            }
        }
        if (buffers[idx].extra.paged.table_ptr) {
            std::free(buffers[idx].extra.paged.table_ptr);
            buffers[idx].extra.paged.table_ptr = nullptr;
        }
        old_ps = PagedBufferState{};
        buffers[idx].memory_offset = 0;
        buffers[idx].capacity_bytes = 0;
    }

    const uint32_t initial_pages = static_cast<uint32_t>(buffers[idx].capacity_bytes / p_page_size_bytes);
    const uint32_t total_pages = (p_virtual_page_count > 0) ? p_virtual_page_count : initial_pages;
    const size_t initial_used_bytes = static_cast<size_t>(initial_pages) * p_page_size_bytes;

    if (buffers[idx].capacity_bytes > initial_used_bytes) {
        _insert_free_block_unlocked(buffers[idx].memory_offset + initial_used_bytes, buffers[idx].capacity_bytes - initial_used_bytes);
    }

    uint8_t** table = static_cast<uint8_t**>(std::calloc(std::max<uint32_t>(1u, total_pages), sizeof(uint8_t*)));
    if (!table) return;

    PagedBufferState& ps = paged_states[idx];
    ps.page_offsets.assign(total_pages, INVALID_PAGE_OFFSET);
    ps.pin_counts.assign(total_pages, 0);
    ps.dirty_flags.assign(total_pages, 0);
    ps.free_page_offsets.clear();
    ps.resident_count = 0;
    ps.commit_count = 0;
    ps.evict_count = 0;
    ps.configured = true;

    const size_t base_offset = buffers[idx].memory_offset;
    const uint32_t align = (buffers[idx].alignment_requirement > 0)
        ? static_cast<uint32_t>(buffers[idx].alignment_requirement)
        : 64u;

    buffers[idx].layout_type = BufferLayoutType::PAGED;
    buffers[idx].extra.paged.table_ptr = table;
    buffers[idx].extra.paged.page_size_bytes = p_page_size_bytes;
    buffers[idx].extra.paged.page_count = total_pages;

    if (p_commit_all) {
        const uint32_t pre_commit = std::min(initial_pages, total_pages);
        for (uint32_t i = 0; i < pre_commit; ++i) {
            const size_t off = base_offset + (static_cast<size_t>(i) * p_page_size_bytes);
            ps.page_offsets[i] = off;
            table[i] = master_block_ptr + off;
            ps.resident_count++;
            ps.commit_count++;
        }
        for (uint32_t i = pre_commit; i < initial_pages; ++i) {
            ps.free_page_offsets.push_back(base_offset + (static_cast<size_t>(i) * p_page_size_bytes));
        }
        for (uint32_t i = pre_commit; i < total_pages; ++i) {
            size_t off = 0;
            if (!_allocate_paged_frame_unlocked(idx, p_page_size_bytes, align, off)) {
                break;
            }
            ps.page_offsets[i] = off;
            buffers[idx].extra.paged.table_ptr[i] = master_block_ptr + off;
            ps.resident_count++;
            ps.commit_count++;
        }
    } else {
        ps.free_page_offsets.reserve(initial_pages);
        for (uint32_t i = initial_pages; i > 0; --i) {
            ps.free_page_offsets.push_back(base_offset + (static_cast<size_t>(i - 1u) * p_page_size_bytes));
        }
    }

    buffers[idx].capacity_bytes = static_cast<size_t>(total_pages) * p_page_size_bytes;
    buffers[idx].version++;
}

bool MemoryManagerDOD::expand_paged_buffer(uint32_t p_id, size_t p_new_size_bytes) {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return false;

    const uint32_t idx = id_to_index[p_id];
    MemoryBufferPOD& buf = buffers[idx];
    if (buf.layout_type != BufferLayoutType::PAGED) return false;

    const uint32_t page_size = buf.extra.paged.page_size_bytes;
    if (page_size == 0) return false;
    if (p_new_size_bytes <= buf.capacity_bytes) return true;

    const uint32_t old_page_count = buf.extra.paged.page_count;
    const uint32_t new_page_count = static_cast<uint32_t>((p_new_size_bytes + page_size - 1) / page_size);
    if (new_page_count <= old_page_count) return true;

    // Reallocate the page table FIRST so OOM cannot leak physical frames
    uint8_t** new_table = static_cast<uint8_t**>(std::realloc(buf.extra.paged.table_ptr, static_cast<size_t>(new_page_count) * sizeof(uint8_t*)));
    if (!new_table) return false;

    buf.extra.paged.table_ptr = new_table;
    std::fill(new_table + old_page_count, new_table + new_page_count, nullptr);

    PagedBufferState& ps = paged_states[idx];
    if (!ps.configured) {
        ps.page_offsets.assign(old_page_count, INVALID_PAGE_OFFSET);
        for (uint32_t i = 0; i < old_page_count; ++i) {
            if (new_table[i] != nullptr && new_table[i] >= master_block_ptr) {
                ps.page_offsets[i] = static_cast<size_t>(new_table[i] - master_block_ptr);
                ps.resident_count++;
            }
        }
        ps.pin_counts.assign(old_page_count, 0);
        ps.dirty_flags.assign(old_page_count, 0);
        ps.configured = true;
    }

    ps.page_offsets.resize(new_page_count, INVALID_PAGE_OFFSET);
    ps.pin_counts.resize(new_page_count, 0);
    ps.dirty_flags.resize(new_page_count, 0);

    const uint32_t align = (buf.alignment_requirement > 0)
        ? static_cast<uint32_t>(buf.alignment_requirement)
        : 64u;

    for (uint32_t p = old_page_count; p < new_page_count; ++p) {
        size_t off = 0;
        if (!_allocate_paged_frame_unlocked(idx, page_size, align, off)) {
            return false;
        }
        ps.page_offsets[p] = off;
        buffers[idx].extra.paged.table_ptr[p] = master_block_ptr + off;
        ps.resident_count++;
        ps.commit_count++;
    }

    buffers[idx].capacity_bytes = static_cast<size_t>(new_page_count) * page_size;
    buffers[idx].extra.paged.page_count = new_page_count;
    buffers[idx].version++;
    buffer_dirty_flags[idx] |= 0x1;

    return true;
}

void MemoryManagerDOD::configure_paged_pool(uint32_t p_id, uint32_t p_max_resident_pages) {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return;
    const uint32_t idx = id_to_index[p_id];
    if (buffers[idx].layout_type != BufferLayoutType::PAGED) return;
    paged_states[idx].max_resident_pages = p_max_resident_pages;
}

uint8_t* MemoryManagerDOD::commit_page(uint32_t p_id, uint32_t p_page_index, bool p_zero_init) {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return nullptr;

    const uint32_t idx = id_to_index[p_id];
    MemoryBufferPOD& buf = buffers[idx];
    if (buf.layout_type != BufferLayoutType::PAGED || !buf.extra.paged.table_ptr) return nullptr;
    if (p_page_index >= buf.extra.paged.page_count) return nullptr;

    PagedBufferState& ps = paged_states[idx];
    if (!ps.configured || ps.page_offsets.size() != buf.extra.paged.page_count) return nullptr;

    if (ps.page_offsets[p_page_index] != INVALID_PAGE_OFFSET) {
        return buf.extra.paged.table_ptr[p_page_index];
    }

    if (ps.max_resident_pages > 0 && ps.resident_count >= ps.max_resident_pages) {
        return nullptr;
    }

    const uint32_t page_size = buf.extra.paged.page_size_bytes;
    if (page_size == 0) return nullptr;

    const uint32_t align = (buf.alignment_requirement > 0)
        ? static_cast<uint32_t>(buf.alignment_requirement)
        : 64u;

    size_t off = 0;
    if (!_allocate_paged_frame_unlocked(idx, page_size, align, off)) {
        return nullptr;
    }

    uint8_t* ptr = master_block_ptr + off;
    if (p_zero_init) {
        std::memset(ptr, 0, page_size);
    }

    ps.page_offsets[p_page_index] = off;
    ps.dirty_flags[p_page_index] = 0;
    buffers[idx].extra.paged.table_ptr[p_page_index] = ptr;
    ps.resident_count++;
    ps.commit_count++;
    buffers[idx].version++;
    buffer_dirty_flags[idx] |= 0x1;

    return ptr;
}

bool MemoryManagerDOD::evict_page(uint32_t p_id, uint32_t p_page_index, bool p_allow_dirty) {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return false;

    const uint32_t idx = id_to_index[p_id];
    MemoryBufferPOD& buf = buffers[idx];
    if (buf.layout_type != BufferLayoutType::PAGED || !buf.extra.paged.table_ptr) return false;
    if (p_page_index >= buf.extra.paged.page_count) return false;

    PagedBufferState& ps = paged_states[idx];
    if (!ps.configured || ps.page_offsets.size() != buf.extra.paged.page_count) return false;

    const size_t off = ps.page_offsets[p_page_index];
    if (off == INVALID_PAGE_OFFSET) return false;
    if (ps.pin_counts[p_page_index] > 0) return false;
    if (!p_allow_dirty && ps.dirty_flags[p_page_index] != 0) return false;

    const uint32_t page_size = buf.extra.paged.page_size_bytes;
    if (ps.max_resident_pages > 0 && ps.free_page_offsets.size() < ps.max_resident_pages) {
        ps.free_page_offsets.push_back(off);
    } else if (page_size > 0) {
        _insert_free_block_unlocked(off, page_size);
    }

    ps.page_offsets[p_page_index] = INVALID_PAGE_OFFSET;
    ps.dirty_flags[p_page_index] = 0;
    buf.extra.paged.table_ptr[p_page_index] = nullptr;
    if (ps.resident_count > 0) {
        ps.resident_count--;
    }
    ps.evict_count++;
    buf.version++;
    buffer_dirty_flags[idx] |= 0x1;

    return true;
}

bool MemoryManagerDOD::pin_page(uint32_t p_id, uint32_t p_page_index) {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return false;

    const uint32_t idx = id_to_index[p_id];
    const MemoryBufferPOD& buf = buffers[idx];
    if (buf.layout_type != BufferLayoutType::PAGED || p_page_index >= buf.extra.paged.page_count) return false;

    PagedBufferState& ps = paged_states[idx];
    if (!ps.configured || ps.page_offsets[p_page_index] == INVALID_PAGE_OFFSET) return false;
    if (ps.pin_counts[p_page_index] == std::numeric_limits<uint16_t>::max()) return false;

    ps.pin_counts[p_page_index]++;
    return true;
}

bool MemoryManagerDOD::unpin_page(uint32_t p_id, uint32_t p_page_index) {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return false;

    const uint32_t idx = id_to_index[p_id];
    const MemoryBufferPOD& buf = buffers[idx];
    if (buf.layout_type != BufferLayoutType::PAGED || p_page_index >= buf.extra.paged.page_count) return false;

    PagedBufferState& ps = paged_states[idx];
    if (!ps.configured || ps.pin_counts[p_page_index] == 0) return false;

    ps.pin_counts[p_page_index]--;
    return true;
}

void MemoryManagerDOD::mark_page_dirty(uint32_t p_id, uint32_t p_page_index, bool p_dirty) {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return;

    const uint32_t idx = id_to_index[p_id];
    const MemoryBufferPOD& buf = buffers[idx];
    if (buf.layout_type != BufferLayoutType::PAGED || p_page_index >= buf.extra.paged.page_count) return;

    PagedBufferState& ps = paged_states[idx];
    if (!ps.configured || ps.page_offsets[p_page_index] == INVALID_PAGE_OFFSET) return;

    ps.dirty_flags[p_page_index] = p_dirty ? 1 : 0;
}

bool MemoryManagerDOD::is_page_dirty(uint32_t p_id, uint32_t p_page_index) const {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return false;

    const uint32_t idx = id_to_index[p_id];
    const MemoryBufferPOD& buf = buffers[idx];
    if (buf.layout_type != BufferLayoutType::PAGED || p_page_index >= buf.extra.paged.page_count) return false;

    const PagedBufferState& ps = paged_states[idx];
    return ps.configured && p_page_index < ps.dirty_flags.size() && ps.dirty_flags[p_page_index] != 0;
}

bool MemoryManagerDOD::is_page_resident(uint32_t p_id, uint32_t p_page_index) const {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return false;

    const uint32_t idx = id_to_index[p_id];
    const MemoryBufferPOD& buf = buffers[idx];
    if (buf.layout_type != BufferLayoutType::PAGED || !buf.extra.paged.table_ptr) return false;
    if (p_page_index >= buf.extra.paged.page_count) return false;

    return buf.extra.paged.table_ptr[p_page_index] != nullptr;
}

uint8_t* MemoryManagerDOD::get_page_ptr(uint32_t p_id, uint32_t p_page_index) const {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return nullptr;

    const uint32_t idx = id_to_index[p_id];
    const MemoryBufferPOD& buf = buffers[idx];
    if (buf.layout_type != BufferLayoutType::PAGED || !buf.extra.paged.table_ptr) return nullptr;
    if (p_page_index >= buf.extra.paged.page_count) return nullptr;

    return buf.extra.paged.table_ptr[p_page_index];
}

uint32_t MemoryManagerDOD::get_paged_resident_page_count(uint32_t p_id) const {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return 0;

    const uint32_t idx = id_to_index[p_id];
    const MemoryBufferPOD& buf = buffers[idx];
    if (buf.layout_type != BufferLayoutType::PAGED) return 0;

    const PagedBufferState& ps = paged_states[idx];
    if (ps.configured) return ps.resident_count;

    uint32_t count = 0;
    if (buf.extra.paged.table_ptr) {
        for (uint32_t i = 0; i < buf.extra.paged.page_count; ++i) {
            if (buf.extra.paged.table_ptr[i] != nullptr) count++;
        }
    }
    return count;
}

void MemoryManagerDOD::get_paged_dirty_pages(uint32_t p_id, std::vector<uint32_t>& r_out_pages) const {
    r_out_pages.clear();
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return;

    const uint32_t idx = id_to_index[p_id];
    const MemoryBufferPOD& buf = buffers[idx];
    if (buf.layout_type != BufferLayoutType::PAGED) return;

    const PagedBufferState& ps = paged_states[idx];
    if (!ps.configured) return;

    for (uint32_t p = 0; p < buf.extra.paged.page_count; ++p) {
        if (ps.page_offsets[p] != INVALID_PAGE_OFFSET && ps.dirty_flags[p] != 0) {
            r_out_pages.push_back(p);
        }
    }
}

PagedBufferStats MemoryManagerDOD::get_paged_stats(uint32_t p_id) const {
    PagedBufferStats stats{};
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return stats;

    const uint32_t idx = id_to_index[p_id];
    const MemoryBufferPOD& buf = buffers[idx];
    if (buf.layout_type != BufferLayoutType::PAGED) return stats;

    const PagedBufferState& ps = paged_states[idx];
    stats.total_virtual_pages = buf.extra.paged.page_count;
    stats.page_size_bytes = buf.extra.paged.page_size_bytes;
    stats.max_resident_pages = ps.max_resident_pages;
    stats.pooled_free_pages = static_cast<uint32_t>(ps.free_page_offsets.size());
    stats.commit_count = ps.commit_count;
    stats.evict_count = ps.evict_count;

    if (ps.configured) {
        stats.resident_pages = ps.resident_count;
        for (uint32_t p = 0; p < buf.extra.paged.page_count; ++p) {
            if (ps.page_offsets[p] != INVALID_PAGE_OFFSET) {
                if (ps.pin_counts[p] > 0) stats.pinned_pages++;
                if (ps.dirty_flags[p] != 0) stats.dirty_pages++;
            }
        }
    } else if (buf.extra.paged.table_ptr) {
        for (uint32_t p = 0; p < buf.extra.paged.page_count; ++p) {
            if (buf.extra.paged.table_ptr[p] != nullptr) stats.resident_pages++;
        }
    }
    return stats;
}

void MemoryManagerDOD::configure_buffer_columns(uint32_t p_id, const std::vector<ColumnMetadata>& p_columns) {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock);
    
    // 1. Boundary and State Validation
    if (p_id >= id_to_index.size() || id_to_index[p_id] == 0xFFFFFFFF) return;

    MemoryBufferPOD& buf = buffers[id_to_index[p_id]];
    const uint32_t col_count = std::min(static_cast<uint32_t>(p_columns.size()), static_cast<uint32_t>(MAX_BUFFER_COLUMNS));
    if (buf.layout_type == BufferLayoutType::TILED_SOA && buf.extra.tiled.elements_per_tile == 0) {
        return;
    }

    ColumnMetadata staged[MAX_BUFFER_COLUMNS]{};
    size_t current_offset = 0;
    uint32_t max_alignment = 1;
    uint32_t total_element_size = 0;
    uint32_t resolved_element_stride = buf.element_stride;
    uint32_t resolved_tile_stride = buf.extra.tiled.tile_stride_bytes;
    uint32_t sparse_universe = buf.extra.sparse_set.sparse_universe_size;
    uint32_t sparse_dense_off = buf.extra.sparse_set.dense_offset_bytes;
    uint32_t sparse_data_off = buf.extra.sparse_set.data_offset_bytes;

    if (buf.layout_type == BufferLayoutType::SPARSE_SET) {
        if (sparse_universe == 0) {
            sparse_universe = static_cast<uint32_t>(std::max<int64_t>(0, buf.max_elements));
        }
        if (sparse_dense_off == 0) {
            sparse_dense_off = static_cast<uint32_t>(MemoryUtilities::align_to(static_cast<size_t>(sparse_universe) * sizeof(uint32_t), 64));
        }
        if (sparse_data_off == 0) {
            const size_t max_elems = static_cast<size_t>(std::max<int64_t>(0, buf.max_elements));
            sparse_data_off = static_cast<uint32_t>(MemoryUtilities::align_to(static_cast<size_t>(sparse_dense_off) + (max_elems * sizeof(uint32_t)), 64));
        }
        current_offset = sparse_data_off;
    }

    // 2. Structural Layout Calculation (staged cleanly before mutating buf)
    for (uint32_t i = 0; i < col_count; ++i) {
        staged[i] = p_columns[i];
        
        // Ensures the column is exactly one DataType, not a mask combination.
        auto dt_val = static_cast<uint64_t>(staged[i].data_type);
        assert(dt_val != 0 && (dt_val & (dt_val - 1)) == 0 && "Column must be a single leaf DataType!");

        // Track max alignment for AoS padding requirements
        if (staged[i].alignment > max_alignment) {
            max_alignment = staged[i].alignment;
        }

        if (buf.layout_type == BufferLayoutType::SOA) {
            // --- SOA SIMD ALIGNMENT (64-byte / Cache-Line) ---
            staged[i].offset = MemoryUtilities::align_to(current_offset, 64);
            current_offset = staged[i].offset + (static_cast<size_t>(std::max<int64_t>(0, buf.max_elements)) * staged[i].type_size);
        } 
        else if (buf.layout_type == BufferLayoutType::AOS) {
            // --- AOS INTERNAL STRUCT ALIGNMENT ---
            staged[i].offset = MemoryUtilities::align_to(current_offset, staged[i].alignment);
            current_offset = staged[i].offset + staged[i].type_size;
            total_element_size = static_cast<uint32_t>(current_offset);
        }
        else if (buf.layout_type == BufferLayoutType::FLAT || buf.layout_type == BufferLayoutType::PAGED) {
            staged[i].offset = current_offset;
            current_offset += staged[i].type_size;
            total_element_size = static_cast<uint32_t>(current_offset);
        }
        else if (buf.layout_type == BufferLayoutType::SPARSE_SET) {
            staged[i].offset = MemoryUtilities::align_to(current_offset, 64);
            staged[i].secondary_offset = 0; // Sparse ID -> Dense Index table at slice offset 0
            staged[i].tertiary_offset = sparse_dense_off; // Dense Index -> Entity ID table
            current_offset = staged[i].offset + (static_cast<size_t>(std::max<int64_t>(0, buf.max_elements)) * staged[i].type_size);
        }
    }

    // 3. Post-Loop Finalization and Capacity Checks
    if (buf.layout_type == BufferLayoutType::FLAT || buf.layout_type == BufferLayoutType::PAGED) {
        if (total_element_size > 0) {
            resolved_element_stride = total_element_size;
        }
    } 
    else if (buf.layout_type == BufferLayoutType::SOA) {
        if (current_offset > buf.capacity_bytes) return;
    } 
    else if (buf.layout_type == BufferLayoutType::AOS) {
        resolved_element_stride = static_cast<uint32_t>(MemoryUtilities::align_to(total_element_size, max_alignment));
        if (static_cast<size_t>(resolved_element_stride) * static_cast<size_t>(std::max<int64_t>(0, buf.max_elements)) > buf.capacity_bytes) return;
    } 
    else if (buf.layout_type == BufferLayoutType::TILED_SOA) {
        uint32_t tile_size_bytes = 0;
        for (uint32_t i = 0; i < col_count; ++i) {
            const size_t col_align = (staged[i].alignment > 0) ? staged[i].alignment : 1u;
            staged[i].offset = MemoryUtilities::align_to(tile_size_bytes, col_align);
            tile_size_bytes = static_cast<uint32_t>(staged[i].offset + (static_cast<size_t>(buf.extra.tiled.elements_per_tile) * staged[i].type_size));
        }
        resolved_tile_stride = static_cast<uint32_t>(MemoryUtilities::align_to(tile_size_bytes, 64));
        const size_t ept = buf.extra.tiled.elements_per_tile;
        const size_t max_elems = static_cast<size_t>(std::max<int64_t>(0, buf.max_elements));
        const size_t total_tiles = (max_elems + ept - 1) / ept;
        if (total_tiles * resolved_tile_stride > buf.capacity_bytes) return;
    }
    else if (buf.layout_type == BufferLayoutType::SPARSE_SET) {
        if (current_offset > buf.capacity_bytes) return;
        buf.extra.sparse_set.sparse_universe_size = sparse_universe;
        buf.extra.sparse_set.dense_offset_bytes = sparse_dense_off;
        buf.extra.sparse_set.data_offset_bytes = sparse_data_off;
    }

    // 4. Commit staged layout atomically
    buf.column_count = col_count;
    for (uint32_t i = 0; i < col_count; ++i) {
        buf.columns[i] = staged[i];
    }
    buf.element_stride = resolved_element_stride;
    if (buf.layout_type == BufferLayoutType::TILED_SOA) {
        buf.extra.tiled.tile_stride_bytes = resolved_tile_stride;
    }

    buf.version++; // Notify tasks that memory layout has stabilized
}

size_t MemoryManagerDOD::_get_ring_available_read_bytes_unlocked(const MemoryBufferPOD& p_buf) const noexcept {
    if (p_buf.layout_type != BufferLayoutType::RING || p_buf.capacity_bytes == 0) return 0;
    if (p_buf.extra.ring.is_full) return p_buf.capacity_bytes;
    if (p_buf.extra.ring.head_offset >= p_buf.extra.ring.tail_offset) {
        return p_buf.extra.ring.head_offset - p_buf.extra.ring.tail_offset;
    }
    return p_buf.capacity_bytes - p_buf.extra.ring.tail_offset + p_buf.extra.ring.head_offset;
}

bool MemoryManagerDOD::_ring_push_unlocked_rw(uint32_t p_id, const void* p_data, size_t p_size) {
    std::lock_guard<std::mutex> lock(command_ring_mutex);
    if (!p_data || p_size == 0) return false;
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return false;

    MemoryBufferPOD& buf = buffers[id_to_index[p_id]];
    if (buf.layout_type != BufferLayoutType::RING || buf.capacity_bytes == 0 || !buf.master_block_ptr) return false;

    const size_t avail_read = _get_ring_available_read_bytes_unlocked(buf);
    const size_t avail_write = buf.capacity_bytes - avail_read;
    if (p_size > avail_write) {
        return false;
    }

    uint8_t* buffer_start = buf.master_block_ptr + buf.memory_offset;
    const size_t head = buf.extra.ring.head_offset;
    const size_t first = std::min(p_size, buf.capacity_bytes - head);
    std::memcpy(buffer_start + head, p_data, first);
    const size_t second = p_size - first;
    if (second > 0) {
        std::memcpy(buffer_start, static_cast<const uint8_t*>(p_data) + first, second);
    }

    buf.extra.ring.head_offset = (head + p_size) % buf.capacity_bytes;
    buf.extra.ring.is_full = (buf.extra.ring.head_offset == buf.extra.ring.tail_offset);
    return true;
}

bool MemoryManagerDOD::_ring_pop_unlocked_rw(uint32_t p_id, void* r_dest, size_t p_size) {
    std::lock_guard<std::mutex> lock(command_ring_mutex);
    if (!r_dest || p_size == 0) return false;
    if (p_id >= id_to_index.size() || id_to_index[p_id] == INVALID_ID) return false;

    MemoryBufferPOD& buf = buffers[id_to_index[p_id]];
    if (buf.layout_type != BufferLayoutType::RING || buf.capacity_bytes == 0 || !buf.master_block_ptr) return false;

    const size_t avail_read = _get_ring_available_read_bytes_unlocked(buf);
    if (p_size > avail_read) {
        return false;
    }

    const uint8_t* buffer_start = buf.master_block_ptr + buf.memory_offset;
    const size_t tail = buf.extra.ring.tail_offset;
    const size_t first = std::min(p_size, buf.capacity_bytes - tail);
    std::memcpy(r_dest, buffer_start + tail, first);
    const size_t second = p_size - first;
    if (second > 0) {
        std::memcpy(static_cast<uint8_t*>(r_dest) + first, buffer_start, second);
    }

    buf.extra.ring.tail_offset = (tail + p_size) % buf.capacity_bytes;
    buf.extra.ring.is_full = false;
    return true;
}

bool MemoryManagerDOD::ring_push(uint32_t p_id, const void* p_data, size_t p_size) {
    std::shared_lock<std::shared_mutex> rw_lock(manager_rw_lock);
    return _ring_push_unlocked_rw(p_id, p_data, p_size);
}

bool MemoryManagerDOD::ring_pop(uint32_t p_id, void* r_dest, size_t p_size) {
    std::shared_lock<std::shared_mutex> rw_lock(manager_rw_lock);
    return _ring_pop_unlocked_rw(p_id, r_dest, p_size);
}

// =================================================================================
// --- Topological & Semantic Queries ---
// =================================================================================

bool MemoryManagerDOD::buffer_contains_id(uint32_t p_buffer_id, uint32_t p_entity_id) const {
    return get_dense_index(p_buffer_id, p_entity_id) >= 0;
}

int32_t MemoryManagerDOD::get_dense_index(uint32_t p_buffer_id, uint32_t p_entity_id) const {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_buffer_id >= id_to_index.size() || id_to_index[p_buffer_id] == 0xFFFFFFFF) return -1;
    const MemoryBufferPOD& buf = buffers[id_to_index[p_buffer_id]];
    if (buf.layout_type != BufferLayoutType::SPARSE_SET || !buf.master_block_ptr) return -1;

    const uint32_t universe = (buf.extra.sparse_set.sparse_universe_size > 0)
        ? buf.extra.sparse_set.sparse_universe_size
        : static_cast<uint32_t>(std::max<int64_t>(0, buf.max_elements));
    if (p_entity_id >= universe) return -1;
    if ((static_cast<size_t>(p_entity_id) + 1u) * sizeof(uint32_t) > buf.capacity_bytes) return -1;

    const uint8_t* slice_base = buf.master_block_ptr + buf.memory_offset;
    const uint32_t* sparse_array = reinterpret_cast<const uint32_t*>(slice_base);
    const uint32_t dense_idx = sparse_array[p_entity_id];
    if (dense_idx >= static_cast<uint32_t>(std::max<int64_t>(0, buf.current_count))) return -1;

    const uint32_t dense_off = buf.extra.sparse_set.dense_offset_bytes;
    if (dense_off > 0 && static_cast<size_t>(dense_off) + ((static_cast<size_t>(dense_idx) + 1u) * sizeof(uint32_t)) <= buf.capacity_bytes) {
        const uint32_t* dense_array = reinterpret_cast<const uint32_t*>(slice_base + dense_off);
        if (dense_array[dense_idx] != p_entity_id) return -1;
    }

    return static_cast<int32_t>(dense_idx);
}

bool MemoryManagerDOD::buffer_has_column(uint32_t p_buffer_id, uint32_t p_column_id) const {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_buffer_id >= id_to_index.size() || id_to_index[p_buffer_id] == 0xFFFFFFFF) return false;
    const MemoryBufferPOD& buf = buffers[id_to_index[p_buffer_id]];
    
    for (uint32_t i = 0; i < buf.column_count; ++i) {
        if (buf.columns[i].id == p_column_id) return true;
    }
    return false;
}

bool MemoryManagerDOD::buffer_has_data_type(uint32_t p_buffer_id, DataType p_type) const {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_buffer_id >= id_to_index.size() || id_to_index[p_buffer_id] == 0xFFFFFFFF) return false;
    const MemoryBufferPOD& buf = buffers[id_to_index[p_buffer_id]];
    
    for (uint32_t i = 0; i < buf.column_count; ++i) {
        if (buf.columns[i].data_type == p_type) return true;
    }
    return false;
}

int32_t MemoryManagerDOD::get_column_offset(uint32_t p_buffer_id, uint32_t p_column_id) const {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_buffer_id >= id_to_index.size() || id_to_index[p_buffer_id] == 0xFFFFFFFF) return -1;
    const MemoryBufferPOD& buf = buffers[id_to_index[p_buffer_id]];
    
    for (uint32_t i = 0; i < buf.column_count; ++i) {
        if (buf.columns[i].id == p_column_id) return static_cast<int32_t>(buf.columns[i].offset);
    }
    return -1;
}

size_t MemoryManagerDOD::get_ring_available_read_bytes(uint32_t p_buffer_id) const {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_buffer_id >= id_to_index.size() || id_to_index[p_buffer_id] == 0xFFFFFFFF) return 0;
    return _get_ring_available_read_bytes_unlocked(buffers[id_to_index[p_buffer_id]]);
}

size_t MemoryManagerDOD::get_ring_available_write_bytes(uint32_t p_buffer_id) const {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_buffer_id >= id_to_index.size() || id_to_index[p_buffer_id] == 0xFFFFFFFF) return 0;
    const MemoryBufferPOD& buf = buffers[id_to_index[p_buffer_id]];
    if (buf.layout_type != BufferLayoutType::RING) return 0;
    
    return buf.capacity_bytes - _get_ring_available_read_bytes_unlocked(buf);
}

bool MemoryManagerDOD::is_ring_full(uint32_t p_buffer_id) const {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_buffer_id >= id_to_index.size() || id_to_index[p_buffer_id] == 0xFFFFFFFF) return false;
    const MemoryBufferPOD& buf = buffers[id_to_index[p_buffer_id]];
    return (buf.layout_type == BufferLayoutType::RING) && buf.extra.ring.is_full;
}

bool MemoryManagerDOD::is_ring_empty(uint32_t p_buffer_id) const {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_buffer_id >= id_to_index.size() || id_to_index[p_buffer_id] == 0xFFFFFFFF) return true;
    const MemoryBufferPOD& buf = buffers[id_to_index[p_buffer_id]];
    if (buf.layout_type != BufferLayoutType::RING) return true;
    
    return !buf.extra.ring.is_full && (buf.extra.ring.head_offset == buf.extra.ring.tail_offset);
}

uint32_t MemoryManagerDOD::get_paged_allocated_page_count(uint32_t p_buffer_id) const {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_buffer_id >= id_to_index.size() || id_to_index[p_buffer_id] == 0xFFFFFFFF) return 0;
    const MemoryBufferPOD& buf = buffers[id_to_index[p_buffer_id]];
    
    if (buf.layout_type != BufferLayoutType::PAGED) return 0;
    return buf.extra.paged.page_count;
}

bool MemoryManagerDOD::is_page_allocated_for_index(uint32_t p_buffer_id, size_t p_flat_index) const {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_buffer_id >= id_to_index.size() || id_to_index[p_buffer_id] == 0xFFFFFFFF) return false;
    const MemoryBufferPOD& buf = buffers[id_to_index[p_buffer_id]];
    
    if (buf.layout_type != BufferLayoutType::PAGED) return false;
    if (buf.extra.paged.page_size_bytes == 0 || !buf.extra.paged.table_ptr) return false;

    const size_t stride = (buf.element_stride > 0) ? buf.element_stride : 1u;
    const size_t byte_offset = p_flat_index * stride;
    const uint32_t target_page = static_cast<uint32_t>(byte_offset / buf.extra.paged.page_size_bytes);
    
    return target_page < buf.extra.paged.page_count && buf.extra.paged.table_ptr[target_page] != nullptr;
}

uint32_t MemoryManagerDOD::get_tile_count(uint32_t p_buffer_id) const {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_buffer_id >= id_to_index.size() || id_to_index[p_buffer_id] == 0xFFFFFFFF) return 0;
    const MemoryBufferPOD& buf = buffers[id_to_index[p_buffer_id]];
    
    if (buf.layout_type != BufferLayoutType::TILED_SOA || buf.extra.tiled.elements_per_tile == 0) return 0;
    return static_cast<uint32_t>((buf.max_elements + buf.extra.tiled.elements_per_tile - 1) / buf.extra.tiled.elements_per_tile);
}

uint32_t MemoryManagerDOD::get_elements_per_tile(uint32_t p_buffer_id) const {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    if (p_buffer_id >= id_to_index.size() || id_to_index[p_buffer_id] == 0xFFFFFFFF) return 0;
    const MemoryBufferPOD& buf = buffers[id_to_index[p_buffer_id]];
    
    if (buf.layout_type != BufferLayoutType::TILED_SOA) return 0;
    return buf.extra.tiled.elements_per_tile;
}

// =================================================================================

bool MemoryManagerDOD::_bake_grant_core(GrantPartPOD* r_parts, uint32_t max_parts, uint32_t& r_part_count, uint64_t& r_uniform_handle, std::span<const GrantPartPOD> p_requirements, bool p_needs_gpu) {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);

    godot::Array uniforms;

    auto rollback_write_masks = [&](size_t p_count) {
        for (size_t k = 0; k < p_count; ++k) {
            if (r_parts[k].access_mode != BufferAccessMode::READ) {
                _check_and_apply_selection_to_mask(r_parts[k].buffer_id, r_parts[k].selection, false);
            }
        }
        r_part_count = 0;
    };

    for (size_t i = 0; i < p_requirements.size(); ++i) {
        const GrantPartPOD& req = p_requirements[i];
        if (req.buffer_id >= id_to_index.size() || id_to_index[req.buffer_id] == 0xFFFFFFFF) {
            rollback_write_masks(i);
            return false;
        }
        
        uint32_t idx = id_to_index[req.buffer_id];
        MemoryBufferPOD& buf = buffers[idx];
        MemoryBufferSelectionPOD selection = req.selection;
        
        // This binds the new anti-grant pointers
        _resolve_selection_pointers(req.buffer_id, selection);

        if (req.access_mode != BufferAccessMode::READ) {
            if (_check_and_apply_selection_to_mask(req.buffer_id, selection, true)) {
                rollback_write_masks(i);
                return false;
            }
        }

        if (p_needs_gpu && rd) {
            if (!buffer_gpu_rids[idx].is_valid()) {
                buffer_gpu_rids[idx] = rd->storage_buffer_create(buf.capacity_bytes);
                buffer_dirty_flags[idx] |= 0x1; 
            }
            if (buffer_dirty_flags[idx] & 0x1) {
                _sync_buffer_to_vram(idx);
            }

            godot::Ref<godot::RDUniform> u; u.instantiate();
            u->set_uniform_type(godot::RenderingDevice::UNIFORM_TYPE_STORAGE_BUFFER);
            u->set_binding(static_cast<int>(i));
            u->add_id(buffer_gpu_rids[idx]);
            uniforms.push_back(u);
        }

        r_parts[i] = req; 
        r_parts[i].selection = selection;
        r_parts[i].buffer_version_at_issue = buf.version;
        
        uint8_t* buffer_start = buf.master_block_ptr + buf.memory_offset;
        
        switch (buf.layout_type) {
            case BufferLayoutType::AOS:
                r_parts[i].raw_base_ptr = buffer_start;
                r_parts[i].element_stride = buf.element_stride;
                r_parts[i].capacity_bytes = static_cast<uint32_t>(buf.capacity_bytes);
                break;
            case BufferLayoutType::TILED_SOA: {
                r_parts[i].raw_base_ptr = buffer_start;
                uint32_t resolved_stride = buf.element_stride;
                for (uint32_t c = 0; c < buf.column_count; ++c) {
                    if (buf.columns[c].id == req.column_id) {
                        resolved_stride = static_cast<uint32_t>(buf.columns[c].offset);
                        break;
                    }
                }
                r_parts[i].element_stride = resolved_stride;
                r_parts[i].capacity_bytes = static_cast<uint32_t>(buf.capacity_bytes);
                break;
            }
            case BufferLayoutType::SOA:
            case BufferLayoutType::SPARSE_SET:
                for (uint32_t c = 0; c < buf.column_count; ++c) {
                    if (buf.columns[c].id == req.column_id) {
                        r_parts[i].raw_base_ptr = buffer_start + buf.columns[c].offset;
                        r_parts[i].element_stride = buf.columns[c].type_size;
                        r_parts[i].capacity_bytes = static_cast<uint32_t>(buf.max_elements * buf.columns[c].type_size);
                        break;
                    }
                }
                break;
            case BufferLayoutType::PAGED:
                r_parts[i].raw_base_ptr = reinterpret_cast<uint8_t*>(buf.extra.paged.table_ptr);
                r_parts[i].element_stride = (buf.element_stride > 0)
                    ? buf.element_stride
                    : (r_parts[i].element_stride > 0 ? r_parts[i].element_stride : 1u);
                r_parts[i].capacity_bytes = static_cast<uint32_t>(buf.extra.paged.page_count * sizeof(uint8_t*));
                break;
            case BufferLayoutType::RING:
                r_parts[i].raw_base_ptr = buffer_start;
                r_parts[i].element_stride = (buf.element_stride > 0)
                    ? buf.element_stride
                    : (r_parts[i].element_stride > 0 ? r_parts[i].element_stride : 1u);
                r_parts[i].capacity_bytes = static_cast<uint32_t>(buf.capacity_bytes);
                break;
            case BufferLayoutType::FLAT:
                r_parts[i].raw_base_ptr = buffer_start;
                if (buf.element_stride > 0) {
                    r_parts[i].element_stride = buf.element_stride;
                } else if (r_parts[i].element_stride == 0) {
                    r_parts[i].element_stride = 1;
                }
                r_parts[i].capacity_bytes = static_cast<uint32_t>(buf.capacity_bytes);
                break;
            case BufferLayoutType::NONE:
                break;
        }
        r_part_count++;
    }

    if (rd && !uniforms.is_empty()) {
        godot::RID rid = rd->uniform_set_create(uniforms, godot::RID(), 0);
        r_uniform_handle = rid.get_id(); 
    }

    return true;
}

void MemoryManagerDOD::_release_grant_core(GrantPartPOD* p_parts, uint32_t p_part_count, uint64_t& r_uniform_handle) {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    
    if (rd && r_uniform_handle != 0) {
        godot::RID rid;
        *(reinterpret_cast<uint64_t*>(&rid)) = r_uniform_handle;
        if (rid.is_valid()) rd->free_rid(rid);
        r_uniform_handle = 0;
    }

    for (uint32_t i = 0; i < p_part_count; ++i) {
        GrantPartPOD& part = p_parts[i];
        if (part.access_mode != BufferAccessMode::READ) {
            if (part.buffer_id >= id_to_index.size() || id_to_index[part.buffer_id] == INVALID_ID) continue;
            uint32_t idx = id_to_index[part.buffer_id];
            
            GpuSyncCommand cmd { part.buffer_id, 0, buffers[idx].capacity_bytes };
            
            if (!_ring_push_unlocked_rw(system_command_ring_id, &cmd, sizeof(GpuSyncCommand))) {
                lock.unlock();
                flush_gpu_updates();
                lock.lock();
                if (part.buffer_id >= id_to_index.size() || id_to_index[part.buffer_id] == INVALID_ID) continue;
                idx = id_to_index[part.buffer_id];
                _ring_push_unlocked_rw(system_command_ring_id, &cmd, sizeof(GpuSyncCommand));
            }
            
            buffer_dirty_flags[idx] |= 0x1;

            _check_and_apply_selection_to_mask(part.buffer_id, part.selection, false);
        }
    }
}

void MemoryManagerDOD::_sync_buffer_to_vram(uint32_t p_index) {
    if (!rd) return;
    MemoryBufferPOD& buf = buffers[p_index];
    godot::RID rid = buffer_gpu_rids[p_index];
    if (!rid.is_valid() || buf.capacity_bytes == 0) return;

    godot::PackedByteArray data;
    data.resize(static_cast<int64_t>(buf.capacity_bytes));
    if (buf.layout_type == BufferLayoutType::PAGED && buf.extra.paged.table_ptr && buf.extra.paged.page_size_bytes > 0) {
        std::memset(data.ptrw(), 0, buf.capacity_bytes);
        const size_t page_size = buf.extra.paged.page_size_bytes;
        for (uint32_t p = 0; p < buf.extra.paged.page_count; ++p) {
            const uint8_t* page_ptr = buf.extra.paged.table_ptr[p];
            if (page_ptr) {
                const size_t dst_off = static_cast<size_t>(p) * page_size;
                if (dst_off + page_size <= buf.capacity_bytes) {
                    std::memcpy(data.ptrw() + dst_off, page_ptr, page_size);
                }
            }
        }
    } else if (buf.master_block_ptr) {
        std::memcpy(data.ptrw(), buf.master_block_ptr + buf.memory_offset, buf.capacity_bytes);
    }
    
    rd->buffer_update(rid, 0, buf.capacity_bytes, data);
    buffer_dirty_flags[p_index] &= ~0x1; 
}


void MemoryManagerDOD::populate_inverse_selection(uint32_t p_buffer_id, MemoryBufferSelectionPOD& r_selection) {
    const MemoryBufferPOD* buffer = get_buffer(p_buffer_id);
    if (!buffer) return;

    r_selection.mode = SelectionMode::DENSE;
    r_selection.capacity = buffer->max_elements;
    r_selection.target_buffer_id = p_buffer_id;

    const size_t qwords = (r_selection.capacity + 63) >> 6;
    uint64_t* target_mask = r_selection.data.bitset;
    if (!target_mask) return;

    // global_unclaimed_masks already stores 1 = Unclaimed (Available), 0 = Claimed.
    // Copy available bits (and preserve any bits already claimed by this grant).
    const uint64_t* global_mask = nullptr;
    if (p_buffer_id < global_unclaimed_masks.size() && !global_unclaimed_masks[p_buffer_id].empty()) {
        global_mask = global_unclaimed_masks[p_buffer_id].data();
    }

    if (global_mask) {
        CollisionUtils::apply_union(target_mask, global_mask, qwords);
    } else {
        CollisionUtils::fill_all(target_mask, qwords);
    }

    const uint32_t tail_bits = r_selection.capacity & 63;
    if (tail_bits != 0) {
        target_mask[qwords - 1] &= (1ULL << tail_bits) - 1;
    }

    r_selection.element_count = SelectionUtils::get_popcount(target_mask, r_selection.capacity);
    r_selection.selection_version++;
}

void MemoryManagerDOD::flush_gpu_updates() {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock); 
    if (!rd) return;

    GpuSyncCommand cmd;
    while (_ring_pop_unlocked_rw(system_command_ring_id, &cmd, sizeof(GpuSyncCommand))) {
        if (cmd.buffer_id >= id_to_index.size() || id_to_index[cmd.buffer_id] == 0xFFFFFFFF) continue;
        uint32_t idx = id_to_index[cmd.buffer_id];
        if (buffer_dirty_flags[idx] & 0x1) {
            _sync_buffer_to_vram(idx);
        }
    }
}

void MemoryManagerDOD::_rebase_master_block_unlocked(size_t p_new_capacity) {
    if (p_new_capacity <= master_capacity) return;

#if defined(_MSC_VER)
    uint8_t* new_block = static_cast<uint8_t*>(_aligned_malloc(p_new_capacity, CACHE_LINE_SIZE));
#else
    uint8_t* new_block = static_cast<uint8_t*>(std::aligned_alloc(CACHE_LINE_SIZE, p_new_capacity));
#endif

    if (master_block_ptr && master_used > 0) {
        std::memcpy(new_block, master_block_ptr, master_used);
    }
    // Zero-initialize the newly added capacity region
    std::memset(new_block + master_used, 0, p_new_capacity - master_used);

    if (master_block_ptr) {
#if defined(_MSC_VER)
        _aligned_free(master_block_ptr);
#else
        std::free(master_block_ptr);
#endif
    }

    master_block_ptr = new_block;
    master_capacity = p_new_capacity;
    global_version++;
    rebase_count++;

    for (uint32_t b_idx = 0; b_idx < buffers.size(); ++b_idx) {
        MemoryBufferPOD& buf = buffers[b_idx];
        if (buf.buffer_id >= id_to_index.size() || id_to_index[buf.buffer_id] != b_idx) continue;

        buf.master_block_ptr = master_block_ptr;
        buf.version++; 
        
        if (buf.layout_type == BufferLayoutType::PAGED && buf.extra.paged.table_ptr) {
            const PagedBufferState& ps = paged_states[b_idx];
            if (ps.configured && ps.page_offsets.size() == buf.extra.paged.page_count) {
                for (uint32_t p = 0; p < buf.extra.paged.page_count; ++p) {
                    const size_t off = ps.page_offsets[p];
                    buf.extra.paged.table_ptr[p] = (off != INVALID_PAGE_OFFSET) ? (master_block_ptr + off) : nullptr;
                }
            } else {
                uint8_t* buffer_start = buf.master_block_ptr + buf.memory_offset;
                for (uint32_t p = 0; p < buf.extra.paged.page_count; ++p) {
                    buf.extra.paged.table_ptr[p] = buffer_start + (static_cast<size_t>(p) * buf.extra.paged.page_size_bytes);
                }
            }
        }
        
        buffer_dirty_flags[b_idx] |= 0x1; 
    }
}

void MemoryManagerDOD::rebase_master_block(size_t p_new_capacity) {
    std::unique_lock<std::shared_mutex> lock(manager_rw_lock);
    _rebase_master_block_unlocked(p_new_capacity);
}

MemoryBufferPOD* MemoryManagerDOD::get_buffer(uint32_t p_id) {
    if (p_id >= id_to_index.size() || id_to_index[p_id] == 0xFFFFFFFF) return nullptr;
    return &buffers[id_to_index[p_id]];
}

const MemoryBufferPOD* MemoryManagerDOD::get_buffer(uint32_t p_id) const {
    if (p_id >= id_to_index.size() || id_to_index[p_id] == 0xFFFFFFFF) return nullptr;
    return &buffers[id_to_index[p_id]];
}

godot::String MemoryManagerDOD::get_allocation_report() const {
    std::shared_lock<std::shared_mutex> lock(manager_rw_lock);
    godot::String report = "\n=== DOD Memory Manager Physical Allocation Report ===\n";
    
    float master_mb = master_capacity / (1024.0f * 1024.0f);
    float master_used_mb = master_used / (1024.0f * 1024.0f);
    float transient_mb = transient_capacity / (1024.0f * 1024.0f);

    size_t total_free_bytes = 0;
    for (const auto& fb : free_blocks) {
        total_free_bytes += fb.size;
    }
    uint32_t active_buffer_count = 0;
    for (uint32_t i = 0; i < buffers.size(); ++i) {
        if (buffers[i].buffer_id < id_to_index.size() && id_to_index[buffers[i].buffer_id] == i) {
            active_buffer_count++;
        }
    }
    const float frag_ratio = (master_capacity > 0)
        ? static_cast<float>(static_cast<double>(total_free_bytes) / static_cast<double>(master_capacity))
        : 0.0f;

    report += "Master Block Capacity: " + godot::String::num(master_mb, 2) + " MB\n";
    report += "Master Block Used:     " + godot::String::num(master_used_mb, 2) + " MB\n";
    report += "Transient Capacity:    " + godot::String::num(transient_mb, 2) + " MB\n";
    report += "Active Buffers:        " + godot::String::num_int64(active_buffer_count) + "\n";
    report += "Free Blocks:           " + godot::String::num_int64(free_blocks.size()) + " (" + godot::String::num(frag_ratio * 100.0f, 1) + "% frag)\n";
    report += "Rebase Count:          " + godot::String::num_int64(rebase_count) + "\n";
    report += "Active Scale Factor:   " + godot::String::num(active_scale_factor, 2) + "x\n";
    report += "------------------------------------------------------\n";

    for (size_t i = 0; i < buffers.size(); ++i) {
        const MemoryBufferPOD& buf = buffers[i];
        if (buf.buffer_id >= id_to_index.size() || id_to_index[buf.buffer_id] != i) continue;
        
        godot::String layout_str = "UNKNOWN";
        switch(buf.layout_type) {
            case BufferLayoutType::FLAT: layout_str = "FLAT"; break;
            case BufferLayoutType::AOS: layout_str = "AOS"; break;
            case BufferLayoutType::SOA: layout_str = "SOA"; break;
            case BufferLayoutType::SPARSE_SET: layout_str = "SPARSE_SET"; break;
            case BufferLayoutType::TILED_SOA: layout_str = "TILED_SOA"; break;
            case BufferLayoutType::RING: layout_str = "RING"; break;
            case BufferLayoutType::PAGED: layout_str = "PAGED"; break;
            default: break;
        }

        float kb = buf.capacity_bytes / 1024.0f;
        report += "  [Buffer " + godot::String::num_int64(buf.buffer_id) + "] ";
        report += layout_str.rpad(12) + " | ";
        report += godot::String::num_int64(buf.capacity_bytes).lpad(8) + " bytes ";
        report += "(" + godot::String::num(kb, 2) + " KB)\n";
    }
    
    report += "======================================================\n";
    return report;
}

} // namespace ideam::core