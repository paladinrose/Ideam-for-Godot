#pragma once

#ifdef TOOLS_ENABLED

/**
 * @file geometry_editor_inspector_base.h
 * @brief Shared base `EditorInspectorPlugin` and concrete Resource Inspectors for `ideam_spatial/godot/geometry/`.
 *
 * Extends `IdeamEditorInspectorPlugin` to centralize:
 * 1. Automatic `EditorUndoRedoManager` resolution via the neutral `ToolRegistry` service
 *    `IDEAM_EDITOR_UNDO_REDO_SERVICE_ID` (breaking `geometry <-> splines/tiles` cycles).
 * 2. Guaranteed `IdeamUndoRedo` injection in `_parse_begin()` before custom UI mounting.
 * 3. Thin Inspector launcher bar opening resources in `GeometryComposer` (with optional inline embedding).
 */

#include "export.h"
#include "godot/editor/ideam_editor_inspector_plugin.h"
#include "godot/geometry/paged_vector_tile_cache_bridge.h"
#include "godot/geometry/resources/polygon_2d_resource.h"
#include "godot/geometry/resources/sdf_field_resource.h"
#include "godot/geometry/resources/sdf_grid_2d_resource.h"
#include "godot/geometry/resources/tensor_field_2d_resource.h"
#include "godot/geometry/resources/vector_graphic_resource.h"
#include "godot/geometry/resources/voronoi_diagram_2d_resource.h"
#include "godot/geometry/sdf_volume_node_3d.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>

namespace ideam::godot_ext {

class IDEAM_SPATIAL_API GeometryEditorInspectorBase : public IdeamEditorInspectorPlugin {
    GDCLASS(GeometryEditorInspectorBase, IdeamEditorInspectorPlugin)

private:
    godot::Control *editor_root           = nullptr;
    bool hide_managed_geometry_properties = false;
    bool embed_full_control_in_inspector  = false;

protected:
    static void _bind_methods();

    /**
     * @brief Subclasses override to instantiate and bind their custom Inspector UI control
     *        after `IdeamEditorInspectorPlugin::_parse_begin` has injected `IdeamUndoRedo`.
     */
    [[nodiscard]] virtual godot::Control *_create_inspector_control(godot::Object *p_object) {
        (void)p_object;
        return nullptr;
    }

    /**
     * @brief Returns `true` if `p_name` is managed interactively by the custom control and should
     *        be hidden when `hide_managed_geometry_properties` is enabled.
     */
    [[nodiscard]] virtual bool _is_managed_property(
        godot::Object *p_object,
        const godot::String &p_name
    ) const {
        (void)p_object;
        (void)p_name;
        return false;
    }

public:
    GeometryEditorInspectorBase() = default;
    ~GeometryEditorInspectorBase() override = default;

    void set_editor_root(godot::Control *p_root);
    [[nodiscard]] godot::Control *get_editor_root() const noexcept { return editor_root; }

    void set_hide_managed_geometry_properties(bool p_hide);
    [[nodiscard]] bool get_hide_managed_geometry_properties() const noexcept {
        return hide_managed_geometry_properties;
    }

    void set_embed_full_control_in_inspector(bool p_embed);
    [[nodiscard]] bool get_embed_full_control_in_inspector() const noexcept {
        return embed_full_control_in_inspector;
    }

    void _on_open_in_geometry_composer(const godot::Ref<godot::Resource> &p_resource);

    [[nodiscard]] godot::EditorUndoRedoManager *get_undo_redo() const override;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
    void _parse_begin(godot::Object *p_object) override;
    bool _parse_property(
        godot::Object *p_object,
        godot::Variant::Type p_type,
        const godot::String &p_name,
        godot::PropertyHint p_hint_type,
        const godot::String &p_hint_string,
        godot::BitField<godot::PropertyUsageFlags> p_usage_flags,
        bool p_wide
    ) override;
};

/**
 * @brief Inspector Plugin for `Polygon2DResource` mounting `Polygon2DControl`.
 */
class IDEAM_SPATIAL_API Polygon2DResourceInspector : public GeometryEditorInspectorBase {
    GDCLASS(Polygon2DResourceInspector, GeometryEditorInspectorBase)

protected:
    static void _bind_methods() {}

    [[nodiscard]] godot::Control *_create_inspector_control(godot::Object *p_object) override;
    [[nodiscard]] bool _is_managed_property(
        godot::Object *p_object,
        const godot::String &p_name
    ) const override;

public:
    Polygon2DResourceInspector() = default;
    ~Polygon2DResourceInspector() override = default;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
};

/**
 * @brief Inspector Plugin for `VoronoiDiagram2DResource` mounting `Voronoi2DControl`.
 */
class IDEAM_SPATIAL_API VoronoiDiagram2DResourceInspector : public GeometryEditorInspectorBase {
    GDCLASS(VoronoiDiagram2DResourceInspector, GeometryEditorInspectorBase)

protected:
    static void _bind_methods() {}

