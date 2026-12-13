#pragma once

/**
 * @file stratigraphic_column_inspector_control.h
 * @brief Bore-hole cross-section inspector widget for `IdeamGeomorphology`
 *        (`src/ideam_worldgen/godot/geomorphology/ui/`).
 *
 * Renders the vertical stratigraphic stack at a selected `(x, y)` terrain cell,
 * showing bedrock elevation, stacked rock strata with color-coded lithology,
 * karst cavity void height, regolith/soil cap, and surface water depth.
 */

#include "export.h"
#include "godot/geomorphology/geomorphology_terrain_resource.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector2i.hpp>

namespace ideam::godot_ext {

/**
 * @brief Cross-section borehole inspector `Control` displaying rock strata and hydrology at a cell.
 */
class IDEAM_WORLDGEN_API StratigraphicColumnInspectorControl : public godot::Control {
    GDCLASS(StratigraphicColumnInspectorControl, godot::Control)

private:
    godot::Ref<GeomorphologyTerrainResource> terrain_resource_;
    godot::Vector2i inspected_cell_{32, 32};
    godot::Dictionary cached_column_data_;

protected:
    static void _bind_methods();

public:
    StratigraphicColumnInspectorControl();
    ~StratigraphicColumnInspectorControl() override = default;

    void set_terrain_resource(const godot::Ref<GeomorphologyTerrainResource> &p_resource);
    [[nodiscard]] godot::Ref<GeomorphologyTerrainResource> get_terrain_resource() const;

    void set_inspected_cell(const godot::Vector2i &p_cell);
    [[nodiscard]] godot::Vector2i get_inspected_cell() const;

    /** @brief Re-queries `terrain_resource` at `inspected_cell` and schedules a redraw. */
    void refresh_column_view();
    void _draw() override;
};

} // namespace ideam::godot_ext
