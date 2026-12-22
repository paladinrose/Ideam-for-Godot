#include "godot/geometry/paged_vector_tile_cache_bridge.h"

#include "core/compute/rd_texture_2drd_bridge_transform_logic.h"
#include "core/memory/memory_grant_pod.h"
#include "core/tasks/i_native_task.h"

#include <godot_cpp/classes/rd_texture_format.hpp>
#include <godot_cpp/classes/rd_texture_view.hpp>
#include <godot_cpp/classes/rendering_device.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include <algorithm>
#include <cstring>
#include <limits>

namespace ideam::godot_ext {

namespace {

[[nodiscard]] godot::RenderingDevice *get_active_rd_tile() {
    auto *rs = godot::RenderingServer::get_singleton();
    return rs ? rs->get_rendering_device() : nullptr;
}

} // namespace

PagedVectorTileCache::~PagedVectorTileCache() {
    release_gpu_resources();
}

void PagedVectorTileCache::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(
        D_METHOD("configure_atlas", "tile_size_px", "atlas_cols", "atlas_rows", "max_resident_pages"),
        &PagedVectorTileCache::configure_atlas,
        DEFVAL(64), DEFVAL(4), DEFVAL(4), DEFVAL(8)
    );
    ClassDB::bind_method(
        D_METHOD("register_tile", "tile_id", "graphic", "uv_rect", "tiling", "derive_pbr", "bump_strength", "base_roughness"),
        &PagedVectorTileCache::register_tile,
        DEFVAL(Rect2(0.0f, 0.0f, 1.0f, 1.0f)),
        DEFVAL(Ref<WallpaperTilingResource>()),
        DEFVAL(true),
        DEFVAL(2.0f),
        DEFVAL(0.55f)
    );
    ClassDB::bind_method(D_METHOD("request_tile", "tile_id", "pin"), &PagedVectorTileCache::request_tile, DEFVAL(false));
    ClassDB::bind_method(D_METHOD("unpin_tile", "tile_id"), &PagedVectorTileCache::unpin_tile);
    ClassDB::bind_method(D_METHOD("evict_tile", "tile_id", "allow_dirty"), &PagedVectorTileCache::evict_tile, DEFVAL(false));
    ClassDB::bind_method(D_METHOD("evict_lru_to_budget", "target_resident"), &PagedVectorTileCache::evict_lru_to_budget);
    ClassDB::bind_method(
        D_METHOD("recolor_all_with_palette", "palette", "force_bypass"),
        &PagedVectorTileCache::recolor_all_with_palette,
        DEFVAL(false)
    );
    ClassDB::bind_method(D_METHOD("submit_visibility_feedback", "tile_ids"), &PagedVectorTileCache::submit_visibility_feedback);
    ClassDB::bind_method(D_METHOD("step_dirty_rasterize", "max_tiles_per_frame"), &PagedVectorTileCache::step_dirty_rasterize, DEFVAL(4));
    ClassDB::bind_method(D_METHOD("get_albedo_atlas_texture"), &PagedVectorTileCache::get_albedo_atlas_texture);
    ClassDB::bind_method(D_METHOD("get_normal_atlas_texture"), &PagedVectorTileCache::get_normal_atlas_texture);
    ClassDB::bind_method(D_METHOD("get_roughness_atlas_texture"), &PagedVectorTileCache::get_roughness_atlas_texture);
    ClassDB::bind_method(D_METHOD("get_tile_uv_rect", "tile_id"), &PagedVectorTileCache::get_tile_uv_rect);
    ClassDB::bind_method(D_METHOD("get_cache_stats"), &PagedVectorTileCache::get_cache_stats);
    ClassDB::bind_method(D_METHOD("release_gpu_resources"), &PagedVectorTileCache::release_gpu_resources);
}

