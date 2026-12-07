#ifdef TOOLS_ENABLED

#include "godot/memory/soa_visualizer.h"
#include "godot/memory/memory_visualizer_helpers.h"

#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>

using namespace godot;

namespace ideam::godot_ext {

void SoAVisualizer::_bind_methods() {
    ClassDB::bind_method(D_METHOD("setup_from_resource", "buffer"), &SoAVisualizer::setup_from_resource);
    ClassDB::bind_method(D_METHOD("_on_buffer_changed"), &SoAVisualizer::_on_buffer_changed);

    ClassDB::bind_method(D_METHOD("set_needs_compaction", "needed"), &SoAVisualizer::set_needs_compaction);
    ClassDB::bind_method(D_METHOD("get_needs_compaction"), &SoAVisualizer::get_needs_compaction);

    ClassDB::bind_method(D_METHOD("set_active_element_count", "count"), &SoAVisualizer::set_active_element_count);
    ClassDB::bind_method(D_METHOD("get_active_element_count"), &SoAVisualizer::get_active_element_count);

    ClassDB::bind_method(D_METHOD("set_dead_element_count", "count"), &SoAVisualizer::set_dead_element_count);
    ClassDB::bind_method(D_METHOD("get_dead_element_count"), &SoAVisualizer::get_dead_element_count);

    ClassDB::bind_method(D_METHOD("set_tombstone_indices", "indices"), &SoAVisualizer::set_tombstone_indices);
    ClassDB::bind_method(D_METHOD("get_tombstone_indices"), &SoAVisualizer::get_tombstone_indices);

    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "needs_compaction"), "set_needs_compaction", "get_needs_compaction");
    ADD_PROPERTY(PropertyInfo(Variant::INT, "active_element_count"), "set_active_element_count", "get_active_element_count");
    ADD_PROPERTY(PropertyInfo(Variant::INT, "dead_element_count"), "set_dead_element_count", "get_dead_element_count");
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_INT32_ARRAY, "tombstone_indices"), "set_tombstone_indices", "get_tombstone_indices");
}

SoAVisualizer::SoAVisualizer() {
    set_clip_contents(true);
    set_mouse_filter(MOUSE_FILTER_STOP);
    set_h_size_flags(SIZE_EXPAND_FILL);
    set_v_size_flags(SIZE_EXPAND_FILL);
}

SoAVisualizer::~SoAVisualizer() {
    _clear_connections();
}

void SoAVisualizer::_clear_connections() {
    if (active_buffer.is_valid() && active_buffer->is_connected("changed", Callable(this, "_on_buffer_changed"))) {
        active_buffer->disconnect("changed", Callable(this, "_on_buffer_changed"));
    }
}

void SoAVisualizer::setup_from_resource(Ref<MemoryBufferResource> p_buffer) {
    if (active_buffer == p_buffer) {
        return;
    }

    _clear_connections();
    active_buffer = p_buffer;

    if (active_buffer.is_valid()) {
        active_buffer->connect("changed", Callable(this, "_on_buffer_changed"));
    }

    hovered_element_index = -1;
    hovered_ribbon_index = -1;
    _recalculate_layout();
    queue_redraw();
    update_minimum_size();
}

void SoAVisualizer::_on_buffer_changed() {
    _recalculate_layout();
    queue_redraw();
    update_minimum_size();
}

void SoAVisualizer::_recalculate_layout() {
    cached_ribbons.clear();
    if (!active_buffer.is_valid()) {
        return;
    }

    const TypedArray<Dictionary> cols = active_buffer->get_columns();
    const int max_elements = active_buffer->get_max_elements();
    if (cols.is_empty() || max_elements <= 0) {
        return;
    }

    size_t current_offset = 0;
    for (int i = 0; i < cols.size(); ++i) {
        const Dictionary col = cols[i];
        RibbonMetadata r;
        r.name = col.has("name") ? String(col["name"]) : "stream_" + String::num_int64(i);
        const int64_t raw_dt = col.has("data_type")
                ? static_cast<int64_t>(col["data_type"])
                : static_cast<int64_t>(DataType::FLOAT32);
        r.data_type = static_cast<DataType>(raw_dt);
        r.col_size = col.has("size") ? static_cast<int>(col["size"]) : 4;
        r.alignment = col.has("alignment") ? static_cast<int>(col["alignment"]) : r.col_size;

        current_offset = ideam::core::MemoryUtilities::align_to(current_offset, 64);
        r.stream_offset_bytes = current_offset;
        r.total_stream_bytes = static_cast<size_t>(max_elements) * static_cast<size_t>(r.col_size);
        current_offset += r.total_stream_bytes;

        cached_ribbons.push_back(r);
    }
}

