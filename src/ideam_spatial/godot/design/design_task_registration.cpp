#include "godot/design/design_task_registration.h"

#include "core/design/metadata_logic/parametric_assembly_morph_metadata_logic.h"
#include "core/design/transform_logic/aperture_host_cutout_bridge_transform_logic.h"
#include "core/design/transform_logic/structure_socket_constraint_solve_transform_logic.h"
#include "core/design/transform_logic/style_3d_theme_reskin_transform_logic.h"
#include "godot/task_domain_registration_helpers.h"

namespace ideam::godot_ext {

namespace {

using namespace ideam::core;

void generate_design_transform_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<ApertureHostCutoutBridgeTransformLogic<>>(
        r_out, static_cast<uint32_t>(DesignTransformLogicId::APERTURE_HOST_CUTOUT_BRIDGE)
    );
    detail::populate_logic_ui_entry<StructureSocketConstraintSolveTransformLogic<>>(
        r_out, static_cast<uint32_t>(DesignTransformLogicId::STRUCTURE_SOCKET_CONSTRAINT_SOLVE)
    );
    detail::populate_logic_ui_entry<Style3DThemeReskinTransformLogic<>>(
        r_out, static_cast<uint32_t>(DesignTransformLogicId::STYLE_3D_THEME_RESKIN)
    );
}

void generate_design_metadata_ui(godot::Dictionary &r_out) {
    detail::populate_logic_ui_entry<ParametricAssemblyMorphMetadataLogic<>>(
        r_out, static_cast<uint32_t>(DesignMetadataLogicId::PARAMETRIC_ASSEMBLY_MORPH)
    );
}

[[nodiscard]] std::unique_ptr<INativeTask> create_design_transform_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<DesignTransformLogicId>(p_logic_id)) {
        case DesignTransformLogicId::APERTURE_HOST_CUTOUT_BRIDGE:
            return detail::make_transform_task<ApertureHostCutoutBridgeTransformLogic<>>();
        case DesignTransformLogicId::STRUCTURE_SOCKET_CONSTRAINT_SOLVE:
            return detail::make_transform_task<StructureSocketConstraintSolveTransformLogic<>>();
        case DesignTransformLogicId::STYLE_3D_THEME_RESKIN:
            return detail::make_transform_task<Style3DThemeReskinTransformLogic<>>();
        default:
            return nullptr;
    }
}

[[nodiscard]] std::unique_ptr<INativeTask> create_design_query_task(
    uint32_t p_op_id,
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_op_id;
    (void)p_logic_id;
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;
    return nullptr;
}

[[nodiscard]] std::unique_ptr<INativeTask> create_design_metadata_task(
    uint32_t p_logic_id,
    uint32_t p_view_id,
    uint32_t p_strategy_id,
    uint32_t p_type_id
) {
    (void)p_view_id;
    (void)p_strategy_id;
    (void)p_type_id;

    switch (static_cast<DesignMetadataLogicId>(p_logic_id)) {
        case DesignMetadataLogicId::PARAMETRIC_ASSEMBLY_MORPH:
            return detail::make_metadata_task<ParametricAssemblyMorphMetadataLogic<>>();
        default:
            return nullptr;
    }
}

} // namespace

void register_design_task_domain() {
    detail::register_spatial_task_domain(
        DESIGN_TASK_DOMAIN_NAME,
        "Design",
        DESIGN_TASK_MANIFEST_PATH,
        DESIGN_TASK_MANIFEST_VERSION,
        nullptr,
        &generate_design_transform_ui,
        &generate_design_metadata_ui,
        &create_design_transform_task,
        &create_design_query_task,
        &create_design_metadata_task
    );
}

void unregister_design_task_domain() {
    detail::unregister_spatial_task_domain(DESIGN_TASK_DOMAIN_NAME);
}

} // namespace ideam::godot_ext
