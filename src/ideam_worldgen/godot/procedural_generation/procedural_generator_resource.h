#pragma once

/**
 * @file procedural_generator_resource.h
 * @brief Base `ProceduralGeneratorResource` and `ProceduralGenerationHost` node for `IdeamProceduralGeneration`.
 */

#include "export.h"
#include "core/procedural_generation/procgen_common.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Base `Resource` providing deterministic seed control, opaque semantic tag binding, and undo/redo snapshots.
 */
class IDEAM_WORLDGEN_API ProceduralGeneratorResource : public godot::Resource {
    GDCLASS(ProceduralGeneratorResource, godot::Resource)

private:
    int64_t master_seed_     = 1337;
    bool deterministic_mode_ = true;
    godot::Ref<godot::Resource> semantic_tags_;
    godot::Ref<IdeamUndoRedo> undo_redo_;

protected:
    static void _bind_methods();

public:
    ProceduralGeneratorResource()           = default;
    ~ProceduralGeneratorResource() override = default;

    void set_undo_redo(const godot::Ref<IdeamUndoRedo> &p_undo_redo) { undo_redo_ = p_undo_redo; }
    [[nodiscard]] godot::Ref<IdeamUndoRedo> get_undo_redo() const { return undo_redo_; }

    void set_master_seed(int64_t p_seed);
    [[nodiscard]] int64_t get_master_seed() const noexcept { return master_seed_; }

    void set_deterministic_mode(bool p_deterministic);
    [[nodiscard]] bool get_deterministic_mode() const noexcept { return deterministic_mode_; }

    void set_semantic_tags(const godot::Ref<godot::Resource> &p_tags);
    [[nodiscard]] godot::Ref<godot::Resource> get_semantic_tags() const { return semantic_tags_; }

    /** @brief Captures serializable generator state for `IdeamUndoRedo` snapshots. */
    [[nodiscard]] virtual godot::Dictionary get_snapshot_state() const;
    /** @brief Restores generator state from a snapshot dictionary. */
    virtual void apply_snapshot_state(const godot::Dictionary &p_state);
    /** @brief Commits an undoable snapshot mutation via `IdeamUndoRedo`. */
    void commit_snapshot_mutation(const godot::String &p_action_name, const godot::Dictionary &p_before_state);
    /** @brief Commits a seed change as a named undoable action. */
    void commit_seed_change(int64_t p_new_seed, const godot::String &p_action_name = "Change Procedural Generator Seed");
};

/**
 * @brief SceneTree host `Node` holding a `ProceduralGeneratorResource` and optional ready-time trigger.
 */
class IDEAM_WORLDGEN_API ProceduralGenerationHost : public godot::Node {
    GDCLASS(ProceduralGenerationHost, godot::Node)

private:
    godot::Ref<ProceduralGeneratorResource> generator_resource_;
    bool auto_generate_on_ready_ = false;

protected:
    static void _bind_methods();

public:
    ProceduralGenerationHost()           = default;
    ~ProceduralGenerationHost() override = default;

    void _ready() override;

    void set_generator_resource(const godot::Ref<ProceduralGeneratorResource> &p_res);
    [[nodiscard]] godot::Ref<ProceduralGeneratorResource> get_generator_resource() const { return generator_resource_; }

    void set_auto_generate_on_ready(bool p_auto);
    [[nodiscard]] bool get_auto_generate_on_ready() const { return auto_generate_on_ready_; }
};

} // namespace ideam::godot_ext