bool PagedVectorTileCache::configure_atlas(int p_tile_size_px, int p_atlas_cols, int p_atlas_rows, int p_max_resident_pages) {
    release_gpu_resources();

    tile_size_px_       = static_cast<uint32_t>(std::clamp(p_tile_size_px, 4, 512));
    atlas_cols_         = static_cast<uint32_t>(std::clamp(p_atlas_cols, 1, 32));
    atlas_rows_         = static_cast<uint32_t>(std::clamp(p_atlas_rows, 1, 32));
    const uint32_t total_slots = atlas_cols_ * atlas_rows_;
    max_resident_pages_ = static_cast<uint32_t>(std::clamp(p_max_resident_pages, 1, static_cast<int>(total_slots)));

    // Power-of-two page byte size holding one RGBA32F tile
    size_t raw_page_bytes = static_cast<size_t>(tile_size_px_) * tile_size_px_ * 4u * sizeof(float);
    size_t page_bytes = 64u;
    while (page_bytes < raw_page_bytes) {
        page_bytes <<= 1u;
    }

    const size_t arena_bytes = std::max<size_t>(1024u * 1024u, page_bytes * (total_slots + 2u));
    memory_mgr_ = std::make_unique<core::MemoryManagerDOD>(arena_bytes, 0u);
    memory_mgr_->set_rendering_device(get_active_rd_tile());
    paged_buffer_id_ = memory_mgr_->create_buffer(core::BufferLayoutType::PAGED, page_bytes * total_slots, 64u);
    memory_mgr_->configure_paged(paged_buffer_id_, static_cast<uint32_t>(page_bytes), total_slots, false);
    memory_mgr_->configure_paged_pool(paged_buffer_id_, max_resident_pages_);

    tiles_.clear();
    slot_to_tile_id_.assign(total_slots, core::INVALID_ID);

    const uint32_t aw = atlas_cols_ * tile_size_px_;
    const uint32_t ah = atlas_rows_ * tile_size_px_;
    albedo_atlas_rgba_.assign(static_cast<size_t>(aw) * ah * 4u, 0.0f);
    normal_atlas_rgba_.assign(static_cast<size_t>(aw) * ah * 4u, 0.0f);
    roughness_atlas_r32_.assign(static_cast<size_t>(aw) * ah, 0.55f);
    scratch_height_r32_.assign(static_cast<size_t>(tile_size_px_) * tile_size_px_, 0.5f);

    for (size_t i = 0; i < static_cast<size_t>(aw) * ah; ++i) {
        normal_atlas_rgba_[i * 4u + 0u] = 0.5f;
        normal_atlas_rgba_[i * 4u + 1u] = 0.5f;
        normal_atlas_rgba_[i * 4u + 2u] = 1.0f;
        normal_atlas_rgba_[i * 4u + 3u] = 1.0f;
    }

    _upload_atlas_textures();
    return true;
}

