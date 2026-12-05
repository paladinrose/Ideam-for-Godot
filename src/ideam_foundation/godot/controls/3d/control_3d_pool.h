#pragma once

/**
 * @file control_3d_pool.h
 * @brief Shared-atlas pool of `Control3D` panels for world-space callouts and badges.
 *
 * All pooled `Control3D` panels share one `UIAtlasSubViewport` so floating badges and
 * diagnostics reuse a single SubViewport texture instead of allocating one per callout.
 *
 * @note Thread-safety: Scene-tree Node; must be mutated on the Godot main thread.
 */

#include "export.h"
#include "godot/controls/3d/control_3d.h"
#include "godot/controls/3d/ui_atlas_subviewport.h"

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/vector2.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Reusable pool of `Control3D` nodes sharing a common `UIAtlasSubViewport` and `Control3DTheme`.
 */
class IDEAM_FOUNDATION_API Control3DPool : public godot::Node {
    GDCLASS(Control3DPool, godot::Node)

private:
    godot::ObjectID atlas_viewport_id_;
    godot::Ref<Control3DTheme> default_theme_;
    godot::Vector2 default_panel_size_ = godot::Vector2(0.32f, 0.12f);
    int32_t max_pool_size_ = 32;

    struct PoolSlot {
        godot::ObjectID control_3d_id;
        bool available = true;
    };
    std::vector<PoolSlot> slots_;

    Control3D *_create_pooled_control();

protected:
    static void _bind_methods();

public:
    Control3DPool() = default;
    ~Control3DPool() override = default;

    /** @brief Assigns the shared `UIAtlasSubViewport` bound to newly created pooled panels. */
    void set_atlas_viewport(UIAtlasSubViewport *p_atlas);
    /** @brief Returns the shared `UIAtlasSubViewport`, or `nullptr`. */
    [[nodiscard]] UIAtlasSubViewport *get_atlas_viewport() const;

    /** @brief Sets the default `Control3DTheme` applied to newly spawned pooled panels. */
    void set_default_theme(const godot::Ref<Control3DTheme> &p_theme);
    /** @brief Returns the default `Control3DTheme`. */
    [[nodiscard]] godot::Ref<Control3DTheme> get_default_theme() const { return default_theme_; }

    /** @brief Sets the physical panel size `(width, height)` in meters for newly spawned panels. */
    void set_default_panel_size(const godot::Vector2 &p_size);
    /** @brief Returns the default panel size in meters. */
    [[nodiscard]] godot::Vector2 get_default_panel_size() const noexcept { return default_panel_size_; }

    /** @brief Sets the maximum pooled panel capacity (`0` = unbounded). */
    void set_max_pool_size(int32_t p_max);
    /** @brief Returns the maximum pooled panel capacity. */
    [[nodiscard]] int32_t get_max_pool_size() const noexcept { return max_pool_size_; }

    /**
     * @brief Acquires an idle `Control3D` or creates one if capacity permits.
     * @return Active `Control3D` instance, or `nullptr` if `max_pool_size` is exhausted.
     */
    Control3D *request_control();

    /** @brief Marks `p_control` available again, hides it, and emits `control_returned`. */
    void return_control(Control3D *p_control);

    /** @brief Returns the number of currently checked-out `Control3D` instances. */
    [[nodiscard]] int32_t get_active_count() const;
};

} // namespace ideam::godot_ext
