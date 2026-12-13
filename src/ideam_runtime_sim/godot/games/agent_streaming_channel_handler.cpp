#include "godot/games/agent_streaming_channel_handler.h"

#include "core/memory/memory_manager_dod.h"
#include "godot/games/data_oriented_game.h"
#include "godot/games/game_entity.h"

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/core/object.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ideam::godot_ext {

AgentStreamingChannelHandler::~AgentStreamingChannelHandler() {
    for (auto &kv : channels_) {
        for (auto &ckv : kv.second.cells) {
            _release_cell_resources(ckv.second);
        }
    }
    channels_.clear();
}

AgentStreamingChannelHandler &AgentStreamingChannelHandler::get_singleton() {
    static AgentStreamingChannelHandler instance;
    return instance;
}

void AgentStreamingChannelHandler::bind_data_oriented_game(DataOrientedGame *p_game) noexcept {
    dod_game_id_ = p_game ? godot::ObjectID(p_game->get_instance_id()) : godot::ObjectID();
}

DataOrientedGame *AgentStreamingChannelHandler::get_bound_data_oriented_game() const {
    return _resolve_dod_game();
}

DataOrientedGame *AgentStreamingChannelHandler::_resolve_dod_game() const {
    if (!dod_game_id_.is_valid()) {
        return nullptr;
    }
    return godot::Object::cast_to<DataOrientedGame>(godot::ObjectDB::get_instance(dod_game_id_));
}

godot::Node *AgentStreamingChannelHandler::_resolve_spawn_parent(
    const ArchetypeBinding &p_binding,
    DataOrientedGame *p_game
) const {
    if (!p_game) {
        return nullptr;
    }
    if (!p_binding.parent_path.is_empty() && p_game->has_node(p_binding.parent_path)) {
        if (godot::Node *target = p_game->get_node<godot::Node>(p_binding.parent_path)) {
            return target;
        }
    }
    return p_game;
}

void AgentStreamingChannelHandler::register_archetype(
    uint32_t p_archetype_id,
    const godot::Ref<godot::PackedScene> &p_scene,
    const godot::NodePath &p_parent_path,
    uint32_t p_default_agent_count
) {
    ArchetypeBinding binding;
    binding.scene               = p_scene;
    binding.parent_path         = p_parent_path;
    binding.default_agent_count = std::max(1u, p_default_agent_count);
    archetypes_[p_archetype_id] = std::move(binding);
}

void AgentStreamingChannelHandler::clear_archetypes() {
    archetypes_.clear();
}

void AgentStreamingChannelHandler::_release_cell_resources(CellResidency &r_cell) {
    DataOrientedGame *dod_game = _resolve_dod_game();
    for (core::AgentStreamingEntityPOD &ent : r_cell.aos_entities) {
        if (ent.godot_object_id != 0ULL) {
            if (godot::Object *obj = godot::ObjectDB::get_instance(godot::ObjectID(ent.godot_object_id))) {
                if (godot::Node *node = godot::Object::cast_to<godot::Node>(obj)) {
                    node->queue_free();
                }
            }
            ent.godot_object_id = 0ULL;
        }
        if (dod_game && ent.entity_slot != core::INVALID_ID) {
            dod_game->free_dod_entity(static_cast<int>(ent.entity_slot));
            ent.entity_slot = core::INVALID_ID;
        }
    }
    r_cell.aos_entities.clear();
}

void AgentStreamingChannelHandler::_write_cell_to_channel_buffer(
    const ChannelState &p_channel,
    const CellResidency &p_cell,
    core::MemoryManagerDOD &p_memory
) const {
    if (p_channel.desc.buffer_id == core::INVALID_ID) {
        return;
    }
    const core::MemoryBufferPOD *buf = p_memory.get_buffer(p_channel.desc.buffer_id);
    if (!buf || buf->layout_type != core::BufferLayoutType::PAGED) {
        return;
    }

    const uint32_t page_idx = static_cast<uint32_t>(p_cell.cell_id % std::max(1u, p_channel.desc.max_cells_resident));
    if (!p_memory.is_page_resident(p_channel.desc.buffer_id, page_idx)) {
        return;
    }

    uint8_t *dst_bytes = p_memory.get_page_ptr(p_channel.desc.buffer_id, page_idx);
    if (!dst_bytes) {
        return;
    }
    const uint32_t page_bytes = std::max(1u, buf->extra.paged.page_size_bytes);
    const size_t max_pods     = static_cast<size_t>(page_bytes) / sizeof(core::AgentStreamingEntityPOD);
    const size_t copy_count   = std::min<size_t>(p_cell.aos_entities.size(), max_pods);
    if (copy_count > 0) {
        std::memcpy(dst_bytes, p_cell.aos_entities.data(), copy_count * sizeof(core::AgentStreamingEntityPOD));
        p_memory.mark_page_dirty(p_channel.desc.buffer_id, page_idx);
    }
}

void AgentStreamingChannelHandler::_promote_cell_to_tier(
    ChannelState &r_channel,
    CellResidency &r_cell,
    core::AgentStreamingTier p_target_tier,
    core::MemoryManagerDOD &p_memory
) {
    DataOrientedGame *dod_game = _resolve_dod_game();
    const uint32_t arch_id = r_cell.summary.archetype_id;
    const auto arch_it = archetypes_.find(arch_id);
    const uint32_t target_count = (r_cell.summary.agent_count > 0u)
        ? r_cell.summary.agent_count
        : (arch_it != archetypes_.end() ? arch_it->second.default_agent_count : 1u);

    // Ensure AoS records exist when entering AOS_ENTITY or NODE_HIERARCHY
    if (p_target_tier != core::AgentStreamingTier::SOA_ARCHETYPE && r_cell.aos_entities.empty()) {
        r_cell.aos_entities.resize(target_count);
        for (uint32_t i = 0; i < target_count; ++i) {
            core::AgentStreamingEntityPOD &ent = r_cell.aos_entities[i];
            ent.cell_id             = r_cell.cell_id;
            ent.archetype_id        = arch_id;
            ent.archetype_mask      = core::ENTITY_ARCHETYPE_AGENT;
            ent.position[0]         = r_cell.summary.centroid[0] + static_cast<float>(i % 4u) * 1.5f;
            ent.position[1]         = r_cell.summary.centroid[1];
            ent.position[2]         = r_cell.summary.centroid[2] + static_cast<float>(i / 4u) * 1.5f;
            ent.representation_tier = static_cast<uint8_t>(p_target_tier);
            ent.flags               = core::AGENT_STREAM_FLAG_ACTIVE;
            if (dod_game) {
                const int slot = dod_game->create_pure_dod_entity(
                    static_cast<int>(core::ENTITY_ARCHETYPE_AGENT),
                    -1,
                    -1,
                    1.0f,
                    0
                );
                if (slot >= 0) {
                    ent.entity_slot = static_cast<uint32_t>(slot);
                }
            }
        }
    }

    const uint8_t sim_tier = core::map_agent_tier_to_sim_tier(p_target_tier);

    if (p_target_tier == core::AgentStreamingTier::NODE_HIERARCHY) {
        godot::Node *spawn_parent = (arch_it != archetypes_.end())
            ? _resolve_spawn_parent(arch_it->second, dod_game)
            : dod_game;

        for (core::AgentStreamingEntityPOD &ent : r_cell.aos_entities) {
            ent.representation_tier = static_cast<uint8_t>(core::AgentStreamingTier::NODE_HIERARCHY);
            if (ent.godot_object_id == 0ULL && arch_it != archetypes_.end() &&
                arch_it->second.scene.is_valid() && spawn_parent) {
                godot::Node *inst = arch_it->second.scene->instantiate();
                if (inst) {
                    spawn_parent->add_child(inst);
                    if (auto *n3d = godot::Object::cast_to<godot::Node3D>(inst)) {
                        n3d->set_global_position(godot::Vector3(ent.position[0], ent.position[1], ent.position[2]));
                        n3d->set_rotation(godot::Vector3(0.0f, ent.yaw_radians, 0.0f));
                    }
                    ent.godot_object_id = inst->get_instance_id();
                    ent.flags |= core::AGENT_STREAM_FLAG_NODE_OWNED;
                    if (dod_game && ent.entity_slot != core::INVALID_ID) {
                        if (auto *ge = godot::Object::cast_to<GameEntity>(inst)) {
                            dod_game->promote_dod_slot_to_node(static_cast<int>(ent.entity_slot), ge, static_cast<int>(sim_tier));
                        }
                    }
                }
            } else if (dod_game && ent.entity_slot != core::INVALID_ID) {
                dod_game->set_slot_simulation_tier(static_cast<int>(ent.entity_slot), static_cast<int>(sim_tier));
            }
        }
    } else {
        // Demoting from NODE_HIERARCHY -> AOS_ENTITY or SOA_ARCHETYPE
        for (core::AgentStreamingEntityPOD &ent : r_cell.aos_entities) {
            if (ent.godot_object_id != 0ULL) {
                if (godot::Object *obj = godot::ObjectDB::get_instance(godot::ObjectID(ent.godot_object_id))) {
                    if (auto *n3d = godot::Object::cast_to<godot::Node3D>(obj)) {
                        const godot::Vector3 pos = n3d->get_global_position();
                        ent.position[0] = static_cast<float>(pos.x);
                        ent.position[1] = static_cast<float>(pos.y);
                        ent.position[2] = static_cast<float>(pos.z);
                        ent.yaw_radians = static_cast<float>(n3d->get_rotation().y);
                    }
                    if (dod_game) {
                        if (auto *ge = godot::Object::cast_to<GameEntity>(obj)) {
                            const int demoted = dod_game->demote_node_to_dod_slot(ge, static_cast<int>(sim_tier));
                            if (demoted >= 0) {
                                ent.entity_slot = static_cast<uint32_t>(demoted);
                            }
                        }
                    }
                    if (auto *node = godot::Object::cast_to<godot::Node>(obj)) {
                        node->queue_free();
                    }
                }
                ent.godot_object_id = 0ULL;
                ent.flags &= static_cast<uint8_t>(~core::AGENT_STREAM_FLAG_NODE_OWNED);
            } else if (dod_game && ent.entity_slot != core::INVALID_ID) {
                dod_game->set_slot_simulation_tier(static_cast<int>(ent.entity_slot), static_cast<int>(sim_tier));
            }
            ent.representation_tier = static_cast<uint8_t>(p_target_tier);
        }

        if (p_target_tier == core::AgentStreamingTier::SOA_ARCHETYPE && !r_cell.aos_entities.empty()) {
            double sx = 0.0;
            double sy = 0.0;
            double sz = 0.0;
            for (const auto &ent : r_cell.aos_entities) {
                sx += ent.position[0];
                sy += ent.position[1];
                sz += ent.position[2];
            }
            const double inv_n = 1.0 / static_cast<double>(r_cell.aos_entities.size());
            r_cell.summary.centroid[0] = static_cast<float>(sx * inv_n);
            r_cell.summary.centroid[1] = static_cast<float>(sy * inv_n);
            r_cell.summary.centroid[2] = static_cast<float>(sz * inv_n);
            r_cell.summary.agent_count = static_cast<uint32_t>(r_cell.aos_entities.size());
        }
    }

    r_cell.tier                 = p_target_tier;
    r_cell.summary.current_tier = static_cast<uint8_t>(p_target_tier);
    _write_cell_to_channel_buffer(r_channel, r_cell, p_memory);
}

void AgentStreamingChannelHandler::on_channel_attached(
    const core::StreamingChannelDescPOD &p_desc,
    core::MemoryManagerDOD &p_memory
) {
    (void)p_memory;
    ChannelState &state = channels_[p_desc.channel_id];
    state.desc = p_desc;
}

void AgentStreamingChannelHandler::on_channel_detached(uint32_t p_channel_id) {
    auto it = channels_.find(p_channel_id);
    if (it == channels_.end()) {
        return;
    }
    for (auto &ckv : it->second.cells) {
        _release_cell_resources(ckv.second);
    }
    channels_.erase(it);
}

void AgentStreamingChannelHandler::process_requests(
    uint32_t p_channel_id,
    std::span<const core::StreamingRequestPOD> p_requests,
    std::vector<core::StreamingCompletionPOD> &r_completions,
    core::MemoryManagerDOD &p_memory
) {
    auto ch_it = channels_.find(p_channel_id);
    if (ch_it == channels_.end()) {
        for (const auto &req : p_requests) {
            core::StreamingCompletionPOD comp{};
            comp.cell_id            = req.cell_id;
            comp.cell_slot          = req.cell_slot;
            comp.channel_id         = req.channel_id;
            comp.sequence           = req.sequence;
            comp.page_or_tile_index = req.page_or_tile_index;
            comp.op_kind            = req.op_kind;
            comp.status_code        = static_cast<uint8_t>(core::StreamingStatusCode::NOT_FOUND);
            r_completions.push_back(comp);
        }
        return;
    }

    ChannelState &channel = ch_it->second;
    for (const core::StreamingRequestPOD &req : p_requests) {
        core::StreamingCompletionPOD comp{};
        comp.cell_id            = req.cell_id;
        comp.cell_slot          = req.cell_slot;
        comp.channel_id         = req.channel_id;
        comp.sequence           = req.sequence;
        comp.page_or_tile_index = req.page_or_tile_index;
        comp.op_kind            = req.op_kind;
        comp.achieved_tier      = req.to_tier;
        comp.status_code        = static_cast<uint8_t>(core::StreamingStatusCode::OK);

        const auto op = static_cast<core::StreamingOpKind>(req.op_kind);
        switch (op) {
            case core::StreamingOpKind::LOAD:
            case core::StreamingOpKind::TIER_UP:
            case core::StreamingOpKind::TIER_DOWN: {
                CellResidency &cell = channel.cells[req.cell_id];
                cell.cell_id = req.cell_id;
                cell.summary.cell_id = req.cell_id;
                const core::AgentStreamingTier target_tier = core::map_streaming_tier_to_agent_tier(req.to_tier);
                _promote_cell_to_tier(channel, cell, target_tier, p_memory);
                comp.bytes_transferred = static_cast<uint32_t>(
                    cell.aos_entities.size() * sizeof(core::AgentStreamingEntityPOD) +
                    sizeof(core::AgentArchetypeCellSummaryPOD)
                );
                break;
            }
            case core::StreamingOpKind::PROXY_ACTIVATE: {
                CellResidency &cell = channel.cells[req.cell_id];
                cell.cell_id = req.cell_id;
                cell.summary.cell_id = req.cell_id;
                cell.summary.flags |= core::AGENT_STREAM_FLAG_PROXY_ONLY;
                _promote_cell_to_tier(channel, cell, core::AgentStreamingTier::SOA_ARCHETYPE, p_memory);
                comp.bytes_transferred = sizeof(core::AgentArchetypeCellSummaryPOD);
                break;
            }
            case core::StreamingOpKind::PROXY_DEACTIVATE: {
                auto cell_it = channel.cells.find(req.cell_id);
                if (cell_it != channel.cells.end()) {
                    cell_it->second.summary.flags &= static_cast<uint8_t>(~core::AGENT_STREAM_FLAG_PROXY_ONLY);
                    const core::AgentStreamingTier target_tier = core::map_streaming_tier_to_agent_tier(req.to_tier);
                    _promote_cell_to_tier(channel, cell_it->second, target_tier, p_memory);
                }
                break;
            }
            case core::StreamingOpKind::FLUSH_DIRTY: {
                auto cell_it = channel.cells.find(req.cell_id);
                if (cell_it != channel.cells.end()) {
                    _write_cell_to_channel_buffer(channel, cell_it->second, p_memory);
                }
                break;
            }
            case core::StreamingOpKind::UNLOAD: {
                auto cell_it = channel.cells.find(req.cell_id);
                if (cell_it != channel.cells.end()) {
                    _release_cell_resources(cell_it->second);
                    channel.cells.erase(cell_it);
                }
                break;
            }
        }

        r_completions.push_back(comp);
    }
}

void AgentStreamingChannelHandler::on_frame_render_sync(uint32_t p_channel_id, core::MemoryManagerDOD &p_memory) {
    auto ch_it = channels_.find(p_channel_id);
    if (ch_it == channels_.end()) {
        return;
    }

    ChannelState &channel = ch_it->second;
    for (auto &ckv : channel.cells) {
        CellResidency &cell = ckv.second;
        if (cell.tier != core::AgentStreamingTier::NODE_HIERARCHY) {
            continue;
        }
        bool any_dirty = false;
        for (core::AgentStreamingEntityPOD &ent : cell.aos_entities) {
            if (ent.godot_object_id == 0ULL) {
                continue;
            }
            if (godot::Object *obj = godot::ObjectDB::get_instance(godot::ObjectID(ent.godot_object_id))) {
                if (auto *n3d = godot::Object::cast_to<godot::Node3D>(obj)) {
                    const godot::Vector3 pos = n3d->get_global_position();
                    const float px = static_cast<float>(pos.x);
                    const float py = static_cast<float>(pos.y);
                    const float pz = static_cast<float>(pos.z);
                    if (std::abs(px - ent.position[0]) > 1e-4f ||
                        std::abs(py - ent.position[1]) > 1e-4f ||
                        std::abs(pz - ent.position[2]) > 1e-4f) {
                        ent.position[0] = px;
                        ent.position[1] = py;
                        ent.position[2] = pz;
                        ent.yaw_radians = static_cast<float>(n3d->get_rotation().y);
                        ent.flags |= core::AGENT_STREAM_FLAG_DIRTY;
                        any_dirty = true;
                    }
                }
            }
        }
        if (any_dirty) {
            _write_cell_to_channel_buffer(channel, cell, p_memory);
        }
    }
}

godot::Dictionary AgentStreamingChannelHandler::get_stats() const {
    int soa_cells  = 0;
    int aos_cells  = 0;
    int node_cells = 0;
    int total_agents = 0;

    for (const auto &ch : channels_) {
        for (const auto &ckv : ch.second.cells) {
            const CellResidency &c = ckv.second;
            total_agents += static_cast<int>(std::max<size_t>(c.aos_entities.size(), c.summary.agent_count));
            switch (c.tier) {
                case core::AgentStreamingTier::SOA_ARCHETYPE:
                    ++soa_cells;
                    break;
                case core::AgentStreamingTier::AOS_ENTITY:
                    ++aos_cells;
                    break;
                case core::AgentStreamingTier::NODE_HIERARCHY:
                    ++node_cells;
                    break;
            }
        }
    }

    godot::Dictionary d;
    d["attached_channels"]    = static_cast<int>(channels_.size());
    d["resident_cells"]       = soa_cells + aos_cells + node_cells;
    d["soa_cells"]            = soa_cells;
    d["aos_cells"]            = aos_cells;
    d["node_cells"]           = node_cells;
    d["total_tracked_agents"] = total_agents;
    d["bound_dod_game"]       = (_resolve_dod_game() != nullptr);
    return d;
}

} // namespace ideam::godot_ext
