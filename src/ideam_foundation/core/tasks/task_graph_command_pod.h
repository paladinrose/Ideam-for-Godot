#pragma once

#include <cstdint>
#include <cstddef>
#include <cstring>
#include <type_traits>

namespace ideam::core {

/**
 * Tier1CommandType
 * Standardized command signatures for deferred end-of-graph structural mutations
 * processed in TaskGraphDOD::_process_tier1_commands().
 */
enum class Tier1CommandType : uint32_t {
    BUBBLE_SELECTION    = 0x5E1EC710, // SubGraph selection bubbling (compat with BubbleSelectionCommand)
    RESIZE_BUFFER       = 0x5245535A, // "RESZ" -> MemoryManagerDOD::resize_buffer()
    FREE_BUFFER         = 0x46524545, // "FREE" -> MemoryManagerDOD::free_buffer()
    CREATE_BUFFER       = 0x43524541, // "CREA" -> Deferred buffer creation
    SCALE_MEMORY_BUDGET = 0x5343414C, // "SCAL" -> MemoryManagerDOD::apply_memory_scale()
    COMPACT_STEP        = 0x434D5054  // "CMPT" -> MemoryManagerDOD::compact_step()
};

/**
 * Tier1CommandHeader
 * Fixed 16-byte header shared by all Tier 1 structural commands so readers can
 * safely dispatch known commands and skip unknown commands via byte_size.
 */
struct Tier1CommandHeader {
    Tier1CommandType type;
    uint32_t byte_size;        // Total bytes including this header (8-byte aligned)
    uint32_t target_buffer_id;
    uint32_t flags;            // Command-specific flags (e.g., bit 0 = shrink_master_block)
};
static_assert(sizeof(Tier1CommandHeader) == 16, "Tier1CommandHeader must be exactly 16 bytes!");

struct Tier1ResizeBufferCommand {
    Tier1CommandHeader header;
    uint64_t new_size_bytes;
};

struct Tier1FreeBufferCommand {
    Tier1CommandHeader header;
};

struct Tier1ScaleMemoryBudgetCommand {
    Tier1CommandHeader header;
    float scale_factor;
    uint32_t reserved;
};

struct Tier1CompactStepCommand {
    Tier1CommandHeader header;
    uint64_t max_bytes_budget;
};

/**
 * TaskGraphCommandPOD
 * A raw byte bump-allocator for deferring Tier 1 Physical Extensions
 * (e.g., buffer resizing, freeing, compaction, adaptive budget scaling) to the
 * end of the graph cycle (Unity-ECB style) without touching memory mid-wave.
 */
struct TaskGraphCommandPOD {
    uint8_t* arena_ptr = nullptr;
    uint32_t write_offset = 0;
    uint32_t capacity = 0;

    /**
     * push_command
     * Serializes an arbitrary POD struct into the Tier 1 buffer.
     */
    template <typename T>
    inline bool push_command(const T& p_cmd) noexcept {
        static_assert(std::is_trivially_copyable_v<T>, "Tier 1 commands must be trivially copyable PODs.");
        if (!arena_ptr || write_offset + sizeof(T) > capacity) return false;
        std::memcpy(arena_ptr + write_offset, &p_cmd, sizeof(T));
        write_offset += static_cast<uint32_t>(sizeof(T));
        return true;
    }

    inline bool push_resize_buffer(uint32_t p_buffer_id, size_t p_new_size_bytes) noexcept {
        Tier1ResizeBufferCommand cmd{
            Tier1CommandHeader{ Tier1CommandType::RESIZE_BUFFER, static_cast<uint32_t>(sizeof(Tier1ResizeBufferCommand)), p_buffer_id, 0 },
            static_cast<uint64_t>(p_new_size_bytes)
        };
        return push_command(cmd);
    }

    inline bool push_free_buffer(uint32_t p_buffer_id) noexcept {
        Tier1FreeBufferCommand cmd{
            Tier1CommandHeader{ Tier1CommandType::FREE_BUFFER, static_cast<uint32_t>(sizeof(Tier1FreeBufferCommand)), p_buffer_id, 0 }
        };
        return push_command(cmd);
    }

    inline bool push_scale_memory_budget(float p_scale_factor, bool p_shrink_master_block = false) noexcept {
        Tier1ScaleMemoryBudgetCommand cmd{
            Tier1CommandHeader{ Tier1CommandType::SCALE_MEMORY_BUDGET, static_cast<uint32_t>(sizeof(Tier1ScaleMemoryBudgetCommand)), 0, p_shrink_master_block ? 1u : 0u },
            p_scale_factor,
            0
        };
        return push_command(cmd);
    }

    inline bool push_compact_step(size_t p_max_bytes_budget) noexcept {
        Tier1CompactStepCommand cmd{
            Tier1CommandHeader{ Tier1CommandType::COMPACT_STEP, static_cast<uint32_t>(sizeof(Tier1CompactStepCommand)), 0, 0 },
            static_cast<uint64_t>(p_max_bytes_budget)
        };
        return push_command(cmd);
    }
    
    inline void reset() noexcept {
        write_offset = 0;
    }
};

} // namespace ideam::core
