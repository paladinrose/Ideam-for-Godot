#pragma once

/**
 * @file plot_event.h
 * @brief Binds an `Incident` and its `IncidentRequirement` rule inside a `Plot`.
 */

#include "export.h"

#include "godot/narratives/narremes/incident.h"
#include "godot/utilities/ideam_resource_link.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/string.hpp>

namespace ideam::godot_ext {

/** @brief Requirement policy determining how an `Incident` drives `Plot` progression. */
enum IncidentRequirement {
    INCIDENT_REQ_HAS_NOT_HAPPENED = 0,
    INCIDENT_REQ_HAS_HAPPENED     = 1,
    INCIDENT_REQ_CANNOT_HAPPEN    = 2,
    INCIDENT_REQ_INSTANT_SUCCESS  = 3,
    INCIDENT_REQ_INSTANT_FAILURE  = 4
};

/**
 * @brief Step/milestone entry linking an `Incident` to a `Plot` via an `IncidentRequirement`.
 */
class IDEAM_NARRATIVE_AI_API Plot_Event : public godot::Resource {
    GDCLASS(Plot_Event, godot::Resource)

protected:
    static void _bind_methods();

private:
    godot::Ref<IdeamUndoRedo> undo_redo_;
    godot::String title;
    godot::Ref<IdeamResourceLink> incident_link;
    IncidentRequirement requirement = INCIDENT_REQ_HAS_NOT_HAPPENED;

    bool _is_ready = false;
    bool _instant  = false;

    [[nodiscard]] bool _can_record_undo() const noexcept {
        return undo_redo_.is_valid();
    }

    void _apply_edit_direct(
        const godot::String &p_title,
        const godot::Ref<Incident> &p_incident,
        int p_requirement
    );
    void _connect_to_incident();
    void _disconnect_from_incident();

public:
    Plot_Event();
    ~Plot_Event() override;

    void initialize();

    void set_undo_redo(const godot::Ref<IdeamUndoRedo> &p_undo_redo);
    [[nodiscard]] godot::Ref<IdeamUndoRedo> get_undo_redo() const { return undo_redo_; }

    void set_title(const godot::String &p_title);
    [[nodiscard]] godot::String get_title() const;

    void set_incident_link(const godot::Ref<IdeamResourceLink> &p_link);
    [[nodiscard]] godot::Ref<IdeamResourceLink> get_incident_link() const;

    void set_incident(const godot::Ref<Incident> &p_incident);
    [[nodiscard]] godot::Ref<Incident> get_incident() const;

    void set_requirement(IncidentRequirement p_requirement);
    [[nodiscard]] IncidentRequirement get_requirement() const;

    void commit_edit(
        const godot::String &p_title,
        const godot::Ref<Incident> &p_incident,
        IncidentRequirement p_requirement,
        const godot::String &p_action_name = godot::String("Edit Plot Event")
    );

    [[nodiscard]] bool check_requirement();
    void _cannot_happen();
    void _happened();
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::IncidentRequirement);
