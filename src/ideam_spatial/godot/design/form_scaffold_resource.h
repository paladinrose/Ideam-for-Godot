#pragma once

/**
 * @file form_scaffold_resource.h
 * @brief Godot `Resource` wrapping `ideam::core::FormScaffoldCore` (`src/ideam_spatial/godot/design/`).
 *
 * Bridges volumetric Andrew Loomis scaffolds, `ProportionRulerGraphResource`,
 * optional `Spline3DResource` Line of Action, Contrapposto, Center-of-Gravity balance,
 * curvilinear `sample_scaffold_frame(node_id, u, v)` anchoring, and `Skeleton3D` /
 * ragdoll bone plans into Godot.
 *
 * @note Thread-safety: Resource mutations must occur on the Godot main thread.
 */

#include "export.h"
#include "core/design/form_scaffold.h"
#include "godot/design/proportion_ruler_resource.h"
#include "godot/splines/spline_3d/spline_3d_resource.h"
#include "godot/splines/spline_3d/spline_cage_volume_resource.h"
#include "godot/utilities/ideam_undo_redo.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/templates/hash_map.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector3.hpp>

namespace ideam::godot_ext {

/**
 * @brief Built-in Loomis body-plan archetype preset selector.
 */
enum FormScaffoldArchetype : int32_t {
    SCAFFOLD_ARCHETYPE_BIPED_NORMAL     = 0,
    SCAFFOLD_ARCHETYPE_BIPED_IDEALISTIC = 1,
    SCAFFOLD_ARCHETYPE_BIPED_HEROIC     = 2,
    SCAFFOLD_ARCHETYPE_BIPED_CHILD      = 3,
    SCAFFOLD_ARCHETYPE_BIPED_STYLIZED   = 4,
    SCAFFOLD_ARCHETYPE_QUADRUPED        = 5,
    SCAFFOLD_ARCHETYPE_AVIAN            = 6,
    SCAFFOLD_ARCHETYPE_SERPENTINE       = 7
};

/**
 * @brief Godot `Resource` facade for a volumetric `FormScaffoldCore` character/prop scaffold.
 */
class IDEAM_SPATIAL_API FormScaffoldResource : public godot::Resource {
    GDCLASS(FormScaffoldResource, godot::Resource)

private:
    core::FormScaffoldCore core_scaffold_;
    godot::Ref<ProportionRulerGraphResource> ruler_graph_;
    godot::Ref<Spline3DResource> line_of_action_;
    FormScaffoldArchetype archetype_ = SCAFFOLD_ARCHETYPE_BIPED_NORMAL;
    godot::Color scaffold_color_     = godot::Color(0.86f, 0.80f, 0.72f, 1.0f);

    godot::Ref<IdeamUndoRedo> undo_redo_;
    godot::StringName help_topic_id_;
    godot::PackedStringArray semantic_tags_;

    mutable godot::HashMap<int, godot::Ref<SplineCageVolumeResource>> node_cages_;

    void _on_dependency_changed();
    void _on_node_cage_changed(int p_node_id);
    void _sync_from_dependencies();
    void _sync_ruler_resource_from_core();
    void _clear_node_cages();

protected:
    static void _bind_methods();

public:
    FormScaffoldResource();
    ~FormScaffoldResource() override;

    /** @brief Returns a read-only reference to the underlying `core::FormScaffoldCore`. */
    [[nodiscard]] const core::FormScaffoldCore &get_core_scaffold() const noexcept { return core_scaffold_; }
    /** @brief Returns a mutable reference to the underlying `core::FormScaffoldCore`. */
    [[nodiscard]] core::FormScaffoldCore &get_core_scaffold_mut() noexcept { return core_scaffold_; }

    /** @brief Sets the human-readable scaffold name. */
    void set_scaffold_name(const godot::String &p_name);
    /** @brief Returns the human-readable scaffold name. */
    [[nodiscard]] godot::String get_scaffold_name() const;

    /** @brief Switches the active Loomis body-plan archetype and regenerates nodes. */
    void set_archetype(FormScaffoldArchetype p_arch);
    /** @brief Returns the active Loomis body-plan archetype. */
    [[nodiscard]] FormScaffoldArchetype get_archetype() const noexcept { return archetype_; }

    /** @brief Binds an external `ProportionRulerGraphResource` and syncs proportions. */
    void set_ruler_graph(const godot::Ref<ProportionRulerGraphResource> &p_ruler);
    /** @brief Returns the bound `ProportionRulerGraphResource`, if any. */
    [[nodiscard]] godot::Ref<ProportionRulerGraphResource> get_ruler_graph() const { return ruler_graph_; }

    /** @brief Binds an optional Line-of-Action `Spline3DResource` gesture curve. */
    void set_line_of_action(const godot::Ref<Spline3DResource> &p_spline);
    /** @brief Returns the bound Line-of-Action `Spline3DResource`, if any. */
    [[nodiscard]] godot::Ref<Spline3DResource> get_line_of_action() const { return line_of_action_; }

