---
trigger: model_decision
description: "Load when porting files from src/legacy/ or referencing legacy_doc_classes/, resolving cross-pack #includes, or breaking circular dependencies across the 6 Ideam DLL packs."
---
# 6-Pack DAG & Circular Dependency Breaks
> **Legacy Reference Layout (read-only):** `src/legacy/` (`core/` + `godot/`, 1,782 files) and `legacy_doc_classes/` (368 XML class docs) reflect the old monolithic layout. Treat domain/module labels in legacy XMLs (e.g., `IdeamUtilities`, `IdeamControls`) as historical context only—always place ported classes and XML docs in their target pack below.

- **Tier 0:** `ideam_foundation` (memory, graphs, ~30 core tasks, compute `rd_*`, utilities+security, ui, controls, tools, gizmos, vr, tutorials, editor, project_tools)
- **Tier 1:** `ideam_spatial` -> `ideam_foundation` (geometry, mesh, splines, surfaces, tiles, design, images, animation, characters)
- **Tier 2:** `ideam_presentation`, `ideam_runtime_sim`, `ideam_worldgen` -> `ideam_foundation`, `ideam_spatial`
- **Tier 3:** `ideam_narrative_ai` -> `ideam_foundation`, `ideam_runtime_sim` (soft hooks only to `ideam_spatial`)

## Mandatory Cycle Breaks When Porting
- `gizmos <-> design`: Base `Theme3DResource`/`Style3DResource` lives in `ideam_foundation/godot/controls/` or `tools/`.
- `vr -> games` & `tutorials -> linguistics`: Decouple upward includes; both live in `ideam_foundation`.
- `geometry <-> splines/tiles`: Route inspector discovery via `ToolRegistry`.
- `splines/design <-> surfaces`: Host `SurfaceQuadMesh3D` (`surface_common.h`) and `SurfaceMeshUpload` in `ideam_spatial/core/mesh/`.
- `tasks <-> characters`: Move `omni_rotation_constraint` & `physical_animator_pd_synchronizer` to `ideam_spatial/core/animation/`.
- `tasks <-> games`: Move `gauge_batch_telemetry` to `ideam_runtime_sim/core/games/`.
- `linguistics <-> procedural_generation`: Use foundation `seed_stream.h` in `ideam_foundation/core/utilities/`; connect optional linguistic metadata via registry.
- Cross-pack optional integrations (e.g., `IdeamAudio <-> IdeamCymatics`) MUST go through `ToolRegistry`/`TaskRegistry` or abstract interfaces—never hard DLL link edges.