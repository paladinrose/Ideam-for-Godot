#pragma once

/**
 * @file semantic_prompt_parser.h
 * @brief Natural-language prompt, compound identifier, and FrameNet clause parser.
 *
 * Compiles natural-language prompts and Godot identifiers (`PascalCase`, `camelCase`,
 * `snake_case`, `kebab-case`) into `SemanticTagSetResource` bitmasks, FrameNet role
 * clauses, similarity scores, and SLM/GBNF constraints.
 */

#include "export.h"

#include "godot/linguistics/lexicon_resource.h"
#include "godot/linguistics/sememe_resource.h"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>

namespace ideam::godot_ext {

/** @brief Natural-language & identifier semantic parser compiling into `SemanticTagSetResource`. */
class IDEAM_NARRATIVE_AI_API SemanticPromptParser : public godot::RefCounted {
    GDCLASS(SemanticPromptParser, godot::RefCounted)

private:
    mutable godot::Ref<LanguageAssetResource> language_asset_;
    bool treat_modifiers_as_peripheral_ = false;

    void _ensure_default_language_asset() const;

protected:
    static void _bind_methods();

public:
    SemanticPromptParser() = default;
    ~SemanticPromptParser() override = default;

    void set_language_asset(const godot::Ref<LanguageAssetResource> &p_asset) { language_asset_ = p_asset; }
    [[nodiscard]] godot::Ref<LanguageAssetResource> get_language_asset() const;

    void set_treat_modifiers_as_peripheral(bool p_peripheral) { treat_modifiers_as_peripheral_ = p_peripheral; }
    [[nodiscard]] bool get_treat_modifiers_as_peripheral() const noexcept { return treat_modifiers_as_peripheral_; }

    [[nodiscard]] static godot::PackedStringArray split_compound_identifier(
        const godot::String &p_identifier
    );

    [[nodiscard]] godot::PackedStringArray tokenize_and_normalize_prompt(
        const godot::String &p_prompt
    ) const;

    [[nodiscard]] godot::Array extract_structured_tokens(
        const godot::String &p_prompt
    ) const;

    [[nodiscard]] godot::Ref<SemanticTagSetResource> parse_prompt_to_tag_set(
        const godot::String &p_prompt
    ) const;

    [[nodiscard]] godot::Ref<SemanticTagSetResource> parse_identifier_to_tag_set(
        const godot::String &p_identifier,
        bool p_head_noun_only_nuclear = true
    ) const;

    [[nodiscard]] godot::Dictionary parse_prompt_to_semantic_frame(
        const godot::String &p_prompt
    ) const;

    [[nodiscard]] float score_prompt_similarity(
        const godot::String &p_prompt_a,
        const godot::String &p_prompt_b
    ) const;

    [[nodiscard]] godot::Dictionary compile_prompt_to_slm_constraints(
        const godot::String &p_prompt,
        int p_lect_id = 0
    ) const;
};

} // namespace ideam::godot_ext