bool SoAVisualizer::_is_element_dead(int p_index, int p_effective_active) const {
    if (p_index >= p_effective_active) {
        return false;
    }
    if (!tombstone_indices.is_empty()) {
        return tombstone_indices.has(p_index);
    }
    if (dead_element_count > 0) {
        const int death_row_start = Math::max(0, p_effective_active - dead_element_count);
        return (p_index >= death_row_start);
    }
    return false;
}

void SoAVisualizer::_notification(int p_what) {
    if (p_what == NOTIFICATION_THEME_CHANGED) {
        queue_redraw();
    } else if (p_what == NOTIFICATION_MOUSE_EXIT) {
        if (hovered_element_index != -1 || hovered_ribbon_index != -1) {
            hovered_element_index = -1;
            hovered_ribbon_index = -1;
            queue_redraw();
        }
    } else if (p_what == NOTIFICATION_DRAW) {
        const Vector2 size = get_size();
        if (size.x <= 0.0f || size.y <= 0.0f) {
            return;
        }

        const Ref<Font> font = get_theme_font("font", "Label");
        int font_size = get_theme_font_size("font_size", "Label");
        if (font_size <= 0) {
            font_size = 12;
        }

        if (!active_buffer.is_valid() || cached_ribbons.is_empty()) {
            const Color placeholder_col(0.5f, 0.5f, 0.55f, 0.8f);
            const String msg = "No SoA streams defined. Add columns in the Column Panel.";
            if (font.is_valid()) {
                const Vector2 text_sz = font->get_string_size(msg, HORIZONTAL_ALIGNMENT_CENTER, -1, font_size);
                draw_string(font, (size - text_sz) / 2.0f + Vector2(0.0f, text_sz.y), msg, HORIZONTAL_ALIGNMENT_CENTER, -1, font_size, placeholder_col);
            }
            return;
        }

        const int max_elements = active_buffer->get_max_elements();
        if (max_elements <= 0) {
            return;
        }

        const int effective_active = (active_element_count >= 0)
                ? Math::min(active_element_count, max_elements)
                : max_elements;

        const int num_ribbons = static_cast<int>(cached_ribbons.size());

        constexpr float header_h = 24.0f;
        constexpr float footer_h = 22.0f;
        constexpr float spacing = 6.0f;
        const float total_spacing = spacing * static_cast<float>(num_ribbons - 1);
        const float available_ribbon_h = size.y - header_h - footer_h - total_spacing;
        float ribbon_h = available_ribbon_h / static_cast<float>(num_ribbons);
        if (ribbon_h < 24.0f) {
            ribbon_h = 24.0f;
        }

        const Color text_primary = has_theme_color("text_color", "SoAVisualizer")
                ? get_theme_color("text_color", "SoAVisualizer")
                : Color(0.95f, 0.95f, 0.95f, 1.0f);
        const Color text_muted(0.65f, 0.65f, 0.70f, 0.9f);
        const Color border_col(0.12f, 0.12f, 0.15f, 1.0f);
        const Color unallocated_col(0.15f, 0.15f, 0.17f, 1.0f);
        const Color dead_space_col(0.85f, 0.22f, 0.22f, 0.85f);
        const Color dead_cross_col(0.35f, 0.10f, 0.10f, 0.90f);
        const Color cache_boundary_col(0.95f, 0.75f, 0.15f, 0.80f);
        const Color simd_boundary_col(1.0f, 1.0f, 1.0f, 0.22f);
        const Color hover_cursor_col(1.0f, 1.0f, 1.0f, 0.65f);

        // 1. Top Telemetry Header
        if (font.is_valid()) {
            const String title_str = String("PARALLEL STREAMS (SOA): ") + String::num_int64(num_ribbons) + " Streams | " +
                                     String::num_int64(max_elements) + " Max Elements | 64B Cache-Aligned";
            draw_string(font, Vector2(0.0f, header_h - 7.0f), title_str, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, text_primary);

            if (needs_compaction || dead_element_count > 0 || !tombstone_indices.is_empty()) {
                const int tombstones = tombstone_indices.is_empty()
                        ? dead_element_count
                        : static_cast<int>(tombstone_indices.size());
                const String comp_str = String("[DEATH ROW / COMPACTION REQUIRED: ") + String::num_int64(tombstones) + " Dead Slots]";
                const Vector2 comp_sz = font->get_string_size(comp_str, HORIZONTAL_ALIGNMENT_RIGHT, -1, font_size);
                draw_string(font, Vector2(size.x - comp_sz.x, header_h - 7.0f), comp_str, HORIZONTAL_ALIGNMENT_RIGHT, -1, font_size, Color(0.95f, 0.35f, 0.35f, 1.0f));
            }
        }

        const float pixels_per_element = size.x / static_cast<float>(max_elements);
        float cur_y = header_h;

        // 2. Stacked Ribbons
        for (int r = 0; r < num_ribbons; ++r) {
            RibbonMetadata& meta = cached_ribbons.write[r];
            meta.rect = Rect2(0.0f, cur_y, size.x, ribbon_h);

            const float active_w = static_cast<float>(effective_active) * pixels_per_element;
            const Color type_col = memory_viz::get_data_type_color(this, meta.data_type);

            if (active_w > 0.0f) {
                draw_rect(Rect2(0.0f, cur_y, active_w, ribbon_h), type_col);
            }

            if (active_w < size.x) {
                const Rect2 headroom_rect(active_w, cur_y, size.x - active_w, ribbon_h);
                draw_rect(headroom_rect, unallocated_col);
                memory_viz::draw_crosshatch(this, headroom_rect, Color(0.22f, 0.22f, 0.26f, 0.6f), 10.0f, true);
            }

            if (tombstone_indices.size() > 0) {
                for (int t = 0; t < tombstone_indices.size(); ++t) {
                    const int dead_idx = tombstone_indices[t];
                    if (dead_idx >= 0 && dead_idx < effective_active) {
                        const float dx = static_cast<float>(dead_idx) * pixels_per_element;
                        const float dw = Math::max(pixels_per_element, 2.0f);
                        const Rect2 dead_rect(dx, cur_y, dw, ribbon_h);
                        draw_rect(dead_rect, dead_space_col);
                        if (dw > 8.0f) {
                            memory_viz::draw_crosshatch(this, dead_rect, dead_cross_col, 4.0f, true);
                        }
                    }
                }
            } else if (dead_element_count > 0) {
                const int dead_start = Math::max(0, effective_active - dead_element_count);
                const float dx = static_cast<float>(dead_start) * pixels_per_element;
                const float dw = static_cast<float>(effective_active - dead_start) * pixels_per_element;
                if (dw > 0.0f) {
                    const Rect2 dead_rect(dx, cur_y, dw, ribbon_h);
                    draw_rect(dead_rect, dead_space_col);
                    memory_viz::draw_crosshatch(this, dead_rect, dead_cross_col, 5.0f, true);
                }
            }

            const int align_bytes = active_buffer->get_alignment() > 0 ? active_buffer->get_alignment() : 64;
            const int col_size_safe = Math::max(1, meta.col_size);
            const int elems_per_cache_line = Math::max(1, align_bytes / col_size_safe);
            const int elems_per_simd_lane = Math::max(1, 16 / col_size_safe);

            const int simd_count = max_elements / elems_per_simd_lane;
            if (simd_count < 600 && pixels_per_element * static_cast<float>(elems_per_simd_lane) >= 4.0f) {
                const float simd_step = pixels_per_element * static_cast<float>(elems_per_simd_lane);
                for (float sx = simd_step; sx < size.x; sx += simd_step) {
                    draw_line(Vector2(sx, cur_y), Vector2(sx, cur_y + 4.0f), simd_boundary_col, 1.0f);
                    draw_line(Vector2(sx, cur_y + ribbon_h - 4.0f), Vector2(sx, cur_y + ribbon_h), simd_boundary_col, 1.0f);
                }
            }

            const int cache_count = max_elements / elems_per_cache_line;
            if (cache_count < 1000 && pixels_per_element * static_cast<float>(elems_per_cache_line) >= 3.0f) {
                const float cache_step = pixels_per_element * static_cast<float>(elems_per_cache_line);
                for (float cx = cache_step; cx < size.x; cx += cache_step) {
                    draw_line(Vector2(cx, cur_y), Vector2(cx, cur_y + ribbon_h), cache_boundary_col, 1.0f);
                }
            }

            draw_rect(meta.rect, border_col, false, 1.5f);

            if (font.is_valid()) {
                const String badge = memory_viz::get_data_type_badge(meta.data_type);
                const String label_text = badge + String(" ") + String(meta.name) + String(" (") +
                                          String::num_int64(meta.col_size) + String("B/elem) | 64B Cache = ") +
                                          String::num_int64(elems_per_cache_line) + String(" elems");

                const Vector2 str_sz = font->get_string_size(label_text, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size - 1);
                const float pill_w = str_sz.x + 16.0f;
                const Rect2 pill_rect(2.0f, cur_y + 2.0f, pill_w, ribbon_h - 4.0f);

                draw_rect(pill_rect, Color(0.08f, 0.08f, 0.10f, 0.82f));
                draw_rect(pill_rect, border_col, false, 1.0f);

                const Vector2 text_pos(pill_rect.position.x + 8.0f, cur_y + (ribbon_h * 0.5f) + (static_cast<float>(font_size - 1) * 0.35f));
                draw_string(font, text_pos + Vector2(1.0f, 1.0f), label_text, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size - 1, Color(0, 0, 0, 0.95f));
                draw_string(font, text_pos, label_text, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size - 1, text_primary);
            }

            cur_y += ribbon_h + spacing;
        }

        // 3. Synchronized Multi-Stream Cursor
        if (hovered_element_index >= 0 && hovered_element_index < max_elements) {
            const float cursor_x = static_cast<float>(hovered_element_index) * pixels_per_element;
            const float cursor_w = Math::max(pixels_per_element, 2.0f);

            constexpr float all_ribbons_y = header_h;
            const float all_ribbons_h = size.y - header_h - footer_h;

            draw_rect(Rect2(cursor_x, all_ribbons_y, cursor_w, all_ribbons_h), hover_cursor_col);

            if (hovered_ribbon_index >= 0 && hovered_ribbon_index < num_ribbons) {
                const RibbonMetadata& r_meta = cached_ribbons[hovered_ribbon_index];
                draw_rect(Rect2(cursor_x, r_meta.rect.position.y, cursor_w, r_meta.rect.size.y), Color(1.0f, 0.85f, 0.25f, 0.9f), false, 2.0f);
            }
        }

        // 4. Bottom Footer Telemetry
        if (font.is_valid()) {
            const int total_soa_bytes = active_buffer->calculate_raw_data_bytes();
            String footer_str;

            if (hovered_element_index >= 0) {
                const bool is_dead = _is_element_dead(hovered_element_index, effective_active);
                const bool is_headroom = (hovered_element_index >= effective_active);
                const String state_str = is_headroom ? "UNALLOCATED HEADROOM" : (is_dead ? "TOMBSTONE (DEAD)" : "ACTIVE");

                footer_str = String("Selected Entity: [") + String::num_int64(hovered_element_index) + " / " + String::num_int64(max_elements - 1) + "] " +
                             "| State: " + state_str + " | Total SoA Footprint: " + String::num_int64(total_soa_bytes) + " Bytes";
            } else {
                footer_str = String("Total SoA Raw Allocation: ") + String::num_int64(total_soa_bytes) + " Bytes (" +
                             String::num_real(static_cast<double>(total_soa_bytes) / 1024.0, false) + " KB)";
            }

            draw_string(font, Vector2(0.0f, size.y - 6.0f), footer_str, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size - 1, text_muted);
        }
    }
}

