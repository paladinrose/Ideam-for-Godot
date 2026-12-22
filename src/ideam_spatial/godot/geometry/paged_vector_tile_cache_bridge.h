#pragma once

/**
 * @file paged_vector_tile_cache_bridge.h
 * @brief Godot `RefCounted` controller for the on-demand Paged Vector Tile Cache (SVT stepping stone),
 *        backed by `MemoryManagerDOD`'s `PAGED` buffer API (`commit_page`, `evict_page`, `pin_page`,
 *        `mark_page_dirty`, `get_paged_stats`), `PaletteBudgetResource`, `WallpaperTilingResource`,
 *        `IdeamImages` Sobel normal derivation, and `RDTexture2DRDBridgeTransformLogic`.
 */

#include "export.h"
#include "core/geometry/paged_vector_tile_cache.h"
#include "core/memory/memory_manager_dod.h"
#include "godot/geometry/resources/vector_graphic_resource.h"
#include "godot/primitives/palette_budget_resource.h"
#include "godot/tiles/wallpaper_tiling_resource.h"

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/classes/texture2drd.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/rid.hpp>

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief On-demand paged 2D vector tile atlas with PBR normal/roughness derivation and LRU eviction.
 */
class IDEAM_SPATIAL_API PagedVectorTileCache : public godot::RefCounted {
    GDCLASS(PagedVectorTileCache, godot::RefCounted)

private:
    struct TileEntry {
        core::VectorTileDescriptorPOD desc{};
        godot::Ref<VectorGraphicResource> graphic;
        godot::Ref<WallpaperTilingResource> tiling;
        core::LatticeBasis2DPOD<float> cached_basis{};
        bool has_basis = false;
    };

    uint32_t tile_size_px_       = 64u;
    uint32_t atlas_cols_         = 4u;
    uint32_t atlas_rows_         = 4u;
    uint32_t max_resident_pages_ = 8u;
    uint64_t frame_counter_      = 1ULL;

    std::unique_ptr<core::MemoryManagerDOD> memory_mgr_;
    uint32_t paged_buffer_id_ = core::INVALID_ID;
    std::unordered_map<uint32_t, TileEntry> tiles_;
    std::vector<uint32_t> slot_to_tile_id_;

    std::vector<float> albedo_atlas_rgba_;
    std::vector<float> normal_atlas_rgba_;
    std::vector<float> roughness_atlas_r32_;
    std::vector<float> scratch_height_r32_;

    godot::RID albedo_tex_rid_;
    godot::RID normal_tex_rid_;
    godot::RID roughness_tex_rid_;
    godot::Ref<godot::Texture2DRD> albedo_tex_rd_;
    godot::Ref<godot::Texture2DRD> normal_tex_rd_;
    godot::Ref<godot::Texture2DRD> roughness_tex_rd_;

    godot::Ref<godot::ImageTexture> albedo_tex_fallback_;
    godot::Ref<godot::ImageTexture> normal_tex_fallback_;
    godot::Ref<godot::ImageTexture> roughness_tex_fallback_;

    bool _evict_one_lru_unlocked(bool p_allow_dirty);
    void _upload_atlas_textures();
    static void _upload_rd_rgba(
        godot::RID &r_rid,
        godot::Ref<godot::Texture2DRD> &r_tex_rd,
        const std::vector<float> &p_rgba,
        int32_t p_width,
        int32_t p_height
    );

protected:
    static void _bind_methods();

public:
    PagedVectorTileCache() = default;
    ~PagedVectorTileCache() override;

    bool configure_atlas(int p_tile_size_px = 64, int p_atlas_cols = 4, int p_atlas_rows = 4, int p_max_resident_pages = 8);
    bool register_tile(
        int p_tile_id,
        const godot::Ref<VectorGraphicResource> &p_graphic,
        const godot::Rect2 &p_uv_rect = godot::Rect2(0.0f, 0.0f, 1.0f, 1.0f),
        const godot::Ref<WallpaperTilingResource> &p_tiling = godot::Ref<WallpaperTilingResource>(),
        bool p_derive_pbr = true,
        float p_bump_strength = 2.0f,
        float p_base_roughness = 0.55f
    );
    bool request_tile(int p_tile_id, bool p_pin = false);
    bool unpin_tile(int p_tile_id);
    bool evict_tile(int p_tile_id, bool p_allow_dirty = false);
    int evict_lru_to_budget(int p_target_resident);
    int recolor_all_with_palette(const godot::Ref<PaletteBudgetResource> &p_palette, bool p_force_bypass = false);
    int submit_visibility_feedback(const godot::PackedInt32Array &p_tile_ids);
    int step_dirty_rasterize(int p_max_tiles_per_frame = 4);

    [[nodiscard]] godot::Ref<godot::Texture2D> get_albedo_atlas_texture() const;
    [[nodiscard]] godot::Ref<godot::Texture2D> get_normal_atlas_texture() const;
    [[nodiscard]] godot::Ref<godot::Texture2D> get_roughness_atlas_texture() const;
    [[nodiscard]] godot::Rect2 get_tile_uv_rect(int p_tile_id) const;
    [[nodiscard]] godot::Dictionary get_cache_stats() const;
    void release_gpu_resources();
};

} // namespace ideam::godot_ext
