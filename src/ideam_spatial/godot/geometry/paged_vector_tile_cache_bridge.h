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
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/classes/texture2drd.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Editor-creatable on-demand paged 2D vector tile atlas `Resource` with PBR
 *        normal/roughness derivation and LRU eviction (DOD/RD runtime state is transient).
 */
class IDEAM_SPATIAL_API PagedVectorTileCache : public godot::Resource {
    GDCLASS(PagedVectorTileCache, godot::Resource)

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
    bool rebuilding_entries_     = false;

    godot::Ref<PaletteBudgetResource> palette_budget_;
    godot::TypedArray<godot::Dictionary> tile_entries_;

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

    void _ensure_configured();
    void _upsert_tile_entry_dict(
        int p_tile_id,
        const godot::Ref<VectorGraphicResource> &p_graphic,
        const godot::Rect2 &p_uv_rect,
        const godot::Ref<WallpaperTilingResource> &p_tiling,
        bool p_derive_pbr,
        float p_bump_strength,
        float p_base_roughness
    );
    void _remove_tile_entry_dict(int p_tile_id);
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

    // --- Serialized Resource Properties ---
    void set_tile_size_px(int p_size);
    [[nodiscard]] int get_tile_size_px() const noexcept { return static_cast<int>(tile_size_px_); }

    void set_atlas_cols(int p_cols);
    [[nodiscard]] int get_atlas_cols() const noexcept { return static_cast<int>(atlas_cols_); }

    void set_atlas_rows(int p_rows);
    [[nodiscard]] int get_atlas_rows() const noexcept { return static_cast<int>(atlas_rows_); }

    void set_max_resident_pages(int p_max);
    [[nodiscard]] int get_max_resident_pages() const noexcept { return static_cast<int>(max_resident_pages_); }

    void set_palette_budget(const godot::Ref<PaletteBudgetResource> &p_palette);
    [[nodiscard]] godot::Ref<PaletteBudgetResource> get_palette_budget() const { return palette_budget_; }

    void set_tile_entries(const godot::TypedArray<godot::Dictionary> &p_entries);
    [[nodiscard]] godot::TypedArray<godot::Dictionary> get_tile_entries() const;

    bool unregister_tile(int p_tile_id);
    [[nodiscard]] godot::Dictionary get_slot_info(int p_slot_index) const;
    int rasterize_all_registered();
    void rebuild_from_entries();
    godot::Dictionary export_pbr_png_set(const godot::String &p_base_path);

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
