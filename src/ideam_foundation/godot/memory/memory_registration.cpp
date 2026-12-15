#include "godot/memory/memory_registration.h"

#include "godot/memory/grant_part_resource.h"
#include "godot/memory/managed_buffer_resource.h"
#include "godot/memory/memory_buffer_resource.h"
#include "godot/memory/memory_buffer_selection_resource.h"
#include "godot/memory/memory_grant_resource.h"
#include "godot/memory/memory_graph_node_resource.h"
#include "godot/memory/memory_graph_resource.h"
#include "godot/memory/memory_inspectors.h"
#include "godot/memory/memory_manager_resource.h"

#ifdef TOOLS_ENABLED
#include "godot/memory/aos_visualizer.h"
#include "godot/memory/block_grant_badge.h"
#include "godot/memory/flat_visualizer.h"
#include "godot/memory/grant_part_view.h"
#include "godot/memory/grant_request_window.h"
#include "godot/memory/ideam_memory_plugin.h"
#include "godot/memory/managed_buffer_view.h"
#include "godot/memory/manager_swap_migration_dialog.h"
#include "godot/memory/memory_block_button.h"
#include "godot/memory/memory_buffer_column_panel.h"
#include "godot/memory/memory_buffer_linkage_panel.h"
#include "godot/memory/memory_buffer_selection_view.h"
#include "godot/memory/memory_buffer_tooltip.h"
#include "godot/memory/memory_buffer_view.h"
#include "godot/memory/memory_grant_view.h"
#include "godot/memory/memory_graph_edit.h"
#include "godot/memory/memory_graph_inspector.h"
#include "godot/memory/memory_graph_node.h"
#include "godot/memory/memory_manager_inspector.h"
#include "godot/memory/memory_page_grid.h"
#include "godot/memory/memory_profiler.h"
#include "godot/memory/memory_ribbon.h"
#include "godot/memory/memory_ribbon_button.h"
#include "godot/memory/ring_visualizer.h"
#include "godot/memory/soa_visualizer.h"
#include "godot/memory/sparse_set_visualizer.h"
#include "godot/memory/tiled_soa_visualizer.h"
#endif

namespace ideam::godot_ext {

void register_memory_types(godot::ModuleInitializationLevel p_level) {
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(MemoryBufferSelectionResource);
        GDREGISTER_CLASS(MemoryBufferResource);
        GDREGISTER_CLASS(ManagedBufferResource);
        GDREGISTER_CLASS(GrantPartResource);
        GDREGISTER_CLASS(MemoryGrantResource);
        GDREGISTER_CLASS(MemoryManagerResource);
        GDREGISTER_CLASS(MemoryGraphNodeResource);
        GDREGISTER_CLASS(MemoryGraphResource);
        GDREGISTER_CLASS(MemorySelectionInspector);
        GDREGISTER_CLASS(MemoryGrantInspector);
    }
#ifdef TOOLS_ENABLED
    if (p_level == godot::MODULE_INITIALIZATION_LEVEL_EDITOR) {
        // 3 Graph Authoring UIs (deferred from B5.1)
        GDREGISTER_CLASS(GrantRequestWindow);
        GDREGISTER_CLASS(ManagerSwapMigrationDialog);
        GDREGISTER_CLASS(MemoryGraphNode);
        GDREGISTER_CLASS(MemoryGraphEdit);

        // 7 Layout Visualizers
        GDREGISTER_CLASS(FlatVisualizer);
        GDREGISTER_CLASS(AoSVisualizer);
        GDREGISTER_CLASS(SoAVisualizer);
        GDREGISTER_CLASS(TiledSoAVisualizer);
        GDREGISTER_CLASS(SparseSetVisualizer);
        GDREGISTER_CLASS(RingVisualizer);
        GDREGISTER_CLASS(MemoryPageGrid);

        // 5 Ribbon & Tooltip Widgets
        GDREGISTER_CLASS(MemoryBufferTooltip);
        GDREGISTER_CLASS(BlockGrantBadge);
        GDREGISTER_CLASS(MemoryBlockButton);
        GDREGISTER_CLASS(MemoryRibbonButton);
        GDREGISTER_CLASS(MemoryRibbon);

        // 7 Buffer, Managed & Grant Views / Panels
        GDREGISTER_CLASS(MemoryBufferColumnPanel);
        GDREGISTER_CLASS(MemoryBufferLinkagePanel);
        GDREGISTER_CLASS(MemoryBufferSelectionView);
        GDREGISTER_CLASS(GrantPartView);
        GDREGISTER_CLASS(MemoryGrantView);
        GDREGISTER_CLASS(MemoryBufferView);
        GDREGISTER_CLASS(ManagedBufferView);

        // Profiler, Inspectors & Editor Plugin
        GDREGISTER_CLASS(MemoryProfiler);
        GDREGISTER_CLASS(MemoryManagerInspector);
        GDREGISTER_CLASS(MemoryGraphInspector);
        GDREGISTER_CLASS(IdeamMemoryPlugin);
    }
#endif
}

void unregister_memory_types(godot::ModuleInitializationLevel /*p_level*/) {}

} // namespace ideam::godot_ext
