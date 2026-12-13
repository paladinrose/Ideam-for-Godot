#include "core/world_streaming/world_streaming_kernel_core.h"

#include <algorithm>
#include <cmath>

namespace ideam::core {

WorldStreamingKernelCore::WorldStreamingKernelCore() {
    tier_bands_.resize(static_cast<size_t>(WS_MAX_CHANNELS) * STREAMING_MAX_TIERS, StreamingTierBandPOD{});
}

void WorldStreamingKernelCore::configure(const WorldStreamingKernelConfigPOD& p_config) {
    const uint32_t prev_active_cells = config_.active_cell_count;
    const uint8_t prev_channels = config_.active_channel_count;
    const uint8_t prev_targets = config_.active_target_count;
    config_ = p_config;
    config_.active_cell_count = prev_active_cells;
    config_.active_channel_count = prev_channels;
    config_.active_target_count = prev_targets;

    for (StreamingCellRecordPOD& rec : cells_) {
        if ((rec.cell_flags & WS_CELL_FLAG_ACTIVE) != 0u) {
            ws_compute_cell_aabb(rec.key.coord, config_.cell_size, config_.world_origin, rec.aabb_min, rec.aabb_max);
        }
    }
}

void WorldStreamingKernelCore::clear_cells() {
    cells_.clear();
    free_cell_slots_.clear();
    graph_adj_offsets_.clear();
    graph_adj_neighbors_.clear();
    custom_relevance_.clear();
    config_.active_cell_count = 0u;
}

uint32_t WorldStreamingKernelCore::register_cell(const StreamingKeyPOD& p_key) {
    uint32_t slot = INVALID_ID;
    if (!free_cell_slots_.empty()) {
        slot = free_cell_slots_.back();
        free_cell_slots_.pop_back();
    } else {
        slot = static_cast<uint32_t>(cells_.size());
        cells_.emplace_back();
        custom_relevance_.push_back(1.0e9f);
    }

    StreamingCellRecordPOD& rec = cells_[slot];
    rec = StreamingCellRecordPOD{};
    rec.key = p_key;
    if (rec.key.cell_id == 0ULL &&
        (rec.key.key_space == static_cast<uint8_t>(StreamingKeySpace::SPATIAL_2D) ||
         rec.key.key_space == static_cast<uint8_t>(StreamingKeySpace::SPATIAL_3D))) {
        rec.key.cell_id = ws_morton_encode3(rec.key.coord[0], rec.key.coord[1], rec.key.coord[2]);
    }
    ws_compute_cell_aabb(rec.key.coord, config_.cell_size, config_.world_origin, rec.aabb_min, rec.aabb_max);
    rec.best_relevance_score = 1.0e9f;
    rec.cell_flags = WS_CELL_FLAG_ACTIVE;

    config_.active_cell_count++;
    return slot;
}

bool WorldStreamingKernelCore::unregister_cell(uint32_t p_cell_slot) {
    if (p_cell_slot >= cells_.size()) {
        return false;
    }
    StreamingCellRecordPOD& rec = cells_[p_cell_slot];
    if ((rec.cell_flags & WS_CELL_FLAG_ACTIVE) == 0u) {
        return false;
    }
    rec.cell_flags = 0u;
    rec.best_relevance_score = 1.0e9f;
    free_cell_slots_.push_back(p_cell_slot);
    if (config_.active_cell_count > 0u) {
        config_.active_cell_count--;
    }
    return true;
}

void WorldStreamingKernelCore::build_spatial_grid(int32_t p_radius_x, int32_t p_radius_y, int32_t p_radius_z) {
    clear_cells();

    const int32_t rx = std::max<int32_t>(0, p_radius_x);
    const int32_t ry = (config_.partition_dims <= 2u) ? 0 : std::max<int32_t>(0, p_radius_y);
    const int32_t rz = std::max<int32_t>(0, p_radius_z);

    const size_t total = static_cast<size_t>(2 * rx + 1) * static_cast<size_t>(2 * ry + 1) * static_cast<size_t>(2 * rz + 1);
    cells_.reserve(total);
    custom_relevance_.reserve(total);

    for (int32_t y = -ry; y <= ry; ++y) {
        for (int32_t z = -rz; z <= rz; ++z) {
            for (int32_t x = -rx; x <= rx; ++x) {
                StreamingKeyPOD key{};
                key.coord[0] = x;
                key.coord[1] = y;
                key.coord[2] = z;
                key.key_space = config_.key_space;
                key.cell_id = ws_morton_encode3(x, y, z);
                register_cell(key);
            }
        }
    }
}

void WorldStreamingKernelCore::build_scalar_cells(float p_min, float p_max, float p_step) {
    clear_cells();
    const float step = std::max(1.0e-4f, std::fabs(p_step));
    const float lo = std::min(p_min, p_max);
    const float hi = std::max(p_min, p_max);
    const int32_t count = static_cast<int32_t>(std::floor((hi - lo) / step)) + 1;
    cells_.reserve(static_cast<size_t>(std::max<int32_t>(1, count)));
    custom_relevance_.reserve(static_cast<size_t>(std::max<int32_t>(1, count)));

    for (int32_t i = 0; i < count; ++i) {
        StreamingKeyPOD key{};
        key.cell_id = static_cast<uint64_t>(i + 1);
        key.coord[0] = i;
        key.scalar_coord = lo + static_cast<float>(i) * step;
        key.key_space = static_cast<uint8_t>(StreamingKeySpace::SCALAR_1D);
        register_cell(key);
    }
}

void WorldStreamingKernelCore::set_graph_edges(std::span<const std::pair<uint32_t, uint32_t>> p_edges) {
    const size_t n = cells_.size();
    graph_adj_offsets_.assign(n + 1u, 0u);
    graph_adj_neighbors_.clear();
    if (n == 0u || p_edges.empty()) {
        return;
    }

    std::vector<std::vector<uint32_t>> buckets(n);
    for (const auto& e : p_edges) {
        if (e.first < n && e.second < n && e.first != e.second) {
            buckets[e.first].push_back(e.second);
            buckets[e.second].push_back(e.first);
        }
    }

    uint32_t cursor = 0u;
    for (size_t i = 0; i < n; ++i) {
        graph_adj_offsets_[i] = cursor;
        cursor += static_cast<uint32_t>(buckets[i].size());
    }
    graph_adj_offsets_[n] = cursor;

    graph_adj_neighbors_.reserve(cursor);
    for (size_t i = 0; i < n; ++i) {
        graph_adj_neighbors_.insert(graph_adj_neighbors_.end(), buckets[i].begin(), buckets[i].end());
    }
}

void WorldStreamingKernelCore::set_target(uint32_t p_index, const StreamingTargetPOD& p_target) {
    if (p_index >= WS_MAX_TARGETS) {
        return;
    }
    if (p_index >= targets_.size()) {
        targets_.resize(static_cast<size_t>(p_index) + 1u, StreamingTargetPOD{});
    }
    targets_[p_index] = p_target;
    targets_[p_index].target_id = p_index;
    config_.active_target_count = static_cast<uint8_t>(targets_.size());
}

void WorldStreamingKernelCore::clear_targets() {
    targets_.clear();
    config_.active_target_count = 0u;
}

uint32_t WorldStreamingKernelCore::register_channel(
    const StreamingChannelDescPOD& p_desc,
    std::span<const StreamingTierBandPOD> p_bands
) {
    if (channels_.size() >= WS_MAX_CHANNELS) {
        return INVALID_ID;
    }
    const uint32_t ch_id = static_cast<uint32_t>(channels_.size());
    StreamingChannelDescPOD desc = p_desc;
    desc.channel_id = ch_id;

    const uint16_t band_count = static_cast<uint16_t>(std::min<size_t>(p_bands.size(), STREAMING_MAX_TIERS));
    desc.tier_count = std::max<uint16_t>(1u, band_count);
    channels_.push_back(desc);

    const size_t base = static_cast<size_t>(ch_id) * STREAMING_MAX_TIERS;
    for (uint16_t t = 0; t < STREAMING_MAX_TIERS; ++t) {
        if (t < band_count) {
            tier_bands_[base + t] = p_bands[t];
            tier_bands_[base + t].tier_index = t;
        } else {
            tier_bands_[base + t] = StreamingTierBandPOD{};
        }
    }

    config_.active_channel_count = static_cast<uint8_t>(channels_.size());
    return ch_id;
}

void WorldStreamingKernelCore::clear_channels() {
    channels_.clear();
    std::fill(tier_bands_.begin(), tier_bands_.end(), StreamingTierBandPOD{});
    config_.active_channel_count = 0u;
}

void WorldStreamingKernelCore::set_custom_relevance(uint32_t p_cell_slot, float p_score) {
    if (p_cell_slot >= custom_relevance_.size()) {
        return;
    }
    custom_relevance_[p_cell_slot] = p_score;
}

void WorldStreamingKernelCore::set_channel_buffer_id(uint32_t p_channel_id, uint32_t p_buffer_id) {
    if (p_channel_id < channels_.size()) {
        channels_[p_channel_id].buffer_id = p_buffer_id;
    }
}

} // namespace ideam::core
