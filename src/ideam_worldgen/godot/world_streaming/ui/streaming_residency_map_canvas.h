#pragma once

/**
 * @file streaming_residency_map_canvas.h
 * @brief Lazy `_ready()` `Control` visualizing per-channel cell residency, detail tiers,
 *        and virtual page-pool telemetry (`src/ideam_worldgen/godot/world_streaming/ui/`).
 */

#include "export.h"
#include "godot/world_streaming/data_oriented_world_streaming.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/core/class_db.hpp>

namespace ideam::godot_ext {

/**
 * @brief Top-down/grid cell residency, tier, and page-pool diagnostic minimap `Control`.
 */
class IDEAM_WORLDGEN_API StreamingResidencyMapCanvas : public godot::Control {
    GDCLASS(StreamingResidencyMapCanvas, godot::Control)

private:
    godot::Ref<DataOrientedWorldStreaming> streaming_resource_;
    int inspected_channel_id_ = 0;
    bool ui_built_            = false;

protected:
    static void _bind_methods();

public:
    StreamingResidencyMapCanvas();
    ~StreamingResidencyMapCanvas() override = default;

    void _ready() override;
    void _draw() override;

    void set_streaming_resource(const godot::Ref<DataOrientedWorldStreaming> &p_res);
    [[nodiscard]] godot::Ref<DataOrientedWorldStreaming> get_streaming_resource() const { return streaming_resource_; }

    void set_inspected_channel_id(int p_channel_id);
    [[nodiscard]] int get_inspected_channel_id() const noexcept { return inspected_channel_id_; }

    void refresh_view();
};

} // namespace ideam::godot_ext
