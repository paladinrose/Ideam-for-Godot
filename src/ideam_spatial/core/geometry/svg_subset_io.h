#pragma once

/**
 * @file svg_subset_io.h
 * @brief Clean geometric `.svg` subset parser and serializer for `VectorGraphicCore`.
 *
 * Supported subset:
 * - `<svg viewBox="x y w h" width="..." height="...">`
 * - `<defs><linearGradient id="..."><stop offset="..." stop-color="..." stop-opacity="..."/></linearGradient></defs>`
 * - `<path d="...">` with `M/m`, `L/l`, `H/h`, `V/v`, `Q/q`, `C/c`, `A/a`, `Z/z`
 * - `<rect>` (with `rx`/`ry`), `<circle>`, `<ellipse>`, `<polygon>`, `<polyline>`, `<line>`
 * - Solid and gradient fills (`url(#id)`), strokes, `stroke-width`, `opacity`, inline `style="..."`
 *
 * Explicitly out-of-scope (skipped cleanly with diagnostics):
 * - Full W3C CSS cascades, SVG `<filter>` graphs, `<text>` layout, `<script>` DOM scripting.
 *
 * @note Layer isolation: Pure C++26 (`ideam_spatial/core/geometry/`), ZERO `godot-cpp` includes.
 */

#include "export.h"
#include "core/geometry/vector_ir.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace ideam::core {

/**
 * @brief Diagnostic summary emitted by `import_svg_subset()`.
 */
struct SVGImportReport {
    bool        ok               = false;
    uint32_t    imported_ops     = 0u;
    uint32_t    skipped_elements = 0u;
    std::string warning_summary;
};

/**
 * @brief Parses clean geometric SVG XML into `r_out_graphic` (clears existing graphic state first).
 */
IDEAM_SPATIAL_API bool import_svg_subset(
    std::string_view p_svg_xml,
    VectorGraphicCore &r_out_graphic,
    SVGImportReport *r_report = nullptr
);

/**
 * @brief Serializes `p_graphic` into clean geometric SVG 1.1 XML.
 *
 * @param p_graphic Source `VectorGraphicCore` document.
 * @param p_snap_to_grid If `true`, snaps exported coordinates to multiples of `p_grid_step`.
 * @param p_grid_step Grid snapping increment (e.g. `1.0f` for 16×16 Godot icon authoring).
 * @param p_include_overlays If `true`, also exports appendable surface-mark overlay ops.
 */
[[nodiscard]] IDEAM_SPATIAL_API std::string export_svg_subset(
    const VectorGraphicCore &p_graphic,
    bool p_snap_to_grid = false,
    float p_grid_step = 1.0f,
    bool p_include_overlays = false
);

} // namespace ideam::core
