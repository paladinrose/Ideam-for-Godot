#pragma once

/**
 * @file thermodynamic_sounding_skewt_control.h
 * @brief Radiosonde / Skew-T vertical sounding & supercell hodograph inspector widget for `IdeamClimatology` (`ideam_worldgen`).
 */

#include "export.h"
#include "godot/climatology/climatology_weather_resource.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector2i.hpp>

namespace ideam::godot_ext {

/**
 * @brief Diagnostic Skew-T radiosonde panel showing temperature, CAPE, SRH, LCL, and active EF rating.
 */
class IDEAM_WORLDGEN_API ThermodynamicSoundingSkewTControl : public godot::Control {
    GDCLASS(ThermodynamicSoundingSkewTControl, godot::Control)

private:
    godot::Ref<ClimatologyAtmosphereResource> atmosphere_resource_;
    godot::Vector2i inspected_cell_{32, 32};
    godot::Dictionary cached_sounding_;

protected:
    static void _bind_methods();

public:
    ThermodynamicSoundingSkewTControl();
    ~ThermodynamicSoundingSkewTControl() override = default;

    void set_atmosphere_resource(const godot::Ref<ClimatologyAtmosphereResource> &p_resource);
    [[nodiscard]] godot::Ref<ClimatologyAtmosphereResource> get_atmosphere_resource() const;

    void set_inspected_cell(const godot::Vector2i &p_cell);
    [[nodiscard]] godot::Vector2i get_inspected_cell() const;

    void refresh_sounding_view();
    void _draw() override;
};

} // namespace ideam::godot_ext
