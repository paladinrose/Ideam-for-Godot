#pragma once

/**
 * @file memory_buffer_linkage_panel.h
 * @brief Collapsible dependency card panel displaying GPU bindings, registered consumers, and active grants.
 *
 * @note Thread-safety: Editor-only (`TOOLS_ENABLED`); must execute on the Godot main thread.
 */

#ifdef TOOLS_ENABLED

#include "export.h"
#include "core/memory/memory_common.h"
#include "godot/memory/memory_buffer_resource.h"
#include "godot/memory/memory_manager_resource.h"

#include <godot_cpp/classes/foldable_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/string.hpp>

namespace ideam::godot_ext {

/**
 * @brief Displays cross-subsystem GPU compute bindings, consumer profiles, and grant access locks for a buffer.
 */
class IDEAM_FOUNDATION_API MemoryBufferLinkagePanel : public godot::VBoxContainer {
    GDCLASS(MemoryBufferLinkagePanel, godot::VBoxContainer)

private:
    godot::Ref<MemoryBufferResource> active_buffer;
    godot::Ref<MemoryManagerResource> manager_resource;

    godot::FoldableContainer* foldable_container = nullptr;
    godot::VBoxContainer* content_box = nullptr;

    godot::PanelContainer* gpu_card = nullptr;
    godot::Label* gpu_status_label = nullptr;
    godot::Label* gpu_rid_label = nullptr;
    godot::Label* gpu_binding_label = nullptr;
    godot::Label* gpu_sync_label = nullptr;

    godot::PanelContainer* consumers_card = nullptr;
    godot::VBoxContainer* consumers_list = nullptr;
    godot::Label* consumers_count_label = nullptr;

    godot::PanelContainer* grants_card = nullptr;
    godot::VBoxContainer* grants_list = nullptr;
    godot::Label* grants_count_label = nullptr;

    void _clear_connections();
    void _rebuild_panel();
    void _build_gpu_card();
    void _build_consumers_card();
    void _build_grants_card();

    [[nodiscard]] int _get_active_buffer_id() const;
    godot::PanelContainer* _create_card_shell(const godot::String& p_title, const godot::Color& p_accent_color);

protected:
    static void _bind_methods();

public:
    MemoryBufferLinkagePanel();
    ~MemoryBufferLinkagePanel() override;

    /** @brief Binds both a buffer schema and its owning `MemoryManagerResource`, then refreshes cards. */
    void setup(
            const godot::Ref<MemoryBufferResource>& p_buffer,
            const godot::Ref<MemoryManagerResource>& p_manager = godot::Ref<MemoryManagerResource>());

    /** @brief Sets the inspected `MemoryBufferResource`. */
    void set_buffer_resource(const godot::Ref<MemoryBufferResource>& p_buffer);
    /** @brief Returns the inspected `MemoryBufferResource`. */
    [[nodiscard]] godot::Ref<MemoryBufferResource> get_buffer_resource() const;

    /** @brief Sets the owning `MemoryManagerResource`. */
    void set_manager_resource(const godot::Ref<MemoryManagerResource>& p_manager);
    /** @brief Returns the owning `MemoryManagerResource`. */
    [[nodiscard]] godot::Ref<MemoryManagerResource> get_manager_resource() const;

    /** @brief Collapses or expands the outer `FoldableContainer`. */
    void set_folded(bool p_folded);
    /** @brief Returns `true` when the linkage panel is folded. */
    [[nodiscard]] bool is_folded() const;

    /** @brief Rebuilds GPU, consumer, and grant cards from current resource state. */
    void refresh();
    void _on_resource_changed();
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
