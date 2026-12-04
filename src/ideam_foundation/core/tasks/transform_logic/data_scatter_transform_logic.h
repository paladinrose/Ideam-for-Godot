#pragma once

#include "core/memory/memory_common.h"
#include "core/memory/memory_manager_dod.h"
#include "core/memory/memory_buffer_selection_pod.h"
#include "core/memory/views/single_element_view.h"
#include "core/memory/views/strategies.h"
#include "core/tasks/i_native_task.h"
#include "transform_logic_traits.h"
#include <vector>

namespace ideam::core {

/**
 * DataScatterTransformLogic<T>
 * Writes data from a Source Buffer into the Target Buffer according to an Index Map.
 * Restores physical SoA cache contiguity after logical sorting or spatial hashing.
 */
template <typename T>
struct alignas(64) DataScatterTransformLogic {
    using ValueType       = T;
    using DefaultStrategy = FlatStrategy;
    using DefaultView     = SingleElementView<T, DefaultStrategy>;

    // --- DOD Contract Requirements ---
    static constexpr ViewCapability required_capabilities = ViewCapability::LINEAR_ACCESS;
    static constexpr BufferLayoutType required_layouts    = BufferLayoutType::ANY_LINEAR;
    static constexpr DataType required_types              = DataType::ANY;
    
    // --- Explicit Spatial Contracts ---
    static constexpr size_t dimensions = 0; // Point-based lookup
    static constexpr bool requires_static_kernel = false;
    static constexpr size_t kernel_size = 0;
    
    static constexpr size_t transient_workspace_bytes     = 0;

    static constexpr std::string_view display_name = "Data Scatter";
    static constexpr std::string_view ui_category  = "Memory Routing";
    
    // --- Configuration ---
    uint32_t target_buffer_id = INVALID_ID; 
    uint32_t source_buffer_id = INVALID_ID;
    
    // The sorted index map provided by DataSortTransformLogic or SpatialHash task
    const std::vector<int64_t>* input_index_map = nullptr;

    static godot::Array get_ui_properties() {
        godot::Array props;

        godot::Dictionary source_prop;
        source_prop["name"] = "source_buffer_id";
        source_prop["type"] = godot::Variant::INT;
        source_prop["hint_string"] = "buffer_option";

        props.push_back(source_prop);

        return props; 
    }
    
    [[nodiscard]] inline uint32_t get_target_buffer_id() const {
        return target_buffer_id;
    }
    
    void apply_properties(const godot::Dictionary& p_props) noexcept {
        if (p_props.has("source_buffer_id")) {
            source_buffer_id = static_cast<uint32_t>(p_props["source_buffer_id"]);
        }
    }
    
    template <typename T_View, typename T_Strategy>
    inline void execute(const TaskContextPOD& context, const T_View& main_view) const {
        if (!input_index_map || input_index_map->empty()) return;

        const GrantPartPOD* src_part = context.get_grant_part(source_buffer_id);
        if (!src_part) return;

        const T* source_data = reinterpret_cast<const T*>(src_part->raw_base_ptr);
        const int64_t count = static_cast<int64_t>(input_index_map->size());
        const int64_t* indices = input_index_map->data();

        // The Hot Loop: Random read (source), Linear write (main_view).
        // This is why we scatter: to pay the random-access penalty exactly once per frame.
        for (int64_t i = 0; i < count; ++i) {
            _write_view(main_view, i, source_data[indices[i]]);
        }
    }

private:
template <typename T_View>
    #if defined(_MSC_VER)
        [[msvc::forceinline]]
    #else
        [[gnu::always_inline]]
    #endif
    inline void _write_view(const T_View& p_view, int64_t idx, const T& value) const {
        if constexpr (std::is_pointer_v<decltype(p_view[idx])>) {
            *reinterpret_cast<T*>(p_view[idx]) = value;
        } 
        // --- DOD PROXY WRITE ---
        else if constexpr (requires { p_view[idx].write(); }) {
            p_view[idx] = value;
        } 
        // --- ATOMIC REFERENCE STORE ---
        else if constexpr (requires { p_view[idx].store(value); }) {
            p_view[idx].store(value);
        } 
        // --- STANDARD REFERENCE FALLBACK ---
        else {
            (void)(p_view[idx] = value); 
        }
    }
};

} // namespace ideam::core
