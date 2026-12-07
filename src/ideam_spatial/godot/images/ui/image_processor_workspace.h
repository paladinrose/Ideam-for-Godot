#pragma once

/**
 * @file image_processor_workspace.h
 * @brief Tier 3 `ToolWorkspace` (`ImageProcessorWorkspace`) hosting `ImageFilterStackControl`,
 *        `ImagePreviewCanvasControl`, and `ImageProcessorSmartTool` presets & Materializer export.
 *
 * Uses `ObjectID`-safe singleton window lookup and resolves editor `EditorUndoRedoManager`
 * hooks through `ToolRegistry::find_service(IDEAM_EDITOR_UNDO_REDO_SERVICE_ID)` with zero
 * dependency on `ideam_images_plugin.h`.
 *
 * @note Thread-safety: UI workspace inheriting `ToolWorkspace`; all calls must run on the main thread.
 */

#include "export.h"
#include "godot/images/image_processor_smart_tool.h"
#include "godot/tools/tool_workspace.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Tier 3 `ToolWorkspace` orchestrating Image Domain Tools, SmartTool presets, and Materializer exports.
 */
class IDEAM_SPATIAL_API ImageProcessorWorkspace : public ToolWorkspace {
    GDCLASS(ImageProcessorWorkspace, ToolWorkspace)

private:
    static uint64_t shared_instance_id_;
    static uint64_t shared_window_id_;

    godot::Ref<ImageProcessorSmartTool> smart_tool_;
    godot::Button *btn_new_pipeline_   = nullptr;
    godot::OptionButton *preset_opt_   = nullptr;
    godot::Button *btn_apply_preset_   = nullptr;
    godot::Button *btn_export_mat_     = nullptr;

protected:
    static void _bind_methods();

    void _populate_command_bar(godot::HBoxContainer *p_custom_actions) override;
    godot::Control *_create_domain_control_for_asset(const godot::Ref<godot::Resource> &p_asset) override;

public:
    static constexpr const char *WORKSPACE_ID = "ImageProcessorWorkspace";

    ImageProcessorWorkspace();
    ~ImageProcessorWorkspace() override;

    void _ready() override;

    void set_smart_tool(const godot::Ref<ImageProcessorSmartTool> &p_tool);
    [[nodiscard]] godot::Ref<ImageProcessorSmartTool> get_smart_tool() const { return smart_tool_; }

    bool apply_preset_to_active(const godot::String &p_preset_name);
    godot::Dictionary export_active_for_materializer();

    void _on_new_pipeline_pressed();
    void _on_apply_preset_pressed();
    void _on_export_materializer_pressed();

    /** @brief Returns an embedded workspace under `p_owner` or focuses/creates the shared floating window. */
    static ImageProcessorWorkspace *get_or_create_shared_workspace(godot::Control *p_owner = nullptr);

    /** @brief Opens an image/texture/`ImageProcessingAssetResource` in the Image Processor workspace. */
    static void open_image_asset(
        const godot::Ref<godot::Resource> &p_resource,
        godot::Control *p_owner = nullptr
    );
};

} // namespace ideam::godot_ext