    [[nodiscard]] godot::Control *_create_inspector_control(godot::Object *p_object) override;
    [[nodiscard]] bool _is_managed_property(
        godot::Object *p_object,
        const godot::String &p_name
    ) const override;

public:
    VoronoiDiagram2DResourceInspector() = default;
    ~VoronoiDiagram2DResourceInspector() override = default;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
};

/**
 * @brief Inspector Plugin for `SDFGrid2DResource` mounting `SDFGrid2DControl`.
 */
class IDEAM_SPATIAL_API SDFGrid2DResourceInspector : public GeometryEditorInspectorBase {
    GDCLASS(SDFGrid2DResourceInspector, GeometryEditorInspectorBase)

protected:
    static void _bind_methods() {}

    [[nodiscard]] godot::Control *_create_inspector_control(godot::Object *p_object) override;
    [[nodiscard]] bool _is_managed_property(
        godot::Object *p_object,
        const godot::String &p_name
    ) const override;

public:
    SDFGrid2DResourceInspector() = default;
    ~SDFGrid2DResourceInspector() override = default;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
};

/**
 * @brief Inspector Plugin for `TensorField2DResource` mounting `TensorField2DControl`.
 */
class IDEAM_SPATIAL_API TensorField2DResourceInspector : public GeometryEditorInspectorBase {
    GDCLASS(TensorField2DResourceInspector, GeometryEditorInspectorBase)

protected:
    static void _bind_methods() {}

    [[nodiscard]] godot::Control *_create_inspector_control(godot::Object *p_object) override;
    [[nodiscard]] bool _is_managed_property(
        godot::Object *p_object,
        const godot::String &p_name
    ) const override;

public:
    TensorField2DResourceInspector() = default;
    ~TensorField2DResourceInspector() override = default;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
};

/**
 * @brief Inspector Plugin for `SDFFieldResource` embedding `SDFFieldEditorControl` inline.
 */
class IDEAM_SPATIAL_API SDFFieldResourceInspector : public GeometryEditorInspectorBase {
    GDCLASS(SDFFieldResourceInspector, GeometryEditorInspectorBase)

protected:
    static void _bind_methods() {}

    [[nodiscard]] godot::Control *_create_inspector_control(godot::Object *p_object) override;
    [[nodiscard]] bool _is_managed_property(
        godot::Object *p_object,
        const godot::String &p_name
    ) const override;

public:
    SDFFieldResourceInspector();
    ~SDFFieldResourceInspector() override = default;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
};

/**
 * @brief Inspector Plugin for `SDFVolumeNode3D` adding quick starter-field, slice, and bake actions.
 */
class IDEAM_SPATIAL_API SDFVolumeNode3DInspector : public IdeamEditorInspectorPlugin {
    GDCLASS(SDFVolumeNode3DInspector, IdeamEditorInspectorPlugin)

protected:
    static void _bind_methods();

public:
    SDFVolumeNode3DInspector() = default;
    ~SDFVolumeNode3DInspector() override = default;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
    void _parse_begin(godot::Object *p_object) override;

    void _on_create_starter_field(uint64_t p_node_id);
    void _on_open_field_in_composer(uint64_t p_node_id);
    void _on_toggle_slice(uint64_t p_node_id);
    void _on_bake_mesh(uint64_t p_node_id);
    void _on_bake_collider(uint64_t p_node_id);
    void _on_bake_impostor(uint64_t p_node_id);
};

/**
 * @brief Inspector Plugin for `VectorGraphicResource` embedding `VectorGraphicEditorControl` inline.
 */
class IDEAM_SPATIAL_API VectorGraphicResourceInspector : public GeometryEditorInspectorBase {
    GDCLASS(VectorGraphicResourceInspector, GeometryEditorInspectorBase)

protected:
    static void _bind_methods() {}

    [[nodiscard]] godot::Control *_create_inspector_control(godot::Object *p_object) override;
    [[nodiscard]] bool _is_managed_property(
        godot::Object *p_object,
        const godot::String &p_name
    ) const override;

public:
    VectorGraphicResourceInspector();
    ~VectorGraphicResourceInspector() override = default;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
};

/**
 * @brief Inspector Plugin for `PagedVectorTileCache` mounting `PagedVectorTileAtlasEditorControl`.
 */
class IDEAM_SPATIAL_API PagedVectorTileCacheInspector : public IdeamEditorInspectorPlugin {
    GDCLASS(PagedVectorTileCacheInspector, IdeamEditorInspectorPlugin)

protected:
    static void _bind_methods() {}

public:
    PagedVectorTileCacheInspector() = default;
    ~PagedVectorTileCacheInspector() override = default;

    [[nodiscard]] bool _can_handle(godot::Object *p_object) const override;
    void _parse_begin(godot::Object *p_object) override;
    bool _parse_property(
        godot::Object *p_object,
        godot::Variant::Type p_type,
        const godot::String &p_name,
        godot::PropertyHint p_hint_type,
        const godot::String &p_hint_string,
        godot::BitField<godot::PropertyUsageFlags> p_usage_flags,
        bool p_wide
    ) override;
};

} // namespace ideam::godot_ext

#endif // TOOLS_ENABLED
