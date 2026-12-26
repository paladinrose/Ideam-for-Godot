#pragma once

/**
 * @file sdf_field_resource.h
 * @brief Unified 2D/3D SDF field compiler `Resource` wrapping `SDFFieldCompiler` and
 *        `SDFBytecodeStream` (32B `SDFInstructionPOD` + appendable per-instance delta slices).
 */

#include "export.h"
#include "core/geometry/sdf_field_compiler.h"
#include "godot/design/blueprint_resource.h"
#include "godot/design/form_scaffold_resource.h"
#include "godot/design/metamorphic_container_3d.h"
#include "godot/geometry/geometry_resource.h"
#include "godot/geometry/resources/polygon_2d_resource.h"
#include "godot/geometry/resources/sdf_grid_2d_resource.h"
#include "godot/geometry/resources/vector_graphic_resource.h"
#include "godot/splines/spline_2d/spline_2d_resource.h"
#include "godot/splines/spline_3d/csg_spline_node_3d.h"
#include "godot/splines/spline_3d/spline_3d_resource.h"
#include "godot/splines/spline_4d/spline_4d_resource.h"
#include "godot/tiles/wallpaper_tiling_resource.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector2i.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector3i.hpp>

#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Unified compiled SDF bytecode resource accepting Geometry, Vector, Splines, Tiles,
 *        and Design inputs, plus a serialized non-destructive CSG layer stack and O(1)
 *        appendable per-instance CSG delta carving/union ops.
 */
class IDEAM_SPATIAL_API SDFFieldResource : public GeometryResource {
    GDCLASS(SDFFieldResource, GeometryResource)

public:
    enum SDFCombineMode : int32_t {
        COMBINE_UNION               = 0,
        COMBINE_SUBTRACTION         = 1,
        COMBINE_INTERSECTION        = 2,
        COMBINE_XOR                 = 3,
        COMBINE_SMOOTH_UNION        = 4,
        COMBINE_SMOOTH_SUBTRACTION  = 5,
        COMBINE_SMOOTH_INTERSECTION = 6
    };

    enum SDFLayerKind : int32_t {
        LAYER_SPHERE                = 0,
        LAYER_BOX                   = 1,
        LAYER_ROUNDED_BOX           = 2,
        LAYER_CAPSULE               = 3,
        LAYER_CYLINDER              = 4,
        LAYER_TORUS                 = 5,
        LAYER_ELLIPSOID             = 6,
        LAYER_DOMAIN_MIRROR         = 7,
        LAYER_DOMAIN_REPEAT         = 8,
        LAYER_UNARY_SHELL           = 9,
        LAYER_SOURCE_FORM_SCAFFOLD  = 10,
        LAYER_SOURCE_BLUEPRINT      = 11,
        LAYER_SOURCE_SPLINE_3D      = 12,
        LAYER_SOURCE_VECTOR_GRAPHIC = 13,
        LAYER_SOURCE_SPLINE_LATHE   = 14
    };

private:
    struct RecordedDelta {
        int kind           = LAYER_SPHERE;
        godot::Vector3 pos_a;
        godot::Vector3 pos_b;
        godot::Vector3 size = godot::Vector3(0.25f, 0.25f, 0.25f);
        float radius       = 0.25f;
        float rounding     = 0.02f;
        float smooth_k     = 0.04f;
        int style_slot     = 0;
        bool additive      = false;
    };

    core::SDFFieldCompiler compiler_;
    godot::TypedArray<godot::Dictionary> layers_;
    std::vector<RecordedDelta> recorded_deltas_;

    bool applying_undo_redo_ = false;
    bool undo_tx_active_     = false;
    bool undo_tx_dirty_      = false;
    bool recompiling_layers_ = false;
    std::vector<uint64_t> connected_source_ids_;
    godot::String undo_tx_name_;
    godot::Dictionary undo_tx_before_;

