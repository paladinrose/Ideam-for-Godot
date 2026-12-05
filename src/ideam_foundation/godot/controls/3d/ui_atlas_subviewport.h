#pragma once

/**
 * @file ui_atlas_subviewport.h
 * @brief Single-SubViewport dynamic 2D UI texture atlas packing multiple `Control` trees.
 *
 * Uses `core::RectAtlasPacker` (MaxRects-BSSF) to pack registered 2D `Control` nodes into one
 * shared `SubViewport`, exposes a GPU-instanced `ShaderMaterial` driven by
 * `instance uniform vec4 atlas_uv_rect`, renders on-demand (`UPDATE_ONCE`), and forwards
 * 3D pointer UV events into `SubViewport::push_input()`.
 *
 * @note Thread-safety: Scene-tree Node; must be mutated and dispatched on the Godot main thread.
 */

#include "export.h"
#include "core/ui/rect_atlas_packer.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/sub_viewport.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/rect2i.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <cstdint>
#include <vector>

namespace ideam::godot_ext {

/**
 * @brief Pointer interaction event types routed from 3D UI raycasters to `Control3D` and `UIAtlasSubViewport`.
 */
enum SpatialPointerEventType : int32_t {
    POINTER_EVENT_ENTERED  = 0, ///< Pointer ray entered the `Control3D` surface.
    POINTER_EVENT_EXITED   = 1, ///< Pointer ray exited the `Control3D` surface.
    POINTER_EVENT_MOVED    = 2, ///< Pointer moved across the `Control3D` surface.
    POINTER_EVENT_PRESSED  = 3, ///< Pointer button was pressed on the `Control3D` surface.
    POINTER_EVENT_RELEASED = 4  ///< Pointer button was released.
};

/**
 * @brief Shared `SubViewport` packing multiple 2D UI `Control` panels into a single GPU-instanced texture atlas.
 */
class IDEAM_FOUNDATION_API UIAtlasSubViewport : public godot::SubViewport {
    GDCLASS(UIAtlasSubViewport, godot::SubViewport)

private:
    struct PackedEntry {
        godot::ObjectID control_id;
        godot::ObjectID original_parent_id;
        bool restore_on_release = false;
        godot::Rect2i pixel_rect;
        godot::Vector4 uv_rect = godot::Vector4(0.0f, 0.0f, 1.0f, 1.0f);
    };

    std::vector<PackedEntry> entries_;
    int32_t atlas_padding_px_ = 4;
    bool always_update_ = false;

    godot::Ref<godot::Shader> shared_atlas_shader_;
    godot::Ref<godot::ShaderMaterial> shared_atlas_material_;

    void _ensure_shared_material();
    [[nodiscard]] int32_t _find_entry_index(const godot::Control *p_control) const;
    void _on_viewport_size_changed();

protected:
    static void _bind_methods();

public:
    UIAtlasSubViewport();
    ~UIAtlasSubViewport() override = default;

    void _ready() override;

    /** @brief Sets inter-control padding in pixels (`[0, 32]`, clamped) and repacks the atlas. */
    void set_atlas_padding_px(int32_t p_padding);
    /** @brief Returns inter-control padding in pixels. */
    [[nodiscard]] int32_t get_atlas_padding_px() const noexcept { return atlas_padding_px_; }

    /** @brief Enables continuous per-frame viewport updates instead of on-demand `UPDATE_ONCE`. */
    void set_always_update(bool p_always);
    /** @brief Returns `true` when the viewport updates every frame. */
    [[nodiscard]] bool get_always_update() const noexcept { return always_update_; }

    /**
     * @brief Reparents `p_control` into the atlas viewport and packs it via MaxRects-BSSF.
     * @param p_control Target 2D `Control` to pack.
     * @param p_restore_on_release When `true`, restores `p_control` to its original parent upon unregister.
     * @return `true` if registered and packed within the viewport bounds.
     */
    bool register_control(godot::Control *p_control, bool p_restore_on_release = false);

    /** @brief Removes `p_control` from the atlas (optionally restoring its original parent) and repacks. */
    void unregister_control(godot::Control *p_control);

    /** @brief Recomputes MaxRects layout for all registered controls and emits `atlas_repacked`. */
    bool repack_atlas();

    /** @brief Requests an `UPDATE_ONCE` viewport redraw unless `always_update` is enabled. */
    void mark_dirty();

    /** @brief Returns normalized `(u0, v0, du, dv)` UV coordinates for `p_control`. */
    [[nodiscard]] godot::Vector4 get_control_uv_rect(const godot::Control *p_control) const;
    /** @brief Returns packed pixel rectangle for `p_control`. */
    [[nodiscard]] godot::Rect2i get_control_pixel_rect(const godot::Control *p_control) const;
    /** @brief Returns (lazily creating) the shared instanced `ShaderMaterial` bound to this viewport's texture. */
    [[nodiscard]] godot::Ref<godot::ShaderMaterial> get_shared_atlas_material();

    /**
     * @brief Translates normalized panel `[0..1]` UV coordinates into SubViewport mouse events.
     * @param p_control Registered target control.
     * @param p_event_type Pointer event kind.
     * @param p_local_uv Current normalized panel UV.
     * @param p_prev_local_uv Previous normalized panel UV for relative motion.
     * @param p_button_index Godot mouse button index (`1` = left).
     */
    void dispatch_pointer_event(
        godot::Control *p_control,
        SpatialPointerEventType p_event_type,
        const godot::Vector2 &p_local_uv,
        const godot::Vector2 &p_prev_local_uv,
        int32_t p_button_index = 1
    );
};

} // namespace ideam::godot_ext

VARIANT_ENUM_CAST(ideam::godot_ext::SpatialPointerEventType);