bool PagedVectorTileCache::register_tile(
    int p_tile_id,
    const godot::Ref<VectorGraphicResource> &p_graphic,
    const godot::Rect2 &p_uv_rect,
    const godot::Ref<WallpaperTilingResource> &p_tiling,
    bool p_derive_pbr,
    float p_bump_strength,
    float p_base_roughness
) {
    if (!memory_mgr_ || p_tile_id < 0 || p_graphic.is_null()) {
        return false;
    }
    const uint32_t tid = static_cast<uint32_t>(p_tile_id);
    uint32_t slot = core::INVALID_ID;
    auto existing = tiles_.find(tid);
    if (existing != tiles_.end()) {
        slot = existing->second.desc.page_index;
    } else {
        for (uint32_t s = 0u; s < slot_to_tile_id_.size(); ++s) {
            if (slot_to_tile_id_[s] == core::INVALID_ID) {
                slot = s;
                slot_to_tile_id_[s] = tid;
                break;
            }
        }
    }
    if (slot == core::INVALID_ID) {
        return false;
    }

    TileEntry entry;
    entry.desc.tile_id          = tid;
    entry.desc.page_index       = slot;
    entry.desc.atlas_slot_x     = static_cast<uint16_t>(slot % atlas_cols_);
    entry.desc.atlas_slot_y     = static_cast<uint16_t>(slot / atlas_cols_);
    entry.desc.vector_revision  = static_cast<uint32_t>(p_graphic->get_revision());
    entry.desc.palette_revision = 0u;
    entry.desc.flags            = core::TILE_FLAG_DIRTY |
                                  (p_derive_pbr ? core::TILE_FLAG_DERIVE_PBR : 0u) |
                                  (p_tiling.is_valid() ? core::TILE_FLAG_WALLPAPER_FOLD : 0u);
    entry.desc.uv_min[0]        = p_uv_rect.position.x;
    entry.desc.uv_min[1]        = p_uv_rect.position.y;
    entry.desc.uv_max[0]        = p_uv_rect.position.x + p_uv_rect.size.x;
    entry.desc.uv_max[1]        = p_uv_rect.position.y + p_uv_rect.size.y;
    entry.desc.bump_strength    = std::max(0.0f, p_bump_strength);
    entry.desc.base_roughness   = std::clamp(p_base_roughness, 0.05f, 1.0f);
    entry.desc.last_used_frame  = ++frame_counter_;
    entry.graphic               = p_graphic;
    entry.tiling                = p_tiling;
    if (p_tiling.is_valid()) {
        const auto &b = p_tiling->get_core_tiling().get_baked_prototile().lattice_basis;
        entry.cached_basis.t1        = glm::vec2(static_cast<float>(b.t1.x), static_cast<float>(b.t1.y));
        entry.cached_basis.t2        = glm::vec2(static_cast<float>(b.t2.x), static_cast<float>(b.t2.y));
        entry.cached_basis.origin    = glm::vec2(static_cast<float>(b.origin.x), static_cast<float>(b.origin.y));
        entry.cached_basis.inv_basis = glm::mat2(b.inv_basis);
        entry.has_basis = true;
    }

    tiles_[tid] = std::move(entry);
    return true;
}

bool PagedVectorTileCache::_evict_one_lru_unlocked(bool p_allow_dirty) {
    if (!memory_mgr_) {
        return false;
    }
    uint32_t victim_id = core::INVALID_ID;
    uint64_t oldest_frame = std::numeric_limits<uint64_t>::max();
    for (const auto &[tid, entry] : tiles_) {
        if ((entry.desc.flags & core::TILE_FLAG_PINNED) != 0u) {
            continue;
        }
        if (!memory_mgr_->is_page_resident(paged_buffer_id_, entry.desc.page_index)) {
            continue;
        }
        if (!p_allow_dirty && memory_mgr_->is_page_dirty(paged_buffer_id_, entry.desc.page_index)) {
            continue;
        }
        if (entry.desc.last_used_frame < oldest_frame) {
            oldest_frame = entry.desc.last_used_frame;
            victim_id = tid;
        }
    }
    if (victim_id == core::INVALID_ID) {
        return false;
    }
    TileEntry &victim = tiles_[victim_id];
    const bool ok = memory_mgr_->evict_page(paged_buffer_id_, victim.desc.page_index, p_allow_dirty);
    if (ok) {
        victim.desc.flags |= core::TILE_FLAG_DIRTY;
    }
    return ok;
}

bool PagedVectorTileCache::request_tile(int p_tile_id, bool p_pin) {
    if (!memory_mgr_ || p_tile_id < 0) {
        return false;
    }
    auto it = tiles_.find(static_cast<uint32_t>(p_tile_id));
    if (it == tiles_.end()) {
        return false;
    }
    TileEntry &entry = it->second;
    entry.desc.last_used_frame = ++frame_counter_;

    if (!memory_mgr_->is_page_resident(paged_buffer_id_, entry.desc.page_index)) {
        while (memory_mgr_->get_paged_resident_page_count(paged_buffer_id_) >= max_resident_pages_) {
            if (!_evict_one_lru_unlocked(true)) {
                return false;
            }
        }
        if (!memory_mgr_->commit_page(paged_buffer_id_, entry.desc.page_index, true)) {
            return false;
        }
        memory_mgr_->mark_page_dirty(paged_buffer_id_, entry.desc.page_index, true);
        entry.desc.flags |= core::TILE_FLAG_DIRTY;
    }

    if (p_pin && (entry.desc.flags & core::TILE_FLAG_PINNED) == 0u) {
        if (memory_mgr_->pin_page(paged_buffer_id_, entry.desc.page_index)) {
            entry.desc.flags |= core::TILE_FLAG_PINNED;
        }
    }
    return true;
}