    [[nodiscard]] static core::SDFOpCode _to_opcode(int p_mode) noexcept;
    [[nodiscard]] static godot::Dictionary _normalize_layer_dict(const godot::Dictionary &p_raw, int p_index);
    [[nodiscard]] static godot::String _default_layer_name(int p_kind, int p_index);
    [[nodiscard]] static float _eval_single_primitive_local(const godot::Dictionary &p_layer, const godot::Vector3 &p_local_pos);
    void _sync_source_connections();
    void _disconnect_source_connections();
    void _on_source_resource_changed();
    void _replay_recorded_deltas();
    [[nodiscard]] godot::TypedArray<godot::Dictionary> _serialize_recorded_deltas() const;
    void _deserialize_recorded_deltas(const godot::TypedArray<godot::Dictionary> &p_arr);
    [[nodiscard]] bool _should_record_undo() const;
    void _commit_mutation(
        const godot::String &p_action_name,
        const godot::Dictionary &p_before,
        godot::UndoRedo::MergeMode p_merge = godot::UndoRedo::MERGE_DISABLE
    );

protected:
    static void _bind_methods();

public:
    SDFFieldResource() = default;
    ~SDFFieldResource() override;

    [[nodiscard]] const core::SDFBytecodeStream &get_stream() const noexcept { return compiler_.get_stream(); }
    [[nodiscard]] core::SDFFieldCompiler &get_compiler_mut() noexcept { return compiler_; }

    // --- GeometryResource Overrides ---
    [[nodiscard]] int get_geometry_dimension() const override { return compiler_.get_stream().is_2d() ? 2 : 3; }
    [[nodiscard]] godot::Rect2 get_bounds_2d() const override;
    [[nodiscard]] godot::Dictionary get_snapshot_state() const override;
    void apply_snapshot_state(const godot::Dictionary &p_state) override;

    // --- Data-Owned Undo/Redo Transactions ---
    void begin_undo_transaction(const godot::String &p_action_name = "Edit SDF Field");
    void commit_undo_transaction();
    void cancel_undo_transaction();
    [[nodiscard]] bool is_undo_transaction_active() const noexcept { return undo_tx_active_; }

    // --- Non-Destructive Serialized CSG Layer Stack ---
    void set_layers(const godot::TypedArray<godot::Dictionary> &p_layers);
    [[nodiscard]] godot::TypedArray<godot::Dictionary> get_layers() const;

    static godot::Dictionary make_default_layer(int p_kind, const godot::String &p_name = godot::String());
    static godot::Ref<Spline2DResource> make_lathe_profile_preset(const godot::String &p_preset_name = "flask");
    int add_layer(const godot::Dictionary &p_layer);
    int add_primitive_layer(
        int p_kind,
        const godot::Vector3 &p_pos = godot::Vector3(),
        int p_combine = COMBINE_SMOOTH_UNION,
        float p_smooth_k = 0.05f,
        int p_style_slot = 0
    );
    bool remove_layer(int p_index);
    bool move_layer(int p_from_index, int p_to_index);
    int duplicate_layer(int p_index);
    bool update_layer(int p_index, const godot::Dictionary &p_layer);
    [[nodiscard]] godot::Dictionary get_layer(int p_index) const;
    [[nodiscard]] int get_layer_count() const;
    void recompile_layers();
    void bake_deltas_into_base();

