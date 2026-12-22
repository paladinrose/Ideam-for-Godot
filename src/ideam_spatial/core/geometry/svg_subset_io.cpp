#include "core/geometry/svg_subset_io.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>
#include <vector>

namespace ideam::core {

namespace {

constexpr float kSvgPi = 3.14159265358979323846f;

[[nodiscard]] inline std::string trim(std::string_view p_sv) {
    size_t b = 0;
    while (b < p_sv.size() && std::isspace(static_cast<unsigned char>(p_sv[b]))) {
        ++b;
    }
    size_t e = p_sv.size();
    while (e > b && std::isspace(static_cast<unsigned char>(p_sv[e - 1]))) {
        --e;
    }
    return std::string(p_sv.substr(b, e - b));
}

[[nodiscard]] inline std::string to_lower(std::string_view p_sv) {
    std::string s(p_sv);
    for (char &c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

[[nodiscard]] inline float parse_float(std::string_view p_sv, float p_default = 0.0f) {
    const std::string s = trim(p_sv);
    if (s.empty()) {
        return p_default;
    }
    char *endp = nullptr;
    const float val = std::strtof(s.c_str(), &endp);
    return (endp != s.c_str()) ? val : p_default;
}

[[nodiscard]] inline bool parse_hex_digit(char c, int &out) noexcept {
    if (c >= '0' && c <= '9') { out = c - '0'; return true; }
    if (c >= 'a' && c <= 'f') { out = 10 + (c - 'a'); return true; }
    if (c >= 'A' && c <= 'F') { out = 10 + (c - 'A'); return true; }
    return false;
}

[[nodiscard]] bool parse_svg_color(
    std::string_view p_raw,
    const std::unordered_map<std::string, glm::vec4> &p_gradients,
    glm::vec4 &r_out,
    bool &r_is_none
) {
    const std::string s = to_lower(trim(p_raw));
    r_is_none = false;
    if (s.empty() || s == "none" || s == "transparent") {
        r_is_none = true;
        return true;
    }
    if (s.rfind("url(#", 0) == 0) {
        const size_t close = s.find(')');
        if (close != std::string::npos && close > 5) {
            const std::string id = s.substr(5, close - 5);
            const auto it = p_gradients.find(id);
            if (it != p_gradients.end()) {
                r_out = it->second;
                return true;
            }
        }
        r_out = glm::vec4(0.8f, 0.8f, 0.8f, 1.0f);
        return true;
    }
    if (s[0] == '#') {
        int d[8]{};
        const size_t hex_len = s.size() - 1;
        if (hex_len == 3 || hex_len == 4 || hex_len == 6 || hex_len == 8) {
            bool valid = true;
            for (size_t i = 0; i < hex_len; ++i) {
                if (!parse_hex_digit(s[1 + i], d[i])) {
                    valid = false;
                    break;
                }
            }
            if (valid) {
                if (hex_len == 3) {
                    r_out = glm::vec4((d[0] * 17) / 255.0f, (d[1] * 17) / 255.0f, (d[2] * 17) / 255.0f, 1.0f);
                } else if (hex_len == 4) {
                    r_out = glm::vec4((d[0] * 17) / 255.0f, (d[1] * 17) / 255.0f, (d[2] * 17) / 255.0f, (d[3] * 17) / 255.0f);
                } else if (hex_len == 6) {
                    r_out = glm::vec4((d[0] * 16 + d[1]) / 255.0f, (d[2] * 16 + d[3]) / 255.0f, (d[4] * 16 + d[5]) / 255.0f, 1.0f);
                } else {
                    r_out = glm::vec4((d[0] * 16 + d[1]) / 255.0f, (d[2] * 16 + d[3]) / 255.0f, (d[4] * 16 + d[5]) / 255.0f, (d[6] * 16 + d[7]) / 255.0f);
                }
                return true;
            }
        }
    }
    if (s.rfind("rgb(", 0) == 0) {
        float r = 0, g = 0, b = 0;
        if (std::sscanf(s.c_str() + 4, "%f , %f , %f", &r, &g, &b) == 3) {
            r_out = glm::vec4(std::clamp(r / 255.0f, 0.0f, 1.0f), std::clamp(g / 255.0f, 0.0f, 1.0f), std::clamp(b / 255.0f, 0.0f, 1.0f), 1.0f);
            return true;
        }
    }

    static const std::unordered_map<std::string, glm::vec4> kNamed = {
        {"black",   {0.0f, 0.0f, 0.0f, 1.0f}},
        {"white",   {1.0f, 1.0f, 1.0f, 1.0f}},
        {"red",     {1.0f, 0.0f, 0.0f, 1.0f}},
        {"green",   {0.0f, 0.5f, 0.0f, 1.0f}},
        {"lime",    {0.0f, 1.0f, 0.0f, 1.0f}},
        {"blue",    {0.0f, 0.0f, 1.0f, 1.0f}},
        {"yellow",  {1.0f, 1.0f, 0.0f, 1.0f}},
        {"cyan",    {0.0f, 1.0f, 1.0f, 1.0f}},
        {"magenta", {1.0f, 0.0f, 1.0f, 1.0f}},
        {"orange",  {1.0f, 0.647f, 0.0f, 1.0f}},
        {"purple",  {0.5f, 0.0f, 0.5f, 1.0f}},
        {"gray",    {0.5f, 0.5f, 0.5f, 1.0f}},
        {"grey",    {0.5f, 0.5f, 0.5f, 1.0f}},
    };
    const auto it = kNamed.find(s);
    if (it != kNamed.end()) {
        r_out = it->second;
        return true;
    }
    return false;
}

using AttrMap = std::unordered_map<std::string, std::string>;

void parse_inline_style(std::string_view p_style, AttrMap &r_attrs) {
    size_t pos = 0;
    while (pos < p_style.size()) {
        const size_t semi = p_style.find(';', pos);
        const std::string_view decl = (semi == std::string_view::npos) ? p_style.substr(pos) : p_style.substr(pos, semi - pos);
        const size_t colon = decl.find(':');
        if (colon != std::string_view::npos) {
            const std::string key = to_lower(trim(decl.substr(0, colon)));
            const std::string val = trim(decl.substr(colon + 1));
            if (!key.empty()) {
                r_attrs[key] = val;
            }
        }
        if (semi == std::string_view::npos) {
            break;
        }
        pos = semi + 1;
    }
}

void parse_attributes(std::string_view p_body, AttrMap &r_attrs) {
    size_t i = 0;
    while (i < p_body.size()) {
        while (i < p_body.size() && std::isspace(static_cast<unsigned char>(p_body[i]))) ++i;
        if (i >= p_body.size() || p_body[i] == '/') break;
        const size_t k_start = i;
        while (i < p_body.size() && !std::isspace(static_cast<unsigned char>(p_body[i])) && p_body[i] != '=') ++i;
        const std::string key = to_lower(p_body.substr(k_start, i - k_start));
        while (i < p_body.size() && std::isspace(static_cast<unsigned char>(p_body[i]))) ++i;
        if (i >= p_body.size() || p_body[i] != '=') continue;
        ++i;
        while (i < p_body.size() && std::isspace(static_cast<unsigned char>(p_body[i]))) ++i;
        std::string val;
        if (i < p_body.size() && (p_body[i] == '"' || p_body[i] == '\'')) {
            const char q = p_body[i++];
            const size_t v_start = i;
            while (i < p_body.size() && p_body[i] != q) ++i;
            val = std::string(p_body.substr(v_start, i - v_start));
            if (i < p_body.size()) ++i;
        } else {
            const size_t v_start = i;
            while (i < p_body.size() && !std::isspace(static_cast<unsigned char>(p_body[i]))) ++i;
            val = std::string(p_body.substr(v_start, i - v_start));
        }
        if (!key.empty()) {
            r_attrs[key] = val;
        }
    }
    if (const auto it = r_attrs.find("style"); it != r_attrs.end()) {
        parse_inline_style(it->second, r_attrs);
    }
}

[[nodiscard]] std::vector<float> parse_number_list(std::string_view p_sv) {
    std::vector<float> nums;
    size_t i = 0;
    while (i < p_sv.size()) {
        while (i < p_sv.size() && (std::isspace(static_cast<unsigned char>(p_sv[i])) || p_sv[i] == ',')) ++i;
        if (i >= p_sv.size()) break;
        char *endp = nullptr;
        const std::string sub(p_sv.substr(i));
        const float v = std::strtof(sub.c_str(), &endp);
        if (endp == sub.c_str()) {
            ++i;
            continue;
        }
        nums.push_back(v);
        i += static_cast<size_t>(endp - sub.c_str());
    }
    return nums;
}

class StyleAllocator {
private:
    VectorGraphicCore &graphic_;
    uint16_t next_slot_ = 0u;

public:
    explicit StyleAllocator(VectorGraphicCore &r_g) : graphic_(r_g) {}

    uint16_t resolve(
        const AttrMap &p_attrs,
        const std::unordered_map<std::string, glm::vec4> &p_gradients,
        std::string_view p_key,
        std::string_view p_opacity_key,
        bool p_default_solid
    ) {
        const auto it = p_attrs.find(std::string(p_key));
        if (it == p_attrs.end()) {
            if (!p_default_solid) {
                return kVectorStyleNone;
            }
            glm::vec4 col(0.0f, 0.0f, 0.0f, 1.0f);
            if (const auto op = p_attrs.find("opacity"); op != p_attrs.end()) {
                col.a *= std::clamp(parse_float(op->second, 1.0f), 0.0f, 1.0f);
            }
            if (const auto fo = p_attrs.find(std::string(p_opacity_key)); fo != p_attrs.end()) {
                col.a *= std::clamp(parse_float(fo->second, 1.0f), 0.0f, 1.0f);
            }
            VectorStyleSlotPOD slot{};
            slot.color_rgba = col;
            const uint16_t idx = next_slot_++;
            graphic_.set_style_slot(idx, slot);
            return idx;
        }
        glm::vec4 col(1.0f);
        bool is_none = false;
        if (!parse_svg_color(it->second, p_gradients, col, is_none) || is_none) {
            return kVectorStyleNone;
        }
        if (const auto op = p_attrs.find("opacity"); op != p_attrs.end()) {
            col.a *= std::clamp(parse_float(op->second, 1.0f), 0.0f, 1.0f);
        }
        if (const auto fo = p_attrs.find(std::string(p_opacity_key)); fo != p_attrs.end()) {
            col.a *= std::clamp(parse_float(fo->second, 1.0f), 0.0f, 1.0f);
        }
        VectorStyleSlotPOD slot{};
        slot.color_rgba = col;
        const uint16_t idx = next_slot_++;
        graphic_.set_style_slot(idx, slot);
        return idx;
    }
};

void emit_svg_arc_to_graphic(
    VectorGraphicCore &r_g,
    const glm::vec2 &p0,
    float rx_in,
    float ry_in,
    float x_rot_deg,
    bool large_arc,
    bool sweep,
    const glm::vec2 &p1,
    uint16_t p_stroke_slot,
    float p_stroke_width
) {
    if (glm::distance(p0, p1) < 1.0e-5f) {
        return;
    }
    float rx = std::abs(rx_in);
    float ry = std::abs(ry_in);
    if (rx < 1.0e-5f || ry < 1.0e-5f) {
        r_g.add_segment(p0, p1, p_stroke_slot, p_stroke_width);
        return;
    }
    const float phi = x_rot_deg * (kSvgPi / 180.0f);
    const float cosphi = std::cos(phi);
    const float sinphi = std::sin(phi);
    const glm::vec2 half = (p0 - p1) * 0.5f;
    const float x1p =  cosphi * half.x + sinphi * half.y;
    const float y1p = -sinphi * half.x + cosphi * half.y;

    float rx2 = rx * rx;
    float ry2 = ry * ry;
    const float x1p2 = x1p * x1p;
    const float y1p2 = y1p * y1p;
    const float lam = x1p2 / rx2 + y1p2 / ry2;
    if (lam > 1.0f) {
        const float s = std::sqrt(lam);
        rx *= s;
        ry *= s;
        rx2 = rx * rx;
        ry2 = ry * ry;
    }

    const float denom = rx2 * y1p2 + ry2 * x1p2;
    const float num = std::max(0.0f, rx2 * ry2 - denom);
    const float sign = (large_arc == sweep) ? -1.0f : 1.0f;
    const float coef = (denom > 1.0e-12f) ? (sign * std::sqrt(num / denom)) : 0.0f;
    const float cxp =  coef * (rx * y1p / ry);
    const float cyp =  coef * (-ry * x1p / rx);
    const glm::vec2 center(
        cosphi * cxp - sinphi * cyp + (p0.x + p1.x) * 0.5f,
        sinphi * cxp + cosphi * cyp + (p0.y + p1.y) * 0.5f
    );

    auto vec_ang = [](const glm::vec2 &u, const glm::vec2 &v) noexcept -> float {
        const float d = std::clamp(glm::dot(u, v) / std::max(1.0e-8f, glm::length(u) * glm::length(v)), -1.0f, 1.0f);
        const float ang = std::acos(d);
        return (u.x * v.y - u.y * v.x < 0.0f) ? -ang : ang;
    };
    const glm::vec2 u((x1p - cxp) / rx, (y1p - cyp) / ry);
    const glm::vec2 v((-x1p - cxp) / rx, (-y1p - cyp) / ry);
    const float theta1 = vec_ang(glm::vec2(1.0f, 0.0f), u);
    float dtheta = vec_ang(u, v);
    if (!sweep && dtheta > 0.0f) {
        dtheta -= 2.0f * kSvgPi;
    } else if (sweep && dtheta < 0.0f) {
        dtheta += 2.0f * kSvgPi;
    }

    if (std::abs(rx - ry) < 1.0e-3f && std::abs(x_rot_deg) < 1.0e-2f) {
        r_g.add_arc(center, rx, theta1, theta1 + dtheta, p_stroke_slot, p_stroke_width);
        return;
    }

    // Approximate elliptical arc with cubic Bézier segments (max 90° per segment).
    const int segs = std::max(1, static_cast<int>(std::ceil(std::abs(dtheta) / (0.5f * kSvgPi))));
    const float step = dtheta / static_cast<float>(segs);
    const float k = (4.0f / 3.0f) * std::tan(step * 0.25f);
    auto eval_pt = [&](float th) noexcept -> glm::vec2 {
        const float ex = rx * std::cos(th);
        const float ey = ry * std::sin(th);
        return center + glm::vec2(cosphi * ex - sinphi * ey, sinphi * ex + cosphi * ey);
    };
    auto eval_tan = [&](float th) noexcept -> glm::vec2 {
        const float dx = -rx * std::sin(th);
        const float dy =  ry * std::cos(th);
        return glm::vec2(cosphi * dx - sinphi * dy, sinphi * dx + cosphi * dy);
    };
    for (int i = 0; i < segs; ++i) {
        const float a0 = theta1 + step * static_cast<float>(i);
        const float a1 = a0 + step;
        const glm::vec2 q0 = eval_pt(a0);
        const glm::vec2 q3 = eval_pt(a1);
        const glm::vec2 q1 = q0 + eval_tan(a0) * k;
        const glm::vec2 q2 = q3 - eval_tan(a1) * k;
        r_g.add_cubic_bezier(q0, q1, q2, q3, p_stroke_slot, p_stroke_width);
    }
}

uint32_t parse_svg_path_d(
    std::string_view p_d,
    VectorGraphicCore &r_g,
    uint16_t p_fill_slot,
    uint16_t p_stroke_slot,
    float p_stroke_width
) {
    uint32_t emitted = 0u;
    size_t i = 0;
    auto skip_sep = [&]() {
        while (i < p_d.size() && (std::isspace(static_cast<unsigned char>(p_d[i])) || p_d[i] == ',')) ++i;
    };
    auto has_num = [&]() -> bool {
        skip_sep();
        if (i >= p_d.size()) return false;
        const char c = p_d[i];
        return std::isdigit(static_cast<unsigned char>(c)) || c == '-' || c == '+' || c == '.';
    };
    auto read_num = [&]() -> float {
        skip_sep();
        if (i >= p_d.size()) return 0.0f;
        const std::string sub(p_d.substr(i));
        char *endp = nullptr;
        const float v = std::strtof(sub.c_str(), &endp);
        i += static_cast<size_t>(endp - sub.c_str());
        return v;
    };
    auto read_flag = [&]() -> bool {
        skip_sep();
        if (i >= p_d.size()) return false;
        const char c = p_d[i++];
        return c == '1';
    };

    const uint16_t stroke_eff = (p_stroke_slot != kVectorStyleNone) ? p_stroke_slot : p_fill_slot;
    const float sw = (p_stroke_slot != kVectorStyleNone) ? p_stroke_width : std::max(0.5f, p_stroke_width);

    glm::vec2 cur(0.0f);
    glm::vec2 start(0.0f);
    char cmd = 0;
    std::vector<glm::vec2> poly_pts;
    bool poly_only_lines = true;

    auto flush_closed_poly = [&]() {
        if (poly_only_lines && poly_pts.size() >= 3u && p_fill_slot != kVectorStyleNone) {
            r_g.add_polygon(poly_pts, p_fill_slot, p_stroke_slot, p_stroke_width);
            ++emitted;
        }
        poly_pts.clear();
        poly_only_lines = true;
    };

    while (i < p_d.size()) {
        skip_sep();
        if (i >= p_d.size()) break;
        if (std::isalpha(static_cast<unsigned char>(p_d[i]))) {
            cmd = p_d[i++];
        }
        const bool rel = (cmd >= 'a' && cmd <= 'z');
        const char ucmd = static_cast<char>(std::toupper(static_cast<unsigned char>(cmd)));

        if (ucmd == 'M') {
            if (!poly_pts.empty()) {
                poly_pts.clear();
                poly_only_lines = true;
            }
            const float x = read_num();
            const float y = read_num();
            cur = rel ? (cur + glm::vec2(x, y)) : glm::vec2(x, y);
            start = cur;
            poly_pts.push_back(cur);
            cmd = rel ? 'l' : 'L';
        } else if (ucmd == 'L') {
            if (!has_num()) break;
            const float x = read_num();
            const float y = read_num();
            const glm::vec2 nxt = rel ? (cur + glm::vec2(x, y)) : glm::vec2(x, y);
            if (p_stroke_slot != kVectorStyleNone || p_fill_slot == kVectorStyleNone) {
                r_g.add_segment(cur, nxt, stroke_eff, sw);
                ++emitted;
            }
            cur = nxt;
            poly_pts.push_back(cur);
        } else if (ucmd == 'H') {
            if (!has_num()) break;
            const float x = read_num();
            const glm::vec2 nxt(rel ? (cur.x + x) : x, cur.y);
            if (p_stroke_slot != kVectorStyleNone || p_fill_slot == kVectorStyleNone) {
                r_g.add_segment(cur, nxt, stroke_eff, sw);
                ++emitted;
            }
            cur = nxt;
            poly_pts.push_back(cur);
        } else if (ucmd == 'V') {
            if (!has_num()) break;
            const float y = read_num();
            const glm::vec2 nxt(cur.x, rel ? (cur.y + y) : y);
            if (p_stroke_slot != kVectorStyleNone || p_fill_slot == kVectorStyleNone) {
                r_g.add_segment(cur, nxt, stroke_eff, sw);
                ++emitted;
            }
            cur = nxt;
            poly_pts.push_back(cur);
        } else if (ucmd == 'Q') {
            if (!has_num()) break;
            const float x1 = read_num(), y1 = read_num();
            const float x = read_num(), y = read_num();
            const glm::vec2 p1 = rel ? (cur + glm::vec2(x1, y1)) : glm::vec2(x1, y1);
            const glm::vec2 p2 = rel ? (cur + glm::vec2(x, y)) : glm::vec2(x, y);
            r_g.add_quadratic_bezier(cur, p1, p2, stroke_eff, sw);
            ++emitted;
            cur = p2;
            poly_only_lines = false;
        } else if (ucmd == 'C') {
            if (!has_num()) break;
            const float x1 = read_num(), y1 = read_num();
            const float x2 = read_num(), y2 = read_num();
            const float x = read_num(), y = read_num();
            const glm::vec2 p1 = rel ? (cur + glm::vec2(x1, y1)) : glm::vec2(x1, y1);
            const glm::vec2 p2 = rel ? (cur + glm::vec2(x2, y2)) : glm::vec2(x2, y2);
            const glm::vec2 p3 = rel ? (cur + glm::vec2(x, y)) : glm::vec2(x, y);
            r_g.add_cubic_bezier(cur, p1, p2, p3, stroke_eff, sw);
            ++emitted;
            cur = p3;
            poly_only_lines = false;
        } else if (ucmd == 'A') {
            if (!has_num()) break;
            const float rx = read_num();
            const float ry = read_num();
            const float rot = read_num();
            const bool large_arc = read_flag();
            const bool sweep = read_flag();
            const float x = read_num();
            const float y = read_num();
            const glm::vec2 nxt = rel ? (cur + glm::vec2(x, y)) : glm::vec2(x, y);
            emit_svg_arc_to_graphic(r_g, cur, rx, ry, rot, large_arc, sweep, nxt, stroke_eff, sw);
            ++emitted;
            cur = nxt;
            poly_only_lines = false;
        } else if (ucmd == 'Z') {
            if (glm::distance(cur, start) > 1.0e-5f && (p_stroke_slot != kVectorStyleNone || !poly_only_lines)) {
                r_g.add_segment(cur, start, stroke_eff, sw);
                ++emitted;
            }
            cur = start;
            flush_closed_poly();
        } else {
            break;
        }
    }
    return emitted;
}

[[nodiscard]] std::string fmt_num(float v, bool p_snap, float p_step) {
    if (p_snap && p_step > 1.0e-6f) {
        v = std::round(v / p_step) * p_step;
    }
    if (std::abs(v) < 1.0e-5f) {
        return "0";
    }
    char buf[48];
    if (std::abs(v - std::round(v)) < 1.0e-4f) {
        std::snprintf(buf, sizeof(buf), "%.0f", std::round(v));
    } else {
        std::snprintf(buf, sizeof(buf), "%.3f", v);
        std::string s(buf);
        while (!s.empty() && s.back() == '0') s.pop_back();
        if (!s.empty() && s.back() == '.') s.pop_back();
        return s;
    }
    return std::string(buf);
}

[[nodiscard]] std::string fmt_hex_rgb(const glm::vec4 &c) {
    const int r = std::clamp(static_cast<int>(std::round(c.r * 255.0f)), 0, 255);
    const int g = std::clamp(static_cast<int>(std::round(c.g * 255.0f)), 0, 255);
    const int b = std::clamp(static_cast<int>(std::round(c.b * 255.0f)), 0, 255);
    char buf[16];
    std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", r, g, b);
    return std::string(buf);
}

} // namespace

bool import_svg_subset(
    std::string_view p_svg_xml,
    VectorGraphicCore &r_out_graphic,
    SVGImportReport *r_report
) {
    SVGImportReport report;
    r_out_graphic.clear();

    if (p_svg_xml.find('<') == std::string_view::npos) {
        report.warning_summary = "Input is not valid SVG XML.";
        if (r_report) *r_report = report;
        return false;
    }

    std::unordered_map<std::string, glm::vec4> gradients;
    std::string active_gradient_id;
    bool active_gradient_has_stop = false;
    int skip_subtree_depth = 0;
    std::string skip_tag_name;
    StyleAllocator style_alloc(r_out_graphic);

    size_t pos = 0;
    while (pos < p_svg_xml.size()) {
        const size_t lt = p_svg_xml.find('<', pos);
        if (lt == std::string_view::npos) break;
        if (p_svg_xml.compare(lt, 4, "<!--") == 0) {
            const size_t ce = p_svg_xml.find("-->", lt + 4);
            pos = (ce == std::string_view::npos) ? p_svg_xml.size() : (ce + 3);
            continue;
        }
        const size_t gt = p_svg_xml.find('>', lt + 1);
        if (gt == std::string_view::npos) break;
        pos = gt + 1;

        std::string_view tag_content = p_svg_xml.substr(lt + 1, gt - lt - 1);
        if (tag_content.empty() || tag_content[0] == '?') {
            continue;
        }

        const bool is_closing = (tag_content[0] == '/');
        if (is_closing) {
            const std::string cname = to_lower(trim(tag_content.substr(1)));
            if (skip_subtree_depth > 0 && cname == skip_tag_name) {
                --skip_subtree_depth;
            }
            if (cname == "lineargradient" || cname == "radialgradient") {
                active_gradient_id.clear();
            }
            continue;
        }

        const bool self_closing = (!tag_content.empty() && tag_content.back() == '/');
        if (self_closing) {
            tag_content = tag_content.substr(0, tag_content.size() - 1);
        }

        size_t name_end = 0;
        while (name_end < tag_content.size() && !std::isspace(static_cast<unsigned char>(tag_content[name_end]))) {
            ++name_end;
        }
        const std::string tag_name = to_lower(tag_content.substr(0, name_end));
        const std::string_view body = tag_content.substr(name_end);

        if (skip_subtree_depth > 0) {
            if (tag_name == skip_tag_name && !self_closing) {
                ++skip_subtree_depth;
            }
            continue;
        }

        if (tag_name == "filter" || tag_name == "text" || tag_name == "style" || tag_name == "script" || tag_name == "image") {
            ++report.skipped_elements;
            if (!self_closing) {
                skip_subtree_depth = 1;
                skip_tag_name = tag_name;
            }
            continue;
        }

        AttrMap attrs;
        parse_attributes(body, attrs);

        if (tag_name == "svg") {
            if (const auto vb = attrs.find("viewbox"); vb != attrs.end()) {
                const auto nums = parse_number_list(vb->second);
                if (nums.size() >= 4u) {
                    r_out_graphic.set_view_box(glm::vec4(nums[0], nums[1], std::max(1.0e-3f, nums[2]), std::max(1.0e-3f, nums[3])));
                }
            } else {
                const float w = attrs.count("width") ? parse_float(attrs["width"], 16.0f) : 16.0f;
                const float h = attrs.count("height") ? parse_float(attrs["height"], 16.0f) : 16.0f;
                r_out_graphic.set_view_box(glm::vec4(0.0f, 0.0f, std::max(1.0e-3f, w), std::max(1.0e-3f, h)));
            }
        } else if (tag_name == "lineargradient" || tag_name == "radialgradient") {
            if (const auto id = attrs.find("id"); id != attrs.end()) {
                active_gradient_id = to_lower(trim(id->second));
                active_gradient_has_stop = false;
                gradients[active_gradient_id] = glm::vec4(0.8f, 0.8f, 0.8f, 1.0f);
            }
        } else if (tag_name == "stop" && !active_gradient_id.empty() && !active_gradient_has_stop) {
            glm::vec4 col(0.8f, 0.8f, 0.8f, 1.0f);
            bool is_none = false;
            if (const auto sc = attrs.find("stop-color"); sc != attrs.end()) {
                parse_svg_color(sc->second, gradients, col, is_none);
            }
            if (const auto so = attrs.find("stop-opacity"); so != attrs.end()) {
                col.a *= std::clamp(parse_float(so->second, 1.0f), 0.0f, 1.0f);
            }
            gradients[active_gradient_id] = col;
            active_gradient_has_stop = true;
        } else if (tag_name == "rect") {
            const float x = attrs.count("x") ? parse_float(attrs["x"], 0.0f) : 0.0f;
            const float y = attrs.count("y") ? parse_float(attrs["y"], 0.0f) : 0.0f;
            const float w = attrs.count("width") ? parse_float(attrs["width"], 0.0f) : 0.0f;
            const float h = attrs.count("height") ? parse_float(attrs["height"], 0.0f) : 0.0f;
            const float rx = attrs.count("rx") ? parse_float(attrs["rx"], 0.0f) : 0.0f;
            const float ry = attrs.count("ry") ? parse_float(attrs["ry"], rx) : rx;
            const float sw = attrs.count("stroke-width") ? parse_float(attrs["stroke-width"], 1.0f) : 1.0f;
            const uint16_t fill_slot   = style_alloc.resolve(attrs, gradients, "fill", "fill-opacity", true);
            const uint16_t stroke_slot = style_alloc.resolve(attrs, gradients, "stroke", "stroke-opacity", false);
            if (w > 0.0f && h > 0.0f) {
                r_out_graphic.add_rect(
                    glm::vec2(x + w * 0.5f, y + h * 0.5f),
                    glm::vec2(w * 0.5f, h * 0.5f),
                    std::max(rx, ry),
                    fill_slot,
                    stroke_slot,
                    sw
                );
                ++report.imported_ops;
            }
        } else if (tag_name == "circle") {
            const float cx = attrs.count("cx") ? parse_float(attrs["cx"], 0.0f) : 0.0f;
            const float cy = attrs.count("cy") ? parse_float(attrs["cy"], 0.0f) : 0.0f;
            const float r  = attrs.count("r") ? parse_float(attrs["r"], 0.0f) : 0.0f;
            const float sw = attrs.count("stroke-width") ? parse_float(attrs["stroke-width"], 1.0f) : 1.0f;
            const uint16_t fill_slot   = style_alloc.resolve(attrs, gradients, "fill", "fill-opacity", true);
            const uint16_t stroke_slot = style_alloc.resolve(attrs, gradients, "stroke", "stroke-opacity", false);
            if (r > 0.0f) {
                r_out_graphic.add_circle(glm::vec2(cx, cy), r, fill_slot, stroke_slot, sw);
                ++report.imported_ops;
            }
        } else if (tag_name == "ellipse") {
            const float cx = attrs.count("cx") ? parse_float(attrs["cx"], 0.0f) : 0.0f;
            const float cy = attrs.count("cy") ? parse_float(attrs["cy"], 0.0f) : 0.0f;
            const float rx = attrs.count("rx") ? parse_float(attrs["rx"], 0.0f) : 0.0f;
            const float ry = attrs.count("ry") ? parse_float(attrs["ry"], 0.0f) : 0.0f;
            const float sw = attrs.count("stroke-width") ? parse_float(attrs["stroke-width"], 1.0f) : 1.0f;
            const uint16_t fill_slot   = style_alloc.resolve(attrs, gradients, "fill", "fill-opacity", true);
            const uint16_t stroke_slot = style_alloc.resolve(attrs, gradients, "stroke", "stroke-opacity", false);
            if (rx > 0.0f && ry > 0.0f) {
                r_out_graphic.add_ellipse(glm::vec2(cx, cy), glm::vec2(rx, ry), fill_slot, stroke_slot, sw);
                ++report.imported_ops;
            }
        } else if (tag_name == "line") {
            const float x1 = attrs.count("x1") ? parse_float(attrs["x1"], 0.0f) : 0.0f;
            const float y1 = attrs.count("y1") ? parse_float(attrs["y1"], 0.0f) : 0.0f;
            const float x2 = attrs.count("x2") ? parse_float(attrs["x2"], 0.0f) : 0.0f;
            const float y2 = attrs.count("y2") ? parse_float(attrs["y2"], 0.0f) : 0.0f;
            const float sw = attrs.count("stroke-width") ? parse_float(attrs["stroke-width"], 1.0f) : 1.0f;
            const uint16_t stroke_slot = style_alloc.resolve(attrs, gradients, "stroke", "stroke-opacity", true);
            r_out_graphic.add_segment(glm::vec2(x1, y1), glm::vec2(x2, y2), stroke_slot, sw);
            ++report.imported_ops;
        } else if (tag_name == "polygon" || tag_name == "polyline") {
            if (const auto pts_it = attrs.find("points"); pts_it != attrs.end()) {
                const auto nums = parse_number_list(pts_it->second);
                std::vector<glm::vec2> pts;
                for (size_t k = 0; k + 1u < nums.size(); k += 2u) {
                    pts.emplace_back(nums[k], nums[k + 1u]);
                }
                const float sw = attrs.count("stroke-width") ? parse_float(attrs["stroke-width"], 1.0f) : 1.0f;
                const uint16_t fill_slot   = style_alloc.resolve(attrs, gradients, "fill", "fill-opacity", tag_name == "polygon");
                const uint16_t stroke_slot = style_alloc.resolve(attrs, gradients, "stroke", "stroke-opacity", tag_name == "polyline");
                if (tag_name == "polygon" && pts.size() >= 3u) {
                    r_out_graphic.add_polygon(pts, fill_slot, stroke_slot, sw);
                    ++report.imported_ops;
                } else if (pts.size() >= 2u) {
                    const uint16_t s = (stroke_slot != kVectorStyleNone) ? stroke_slot : fill_slot;
                    for (size_t k = 0; k + 1u < pts.size(); ++k) {
                        r_out_graphic.add_segment(pts[k], pts[k + 1u], s, sw);
                        ++report.imported_ops;
                    }
                }
            }
        } else if (tag_name == "path") {
            if (const auto d_it = attrs.find("d"); d_it != attrs.end()) {
                const float sw = attrs.count("stroke-width") ? parse_float(attrs["stroke-width"], 1.0f) : 1.0f;
                const uint16_t fill_slot   = style_alloc.resolve(attrs, gradients, "fill", "fill-opacity", true);
                const uint16_t stroke_slot = style_alloc.resolve(attrs, gradients, "stroke", "stroke-opacity", false);
                report.imported_ops += parse_svg_path_d(d_it->second, r_out_graphic, fill_slot, stroke_slot, sw);
            }
        }
    }

    report.ok = true;
    if (report.skipped_elements > 0u) {
        report.warning_summary = "Skipped out-of-scope SVG elements (filter/text/style/script/image).";
    }
    if (r_report) *r_report = report;
    return true;
}

std::string export_svg_subset(
    const VectorGraphicCore &p_graphic,
    bool p_snap_to_grid,
    float p_grid_step,
    bool p_include_overlays
) {
    const glm::vec4 vb = p_graphic.view_box();
    std::string xml;
    xml.reserve(1024);
    xml += "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"";
    xml += fmt_num(vb.x, false, 1.0f) + " " + fmt_num(vb.y, false, 1.0f) + " " +
           fmt_num(vb.z, false, 1.0f) + " " + fmt_num(vb.w, false, 1.0f) + "\" width=\"" +
           fmt_num(vb.z, false, 1.0f) + "\" height=\"" + fmt_num(vb.w, false, 1.0f) + "\">\n";

    const auto &payloads = p_graphic.payload_points();
    auto append_style_attrs = [&](const VectorPathOpPod &op, bool force_no_fill) {
        const uint16_t fslot = op.fill_style_slot();
        const uint16_t sslot = op.stroke_style_slot();
        if (!force_no_fill && fslot != kVectorStyleNone) {
            xml += " fill=\"" + fmt_hex_rgb(p_graphic.get_style_slot(fslot).color_rgba) + "\"";
        } else {
            xml += " fill=\"none\"";
        }
        if (sslot != kVectorStyleNone) {
            xml += " stroke=\"" + fmt_hex_rgb(p_graphic.get_style_slot(sslot).color_rgba) + "\"";
            xml += " stroke-width=\"" + fmt_num(std::max(0.01f, op.stroke_width), false, 0.1f) + "\"";
        }
        if (op.opacity < 0.999f) {
            xml += " opacity=\"" + fmt_num(std::clamp(op.opacity, 0.0f, 1.0f), false, 0.01f) + "\"";
        }
    };

    auto emit_op = [&](const VectorPathOpPod &op) {
        switch (op.op_type()) {
            case VectorPathOpType::PRIM_CIRCLE:
                xml += "  <circle cx=\"" + fmt_num(op.p0.x, p_snap_to_grid, p_grid_step) +
                       "\" cy=\"" + fmt_num(op.p0.y, p_snap_to_grid, p_grid_step) +
                       "\" r=\"" + fmt_num(op.p1.x, p_snap_to_grid, p_grid_step) + "\"";
                append_style_attrs(op, false);
                xml += "/>\n";
                break;
            case VectorPathOpType::PRIM_RECT: {
                const float x = op.p0.x - op.p1.x;
                const float y = op.p0.y - op.p1.y;
                const float w = op.p1.x * 2.0f;
                const float h = op.p1.y * 2.0f;
                xml += "  <rect x=\"" + fmt_num(x, p_snap_to_grid, p_grid_step) +
                       "\" y=\"" + fmt_num(y, p_snap_to_grid, p_grid_step) +
                       "\" width=\"" + fmt_num(w, p_snap_to_grid, p_grid_step) +
                       "\" height=\"" + fmt_num(h, p_snap_to_grid, p_grid_step) + "\"";
                if (op.p2.x > 1.0e-4f) {
                    xml += " rx=\"" + fmt_num(op.p2.x, p_snap_to_grid, p_grid_step) + "\"";
                }
                append_style_attrs(op, false);
                xml += "/>\n";
                break;
            }
            case VectorPathOpType::PRIM_ELLIPSE:
                xml += "  <ellipse cx=\"" + fmt_num(op.p0.x, p_snap_to_grid, p_grid_step) +
                       "\" cy=\"" + fmt_num(op.p0.y, p_snap_to_grid, p_grid_step) +
                       "\" rx=\"" + fmt_num(op.p1.x, p_snap_to_grid, p_grid_step) +
                       "\" ry=\"" + fmt_num(op.p1.y, p_snap_to_grid, p_grid_step) + "\"";
                append_style_attrs(op, false);
                xml += "/>\n";
                break;
            case VectorPathOpType::PRIM_POLYGON_REF:
                if (op.payload_count >= 3u &&
                    static_cast<size_t>(op.payload_offset) + op.payload_count <= payloads.size()) {
                    xml += "  <polygon points=\"";
                    for (uint32_t k = 0; k < op.payload_count; ++k) {
                        if (k > 0u) xml += " ";
                        const glm::vec2 &pt = payloads[op.payload_offset + k];
                        xml += fmt_num(pt.x, p_snap_to_grid, p_grid_step) + "," + fmt_num(pt.y, p_snap_to_grid, p_grid_step);
                    }
                    xml += "\"";
                    append_style_attrs(op, false);
                    xml += "/>\n";
                }
                break;
            case VectorPathOpType::PRIM_LINE_SEGMENT:
                xml += "  <path d=\"M " + fmt_num(op.p0.x, p_snap_to_grid, p_grid_step) + " " +
                       fmt_num(op.p0.y, p_snap_to_grid, p_grid_step) + " L " +
                       fmt_num(op.p1.x, p_snap_to_grid, p_grid_step) + " " +
                       fmt_num(op.p1.y, p_snap_to_grid, p_grid_step) + "\"";
                append_style_attrs(op, true);
                xml += "/>\n";
                break;
            case VectorPathOpType::PRIM_QUADRATIC_BEZ:
                xml += "  <path d=\"M " + fmt_num(op.p0.x, p_snap_to_grid, p_grid_step) + " " +
                       fmt_num(op.p0.y, p_snap_to_grid, p_grid_step) + " Q " +
                       fmt_num(op.p1.x, p_snap_to_grid, p_grid_step) + " " +
                       fmt_num(op.p1.y, p_snap_to_grid, p_grid_step) + " " +
                       fmt_num(op.p2.x, p_snap_to_grid, p_grid_step) + " " +
                       fmt_num(op.p2.y, p_snap_to_grid, p_grid_step) + "\"";
                append_style_attrs(op, true);
                xml += "/>\n";
                break;
            case VectorPathOpType::PRIM_CUBIC_BEZ:
                xml += "  <path d=\"M " + fmt_num(op.p0.x, p_snap_to_grid, p_grid_step) + " " +
                       fmt_num(op.p0.y, p_snap_to_grid, p_grid_step) + " C " +
                       fmt_num(op.p1.x, p_snap_to_grid, p_grid_step) + " " +
                       fmt_num(op.p1.y, p_snap_to_grid, p_grid_step) + " " +
                       fmt_num(op.p2.x, p_snap_to_grid, p_grid_step) + " " +
                       fmt_num(op.p2.y, p_snap_to_grid, p_grid_step) + " " +
                       fmt_num(op.p3.x, p_snap_to_grid, p_grid_step) + " " +
                       fmt_num(op.p3.y, p_snap_to_grid, p_grid_step) + "\"";
                append_style_attrs(op, true);
                xml += "/>\n";
                break;
            case VectorPathOpType::PRIM_ARC: {
                const float r = std::max(0.01f, op.p1.x);
                const float a0 = op.p2.x;
                const float a1 = op.p2.y;
                const glm::vec2 p0 = op.p0 + glm::vec2(std::cos(a0), std::sin(a0)) * r;
                const glm::vec2 p1 = op.p0 + glm::vec2(std::cos(a1), std::sin(a1)) * r;
                const float da = a1 - a0;
                const int large_arc = (std::abs(da) > kSvgPi) ? 1 : 0;
                const int sweep = (da >= 0.0f) ? 1 : 0;
                xml += "  <path d=\"M " + fmt_num(p0.x, p_snap_to_grid, p_grid_step) + " " +
                       fmt_num(p0.y, p_snap_to_grid, p_grid_step) + " A " +
                       fmt_num(r, p_snap_to_grid, p_grid_step) + " " +
                       fmt_num(r, p_snap_to_grid, p_grid_step) + " 0 " +
                       std::to_string(large_arc) + " " + std::to_string(sweep) + " " +
                       fmt_num(p1.x, p_snap_to_grid, p_grid_step) + " " +
                       fmt_num(p1.y, p_snap_to_grid, p_grid_step) + "\"";
                append_style_attrs(op, true);
                xml += "/>\n";
                break;
            }
            default:
                break;
        }
    };

    for (const auto &op : p_graphic.base_ops()) {
        emit_op(op);
    }
    if (p_include_overlays) {
        for (const auto &op : p_graphic.overlay_ops()) {
            emit_op(op);
        }
    }

    xml += "</svg>\n";
    return xml;
}

} // namespace ideam::core