bool PagedVectorTileCache::unpin_tile(int p_tile_id) {
    if (!memory_mgr_ || p_tile_id < 0) {
        return false;
    }
    auto it = tiles_.find(static_cast<uint32_t>(p_tile_id));
    if (it == tiles_.end()) {
        return false;
    }
    TileEntry &entry = it->second;
    const bool ok = memory_mgr_->unpin_page(paged_buffer_id_, entry.desc.page_index);
    if (ok) {
        entry.desc.flags &= ~core::TILE_FLAG_PINNED;
    }
    return ok;
}

bool PagedVectorTileCache::evict_tile(int p_tile_id, bool p_allow_dirty) {
    if (!memory_mgr_ || p_tile_id < 0) {
        return false;
    }
    auto it = tiles_.find(static_cast<uint32_t>(p_tile_id));
    if (it == tiles_.end()) {
        return false;
    }
    return memory_mgr_->evict_page(paged_buffer_id_, it->second.desc.page_index, p_allow_dirty);
}

int PagedVectorTileCache::evict_lru_to_budget(int p_target_resident) {
    if (!memory_mgr_) {
        return 0;
    }
    const uint32_t target = static_cast<uint32_t>(std::max(0, p_target_resident));
    int evicted = 0;
    while (memory_mgr_->get_paged_resident_page_count(paged_buffer_id_) > target) {
        if (!_evict_one_lru_unlocked(true)) {
            break;
        }
        ++evicted;
    }
    return evicted;
}

int PagedVectorTileCache::recolor_all_with_palette(const godot::Ref<PaletteBudgetResource> &p_palette, bool p_force_bypass) {
    if (!memory_mgr_ || p_palette.is_null()) {
        return 0;
    }
    int dirty_count = 0;
    for (auto &[tid, entry] : tiles_) {
        if (entry.graphic.is_valid()) {
            entry.graphic->set_palette_budget(p_palette);
            entry.graphic->resolve_palette_slots(p_force_bypass);
            entry.desc.vector_revision = static_cast<uint32_t>(entry.graphic->get_revision());
            ++entry.desc.palette_revision;
            entry.desc.flags |= core::TILE_FLAG_DIRTY;
            if (memory_mgr_->is_page_resident(paged_buffer_id_, entry.desc.page_index)) {
                memory_mgr_->mark_page_dirty(paged_buffer_id_, entry.desc.page_index, true);
            }
            ++dirty_count;
        }
    }
    return dirty_count;
}

int PagedVectorTileCache::submit_visibility_feedback(const godot::PackedInt32Array &p_tile_ids) {
    int committed = 0;
    for (int64_t i = 0; i < p_tile_ids.size(); ++i) {
        const int tid = p_tile_ids[i];
        auto it = tiles_.find(static_cast<uint32_t>(std::max(0, tid)));
        if (it == tiles_.end()) {
            continue;
        }
        it->second.desc.flags |= core::TILE_FLAG_VISIBILITY_REQUESTED;
        if (request_tile(tid, false)) {
            ++committed;
        }
    }
    return committed;
}

