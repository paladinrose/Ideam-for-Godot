#pragma once

/**
 * @file relationship.h
 * @brief Directed relationship edge `Resource` owned by a `Character` toward another `Narreme`.
 */

#include "export.h"

#include "godot/linguistics/sememe_resource.h"
#include "godot/narratives/narreme.h"
#include "godot/utilities/ideam_resource_link.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/string.hpp>

namespace ideam::godot_ext {

/**
 * @brief Named directed relationship edge linking a `Character` to a target `Narreme` with semantic tags.
 */
class IDEAM_NARRATIVE_AI_API Relationship : public godot::Resource {
    GDCLASS(Relationship, godot::Resource)

protected:
    static void _bind_methods();

private:
    godot::Ref<IdeamUndoRedo> undo_redo_;
    godot::String title;
    godot::Ref<IdeamResourceLink> relation_link;
    godot::Ref<SemanticTagSetResource> semantic_tags_;

    [[nodiscard]] bool _can_record_undo() const noexcept {
        return undo_redo_.is_valid();
    }

    void _apply_edit_direct(
        const godot::String &p_title,
        const godot::Ref<Narreme> &p_relation,
        const godot::Ref<SemanticTagSetResource> &p_tags
    );

public:
    Relationship();
    ~Relationship() override;

    void set_undo_redo(const godot::Ref<IdeamUndoRedo> &p_undo_redo);
    [[nodiscard]] godot::Ref<IdeamUndoRedo> get_undo_redo() const { return undo_redo_; }

    void set_title(const godot::String &p_title);
    [[nodiscard]] godot::String get_title() const;

    void set_relation_link(const godot::Ref<IdeamResourceLink> &p_link);
    [[nodiscard]] godot::Ref<IdeamResourceLink> get_relation_link() const;

    void set_relation(const godot::Ref<Narreme> &p_relation);
    [[nodiscard]] godot::Ref<Narreme> get_relation() const;

    void set_semantic_tags(const godot::Ref<SemanticTagSetResource> &p_tags);
    [[nodiscard]] godot::Ref<SemanticTagSetResource> get_semantic_tags() const { return semantic_tags_; }
    godot::Ref<SemanticTagSetResource> get_or_create_semantic_tags();

    void commit_edit(
        const godot::String &p_title,
        const godot::Ref<Narreme> &p_relation,
        const godot::Ref<SemanticTagSetResource> &p_tags = godot::Ref<SemanticTagSetResource>(),
        const godot::String &p_action_name              = godot::String("Edit Relationship")
    );
};

} // namespace ideam::godot_ext
