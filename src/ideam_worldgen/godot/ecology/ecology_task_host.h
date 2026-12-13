#pragma once

/**
 * @file ecology_task_host.h
 * @brief Scene-tree `Node` host that orchestrates `DataOrientedEcology` within `ideam_worldgen`.
 *
 * @note CDO-safe: `dod_ecology_` is lazily instantiated on first access via `_ensure_dod()`.
 */

#include "export.h"
#include "godot/ecology/data_oriented_ecology.h"

#include <godot_cpp/classes/node.hpp>

namespace ideam::godot_ext {

/**
 * @brief Scene-tree `Node` driving `DataOrientedEcology` simulation ticks.
 */
class IDEAM_WORLDGEN_API EcologyTaskHost : public godot::Node {
    GDCLASS(EcologyTaskHost, godot::Node)

private:
    mutable godot::Ref<DataOrientedEcology> dod_ecology_;
    godot::Ref<EcologyBiosphereResource> biosphere_resource_;
    bool auto_step_in_process_ = false;
    float dt_years_per_step_   = 0.25f;

    void _ensure_dod() const;

protected:
    static void _bind_methods();

public:
    EcologyTaskHost() = default;
    ~EcologyTaskHost() override = default;

    void _ready() override;
    void _process(double p_delta) override;

    void set_biosphere_resource(const godot::Ref<EcologyBiosphereResource> &p_biosphere);
    [[nodiscard]] godot::Ref<EcologyBiosphereResource> get_biosphere_resource() const;

    /** @brief Returns the lazily instantiated `DataOrientedEcology` runner. */
    [[nodiscard]] godot::Ref<DataOrientedEcology> get_dod_ecology() const;

    void set_auto_step_in_process(bool p_enabled);
    [[nodiscard]] bool get_auto_step_in_process() const;

    void set_dt_years_per_step(float p_dt);
    [[nodiscard]] float get_dt_years_per_step() const;

    /** @brief Executes one ecology simulation step using the configured timestep parameters. */
    void step_once();
};

} // namespace ideam::godot_ext