    // --- Direct Primitive Authoring ---
    void clear_field();
    void add_sphere_3d(
        const godot::Vector3 &p_center,
        float p_radius,
        int p_style_slot = 0,
        int p_combine = COMBINE_UNION,
        float p_smooth_k = 0.0f
    );
    void add_box_3d(
        const godot::Vector3 &p_center,
        const godot::Vector3 &p_half_extents,
        int p_style_slot = 0,
        int p_combine = COMBINE_UNION,
        float p_smooth_k = 0.0f
    );
    void add_rounded_box_3d(
        const godot::Vector3 &p_center,
        const godot::Vector3 &p_half_extents,
        float p_rounding = 0.05f,
        int p_style_slot = 0,
        int p_combine = COMBINE_UNION,
        float p_smooth_k = 0.0f
    );
    void add_capsule_3d(
        const godot::Vector3 &p_a,
        const godot::Vector3 &p_b,
        float p_radius = 0.1f,
        int p_style_slot = 0,
        int p_combine = COMBINE_UNION,
        float p_smooth_k = 0.0f
    );
    void add_torus_3d(
        const godot::Vector3 &p_center,
        float p_major_radius = 0.5f,
        float p_minor_radius = 0.15f,
        int p_style_slot = 0,
        int p_combine = COMBINE_UNION,
        float p_smooth_k = 0.0f
    );
    void add_cylinder_3d(
        const godot::Vector3 &p_center,
        float p_radius = 0.3f,
        float p_half_height = 0.5f,
        float p_rounding = 0.0f,
        int p_style_slot = 0,
        int p_combine = COMBINE_UNION,
        float p_smooth_k = 0.0f
    );
    void add_ellipsoid_3d(
        const godot::Vector3 &p_center,
        const godot::Vector3 &p_radii,
        int p_style_slot = 0,
        int p_combine = COMBINE_UNION,
        float p_smooth_k = 0.0f
    );
    void add_circle_2d(
        const godot::Vector2 &p_center,
        float p_radius = 0.5f,
        int p_style_slot = 0,
        int p_combine = COMBINE_UNION,
        float p_smooth_k = 0.0f
    );
    void add_box_2d(
        const godot::Vector2 &p_center,
        const godot::Vector2 &p_half_extents,
        int p_style_slot = 0,
        int p_combine = COMBINE_UNION,
        float p_smooth_k = 0.0f
    );
    void combine_last(int p_combine = COMBINE_UNION, float p_smooth_k = 0.0f, int p_style_slot = 0);

    // --- 4-Domain Compilation Emitters ---
    void compile_from_polygon_2d(
        const godot::Ref<Polygon2DResource> &p_polygon,
        float p_rounding = 0.0f,
        int p_style_slot = 0
    );
    void compile_from_vector_graphic(const godot::Ref<VectorGraphicResource> &p_graphic);
    void compile_from_spline_2d(
        const godot::Ref<Spline2DResource> &p_spline,
        float p_radius = 0.05f,
        bool p_closed_polygon = true,
        int p_style_slot = 0,
        int p_subdivisions = 12
    );
    void compile_from_spline_3d(
        const godot::Ref<Spline3DResource> &p_spline,
        float p_radius = 0.1f,
        int p_style_slot = 0,
        int p_subdivisions = 12,
        float p_smooth_k = 0.02f
    );
    void compile_from_spline_lathe(
        const godot::Ref<godot::Resource> &p_spline,
        bool p_closed_solid = false,
        float p_wall_thickness = 0.045f,
        float p_radial_offset = 0.0f,
        int p_axis = 0,
        int p_flute_count = 0,
        float p_flute_depth = 0.0f,
        int p_style_slot = 0,
        int p_subdivisions = 6,
        int p_combine = COMBINE_SMOOTH_UNION,
        float p_smooth_k = 0.04f
    );
    void compile_from_csg_spline_node(CSGSplineNode3D *p_node, int p_style_slot = 0);
    void compile_from_wallpaper_tiling(
        const godot::Ref<WallpaperTilingResource> &p_tiling,
        int p_style_slot = 0,
        int p_subdivisions = 8,
        bool p_with_wallpaper_fold = true
    );
    void compile_from_form_scaffold(
        const godot::Ref<FormScaffoldResource> &p_scaffold,
        float p_smooth_k = 0.04f
    );
    void compile_from_metamorphic_scaffold(
        const godot::Ref<FormScaffoldResource> &p_scaffold,
        const godot::Ref<MetamorphicMutationResource> &p_mutation,
        float p_phase = 1.0f,
        float p_smooth_k = 0.04f
    );
    void subtract_aperture_cutout(
        const godot::Vector3 &p_local_center,
        const godot::Vector3 &p_half_extents,
        float p_wall_thickness = 0.30f,
        float p_arch_crown_radius = 0.0f,
        const godot::Transform3D &p_wall_transform = godot::Transform3D(),
        int p_style_slot = 0
    );
    void compile_from_blueprint(
        const godot::Ref<BlueprintResource> &p_blueprint,
        int p_wall_style_slot = 0
    );