void SoAVisualizer::_gui_input(const Ref<InputEvent>& p_event) {
    const Ref<InputEventMouseMotion> mm = p_event;
    if (mm.is_valid() && active_buffer.is_valid()) {
        const int max_elements = active_buffer->get_max_elements();
        const Vector2 size = get_size();

        if (max_elements > 0 && size.x > 0.0f) {
            const Vector2 pos = mm->get_position();
            const float rel_x = CLAMP(pos.x, 0.0f, size.x);
            const int new_hovered_elem = CLAMP(static_cast<int>((rel_x / size.x) * static_cast<float>(max_elements)), 0, max_elements - 1);

            int new_hovered_ribbon = -1;
            for (int r = 0; r < cached_ribbons.size(); ++r) {
                if (cached_ribbons[r].rect.has_point(pos)) {
                    new_hovered_ribbon = r;
                    break;
                }
            }

            if (new_hovered_elem != hovered_element_index || new_hovered_ribbon != hovered_ribbon_index) {
                hovered_element_index = new_hovered_elem;
                hovered_ribbon_index = new_hovered_ribbon;
                queue_redraw();
            }
        }
    }
    Control::_gui_input(p_event);
}

String SoAVisualizer::_get_tooltip(const Vector2& p_at_position) const {
    if (!active_buffer.is_valid() || cached_ribbons.is_empty()) {
        return String();
    }

    const int max_elements = active_buffer->get_max_elements();
    if (max_elements <= 0) {
        return String();
    }

    const Vector2 size = get_size();
    if (size.x <= 0.0f) {
        return String();
    }

    const float rel_x = CLAMP(p_at_position.x, 0.0f, size.x);
    const int elem_idx = CLAMP(static_cast<int>((rel_x / size.x) * static_cast<float>(max_elements)), 0, max_elements - 1);

    int target_ribbon = -1;
    for (int r = 0; r < cached_ribbons.size(); ++r) {
        if (cached_ribbons[r].rect.has_point(p_at_position)) {
            target_ribbon = r;
            break;
        }
    }

    const int effective_active = (active_element_count >= 0)
            ? Math::min(active_element_count, max_elements)
            : max_elements;

    const bool is_dead = _is_element_dead(elem_idx, effective_active);
    const bool is_headroom = (elem_idx >= effective_active);

    const String status_desc = is_headroom ? "Unallocated Headroom" : (is_dead ? "Dead (Pending Compaction)" : "Active");

    if (target_ribbon >= 0 && target_ribbon < cached_ribbons.size()) {
        const RibbonMetadata& r = cached_ribbons[target_ribbon];
        const size_t byte_in_stream = static_cast<size_t>(elem_idx) * static_cast<size_t>(r.col_size);
        const size_t abs_byte_offset = r.stream_offset_bytes + byte_in_stream;

        const int align_bytes = active_buffer->get_alignment() > 0 ? active_buffer->get_alignment() : 64;
        const int elems_per_cache = Math::max(1, align_bytes / Math::max(1, r.col_size));
        const int cache_line_idx = elem_idx / elems_per_cache;

        return String("[SoA Parallel Stream: ") + r.name + "]\n" +
               "Data Type: " + memory_viz::get_data_type_name(r.data_type) + " " + memory_viz::get_data_type_badge(r.data_type) + "\n" +
               "Entity Index: [" + String::num_int64(elem_idx) + " / " + String::num_int64(max_elements - 1) + "]\n" +
               "Slot Status: " + status_desc + "\n" +
               "Element Byte Size: " + String::num_int64(r.col_size) + " Bytes\n" +
               "Stream Offset: 0x" + String::num_uint64(abs_byte_offset, 16, true) + " (" + String::num_uint64(abs_byte_offset) + " B)\n" +
               "Cache Line: #" + String::num_int64(cache_line_idx) + " (" + String::num_int64(align_bytes) + "-byte aligned)";
    }

    return String("Entity Index: [") + String::num_int64(elem_idx) + " / " + String::num_int64(max_elements - 1) + "]\n" +
           "Slot Status: " + status_desc;
}

