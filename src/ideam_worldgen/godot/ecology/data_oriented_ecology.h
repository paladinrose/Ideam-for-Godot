#pragma once

/**
 * @file data_oriented_ecology.h
 * @brief Godot-facing Data-Oriented container for high-throughput Ecology simulation (`ideam_worldgen`).
 *
 * Bridges `EcologyBiosphereResource` into the `IdeamTasks` DOD execution pipeline.
 */

#include "export.h"
#include "core/ecology/ecology_dod_common.h"
#include "godot/ecology/ecology_biosphere_resource.h"
#include "godot/ecology/ecology_dod.h"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>

namespace ideam::godot_ext {

/**
 * @brief High-throughput DOD pipeline runner operating on a bound `EcologyBiosphereResource`.
 */
class IDEAM_WORLDGEN_API DataOrientedEcology : public godot::RefCounted {
    GDCLASS(DataOrientedEcology, godot::RefCounted)

private:
    godot::Ref<EcologyBiosphereResource> active_biosphere_;
    uint32_t stage_mask_ = static_cast<uint32_t>(core::EcologyStageFlags::ALL_STAGES);

protected:
    static void _bind_methods();

public:
    DataOrientedEcology() = default;
    ~DataOrientedEcology() override = default;

    void bind_biosphere_resource(const godot::Ref<EcologyBiosphereResource> &p_biosphere);
    [[nodiscard]] godot::Ref<EcologyBiosphereResource> get_bound_biosphere_resource() const;

    void set_stage_mask(int p_mask);
    [[nodiscard]] int get_stage_mask() const;

    void initialize_from_seed();
    void execute_pipeline_step(float p_dt_years);
    [[nodiscard]] godot::Dictionary get_pipeline_telemetry() const;
};

} // namespace ideam::godot_ext