    // --- Appendable Per-Instance CSG Deltas (Never Mutates Base Stream) ---
    void append_delta_carve_sphere(
        const godot::Vector3 &p_center,
        float p_radius = 0.25f,
        float p_smooth_k = 0.04f,
        int p_style_slot = 0
    );
    void append_delta_carve_box(
        const godot::Vector3 &p_center,
        const godot::Vector3 &p_half_extents,
        float p_rounding = 0.02f,
        float p_smooth_k = 0.0f,
        int p_style_slot = 0
    );
    void append_delta_carve_capsule(
        const godot::Vector3 &p_a,
        const godot::Vector3 &p_b,
        float p_radius = 0.15f,
        float p_smooth_k = 0.04f,
        int p_style_slot = 0
    );
    void append_delta_union_sphere(
        const godot::Vector3 &p_center,
        float p_radius = 0.25f,
        float p_smooth_k = 0.04f,
        int p_style_slot = 0
    );
    void clear_deltas();

    // --- CPU Evaluation, Raycasting & Introspection ---
    [[nodiscard]] float evaluate_sdf_3d(const godot::Vector3 &p_pos) const;
    [[nodiscard]] godot::Dictionary evaluate_sample_3d(const godot::Vector3 &p_pos) const;
    [[nodiscard]] godot::Vector3 evaluate_gradient_3d(const godot::Vector3 &p_pos, float p_epsilon = 0.001f) const;
    [[nodiscard]] float evaluate_sdf_2d(const godot::Vector2 &p_pos) const;
    [[nodiscard]] godot::Dictionary raycast_local(
        const godot::Vector3 &p_origin,
        const godot::Vector3 &p_dir,
        float p_max_dist = 20.0f
    ) const;
    [[nodiscard]] int pick_layer_at_point(const godot::Vector3 &p_local_pos) const;
    [[nodiscard]] godot::AABB get_bounds_3d() const;
    [[nodiscard]] int get_base_op_count() const;
    [[nodiscard]] int get_delta_op_count() const;
    [[nodiscard]] int get_payload_count() const;
    [[nodiscard]] int get_revision() const;

    // --- GPU Packing & Baking ---
    [[nodiscard]] godot::PackedByteArray pack_instructions_ssbo() const;
    [[nodiscard]] godot::PackedByteArray pack_payloads_ssbo() const;
    [[nodiscard]] godot::Ref<godot::Image> build_instruction_texture_image() const;
    [[nodiscard]] godot::Ref<godot::Image> build_payload_texture_image() const;
    [[nodiscard]] godot::Ref<SDFGrid2DResource> bake_to_sdf_grid_2d(
        const godot::Vector2i &p_resolution = godot::Vector2i(64, 64),
        const godot::Rect2 &p_bounds = godot::Rect2(-2.0f, -2.0f, 4.0f, 4.0f)
    ) const;
    [[nodiscard]] godot::PackedByteArray bake_3d_distance_field_bytes(
        const godot::Vector3i &p_resolution = godot::Vector3i(16, 16, 16),
        const godot::AABB &p_bounds = godot::AABB(godot::Vector3(-1, -1, -1), godot::Vector3(2, 2, 2))
    ) const;
    /** @brief Extracts a watertight Marching Tetrahedra `ArrayMesh` with smooth outward SDF normals. */
    [[nodiscard]] godot::Ref<godot::ArrayMesh> bake_array_mesh(
        int p_resolution = 24,
        const godot::AABB &p_bounds_override = godot::AABB()
    ) const;
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::SDFFieldResource::SDFCombineMode);
VARIANT_ENUM_CAST(ideam::godot_ext::SDFFieldResource::SDFLayerKind);