Vector2 SoAVisualizer::_get_minimum_size() const {
    int num_ribbons = 1;
    if (active_buffer.is_valid()) {
        num_ribbons = static_cast<int>(active_buffer->get_columns().size());
        if (num_ribbons == 0) {
            num_ribbons = 1;
        }
    }

    constexpr float min_ribbon_h = 24.0f;
    constexpr float spacing = 6.0f;
    constexpr float header_footer = 46.0f;
    const float total_h = header_footer + (min_ribbon_h * static_cast<float>(num_ribbons)) + (spacing * static_cast<float>(num_ribbons - 1));

    return Vector2(140.0f, total_h);
}

void SoAVisualizer::set_needs_compaction(bool p_needed) {
    if (needs_compaction == p_needed) {
        return;
    }
    needs_compaction = p_needed;
    queue_redraw();
}

bool SoAVisualizer::get_needs_compaction() const { return needs_compaction; }

void SoAVisualizer::set_active_element_count(int p_count) {
    if (active_element_count == p_count) {
        return;
    }
    active_element_count = p_count;
    queue_redraw();
}

int SoAVisualizer::get_active_element_count() const { return active_element_count; }

void SoAVisualizer::set_dead_element_count(int p_count) {
    if (dead_element_count == p_count) {
        return;
    }
    dead_element_count = p_count;
    queue_redraw();
}

int SoAVisualizer::get_dead_element_count() const { return dead_element_count; }

void SoAVisualizer::set_tombstone_indices(const PackedInt32Array& p_indices) {
    tombstone_indices = p_indices;
    queue_redraw();
}

PackedInt32Array SoAVisualizer::get_tombstone_indices() const { return tombstone_indices; }

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
