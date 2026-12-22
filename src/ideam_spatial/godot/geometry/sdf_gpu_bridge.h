#pragma once

/**
 * @file sdf_gpu_bridge.h
 * @brief GPU bridge wiring `RDStorageBufferSyncTransformLogic` and
 *        `RDTexture2DRDBridgeTransformLogic` to synchronize `SDFFieldResource` and
 *        `VectorGraphicResource` SSBOs, `Texture2DRD`/`Texture3DRD` atlases, and
 *        Forward+ `ShaderMaterial` uniforms (including M1 `SurfaceAccumulationProfile`
 *        and `PaletteBudgetResource` bindings).
 */

#include "export.h"
#include "godot/controls/style_3d_resource.h"
#include "godot/geometry/resources/sdf_field_resource.h"
#include "godot/geometry/resources/vector_graphic_resource.h"
#include "godot/primitives/palette_budget_resource.h"
#include "godot/primitives/surface_accumulation_profile.h"

#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/classes/texture2drd.hpp>
#include <godot_cpp/classes/texture3d.hpp>
#include <godot_cpp/classes/texture3drd.hpp>
#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector2i.hpp>
#include <godot_cpp/variant/vector3i.hpp>

#include <cstdint>

namespace ideam::godot_ext {

/**
 * @brief Synchronizes unified SDF and 2D vector IR buffers to `RenderingDevice` SSBOs,
 *        `Texture2DRD`/`Texture3DRD` atlases (with graceful `ImageTexture` fallback in headless),
 *        and Godot 4.7 Forward+ `ShaderMaterial` uniforms.
 */
class IDEAM_SPATIAL_API SDFGpuBridge : public godot::RefCounted {
    GDCLASS(SDFGpuBridge, godot::RefCounted)

private:
    godot::RID instruction_ssbo_rid_;
    uint32_t instruction_ssbo_bytes_ = 0u;
    godot::RID payload_ssbo_rid_;
    uint32_t payload_ssbo_bytes_ = 0u;
    godot::RID vector_ssbo_rid_;
    uint32_t vector_ssbo_bytes_ = 0u;

    godot::RID inst_tex_rid_;
    godot::Vector2i inst_tex_size_;
    godot::RID payload_tex_rid_;
    godot::Vector2i payload_tex_size_;
    godot::RID volume_tex_3d_rid_;
    godot::Vector3i volume_tex_3d_size_;
    godot::RID vector_tex_rid_;
    godot::Vector2i vector_tex_size_;

    godot::Ref<godot::Texture2DRD> inst_texture_rd_;
    godot::Ref<godot::Texture2DRD> payload_texture_rd_;
    godot::Ref<godot::Texture3DRD> volume_texture_3d_rd_;
    godot::Ref<godot::Texture2DRD> vector_texture_rd_;

    godot::Ref<godot::ImageTexture> inst_texture_fallback_;
    godot::Ref<godot::ImageTexture> payload_texture_fallback_;
    godot::Ref<godot::ImageTexture> vector_texture_fallback_;

    int64_t last_synced_revision_ = -1;

    static void _ensure_rd_ssbo(godot::RID &r_rid, uint32_t &r_alloc_bytes, const godot::PackedByteArray &p_bytes);
    static void _upload_via_rd_ssbo_task(const godot::RID &p_rid, const godot::PackedByteArray &p_bytes);
    static void _upload_via_rd_texture_task(const godot::RID &p_tex_rid, const godot::PackedByteArray &p_bytes, int32_t p_width, int32_t p_layer = 0);

protected:
    static void _bind_methods();

public:
    SDFGpuBridge() = default;
    ~SDFGpuBridge() override;

    /** @brief Returns `true` if a live `RenderingDevice` is active (false under `--headless`). */
    [[nodiscard]] bool is_rendering_device_available() const;

    /** @brief Uploads `p_field`'s packed instructions and payload buffers via `RDStorageBufferSyncTransformLogic`. */
    bool sync_sdf_field_ssbo(const godot::Ref<SDFFieldResource> &p_field);

