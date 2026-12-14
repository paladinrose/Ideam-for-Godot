---
trigger: model_decision
description: "Load when resolving cross-pack #includes, adding inter-pack service hooks, auditing 6-pack DLL dependencies, or comparing migrated code against src/legacy/."
---
# 6-Pack DAG & Cross-Pack Architecture

Ideam for Godot 4.7 is split into 6 DLL packs arranged in a strict 4-tier DAG:

- **Tier 0:** `ideam_foundation` (memory, graphs, core tasks, compute `rd_*`, utilities, streaming, ui, controls, tools, gizmos, vr, tutorials, editor, project_tools)
- **Tier 1:** `ideam_spatial` -> `ideam_foundation` (geometry, mesh, splines, surfaces, tiles, design, images, animation, characters)
- **Tier 2:**
  - `ideam_presentation` -> `ideam_foundation`, `ideam_spatial` (materials, lighting, cinematography, vfx, audio)
  - `ideam_runtime_sim` -> `ideam_foundation`, `ideam_spatial` (physics, navigation, networking, games)
  - `ideam_worldgen` -> `ideam_foundation`, `ideam_spatial` (procedural_generation, wave_function_collapse, geomorphology, climatology, ecology, cymatics, quantum_darwinism, world_streaming)
- **Tier 3:** `ideam_narrative_ai` -> `ideam_foundation`, `ideam_runtime_sim` (linguistics, minds, narratives, communications; soft hooks only to `ideam_spatial`)

## Cross-Pack Decoupling Rules
- Never introduce upward or circular DLL link edges or `#include`s between sibling packs.
- Optional cross-pack integrations (e.g., `Audio <-> Cymatics`, `Audio <-> Mesh`, `VR <-> Games`, `Tutorials <-> Linguistics`, `Geometry <-> Splines/Tiles`) MUST go through Tier 0 `ToolRegistry`, `IdeamTaskRegistry`, `IdeamProjectContributionRegistry`, or abstract interfaces (`ClassDB::instantiate` / `Object::call` for soft hooks).

## Legacy Debugging Comparison
- Before the 6-DLL split, most of `src/legacy/` (`core/` + `godot/`) was tested and working in Godot.
- When debugging regressions, missing registrations, or cycle-break behavior, consult `legacy_doc_classes/legacy_project_plugin_files/REBUILD_TRACKER.md` to verify intentional migration changes/cycle-breaks, and compare targeted files in `src/legacy/` and `legacy_doc_classes/`.
