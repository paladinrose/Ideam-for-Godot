#pragma once

/**
 * @file vector_icon_editor_control.h
 * @brief Lean Tier 1 `DomainToolInterface` 16×16 Snap-Grid Godot Icon Editor wrapping
 *        `VectorGraphicResource` and clean geometric `.svg` subset I/O.
 *
 * @note Layer isolation: Tier 1 `ideam_spatial` implementing Tier 0 `DomainToolInterface`.
 * @note Thread-safety: UI/Control calls must execute on the Godot main thread.
 */

#include "export.h"
#include "godot/geometry/resources/vector_graphic_resource.h"
#include "godot/primitives/palette_budget_resource.h"
#include "godot/tools/domain/domain_tool_interface.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector2i.hpp>

namespace ideam::godot_ext {

/**
 * @brief Interactive and programmatic 16×16 snap-grid icon editor exporting clean Godot `.svg` icons.
 */
class IDEAM_SPATIAL_API VectorIconEditorControl : public godot::Control, public DomainToolInterface {
    GDCLASS(VectorIconEditorControl, godot::Control)

public:
    enum IconDrawTool : int32_t {
        TOOL_CIRCLE           = 0,
        TOOL_RECT             = 1,
        TOOL_POLYGON          = 2,
        TOOL_LINE             = 3,
        TOOL_QUADRATIC_BEZIER = 4,
        TOOL_SELECT           = 5,
        TOOL_EYEDROPPER       = 6
    };

private:
    godot::Ref<VectorGraphicResource> graphic_;
    godot::Ref<PaletteBudgetResource> palette_budget_;
    godot::Ref<ToolContext> tool_context_;

    int grid_size_          = 16;
    float snap_step_        = 1.0f;
    bool snap_enabled_      = true;
    int active_tool_        = TOOL_RECT;
    int active_fill_slot_   = 0;
    int active_stroke_slot_ = -1;
    float stroke_width_     = 1.0f;

    bool dragging_          = false;
    godot::Vector2 drag_start_;
    godot::Vector2 hover_grid_pos_;

    [[nodiscard]] godot::Vector2 _screen_to_grid(const godot::Vector2 &p_pos) const;
    [[nodiscard]] godot::Vector2 _grid_to_screen(const godot::Vector2 &p_grid) const;

protected:
    static void _bind_methods();

public:
    VectorIconEditorControl();
    ~VectorIconEditorControl() override = default;

    // --- DomainToolInterface ---
    void bind_domain_asset(
        const godot::Ref<godot::Resource> &p_asset,
        const godot::Ref<ToolContext> &p_context
    ) override;
    [[nodiscard]] godot::StringName get_domain_tool_id() const override;
    [[nodiscard]] godot::PackedStringArray get_domain_semantic_tags() const override;

    // --- Godot Control Hooks ---
    void _draw() override;
    void _gui_input(const godot::Ref<godot::InputEvent> &p_event) override;

    // --- Icon Document & Settings ---
    void create_new_icon(int p_grid_size = 16);
    void set_vector_graphic(const godot::Ref<VectorGraphicResource> &p_graphic);
    [[nodiscard]] godot::Ref<VectorGraphicResource> get_vector_graphic() const { return graphic_; }

    void set_palette_budget(const godot::Ref<PaletteBudgetResource> &p_palette);
    [[nodiscard]] godot::Ref<PaletteBudgetResource> get_palette_budget() const { return palette_budget_; }

    void set_grid_size(int p_size);
    [[nodiscard]] int get_grid_size() const noexcept { return grid_size_; }

    void set_snap_step(float p_step);
    [[nodiscard]] float get_snap_step() const noexcept { return snap_step_; }

    void set_snap_enabled(bool p_enabled);
    [[nodiscard]] bool is_snap_enabled() const noexcept { return snap_enabled_; }

    void set_active_tool(int p_tool);
    [[nodiscard]] int get_active_tool() const noexcept { return active_tool_; }

    void set_active_fill_slot(int p_slot);
    [[nodiscard]] int get_active_fill_slot() const noexcept { return active_fill_slot_; }

    void set_active_stroke_slot(int p_slot);
    [[nodiscard]] int get_active_stroke_slot() const noexcept { return active_stroke_slot_; }

    void set_stroke_width(float p_width);
    [[nodiscard]] float get_stroke_width() const noexcept { return stroke_width_; }

    // --- Snap-Grid Authoring ---
    [[nodiscard]] godot::Vector2 snap_point(const godot::Vector2 &p_point) const;
    void add_snapped_circle(
        const godot::Vector2 &p_center,
        float p_radius,
        int p_fill_slot = 0,
        int p_stroke_slot = -1,
        float p_stroke_width = 0.0f
    );
    void add_snapped_rect(
        const godot::Vector2 &p_min,
        const godot::Vector2 &p_max,
        float p_rounding = 0.0f,
        int p_fill_slot = 0,
        int p_stroke_slot = -1,
        float p_stroke_width = 0.0f
    );
    void add_snapped_polygon(
        const godot::PackedVector2Array &p_points,
        int p_fill_slot = 0,
        int p_stroke_slot = -1,
        float p_stroke_width = 0.0f
    );
    void add_snapped_line(
        const godot::Vector2 &p_a,
        const godot::Vector2 &p_b,
        int p_stroke_slot = 0,
        float p_stroke_width = 1.0f
    );
    void add_snapped_quadratic_bezier(
        const godot::Vector2 &p_p0,
        const godot::Vector2 &p_p1,
        const godot::Vector2 &p_p2,
        int p_stroke_slot = 0,
        float p_stroke_width = 1.0f
    );

    // --- SVG Subset I/O & Preview ---
    [[nodiscard]] godot::String export_icon_svg_string() const;
    bool export_icon_svg_file(const godot::String &p_path) const;
    godot::Dictionary import_icon_svg_string(const godot::String &p_svg_xml);
    [[nodiscard]] godot::Ref<godot::Image> render_preview_image(
        const godot::Vector2i &p_resolution = godot::Vector2i(64, 64)
    ) const;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::VectorIconEditorControl::IconDrawTool);