int PagedVectorTileCache::step_dirty_rasterize(int p_max_tiles_per_frame) {
    if (!memory_mgr_ || p_max_tiles_per_frame <= 0) {
        return 0;
    }
    const uint32_t aw = atlas_cols_ * tile_size_px_;
    const uint32_t tile_px = tile_size_px_;
    const size_t tile_pixels = static_cast<size_t>(tile_px) * tile_px;

    std::vector<float> tmp_normal(tile_pixels * 4u, 0.0f);
    std::vector<float> tmp_rough(tile_pixels, 0.55f);

    int rasterized = 0;
    for (auto &[tid, entry] : tiles_) {
        if (rasterized >= p_max_tiles_per_frame) {
            break;
        }
        const bool resident = memory_mgr_->is_page_resident(paged_buffer_id_, entry.desc.page_index);
        if (!resident) {
            continue;
        }
        const bool dirty = ((entry.desc.flags & core::TILE_FLAG_DIRTY) != 0u) ||
                           memory_mgr_->is_page_dirty(paged_buffer_id_, entry.desc.page_index);
        if (!dirty || entry.graphic.is_null()) {
            continue;
        }
        uint8_t *page_ptr = memory_mgr_->get_page_ptr(paged_buffer_id_, entry.desc.page_index);
        if (!page_ptr) {
            continue;
        }
        auto *page_rgba = reinterpret_cast<float *>(page_ptr);
        const bool derive_pbr = (entry.desc.flags & core::TILE_FLAG_DERIVE_PBR) != 0u;
        core::rasterize_vector_tile_pbr(
            entry.graphic->get_core_graphic(),
            entry.desc,
            tile_px,
            entry.has_basis ? &entry.cached_basis : nullptr,
            page_rgba,
            derive_pbr ? tmp_normal.data() : nullptr,
            derive_pbr ? tmp_rough.data() : nullptr,
            derive_pbr ? scratch_height_r32_.data() : nullptr
        );

        const uint32_t ox = static_cast<uint32_t>(entry.desc.atlas_slot_x) * tile_px;
        const uint32_t oy = static_cast<uint32_t>(entry.desc.atlas_slot_y) * tile_px;
        for (uint32_t y = 0u; y < tile_px; ++y) {
            const size_t dst_row = static_cast<size_t>(oy + y) * aw + ox;
            const size_t src_row = static_cast<size_t>(y) * tile_px;
            std::memcpy(albedo_atlas_rgba_.data() + dst_row * 4u, page_rgba + src_row * 4u, tile_px * 4u * sizeof(float));
            if (derive_pbr) {
                std::memcpy(normal_atlas_rgba_.data() + dst_row * 4u, tmp_normal.data() + src_row * 4u, tile_px * 4u * sizeof(float));
                std::memcpy(roughness_atlas_r32_.data() + dst_row, tmp_rough.data() + src_row, tile_px * sizeof(float));
            }
        }

        memory_mgr_->mark_page_dirty(paged_buffer_id_, entry.desc.page_index, false);
        entry.desc.flags &= ~(core::TILE_FLAG_DIRTY | core::TILE_FLAG_VISIBILITY_REQUESTED);
        ++rasterized;
    }

    if (rasterized > 0) {
        _upload_atlas_textures();
    }
    return rasterized;
}

