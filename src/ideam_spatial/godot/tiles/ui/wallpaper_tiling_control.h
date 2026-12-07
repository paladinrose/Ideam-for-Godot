#pragma once

/**
 * @file wallpaper_tiling_control.h
 * @brief Composite Reflective Editor & Runtime UI Control (`VBoxContainer`) for authoring
 *        a `WallpaperTilingResource`.
 *
 * Unites `WallpaperGroupSelectorControl`, `TileFundamentalDomainCanvas`, dynamic Tactile
 * vertex parameter sliders (`0..6`), lattice basis spinboxes, and an embedded `Spline2DCanvas`
 * for Escher-style edge curve sculpting (`J / U / S / I`).
 *
 * @note Thread-safety: UI `Control` methods must run on the Godot main thread.
 */

#include "export.h"
#include "godot/splines/spline_2d/spline_2d_control.h"
#include "godot/tiles/ui/tile_fundamental_domain_canvas.h"
#include "godot/tiles/ui/wallpaper_group_selector_control.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/h_slider.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/classes/v_box_container.hpp>

#include <array>

namespace ideam::godot_ext {

/**
 * @brief Composite authoring panel for `WallpaperTilingResource`.
 */
class IDEAM_SPATIAL_API WallpaperTilingControl : public godot::VBoxContainer {
    GDCLASS(WallpaperTilingControl, godot::VBoxContainer)

private:
    static constexpr size_t MAX_TACTILE_PARAMS = 6;

    godot::Ref<WallpaperTilingResource> wallpaper_tiling_;
    bool is_updating_ui_ = false;

    WallpaperGroupSelectorControl *group_selector_ = nullptr;
    TileFundamentalDomainCanvas *domain_canvas_    = nullptr;

    godot::SpinBox *neighborhood_radius_spin_ = nullptr;
    godot::CheckBox *three_color_check_       = nullptr;
    godot::CheckBox *basis_vectors_check_     = nullptr;
    godot::CheckBox *symmetry_handles_check_  = nullptr;
    godot::CheckBox *edge_badges_check_       = nullptr;
    godot::CheckBox *triangulation_check_     = nullptr;

    godot::VBoxContainer *tactile_params_section_ = nullptr;
    std::array<godot::HBoxContainer *, MAX_TACTILE_PARAMS> param_rows_{};
    std::array<godot::HSlider *, MAX_TACTILE_PARAMS> param_sliders_{};
    std::array<godot::SpinBox *, MAX_TACTILE_PARAMS> param_spins_{};

    godot::SpinBox *scale_x_spin_      = nullptr;
    godot::SpinBox *scale_y_spin_      = nullptr;
    godot::SpinBox *rotation_deg_spin_ = nullptr;
    godot::SpinBox *origin_x_spin_     = nullptr;
    godot::SpinBox *origin_y_spin_     = nullptr;

    godot::OptionButton *edge_slot_opt_        = nullptr;
    godot::Label *edge_constraint_label_       = nullptr;
    godot::CheckBox *show_edge_canvas_check_   = nullptr;
    Spline2DCanvas *edge_spline_canvas_        = nullptr;

    void _build_ui();
    void _rebuild_edge_slot_dropdown();
    void _sync_active_edge_spline_canvas();

    void _on_resource_changed();
    void _on_fit_view_pressed();
    void _on_neighborhood_radius_changed(double p_val);
    void _on_three_color_toggled(bool p_show);
    void _on_basis_vectors_toggled(bool p_show);
    void _on_symmetry_handles_toggled(bool p_show);
    void _on_edge_badges_toggled(bool p_show);
    void _on_triangulation_toggled(bool p_show);

    void _on_tactile_param_changed(double p_val, int p_param_idx);
    void _on_lattice_transform_edited(double p_unused);
    void _on_reset_lattice_pressed();

    void _on_canvas_edge_shape_selected(int p_edge_shape_id);
    void _on_edge_slot_selected(int p_idx);
    void _on_edge_preset_straight_pressed();
    void _on_edge_preset_s_wave_pressed();
    void _on_edge_preset_u_arc_pressed();
    void _on_clear_all_edges_pressed();
    void _on_show_edge_canvas_toggled(bool p_show);

protected:
    static void _bind_methods();

public:
    WallpaperTilingControl();
    ~WallpaperTilingControl() override;

    void set_wallpaper_tiling(const godot::Ref<WallpaperTilingResource> &p_tiling);
    [[nodiscard]] godot::Ref<WallpaperTilingResource> get_wallpaper_tiling() const { return wallpaper_tiling_; }

    [[nodiscard]] WallpaperGroupSelectorControl *get_group_selector() const noexcept { return group_selector_; }
    [[nodiscard]] TileFundamentalDomainCanvas *get_domain_canvas() const noexcept { return domain_canvas_; }
    [[nodiscard]] Spline2DCanvas *get_edge_spline_canvas() const noexcept { return edge_spline_canvas_; }

    void refresh_ui();
};

} // namespace ideam::godot_ext