    /** @brief Sets the contrapposto counter-tilt factor (`[-1..1]`). */
    void set_contrapposto_amount(real_t p_amount);
    /** @brief Returns the contrapposto counter-tilt factor (`[-1..1]`). */
    [[nodiscard]] real_t get_contrapposto_amount() const noexcept { return static_cast<real_t>(core_scaffold_.get_contrapposto_amount()); }

    /** @brief Sets total character mass in kilograms for bone export weighting. */
    void set_total_mass_kg(real_t p_mass);
    /** @brief Returns total character mass in kilograms. */
    [[nodiscard]] real_t get_total_mass_kg() const noexcept { return static_cast<real_t>(core_scaffold_.get_total_mass_kg()); }

    /** @brief Sets preview vertex color used when tessellating the scaffold mesh. */
    void set_scaffold_color(const godot::Color &p_color);
    /** @brief Returns preview vertex color used when tessellating the scaffold mesh. */
    [[nodiscard]] godot::Color get_scaffold_color() const noexcept { return scaffold_color_; }

    /** @brief Attaches an `IdeamUndoRedo` instance for editor/gizmo commit wrappers. */
    void set_undo_redo(const godot::Ref<IdeamUndoRedo> &p_ur);
    /** @brief Returns the attached `IdeamUndoRedo` instance, if any. */
    [[nodiscard]] godot::Ref<IdeamUndoRedo> get_undo_redo() const { return undo_redo_; }

    /** @brief Sets the Help/Tutorials topic identifier. */
    void set_help_topic_id(const godot::StringName &p_topic) { help_topic_id_ = p_topic; }
    /** @brief Returns the Help/Tutorials topic identifier. */
    [[nodiscard]] godot::StringName get_help_topic_id() const;

    /** @brief Sets semantic rubric tags associated with this scaffold. */
    void set_semantic_tags(const godot::PackedStringArray &p_tags);
    /** @brief Returns semantic rubric tags associated with this scaffold. */
    [[nodiscard]] godot::PackedStringArray get_semantic_tags() const { return semantic_tags_; }

    /** @brief Returns the number of volumetric nodes in the scaffold. */
    [[nodiscard]] int get_node_count() const noexcept { return static_cast<int>(core_scaffold_.nodes().size()); }
    /** @brief Returns the local offset of node `p_node_id`. */
    [[nodiscard]] godot::Vector3 get_node_local_offset(int p_node_id) const;
    /** @brief Updates the local offset of node `p_node_id` and re-evaluates the scaffold. */
    void set_node_local_offset(int p_node_id, const godot::Vector3 &p_offset);
    /** @brief Commits a local offset edit for `p_node_id` through `undo_redo_`. */
    void commit_set_node_local_offset(int p_node_id, const godot::Vector3 &p_offset);

    /** @brief Enables or disables bilateral lockstep mirroring across paired nodes. */
    void set_bilateral_symmetry_enabled(bool p_enabled);
    /** @brief Returns `true` if bilateral lockstep mirroring is enabled. */
    [[nodiscard]] bool is_bilateral_symmetry_enabled() const noexcept { return core_scaffold_.is_bilateral_symmetry_enabled(); }
    /** @brief Returns the symmetry partner node index, or `-1` if unpaired. */
    [[nodiscard]] int get_node_symmetry_partner_id(int p_node_id) const;
    /** @brief Explicitly binds `p_node_a` and `p_node_b` as symmetry partners. */
    void bind_symmetry_pair(int p_node_a, int p_node_b);
    /** @brief Automatically pairs nodes matching bilateral left/right naming conventions. */
    void auto_detect_symmetry_pairs();
    /** @brief Assigns a `ScaffoldContainerRole` metadata tag to node `p_node_id`. */
    void set_node_container_role(int p_node_id, int p_role);
    /** @brief Updates `p_node_id`'s local offset and mirrors it to its partner if enabled. */
    void set_node_local_offset_symmetrical(int p_node_id, const godot::Vector3 &p_offset, bool p_mirror_partner = true);
    /** @brief Commits a symmetrical local offset edit through `undo_redo_`. */
    void commit_set_node_local_offset_symmetrical(int p_node_id, const godot::Vector3 &p_offset, bool p_mirror_partner = true);
    /** @brief Mirrors a node's promoted `SplineCageVolumeResource` onto its symmetry partner. */
    bool mirror_node_spline_cage_to_partner(int p_node_id);
    /** @brief Returns the evaluated world-space origin of node `p_node_id`. */
    [[nodiscard]] godot::Vector3 get_node_world_position(int p_node_id) const;
    /** @brief Returns the evaluated world-space transform of node `p_node_id`. */
    [[nodiscard]] godot::Transform3D get_node_world_transform(int p_node_id) const;
    /** @brief Returns the name of node `p_node_id`. */
    [[nodiscard]] godot::String get_node_name(int p_node_id) const;

