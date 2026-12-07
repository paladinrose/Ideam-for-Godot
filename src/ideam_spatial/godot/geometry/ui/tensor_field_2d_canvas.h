#pragma once

#include "export.h"

#include "godot/geometry/ui/geometry_canvas_2d_base.h"
#include "godot/geometry/resources/tensor_field_2d_resource.h"

namespace ideam::godot_ext {

// ============================================================================
// TensorField2DCanvas & TensorField2DControl
// Visualizes 2D symmetric tensor cross-fields, topological singularities
// (Wedges, Trisectors, Centers, Saddles), RK4 major/minor hyperstreamlines,
// and closed DCEL parcel blocks.
// ============================================================================
class IDEAM_SPATIAL_API TensorField2DCanvas : public GeometryCanvas2DBase {
    GDCLASS(TensorField2DCanvas, GeometryCanvas2DBase)

private:
    bool draw_cross_field_ = true;
    bool draw_major_streamlines_ = true;
    bool draw_minor_streamlines_ = true;
    bool draw_singularities_ = true;
    bool draw_closed_parcels_ = true;
    int cross_field_stride_ = 4;

    godot::Color major_streamline_color_ = godot::Color(0.95f, 0.75f, 0.25f, 0.9f);
    godot::Color minor_streamline_color_ = godot::Color(0.25f, 0.78f, 0.95f, 0.75f);
    godot::Color cross_field_color_ = godot::Color(0.75f, 0.82f, 0.9f, 0.35f);

protected:
    static void _bind_methods();

public:
    TensorField2DCanvas() = default;
    ~TensorField2DCanvas() override = default;

    void set_draw_cross_field(bool p_draw);
    bool get_draw_cross_field() const { return draw_cross_field_; }

    void set_draw_major_streamlines(bool p_draw);
    bool get_draw_major_streamlines() const { return draw_major_streamlines_; }

    void set_draw_minor_streamlines(bool p_draw);
    bool get_draw_minor_streamlines() const { return draw_minor_streamlines_; }

    void set_draw_singularities(bool p_draw);
    bool get_draw_singularities() const { return draw_singularities_; }

    void set_draw_closed_parcels(bool p_draw);
    bool get_draw_closed_parcels() const { return draw_closed_parcels_; }

    void set_cross_field_stride(int p_stride);
    int get_cross_field_stride() const { return cross_field_stride_; }

    void _draw() override;
};

class IDEAM_SPATIAL_API TensorField2DControl : public GeometryCanvas2DBase {
    GDCLASS(TensorField2DControl, GeometryCanvas2DBase)

private:
    bool draw_cross_field_ = true;
    bool draw_major_streamlines_ = true;
    bool draw_minor_streamlines_ = true;
    bool draw_singularities_ = true;
    bool draw_closed_parcels_ = true;
    int cross_field_stride_ = 4;

protected:
    static void _bind_methods();

public:
    TensorField2DControl() = default;
    ~TensorField2DControl() override = default;

    void set_draw_cross_field(bool p_draw);
    bool get_draw_cross_field() const { return draw_cross_field_; }

    void set_draw_major_streamlines(bool p_draw);
    bool get_draw_major_streamlines() const { return draw_major_streamlines_; }

    void set_draw_minor_streamlines(bool p_draw);
    bool get_draw_minor_streamlines() const { return draw_minor_streamlines_; }

    void set_draw_singularities(bool p_draw);
    bool get_draw_singularities() const { return draw_singularities_; }

    void set_draw_closed_parcels(bool p_draw);
    bool get_draw_closed_parcels() const { return draw_closed_parcels_; }

    void set_cross_field_stride(int p_stride);
    int get_cross_field_stride() const { return cross_field_stride_; }

    void _draw() override;
};

} // namespace ideam::godot_ext
