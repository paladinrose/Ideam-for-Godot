#pragma once

/**
 * @file memory_graph_node.h
 * @brief Visual GraphNode displaying `MemoryGrantResource` configuration and live DOD telemetry.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "core/memory/memory_buffer_pod.h"
#include "godot/graphs/ideam_graph_node.h"
#include "godot/memory/memory_graph_node_resource.h"
#include "godot/memory/memory_inspectors.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/classes/texture_rect.hpp>

#include <unordered_map>

namespace ideam::godot_ext {

/**
 * @brief Bitmask defining memory capability/strategy traits exposed by a graph node port.
 */
enum MemoryGraphPortTraits : uint32_t {
    TRAIT_NONE           = 0,
    TRAIT_LINEAR_ACCESS  = 1 << 0,
    TRAIT_SPATIAL_ACCESS = 1 << 1,
    TRAIT_SIMD_ACCESS    = 1 << 2,
    TRAIT_RANDOM_ACCESS  = 1 << 3,
    TRAIT_VIRTUAL_MEMORY = 1 << 4,
    TRAIT_IS_SPATIAL     = 1 << 5,
    TRAIT_IS_PAGED       = 1 << 6
};

/**
 * @brief Memory-aware `IdeamGraphNode` displaying grant parts, layout icons, and snapshot telemetry.
 */
class IDEAM_FOUNDATION_API MemoryGraphNode : public IdeamGraphNode {
    GDCLASS(MemoryGraphNode, IdeamGraphNode)

public:
    enum LayoutHeaderState {
        HEADER_VALID,
        HEADER_ERROR
    };

    enum TelemetryBadgeState {
        TELEMETRY_INACTIVE,
        TELEMETRY_ACTIVE,
        TELEMETRY_DIRTY,
        TELEMETRY_ERROR
    };

private:
    godot::Ref<MemoryGrantInspector> latest_grant_snapshot;

    godot::HBoxContainer* memory_controls_hb = nullptr;
    godot::Button* inspect_memory_btn = nullptr;
    godot::Button* request_grant_btn = nullptr;
    godot::TextureRect* telemetry_badge = nullptr;

    godot::OptionButton* grant_selector_btn = nullptr;
    godot::TypedArray<MemoryGrantResource> cached_dropdown_grants;

    LayoutHeaderState header_state = HEADER_VALID;
    TelemetryBadgeState telemetry_state = TELEMETRY_INACTIVE;

    [[nodiscard]] godot::Ref<godot::Texture2D> _get_icon_for_layout(core::BufferLayoutType p_layout) const;
    [[nodiscard]] godot::Ref<godot::Texture2D> _get_telemetry_badge_icon(TelemetryBadgeState p_state) const;

protected:
    std::unordered_map<int, uint32_t> input_port_signatures;
    std::unordered_map<int, uint32_t> output_port_signatures;

    std::unordered_map<int, core::BufferLayoutType> input_port_layouts;
    std::unordered_map<int, core::BufferLayoutType> output_port_layouts;

    static void _bind_methods();
    void _build_ui() override;
    void _notification(int p_what);
    void _update_theme_properties() override;

    void _on_inspect_memory_pressed();
    void _on_request_grant_pressed();
    void _on_grant_dropdown_about_to_popup();
    void _on_grant_selected(int p_index);

public:
    MemoryGraphNode() = default;
    ~MemoryGraphNode() override = default;

    /** @brief Returns the backing `MemoryGraphNodeResource`. */
    [[nodiscard]] godot::Ref<MemoryGraphNodeResource> get_memory_node_resource() const;

    /** @brief Registers compile-time access traits on an input or output port index. */
    void register_port_signature(int p_port_idx, bool p_is_output, uint32_t p_trait_mask);
    /** @brief Returns the capability bitmask registered for `p_port_idx`. */
    [[nodiscard]] uint32_t get_port_signature(int p_port_idx, bool p_is_output) const;

    void update_from_resource(const godot::Ref<IdeamGraphNodeResource>& p_node_res) override;

    /** @brief Updates telemetry badge and inspect button text from a grant snapshot. */
    void update_telemetry(const godot::Ref<MemoryGrantInspector>& p_inspector);
    /** @brief Switches the titlebar visual validity indicator. */
    void set_header_state(LayoutHeaderState p_state);

    /** @brief Assigns a structural `BufferLayoutType` shape icon to a port slot. */
    void update_memory_port(int p_slot_index, bool p_is_left, godot::BitField<core::BufferLayoutType> p_layout);

    /** @brief Receives resolved buffer names returned by the owning `MemoryGraphEdit`. */
    virtual void receive_buffer_names_list(const godot::TypedArray<godot::StringName>& p_names);
    /** @brief Applies a `MemoryGrantResource` to the node resource and configures its port slots. */
    virtual void receive_memory_grant(const godot::Ref<MemoryGrantResource>& p_grant);

    /** @brief Populates the quick-assign grant dropdown with active manager grants. */
    void populate_grant_dropdown(const godot::TypedArray<MemoryGrantResource>& p_grants);

    void receive_connection_info(const godot::Dictionary& p_info) override;
};

} // namespace ideam::godot_ext

VARIANT_BITFIELD_CAST(ideam::core::BufferLayoutType);
VARIANT_ENUM_CAST(ideam::godot_ext::MemoryGraphNode::LayoutHeaderState);
VARIANT_ENUM_CAST(ideam::godot_ext::MemoryGraphNode::TelemetryBadgeState);

#endif // TOOLS_ENABLED
