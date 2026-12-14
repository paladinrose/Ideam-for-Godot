#pragma once

/**
 * @file plot.h
 * @brief Sequence/Goal `Narreme` (Plot / Story) tracking ordered `Plot_Event` progression.
 */

#include "export.h"

#include "godot/narratives/narreme.h"

#include <godot_cpp/variant/typed_array.hpp>

namespace ideam::godot_ext {

class Plot_Event;

/** @brief Lifecycle progression states for a `Plot`. */
enum PlotStatus {
    PLOT_NOT_BEGUN       = 0,
    PLOT_IN_PROGRESS     = 1,
    PLOT_COMPLETE        = 2,
    PLOT_CANNOT_COMPLETE = 3,
    PLOT_FAILED          = 4
};

/**
 * @brief Story arc (or symbolic Story template) composed of `Plot_Event` milestones.
 */
class IDEAM_NARRATIVE_AI_API Plot : public Narreme {
    GDCLASS(Plot, Narreme)

protected:
    static void _bind_methods();

private:
    PlotStatus status = PLOT_NOT_BEGUN;
    godot::TypedArray<Plot_Event> plot_events;

    void _insert_plot_event_at_direct(int p_index, const godot::Ref<Plot_Event> &p_event);
    void _remove_plot_event_at_direct(int p_index);
    void _connect_to_plot_event(const godot::Ref<Plot_Event> &plot_event);
    void _disconnect_from_plot_event(const godot::Ref<Plot_Event> &plot_event);

public:
    Plot();
    ~Plot() override;

    void initialize() override;

    void set_status(PlotStatus p_status);
    [[nodiscard]] PlotStatus get_status() const;

    void set_plot_events(const godot::TypedArray<Plot_Event> &p_events);
    [[nodiscard]] godot::TypedArray<Plot_Event> get_plot_events() const;

    PlotStatus evaluate_plot_status();
    void gather_plot_events();
    int add_plot_event(const godot::Ref<Plot_Event> &new_plot_event);
    [[nodiscard]] int get_plot_event_id(const godot::Ref<Plot_Event> &plot_event) const;
    [[nodiscard]] bool has_plot_event(const godot::Ref<Plot_Event> &plot_event) const;
    bool remove_plot_event(const godot::Ref<Plot_Event> &plot_event);
    bool remove_plot_event_at(int plot_event_ID);

    void _plot_event_change(const godot::Ref<Plot_Event> &plot_event);

    [[nodiscard]] godot::TypedArray<godot::Dictionary> get_narrative_condition_descriptors(Narreme *p_narreme = nullptr) const override;
    [[nodiscard]] godot::Array get_narrative_conditions(Narreme *p_narreme = nullptr) const override;
    [[nodiscard]] NarremeConditionStatus check_narrative_condition(int p_condition_id, Narreme *p_conditional_narreme = nullptr) const override;
    [[nodiscard]] godot::String get_class_name_str() const override;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::PlotStatus);
