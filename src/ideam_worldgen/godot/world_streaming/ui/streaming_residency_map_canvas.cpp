#include "godot/world_streaming/ui/streaming_residency_map_canvas.h"

#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/theme_db.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector2.hpp>

#include <algorithm>
#include <vector>

namespace ideam::godot_ext {

StreamingResidencyMapCanvas::StreamingResidencyMapCanvas() {
    set_custom_minimum_size(godot::Vector2(280.0f, 220.0f));
}

void StreamingResidencyMapCanvas::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_streaming_resource", "streaming"), &StreamingResidencyMapCanvas::set_streaming_resource);
    ClassDB::bind_method(D_METHOD("get_streaming_resource"), &StreamingResidencyMapCanvas::get_streaming_resource);
    ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "streaming_resource", PROPERTY_HINT_RESOURCE_TYPE, "DataOrientedWorldStreaming"), "set_streaming_resource", "get_streaming_resource");

    ClassDB::bind_method(D_METHOD("set_inspected_channel_id", "channel_id"), &StreamingResidencyMapCanvas::set_inspected_channel_id);
    ClassDB::bind_method(D_METHOD("get_inspected_channel_id"), &StreamingResidencyMapCanvas::get_inspected_channel_id);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "inspected_channel_id", PROPERTY_HINT_RANGE, "0,15,1"), "set_inspected_channel_id", "get_inspected_channel_id");

    ClassDB::bind_method(D_METHOD("refresh_view"), &StreamingResidencyMapCanvas::refresh_view);
}

void StreamingResidencyMapCanvas::_ready() {
    ui_built_ = true;
    queue_redraw();
}

void StreamingResidencyMapCanvas::set_streaming_resource(const godot::Ref<DataOrientedWorldStreaming> &p_res) {
    streaming_resource_ = p_res;
    if (ui_built_) {
        queue_redraw();
    }
}

void StreamingResidencyMapCanvas::set_inspected_channel_id(int p_channel_id) {
    inspected_channel_id_ = std::max(0, p_channel_id);
    if (ui_built_) {
        queue_redraw();
    }
}

void StreamingResidencyMapCanvas::refresh_view() {
    if (ui_built_) {
        queue_redraw();
    }
}

void StreamingResidencyMapCanvas::_draw() {
    using namespace godot;

    const Vector2 sz = get_size();
    draw_rect(Rect2(Vector2(0.0f, 0.0f), sz), Color(0.09f, 0.11f, 0.14f, 1.0f), true);

    Ref<Font> font = ThemeDB::get_singleton() ? ThemeDB::get_singleton()->get_fallback_font() : Ref<Font>();

    if (streaming_resource_.is_null() || !streaming_resource_->get_dod_engine()) {
        if (font.is_valid()) {
            draw_string(font, Vector2(12.0f, 24.0f), "No DataOrientedWorldStreaming bound", HORIZONTAL_ALIGNMENT_LEFT, -1, 13, Color(0.75f, 0.80f, 0.86f));
        }
        return;
    }

    const core::WorldStreamingDOD *dod = streaming_resource_->get_dod_engine();
    std::vector<core::StreamingCellRecordPOD> cells;
    std::vector<core::StreamingCellChannelStatePOD> states;
    dod->read_cell_records(cells);
    dod->read_channel_states(static_cast<uint32_t>(inspected_channel_id_), states);

    int32_t min_x = 0, max_x = 0, min_z = 0, max_z = 0;
    bool first = true;
    for (const core::StreamingCellRecordPOD &c : cells) {
        if ((c.cell_flags & core::WS_CELL_FLAG_ACTIVE) == 0u) continue;
        if (first) {
            min_x = max_x = c.key.coord[0];
            min_z = max_z = c.key.coord[2];
            first = false;
        } else {
            min_x = std::min(min_x, c.key.coord[0]);
            max_x = std::max(max_x, c.key.coord[0]);
            min_z = std::min(min_z, c.key.coord[2]);
            max_z = std::max(max_z, c.key.coord[2]);
        }
    }

    const float pad = 12.0f;
    const float header_h = 26.0f;
    const float draw_w = std::max(16.0f, sz.x - pad * 2.0f);
    const float draw_h = std::max(16.0f, sz.y - pad * 2.0f - header_h);
    const int span_x = std::max(1, max_x - min_x + 1);
    const int span_z = std::max(1, max_z - min_z + 1);
    const float tile_sz = std::max(4.0f, std::min(draw_w / static_cast<float>(span_x), draw_h / static_cast<float>(span_z)));

    const float origin_x = pad + (draw_w - tile_sz * static_cast<float>(span_x)) * 0.5f;
    const float origin_y = pad + header_h + (draw_h - tile_sz * static_cast<float>(span_z)) * 0.5f;

    uint32_t resident_cnt = 0u;
    for (size_t i = 0u; i < cells.size(); ++i) {
        const core::StreamingCellRecordPOD &c = cells[i];
        if ((c.cell_flags & core::WS_CELL_FLAG_ACTIVE) == 0u) continue;

        Color col(0.20f, 0.23f, 0.28f, 0.9f);
        if (i < states.size()) {
            const auto st = static_cast<core::StreamingCellState>(states[i].state);
            if (st == core::StreamingCellState::RESIDENT) {
                ++resident_cnt;
                const float tier_t = std::clamp(static_cast<float>(states[i].current_tier) / 3.0f, 0.0f, 1.0f);
                col = Color(0.18f + 0.55f * tier_t, 0.80f - 0.35f * tier_t, 0.38f, 1.0f);
            } else if (st == core::StreamingCellState::QUEUED_LOAD || st == core::StreamingCellState::LOADING) {
                col = Color(0.95f, 0.78f, 0.22f, 1.0f);
            } else if (st == core::StreamingCellState::QUEUED_UNLOAD || st == core::StreamingCellState::EVICTING) {
                col = Color(0.85f, 0.34f, 0.28f, 1.0f);
            } else if (st == core::StreamingCellState::PROXY) {
                col = Color(0.32f, 0.62f, 0.92f, 1.0f);
            }
        }

        const float rx = origin_x + static_cast<float>(c.key.coord[0] - min_x) * tile_sz;
        const float ry = origin_y + static_cast<float>(c.key.coord[2] - min_z) * tile_sz;
        const float inset = std::max(1.0f, tile_sz * 0.08f);
        draw_rect(Rect2(rx + inset, ry + inset, std::max(2.0f, tile_sz - inset * 2.0f), std::max(2.0f, tile_sz - inset * 2.0f)), col, true);
    }

    if (font.is_valid()) {
        const core::PagedBufferStats pstats = dod->get_channel_paged_stats(static_cast<uint32_t>(inspected_channel_id_));
        const String summary = String("Ch ") + String::num_int64(inspected_channel_id_) +
                               " | Resident: " + String::num_int64(resident_cnt) +
                               " | Pages: " + String::num_int64(pstats.resident_pages) + "/" +
                               String::num_int64(pstats.total_virtual_pages) +
                               " (Dirty " + String::num_int64(pstats.dirty_pages) + ")";
        draw_string(font, Vector2(pad, 20.0f), summary, HORIZONTAL_ALIGNMENT_LEFT, -1, 13, Color(0.88f, 0.92f, 0.96f));
    }
}

} // namespace ideam::godot_ext
