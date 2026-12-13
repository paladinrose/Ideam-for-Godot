#pragma once

/**
 * @file procedural_pattern.h
 * @brief `ProceduralPattern` resource storing discovered tokens and cascading `GenerationRule`s.
 */

#include "export.h"
#include "core/procedural_generation/procedural_environment.h"
#include "godot/procedural_generation/generation_rule.h"
#include "godot/procedural_generation/procedural_generator_resource.h"

#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Serializable pattern resource compiling tokens and cascading `GenerationRule`s into `ProceduralEnvironment`.
 */
class IDEAM_WORLDGEN_API ProceduralPattern : public ProceduralGeneratorResource {
    GDCLASS(ProceduralPattern, ProceduralGeneratorResource)

private:
    godot::TypedArray<GenerationRule> generation_rules_;
    godot::PackedStringArray discovered_tokens_;

protected:
    static void _bind_methods();

public:
    ProceduralPattern()           = default;
    ~ProceduralPattern() override = default;

    void set_generation_rules(const godot::TypedArray<GenerationRule> &p_rules);
    [[nodiscard]] godot::TypedArray<GenerationRule> get_generation_rules() const { return generation_rules_; }

    void set_discovered_tokens(const godot::PackedStringArray &p_tokens) { discovered_tokens_ = p_tokens; emit_changed(); }
    [[nodiscard]] godot::PackedStringArray get_discovered_tokens() const { return discovered_tokens_; }

    /** @brief Appends `p_rule` to `generation_rules_`. */
    void add_generation_rule(const godot::Ref<GenerationRule> &p_rule);
    /** @brief Clears all `generation_rules_`. */
    void clear_generation_rules();
    /** @brief Returns the number of top-level generation rules. */
    [[nodiscard]] int get_generation_rule_count() const { return generation_rules_.size(); }

    /** @brief Appends `p_token` to `discovered_tokens_` if not already present. */
    void add_discovered_token(const godot::String &p_token);
    /** @brief Returns the token index matching `p_token`, or `-1` if not found. */
    [[nodiscard]] int find_token_index(const godot::String &p_token) const;

    /** @brief Compiles tokens and rules into `r_env`. */
    void compile_to_environment(core::ProceduralEnvironment &r_env) const;
    /** @brief Compiles tokens and rules into `r_env` and configures `p_slot_count` environment slots. */
    void compile_to_environment(core::ProceduralEnvironment &r_env, uint32_t p_slot_count) const {
        compile_to_environment(r_env);
        if (p_slot_count > 0u) {
            r_env.configure_slots(p_slot_count, static_cast<uint32_t>(r_env.tokens().size()));
            r_env.compile_cascade_and_initialize_domains();
        }
    }

    /** @brief Populates `discovered_tokens_` and `generation_rules_` from `p_env`. */
    void import_from_environment(const core::ProceduralEnvironment &p_env);

    [[nodiscard]] godot::Dictionary get_snapshot_state() const override;
    void apply_snapshot_state(const godot::Dictionary &p_state) override;
    /** @brief Appends `p_rule` as an undoable `IdeamUndoRedo` snapshot mutation. */
    void commit_add_generation_rule(
        const godot::Ref<GenerationRule> &p_rule,
        const godot::String &p_action_name = "Add Generation Rule to ProceduralPattern"
    );
    /** @brief Clears all generation rules as an undoable `IdeamUndoRedo` snapshot mutation. */
    void commit_clear_generation_rules(
        const godot::String &p_action_name = "Clear ProceduralPattern Generation Rules"
    );
};

} // namespace ideam::godot_ext