    /** @brief Promotes analytic node `p_node_id` into an editable `SplineCageVolumeResource`. */
    bool convert_node_to_spline_cage(int p_node_id, int p_meridians = 4, int p_latitudes = 1);
    /** @brief Returns `true` if `p_node_id` uses a valid `PRIMITIVE_SPLINE_CAGE`. */
    [[nodiscard]] bool is_node_spline_cage(int p_node_id) const;
    /** @brief Returns or creates the `SplineCageVolumeResource` wrapper for `p_node_id`. */
    [[nodiscard]] godot::Ref<SplineCageVolumeResource> get_node_spline_cage(int p_node_id) const;
    /** @brief Replaces the `SplineCageVolumeResource` for `p_node_id` and syncs to core. */
    void set_node_spline_cage(int p_node_id, const godot::Ref<SplineCageVolumeResource> &p_cage);
    /** @brief Copies changes from the cached `SplineCageVolumeResource` back to core. */
    void sync_node_cage_to_core(int p_node_id);

    /** @brief Clears all scaffold nodes while keeping or initializing a ruler graph. */
    void clear_scaffold();
    /** @brief Appends a custom volumetric node and returns its index. */
    int add_scaffold_node(
        const godot::String &p_name,
        int p_parent_id = -1,
        int p_primitive_type = 2,
        const godot::Vector3 &p_local_offset = godot::Vector3(),
        const godot::Vector3 &p_half_extents = godot::Vector3(0.15f, 0.20f, 0.15f)
    );
    /** @brief Removes scaffold node `p_node_id`. */
    bool remove_scaffold_node(int p_node_id);
    /** @brief Cycle-safe reparenting of `p_node_id` under `p_new_parent_id`. */
    bool reparent_scaffold_node(int p_node_id, int p_new_parent_id);
    /** @brief Duplicates `p_node_id` mirrored across X and pairs the result. */
    int duplicate_node_mirrored_x(int p_node_id);
    /** @brief Updates the symbolic name of `p_node_id`. */
    void set_node_name(int p_node_id, const godot::String &p_name);
    /** @brief Updates the primitive type of `p_node_id`. */
    void set_node_primitive_type(int p_node_id, int p_primitive_type);
    /** @brief Updates the base half-extents of `p_node_id`. */
    void set_node_half_extents(int p_node_id, const godot::Vector3 &p_half_extents);
    /** @brief Updates mass weight and ground-support participation for `p_node_id`. */
    void set_node_mass_and_support(int p_node_id, real_t p_mass_weight, bool p_is_ground_support);
    /** @brief Configures embedded `SocketPod` physics joint mode and angular limits for `p_node_id`. */
    void set_node_socket_config(int p_node_id, int p_binding_mode, int p_axis_index, real_t p_lower_deg, real_t p_upper_deg);
    /** @brief Binds a ruler graph node to one extent axis (`0=X, 1=Y, 2=Z`) of `p_node_id`. */
    void bind_node_ruler_axis(int p_node_id, int p_axis, int p_ruler_node_id, real_t p_multiplier = static_cast<real_t>(0.5));
    /** @brief Returns a snapshot dictionary describing node `p_node_id`. */
    [[nodiscard]] godot::Dictionary get_node_info(int p_node_id) const;
    /** @brief Returns snapshot dictionaries for every node in the scaffold. */
    [[nodiscard]] godot::TypedArray<godot::Dictionary> get_all_nodes_info() const;

    /** @brief Samples a curvilinear local `Transform3D` surface frame on `p_node_id` at `(p_u, p_v)`. */
    [[nodiscard]] godot::Transform3D sample_scaffold_frame(int p_node_id, real_t p_u, real_t p_v) const;
    /** @brief Returns Loomis Center-of-Gravity plumb-line and support-radius diagnostics. */
    [[nodiscard]] godot::Dictionary get_balance_report() const;
    /** @brief Builds a preview `ArrayMesh` tessellated from all volumetric nodes. */
    [[nodiscard]] godot::Ref<godot::ArrayMesh> build_preview_array_mesh(int p_subdivs = 10) const;
    /** @brief Emits an ordered array of bone/ragdoll dictionaries from the scaffold hierarchy. */
    [[nodiscard]] godot::TypedArray<godot::Dictionary> build_skeleton_export_plan() const;

    /** @brief Initializes a canonical Loomis biped scaffold and syncs `ruler_graph_`. */
    void setup_loomis_biped(LoomisBipedCanonPreset p_preset = LOOMIS_BIPED_NORMAL_7_5H, real_t p_head_height_m = 0.23f);
    /** @brief Initializes a canonical Loomis quadruped scaffold and syncs `ruler_graph_`. */
    void setup_loomis_quadruped(real_t p_shoulder_height_m = 0.80f);
    /** @brief Initializes a canonical Loomis avian scaffold and syncs `ruler_graph_`. */
    void setup_loomis_avian(real_t p_keel_length_m = 0.22f);
    /** @brief Initializes a canonical Loomis serpentine scaffold and syncs `ruler_graph_`. */
    void setup_loomis_serpentine(real_t p_skull_length_m = 0.14f, int p_segments = 10);
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::FormScaffoldArchetype);
