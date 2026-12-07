#pragma once

/**
 * @file memory_inspectors.h
 * @brief Lightweight read-only snapshot objects inspecting DOD memory selections and grants.
 *
 * @note Thread-safety: Snapshot instances store value copies (never raw DOD pointers) and are safe
 *       to pass across Godot scripts on the main thread.
 */

#include "export.h"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include "godot/memory/memory_buffer_selection_resource.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/memory_grant_pod.h"
#include "core/memory/memory_manager_dod.h"

namespace ideam::godot_ext {

/**
 * @brief Read-only snapshot of a `core::MemoryBufferSelectionPOD` or emulated selection resource.
 */
class IDEAM_FOUNDATION_API MemorySelectionInspector : public godot::RefCounted {
    GDCLASS(MemorySelectionInspector, godot::RefCounted)

private:
    int64_t element_count = 0;
    uint32_t target_buffer_id = 0;
    uint64_t buffer_version = 0;
    godot::String selection_mode_name;
    bool valid = false;

protected:
    static void _bind_methods();

public:
    MemorySelectionInspector() = default;
    ~MemorySelectionInspector() override = default;

    /** @brief Populates this snapshot from a live `core::MemoryBufferSelectionPOD`. */
    void initialize_from_pod(const core::MemoryBufferSelectionPOD& p_pod);

    /**
     * @brief Populates an emulated snapshot from an offline `MemoryBufferSelectionResource`.
     * @param p_res Selection schema resource.
     * @param p_capacity Capacity hint (unused for offline schema snapshots).
     * @param p_target_id Target buffer index.
     */
    void setup_emulated_selection(
            const godot::Ref<MemoryBufferSelectionResource>& p_res,
            int p_capacity,
            uint32_t p_target_id);

    /** @brief Returns the number of selected elements in the snapshot. */
    [[nodiscard]] int get_element_count() const { return static_cast<int>(element_count); }
    /** @brief Returns the target buffer ID associated with the selection. */
    [[nodiscard]] int get_target_buffer_id() const { return static_cast<int>(target_buffer_id); }
    /** @brief Returns the buffer version captured when the snapshot was built. */
    [[nodiscard]] int get_buffer_version() const { return static_cast<int>(buffer_version); }
    /** @brief Returns a human-readable selection mode label. */
    [[nodiscard]] godot::String get_selection_mode_string() const { return selection_mode_name; }
    /** @brief Returns `true` when the underlying selection snapshot is valid. */
    [[nodiscard]] bool is_valid() const { return valid; }
};

/**
 * @brief Non-blocking read-only snapshot of an active or emulated `MemoryGrantPOD`.
 */
class IDEAM_FOUNDATION_API MemoryGrantInspector : public godot::RefCounted {
    GDCLASS(MemoryGrantInspector, godot::RefCounted)

private:
    uint64_t manager_version = 0;
    bool active = false;
    bool emulated = false;

    bool error_state = false;
    bool dirty_state = false;

    godot::TypedArray<godot::Dictionary> part_snapshots;

protected:
    static void _bind_methods();

public:
    MemoryGrantInspector() = default;
    ~MemoryGrantInspector() override = default;

    /** @brief Populates this snapshot from a live `core::MemoryGrantPOD` variant. */
    template <core::IsMemoryGrant TGrant>
    void initialize_from_grant(const TGrant& p_grant) {
        manager_version = p_grant.manager_version_at_issue;
        active = p_grant.active;
        error_state = !p_grant.is_valid();
        dirty_state = false;

        part_snapshots.clear();

        for (uint32_t i = 0; i < p_grant.part_count; ++i) {
            const core::GrantPartPOD& part = p_grant.parts[i];

            godot::Dictionary dict;
            dict["buffer_id"] = part.buffer_id;
            dict["access_mode"] = part.access_mode == core::BufferAccessMode::WRITE ? "WRITE" : "READ";
            dict["element_stride"] = part.element_stride;
            dict["element_count"] = part.selection.element_count;
            dict["capacity"] = part.selection.capacity;

            part_snapshots.push_back(dict);
        }
    }

    /**
     * @brief Injects an emulated layout state derived from setup-time schema data.
     * @param p_mock_parts Array of grant-part telemetry dictionaries.
     */
    void setup_emulated_grant(const godot::TypedArray<godot::Dictionary>& p_mock_parts);

    /** @brief Returns the `MemoryManagerDOD` version captured by this grant snapshot. */
    [[nodiscard]] int get_manager_version() const { return static_cast<int>(manager_version); }
    /** @brief Returns `true` when the grant is currently active. */
    [[nodiscard]] bool is_active() const { return active; }
    /** @brief Returns `true` when populated via offline schema emulation. */
    [[nodiscard]] bool is_emulated() const { return emulated; }
    /** @brief Returns the number of `GrantPartPOD` snapshots contained in this grant. */
    [[nodiscard]] int get_part_count() const { return static_cast<int>(part_snapshots.size()); }

    /** @brief Returns the telemetry dictionary for grant part `p_index` (empty if out of bounds). */
    [[nodiscard]] godot::Dictionary get_part_snapshot(int p_index) const;
    /** @brief Returns `true` if grant validation reported structural errors. */
    [[nodiscard]] bool has_error() const { return error_state; }
    /** @brief Returns `true` if the grant snapshot is stale relative to buffer mutations. */
    [[nodiscard]] bool is_dirty() const { return dirty_state; }

    /** @brief Returns all target buffer IDs referenced by parts in this grant. */
    [[nodiscard]] godot::PackedInt32Array get_buffer_ids() const;
};

} // namespace ideam::godot_ext