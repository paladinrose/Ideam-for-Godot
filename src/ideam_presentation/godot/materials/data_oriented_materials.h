#pragma once

/**
 * @file data_oriented_materials.h
 * @brief SceneTree coordinator (`DataOrientedMaterials`) batch-stepping registered `MaterialFX`
 *        nodes and exposing `MaterialsDOD` telemetry.
 *
 * @note Thread-safety: Scene-tree node using `godot::ObjectID` tracking; all calls must
 *       occur on the Godot main thread.
 */

#include "export.h"
#include "godot/materials/material_fx.h"
#include "godot/materials/materials_dod.h"

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief SceneTree coordinator batch-advancing `MaterialFX` controllers and tracking material telemetry.
 */
class IDEAM_PRESENTATION_API DataOrientedMaterials : public godot::Node {
    GDCLASS(DataOrientedMaterials, godot::Node)

private:
    bool auto_process_ = true;
    MaterialsDOD coordinator_dod_;
    std::vector<godot::ObjectID> registered_fx_ids_;
    bool is_ready_ = false;

    void _prune_stale_ids();

protected:
    static void _bind_methods();

public:
    DataOrientedMaterials() = default;
    ~DataOrientedMaterials() override = default;

    void _ready() override;
    void _process(double p_delta) override;

    void set_auto_process(bool p_enabled);
    [[nodiscard]] bool get_auto_process() const noexcept { return auto_process_; }

    /** @brief Registers `p_fx` for batched stepping (disables `p_fx->auto_process` to avoid double-stepping). */
    bool register_material_fx(MaterialFX *p_fx);

    /** @brief Unregisters `p_fx` from batched stepping. */
    void unregister_material_fx(MaterialFX *p_fx);

    /** @brief Returns the number of currently live registered `MaterialFX` nodes. */
    [[nodiscard]] int32_t get_registered_fx_count();

    /** @brief Advances all registered `MaterialFX` nodes by `p_delta` seconds and returns dirty write count. */
    int32_t step_batch(float p_delta);

    /** @brief Records a `Materializer` batch count into coordinator telemetry. */
    void record_materializer_stats(int32_t p_materialized_count, int32_t p_packed_orm_count);

    /** @brief Returns aggregated telemetry (`registered_fx_count`, `frame_counter`, `rid_sync_count`, etc.). */
    [[nodiscard]] godot::Dictionary get_telemetry();
};

} // namespace ideam::godot_ext