void PagedVectorTileCache::_upload_rd_rgba(
    godot::RID &r_rid,
    godot::Ref<godot::Texture2DRD> &r_tex_rd,
    const std::vector<float> &p_rgba,
    int32_t p_width,
    int32_t p_height
) {
    godot::RenderingDevice *rd = get_active_rd_tile();
    if (!rd || p_rgba.empty()) {
        return;
    }
    godot::PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(p_rgba.size() * sizeof(float)));
    std::memcpy(bytes.ptrw(), p_rgba.data(), p_rgba.size() * sizeof(float));

    if (!r_rid.is_valid()) {
        godot::Ref<godot::RDTextureFormat> fmt;
        fmt.instantiate();
        fmt->set_texture_type(godot::RenderingDevice::TEXTURE_TYPE_2D);
        fmt->set_format(godot::RenderingDevice::DATA_FORMAT_R32G32B32A32_SFLOAT);
        fmt->set_width(static_cast<uint32_t>(p_width));
        fmt->set_height(static_cast<uint32_t>(p_height));
        fmt->set_usage_bits(
            godot::RenderingDevice::TEXTURE_USAGE_SAMPLING_BIT |
            godot::RenderingDevice::TEXTURE_USAGE_CAN_UPDATE_BIT |
            godot::RenderingDevice::TEXTURE_USAGE_CAN_COPY_TO_BIT
        );
        godot::Ref<godot::RDTextureView> view;
        view.instantiate();
        godot::TypedArray<godot::PackedByteArray> init_arr;
        init_arr.push_back(bytes);
        r_rid = rd->texture_create(fmt, view, init_arr);
        if (r_tex_rd.is_null()) {
            r_tex_rd.instantiate();
        }
        r_tex_rd->set_texture_rd_rid(r_rid);
        return;
    }

    core::MemoryGrantPOD grant{};
    grant.parts[0].buffer_id      = 1u;
    grant.parts[0].raw_base_ptr   = bytes.ptrw();
    grant.parts[0].capacity_bytes = static_cast<uint32_t>(bytes.size());
    grant.parts[0].element_stride = sizeof(godot::Color);
    grant.parts[0].access_mode    = core::BufferAccessMode::READ;
    grant.parts[0].is_contiguous  = true;
    grant.part_count              = 1u;
    grant.active                  = true;

    core::TaskContextPOD ctx{};
    ctx.grant = &grant;

    core::RDTexture2DRDBridgeTransformLogic<> bridge;
    bridge.texture_buffer_id = 1u;
    bridge.rd_texture_rid    = r_rid;
    bridge.texture_layer     = 0;
    bridge.buffer_width      = std::max<int32_t>(1, p_width);
    bridge.sync_direction    = core::RDTextureSyncDirection::UPLOAD_CPU_TO_TEXTURE;

    core::Spatial2DStrategy strat{};
    core::SingleElementView<godot::Color, core::Spatial2DStrategy> dummy_view{};
    bridge.execute<decltype(dummy_view), core::Spatial2DStrategy>(ctx, dummy_view);
}

void PagedVectorTileCache::_upload_atlas_textures() {
    const int32_t aw = static_cast<int32_t>(atlas_cols_ * tile_size_px_);
    const int32_t ah = static_cast<int32_t>(atlas_rows_ * tile_size_px_);

    if (get_active_rd_tile()) {
        _upload_rd_rgba(albedo_tex_rid_, albedo_tex_rd_, albedo_atlas_rgba_, aw, ah);
        _upload_rd_rgba(normal_tex_rid_, normal_tex_rd_, normal_atlas_rgba_, aw, ah);
        std::vector<float> rough_rgba(static_cast<size_t>(aw) * ah * 4u, 1.0f);
        for (size_t i = 0; i < roughness_atlas_r32_.size(); ++i) {
            const float r = roughness_atlas_r32_[i];
            rough_rgba[i * 4u + 0u] = r;
            rough_rgba[i * 4u + 1u] = r;
            rough_rgba[i * 4u + 2u] = r;
        }
        _upload_rd_rgba(roughness_tex_rid_, roughness_tex_rd_, rough_rgba, aw, ah);
        return;
    }

    auto update_fallback = [&](godot::Ref<godot::ImageTexture> &r_tex, const std::vector<float> &p_floats, godot::Image::Format p_fmt) {
        godot::PackedByteArray bytes;
        bytes.resize(static_cast<int64_t>(p_floats.size() * sizeof(float)));
        std::memcpy(bytes.ptrw(), p_floats.data(), p_floats.size() * sizeof(float));
        godot::Ref<godot::Image> img = godot::Image::create_from_data(aw, ah, false, p_fmt, bytes);
        if (r_tex.is_null() || r_tex->get_size() != img->get_size()) {
            r_tex = godot::ImageTexture::create_from_image(img);
        } else {
            r_tex->update(img);
        }
    };
    update_fallback(albedo_tex_fallback_, albedo_atlas_rgba_, godot::Image::FORMAT_RGBAF);
    update_fallback(normal_tex_fallback_, normal_atlas_rgba_, godot::Image::FORMAT_RGBAF);
    update_fallback(roughness_tex_fallback_, roughness_atlas_r32_, godot::Image::FORMAT_RF);
}