    /** @brief Uploads `p_graphic`'s packed op and style-slot SSBO via `RDStorageBufferSyncTransformLogic`. */
    bool sync_vector_graphic_ssbo(const godot::Ref<VectorGraphicResource> &p_graphic);

    /** @brief Syncs `p_field` instruction texels into a `Texture2DRD` (or `ImageTexture` fallback). */
    [[nodiscard]] godot::Ref<godot::Texture2D> sync_sdf_instruction_texture_2d(const godot::Ref<SDFFieldResource> &p_field);

    /** @brief Syncs `p_field` payload vec4 texels into a `Texture2DRD` (or `ImageTexture` fallback). */
    [[nodiscard]] godot::Ref<godot::Texture2D> sync_sdf_payload_texture_2d(const godot::Ref<SDFFieldResource> &p_field);

    /** @brief Bakes and uploads a 3D `R32F` signed distance atlas into a `Texture3DRD` (null if RD unavailable). */
    [[nodiscard]] godot::Ref<godot::Texture3D> sync_sdf_volume_texture_3d(
        const godot::Ref<SDFFieldResource> &p_field,
        const godot::Vector3i &p_resolution = godot::Vector3i(16, 16, 16),
        const godot::AABB &p_bounds = godot::AABB(godot::Vector3(-1, -1, -1), godot::Vector3(2, 2, 2))
    );

    /** @brief Rasterizes `p_graphic` (RGBA32F) and uploads via `RDTexture2DRDBridgeTransformLogic` into `Texture2DRD` (or `ImageTexture`). */
    [[nodiscard]] godot::Ref<godot::Texture2D> sync_vector_graphic_texture_2d(
        const godot::Ref<VectorGraphicResource> &p_graphic,
        const godot::Vector2i &p_resolution = godot::Vector2i(128, 128)
    );

    /**
     * @brief Syncs textures and binds `ideam_sdf_raymarch_pbr.gdshader` uniforms, including
     *        optional M1 `SurfaceAccumulationProfile` weathering and `PaletteBudgetResource` clamp envelopes.
     */
    bool bind_sdf_to_shader_material(
        const godot::Ref<godot::ShaderMaterial> &p_material,
        const godot::Ref<SDFFieldResource> &p_field,
        const godot::Ref<SurfaceAccumulationProfile> &p_weathering = godot::Ref<SurfaceAccumulationProfile>(),
        const godot::Ref<PaletteBudgetResource> &p_palette = godot::Ref<PaletteBudgetResource>(),
        int p_focus_tier = 0
    );

    /**
     * @brief Resolves up to 8 semantic material slots from `Theme3DResource` / `Style3DResource`
     *        (optionally clamped by `PaletteBudgetResource`) into `ideam_sdf_raymarch_pbr.gdshader`.
     */
    bool bind_theme_3d_to_shader_material(
        const godot::Ref<godot::ShaderMaterial> &p_material,
        const godot::Ref<Theme3DResource> &p_theme,
        const godot::Ref<PaletteBudgetResource> &p_palette = godot::Ref<PaletteBudgetResource>(),
        int p_focus_tier = 0
    );

    [[nodiscard]] godot::RID get_instruction_ssbo_rid() const { return instruction_ssbo_rid_; }
    [[nodiscard]] godot::RID get_payload_ssbo_rid() const { return payload_ssbo_rid_; }
    [[nodiscard]] godot::RID get_vector_ssbo_rid() const { return vector_ssbo_rid_; }
    [[nodiscard]] int64_t get_last_synced_revision() const noexcept { return last_synced_revision_; }

    /** @brief Runs `SDFDeltaCompactTransformLogic` to compact only `DIRTY_SDF_DELTA` slices into SSBO bytes. */
    [[nodiscard]] godot::Dictionary compact_dirty_delta_batch(
        const godot::TypedArray<SDFFieldResource> &p_fields,
        const godot::PackedInt32Array &p_group_masks
    ) const;

    /** @brief Frees all owned `RenderingDevice` buffers and textures cleanly. */
    void release_gpu_resources();
};

} // namespace ideam::godot_ext