godot::Ref<godot::Texture2D> PagedVectorTileCache::get_albedo_atlas_texture() const {
    return albedo_tex_rd_.is_valid() ? godot::Ref<godot::Texture2D>(albedo_tex_rd_) : godot::Ref<godot::Texture2D>(albedo_tex_fallback_);
}

godot::Ref<godot::Texture2D> PagedVectorTileCache::get_normal_atlas_texture() const {
    return normal_tex_rd_.is_valid() ? godot::Ref<godot::Texture2D>(normal_tex_rd_) : godot::Ref<godot::Texture2D>(normal_tex_fallback_);
}

godot::Ref<godot::Texture2D> PagedVectorTileCache::get_roughness_atlas_texture() const {
    return roughness_tex_rd_.is_valid() ? godot::Ref<godot::Texture2D>(roughness_tex_rd_) : godot::Ref<godot::Texture2D>(roughness_tex_fallback_);
}

godot::Rect2 PagedVectorTileCache::get_tile_uv_rect(int p_tile_id) const {
    auto it = tiles_.find(static_cast<uint32_t>(std::max(0, p_tile_id)));
    if (it == tiles_.end()) {
        return godot::Rect2();
    }
    const float w = 1.0f / static_cast<float>(std::max(1u, atlas_cols_));
    const float h = 1.0f / static_cast<float>(std::max(1u, atlas_rows_));
    return godot::Rect2(
        static_cast<float>(it->second.desc.atlas_slot_x) * w,
        static_cast<float>(it->second.desc.atlas_slot_y) * h,
        w,
        h
    );
}

godot::Dictionary PagedVectorTileCache::get_cache_stats() const {
    godot::Dictionary d;
    d["registered_tiles"]   = static_cast<int>(tiles_.size());
    d["max_resident_pages"] = static_cast<int>(max_resident_pages_);
    if (memory_mgr_ && paged_buffer_id_ != core::INVALID_ID) {
        const auto s = memory_mgr_->get_paged_stats(paged_buffer_id_);
        d["resident_pages"] = static_cast<int>(s.resident_pages);
        d["pinned_pages"]   = static_cast<int>(s.pinned_pages);
        d["dirty_pages"]    = static_cast<int>(s.dirty_pages);
        d["commit_count"]   = static_cast<int64_t>(s.commit_count);
        d["evict_count"]    = static_cast<int64_t>(s.evict_count);
    } else {
        d["resident_pages"] = 0;
        d["pinned_pages"]   = 0;
        d["dirty_pages"]    = 0;
        d["commit_count"]   = 0;
        d["evict_count"]    = 0;
    }
    return d;
}

void PagedVectorTileCache::release_gpu_resources() {
    godot::RenderingDevice *rd = get_active_rd_tile();
    if (rd) {
        if (albedo_tex_rid_.is_valid())    rd->free_rid(albedo_tex_rid_);
        if (normal_tex_rid_.is_valid())    rd->free_rid(normal_tex_rid_);
        if (roughness_tex_rid_.is_valid()) rd->free_rid(roughness_tex_rid_);
    }
    albedo_tex_rid_    = godot::RID();
    normal_tex_rid_    = godot::RID();
    roughness_tex_rid_ = godot::RID();
    if (albedo_tex_rd_.is_valid())    albedo_tex_rd_->set_texture_rd_rid(godot::RID());
    if (normal_tex_rd_.is_valid())    normal_tex_rd_->set_texture_rd_rid(godot::RID());
    if (roughness_tex_rd_.is_valid()) roughness_tex_rd_->set_texture_rd_rid(godot::RID());
}

} // namespace ideam::godot_ext
