# Ideam for Godot 4.7 — Rebuild Progress Tracker

Living implementation tracker for the clean-room, Pack-First 6-DLL rebuild of **Ideam for Godot 4.7** (C++26 / MSVC).

## How to Use This Tracker (CLI & Orchestrator Workflow)
- **Shorthand prompts:** Reference any ID below (e.g., *"Proceed with B1.1"* or `/port-milestone B1.1`).
- **Sizing:** Upcoming milestones (`B1.1`–`E2.2`) are scoped as self-contained slices tailored for **Orchestrator (Neon)** — Neon plans/reviews the header contracts and cycle breaks, while Hydrogen executes the file edits, XML docs, and build/verification loop.
- **Complexity tags:**
  - `Standard` — Clean, bounded porting slice; Orchestrator (Neon) can plan and execute straight through.
  - `Arch-Heavy` — Involves cross-pack interface design, cycle-breaking contracts, or major architectural refactors; present a file-by-file plan and approve the header/ABI contract before edits.
- **Status values:** `Complete` | `In Progress` | `Not Started` | `Blocked`
- **Legacy reference inputs (read-only):** `src/legacy/` (1,782 files across `core/` and `godot/`) and `legacy_doc_classes/` (368 legacy Godot XML class docs). Consult both on a targeted, per-milestone basis; treat `legacy_doc_classes/` as API/design reference only and rewrite cleanly into `src/<pack>/doc_classes/` to match refactored bindings and Godot 4.7 BBCode.
- **Done gate (every slice):** Passes `powershell -ExecutionPolicy Bypass -File scripts/agy_build.ps1 -Pack <pack>`, passes `python scripts/check_docs_sync.py --pack <pack>`, satisfies `.agents/rules/porting_rubrik.md`, and updates this file.

---

## Stage 0 — Project Skeleton & Build Infrastructure

| ID | Milestone / Drop | Target Pack(s) | Scope & Key Deliverables | Status |
| :--- | :--- | :--- | :--- | :--- |
| **0.1** | Pack-First Monorepo Skeleton | All 6 Packs | Root `SConstruct`, `scripts/pack_manifest.py`, `scripts/scons_pack_helpers.py` (MSVC `.lib` import libs & `core/` isolation), 6 `.gdextension` manifests, `.vscode/` tasks/launch/IntelliSense, `.clang-format`, `.clang-tidy`, `Doxyfile`, `scripts/check_docs_sync.py`, ADRs 0001 & 0002. | Complete |

## Stage A — Tier 0 Core (`ideam_foundation` DOD Substrate)

| ID | Milestone / Drop | Target Pack(s) | Scope & Key Deliverables | Status |
| :--- | :--- | :--- | :--- | :--- |
| **A1** | Utilities & Security | `ideam_foundation` | Folded security into `core/utilities/` (`bitset_collision.h`, `hash_and_serialization.h`, `seed_stream.h`); ported `IdeamUndoRedo`, `NodeRetargeter`, `SignalConnector` with DRY lookup helpers, modular registration, and full XML doc parity (3 classes). | Complete |
| **A2** | DOD Memory & Graphs Core | `ideam_foundation` | Ported `MemoryManagerDOD`, `MemoryGraphDOD`, `IdeamGraphDOD`, PODs, and all 14 header-only `views/*.h`; added `HardwareMemoryProfilePOD` & hardware-aware arena initialization with user overrides. | Complete |
| **A3** | GPU Compute Bridges | `ideam_foundation` | Extracted all 10 `rd_*` RenderingDevice bridges into `core/compute/`; added `compute_common.h` (std430/cache-line alignment & dispatch helpers) and `i_native_task.h` / `*_logic_traits.h` prerequisites. | Complete |
| **A4** | Lean Core Tasks & Registry Tooling | `ideam_foundation` | Ported `TaskGraphDOD` runtime + 42 domain-agnostic core task logics (trimmed from 151); upgraded pack-aware `scripts/generate_registries.py` (52 foundation logics discovered); wrote ADR `0003-task-subregistry-normalization.md`. | Complete |
| **A5** | Runtime Godot Wrappers & Wiring | `ideam_foundation` | Ported 21 runtime Memory/Graphs/Tasks Resource/Node wrappers + pack-extensible `IdeamTaskRegistry` & `TaskManifest`; wired modular registration & XML parity (24 classes total); fixed `.gdextension` dependency syntax and ClassDB default-resource warnings for clean Godot 4.7 boot. | Complete |

---

## Stage B — Tier 0 Godot Framework (`ideam_foundation` UI, Tools, XR & Editor)

### B1 — UI, Controls & Base Styling
| ID | Sub-Milestone | Pack | Profile | Scope, Legacy Sources & Cycle Breaks | Status |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **B1.1** | Core UI & 2D Controls | `ideam_foundation` | `Standard` | Port `src/legacy/core/ui/` & 2D widgets from `src/legacy/godot/controls/` (`HeatmapGrid`, `CircularGauge`, `SelectionList`, base control helpers); restore `heatmap_grid_buffer_sync`; wire registration + XML docs. | Complete |
| **B1.2** | 3D Controls & Base Styling Interface | `ideam_foundation` | `Arch-Heavy` | Port remaining 3D controls, `ThemeRegistry`, `ThemeSelector`, and hoist minimal base `Theme3DResource` / `Style3DResource` interface into `godot/controls/` (breaks `gizmos <-> design` cycle); wire registration + XML docs. | Complete |

### B2 — 5-Tier Tools Framework & Gizmos
| ID | Sub-Milestone | Pack | Profile | Scope, Legacy Sources & Cycle Breaks | Status |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **B2.1** | 5-Tier Tool Contracts & Registry | `ideam_foundation` | `Arch-Heavy` | Port core abstractions from `src/legacy/godot/tools/` (`ToolDescriptor`, `ToolContext`, `ToolRegistry`, `BridgeContract`, `WorkflowProfile`) with clean cross-DLL `IDEAM_FOUNDATION_API` exports + XML docs. | Complete |
| **B2.2** | `ToolWorkspace` & `SmartToolBase` | `ideam_foundation` | `Standard` | Port `ToolWorkspace`, `SmartToolBase`, and shared inspector/dock slot helpers (DRY consolidation); gate editor-only UI under `#ifdef TOOLS_ENABLED` + XML docs. | Complete |
| **B2.3** | Cycle-Free Gizmos & `IdeamGizmoSession` | `ideam_foundation` | `Standard` | Port `src/legacy/godot/gizmos/` against the new base `Style3DResource` interface from `B1.2` (zero `design` includes); consolidate unified `IdeamGizmoSession` redraw invalidation + XML docs. | Complete |

### B3 — First-Class XR/MR/VR & Tutorials Framework
| ID | Sub-Milestone | Pack | Profile | Scope, Legacy Sources & Cycle Breaks | Status |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **B3.1** | First-Class XR/MR/VR Substrate | `ideam_foundation` | `Standard` | Port `src/legacy/godot/vr/` into Tier 0 `ideam_foundation/godot/vr/`; decouple the 1 upward include to `games` via `ToolRegistry` / neutral interface; wire registration + XML docs. | Complete |
| **B3.2** | Tutorials Runtime & Framework | `ideam_foundation` | `Standard` | Port `src/legacy/core/tutorials/` & `godot/tutorials/` into Tier 0; decouple the 1 upward include to `linguistics`; keep bulky tutorial assets scoped to owning packs' `addons/<pack>/resources/` + XML docs. | Complete |

### B4 — Editor Core & Project Tools (`#ifdef TOOLS_ENABLED`)
| ID | Sub-Milestone | Pack | Profile | Scope, Legacy Sources & Cycle Breaks | Status |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **B4.1** | Editor Core Plugins | `ideam_foundation` | `Standard` | Port `src/legacy/godot/editor/` (`IdeamEditorPlugin`, `IdeamEditorInspectorPlugin`), strictly gated under `#ifdef TOOLS_ENABLED` and `MODULE_INITIALIZATION_LEVEL_EDITOR` + XML docs. | Complete |
| **B4.2** | Project Tools & Plugin Dependency Lifecycle | `ideam_foundation` | `Arch-Heavy` | Port `src/legacy/godot/project_tools/` (`IdeamProjectPlugin`, contribution registry) and implement central plugin dependency manifest + enable/disable cascade warnings (Section 3.4) + XML docs. | Complete |

### B5 — Foundation Visualizers, Editors & Tier 0 ABI Lock (`#ifdef TOOLS_ENABLED`)
| ID | Sub-Milestone | Pack | Profile | Scope, Legacy Sources & Cycle Breaks | Status |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **B5.1** | Memory Visualizers & `IdeamMemoryPlugin` | `ideam_foundation` | `Standard` | Port `#ifdef TOOLS_ENABLED` memory visualizers (`MemoryProfiler`, `MemoryRibbon`, AoS/SoA/Ring/SparseSet/TiledSoA visualizers) and `IdeamMemoryPlugin` + XML docs. | Not Started |
| **B5.2** | Graphs & Tasks Authoring UIs + Tier 0 Lock | `ideam_foundation` | `Standard` | Port `GraphEdit`/`GraphNode` authoring UIs, inspectors, `IdeamGraphsPlugin`, and `IdeamTasksPlugin`; verify full `template_debug` + `template_release` builds and lock Tier 0 ABI. | Not Started |

---

## Stage C — Tier 1 Spatial & Authoring (`ideam_spatial`)

### C1 — Mesh Foundation & Geometry Core
| ID | Sub-Milestone | Pack | Profile | Scope, Legacy Sources & Cycle Breaks | Status |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **C1.1** | `IdeamMesh` Core Substrate | `ideam_spatial` | `Arch-Heavy` | Stand up `src/ideam_spatial/{core,godot}/mesh/` with `SurfaceQuadMesh3D` (`surface_common.h`) and shared `SurfaceMeshUpload` (breaks both `splines <-> surfaces` and `design <-> surfaces` cycles) + XML docs. | Not Started |
| **C1.2** | `IdeamMesh` Redistributed DOD Tasks | `ideam_spatial` | `Standard` | Migrate ~30 `mesh_*` tasks (stream pack/unpack, deform, UV, boolean, decimate, fracture, geodesic, strain, ray-triangle, bounds sync) from legacy `core/tasks/` into `ideam_spatial/core/mesh/`; run `generate_registries.py` + XML docs. | Not Started |
| **C1.3** | `IdeamGeometry` Core & Godot Layer | `ideam_spatial` | `Standard` | Port `src/legacy/{core,godot}/geometry/`; route `geometry_editor_inspector_base` discovery through `ToolRegistry` (breaks `geometry <-> splines` and `geometry <-> tiles` cycles) + XML docs. | Not Started |

### C2 — Splines, Surfaces & Tiles
| ID | Sub-Milestone | Pack | Profile | Scope, Legacy Sources & Cycle Breaks | Status |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **C2.1** | `IdeamSplines` Core & Godot Nodes | `ideam_spatial` | `Standard` | Port `src/legacy/core/splines/` and core runtime `godot/splines/` nodes downward atop `mesh` & `geometry` (zero `surfaces` or `characters` includes; extract shared rope/joint PODs cleanly) + XML docs. | Not Started |
| **C2.2** | `IdeamSplines` Editor Tools, Gizmos & Tasks | `ideam_spatial` | `Standard` | Port spline authoring tools, gizmos (`#ifdef TOOLS_ENABLED`), and spline domain tasks (`ideam_spatial/core/splines/`); run `generate_registries.py` + XML docs. | Not Started |
| **C2.3** | `IdeamSurfaces` Core, Godot & Tools | `ideam_spatial` | `Standard` | Port `src/legacy/{core,godot}/surfaces/` cleanly downward atop `mesh`, `geometry`, and `splines` (no `design` back-edge; keep collider builder neutral or in `design`) + XML docs. | Not Started |
| **C2.4** | `IdeamTiles` Core, Godot & Tools | `ideam_spatial` | `Standard` | Port `src/legacy/{core,godot}/tiles/` cleanly downward atop `geometry` and `splines` + XML docs. | Not Started |

### C3 — Images & Animation Domains
| ID | Sub-Milestone | Pack | Profile | Scope, Legacy Sources & Cycle Breaks | Status |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **C3.1** | `IdeamImages` Core & 16 DOD Tasks | `ideam_spatial` | `Standard` | Stand up `src/ideam_spatial/{core,godot}/images/` absorbing all 15 `image_*` transform logics + `image_gradient_magnitude_query` from legacy `core/tasks/`; run `generate_registries.py` + XML docs. | Not Started |
| **C3.2** | `IdeamImages` Tier 3 Image Processor Workspace | `ideam_spatial` | `Standard` | Build Tier 3 Image Processor workspace and Image Domain Tools (designed to feed textures into `IdeamMaterials`'s Materializer) + XML docs. | Not Started |
| **C3.3** | `IdeamAnimation` Core & 10 IK/Skinning Tasks | `ideam_spatial` | `Standard` | Stand up `src/ideam_spatial/{core,godot}/animation/` absorbing 10 IK/skinning/constraint tasks (`omni_rotation_constraint` & `physical_animator_pd_synchronizer` move here, breaking `tasks <-> characters` cycle) + XML docs. | Not Started |

### C4 — Design & Characters (`WorkflowOrchestrator`)
| ID | Sub-Milestone | Pack | Profile | Scope, Legacy Sources & Cycle Breaks | Status |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **C4.1** | `IdeamDesign` Core, Godot & Tools | `ideam_spatial` | `Standard` | Port `src/legacy/{core,godot}/design/`; remove upward include to `loomis_ideal_male_builder.h` (register preset via factory/registry; breaks `design <-> characters` cycle) + XML docs. | Not Started |
| **C4.2** | `IdeamCharacters` Core & Domain Tools | `ideam_spatial` | `Standard` | Port `src/legacy/{core,godot}/characters/` core PODs, builders (`loomis_ideal_male_builder`), and isolated Character Domain Tools (Tier 1) + XML docs. | Not Started |
| **C4.3** | `CharacterModeler` Tier 3 `WorkflowOrchestrator` | `ideam_spatial` | `Arch-Heavy` | Refactor `CharacterModeler` into a Tier 3 `WorkflowOrchestrator` composing Tier 2 `SmartToolBase` components across `splines`/`surfaces`/`geometry`/`design`/`characters`, exposing `Scaffolds -> Topologies -> Features` as a `TaskGraphDOD` pipeline; update `CharacterModeler.xml`. | Not Started |

---

## Stage D — Tier 2 Independent Packs (`ideam_worldgen`, `ideam_runtime_sim`, `ideam_presentation`)

### D1 — World Generation & Earth Systems (`ideam_worldgen`)
| ID | Sub-Milestone | Pack | Profile | Scope, Legacy Sources & Cycle Breaks | Status |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **D1.1** | `procedural_generation` & `wave_function_collapse` | `ideam_worldgen` | `Standard` | Port both domains using foundation `seed_stream.h`; replace direct `linguistics` includes with optional registry hooks (breaks `linguistics <-> procgen` cycle) + XML docs. | Not Started |
| **D1.2** | `geomorphology` Base Domain | `ideam_worldgen` | `Standard` | Port `src/legacy/{core,godot}/geomorphology/` and associated domain tasks + XML docs. | Not Started |
| **D1.3** | `climatology` & `ecology` | `ideam_worldgen` | `Standard` | Port `src/legacy/{core,godot}/{climatology,ecology}/` downward atop `geomorphology` + XML docs. | Not Started |
| **D1.4** | `cymatics` & `quantum_darwinism` | `ideam_worldgen` | `Standard` | Port `cymatics` (optional `IdeamAudio` integration via foundation registry) and `quantum_darwinism` (downward on `procedural_generation` & `wave_function_collapse`) + XML docs. | Not Started |
| **D1.5** | `IdeamWorldStreaming` (New) | `ideam_worldgen` | `Arch-Heavy` | Implement open-world chunk streaming, HLOD, spatial partitioning, and batched `MultiMesh`/`Transform3D` instancing pools atop DOD buffers + XML docs. | Not Started |

### D2 — Runtime Simulation & Gameplay (`ideam_runtime_sim`)
| ID | Sub-Milestone | Pack | Profile | Scope, Legacy Sources & Cycle Breaks | Status |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **D2.1** | `IdeamPhysics` Core & 12 Jolt/XPBD Tasks | `ideam_runtime_sim` | `Standard` | Stand up `src/ideam_runtime_sim/{core,godot}/physics/` absorbing 12 legacy physics/Jolt/XPBD tasks + shared joint/constraint PODs (breaks `splines <-> characters` rope-bridge cycle) + XML docs. | Not Started |
| **D2.2** | `IdeamGames` Core, Godot & Shared Conditions | `ideam_runtime_sim` | `Standard` | Port `src/legacy/godot/games/` into `{core,godot}/games/`; absorb `gauge_batch_telemetry` (breaks `tasks <-> games` cycle) and host shared gameplay condition interface (breaks `games <-> narratives` cycle) + XML docs. | Not Started |
| **D2.3** | `IdeamNavigation` (New) | `ideam_runtime_sim` | `Standard` | Stand up Godot NavigationServer DOD bridge, contiguous flow fields, crowd steering (Boids/ORCA), influence maps, and WorkerThreadPool batching + XML docs. | Not Started |
| **D2.4** | `IdeamNetworking` (New) | `ideam_runtime_sim` | `Arch-Heavy` | Stand up hardware-agnostic packed/quantized wire schemas (never raw `MemoryBufferPOD`), dirty-bitset delta compression, `NetworkEntityID <-> LocalDODIndex` remapping, POD rollback ring buffers, and `strict_ieee=yes` deterministic channel + XML docs. | Not Started |

### D3 — Presentation, Visuals & Audio (`ideam_presentation`)
| ID | Sub-Milestone | Pack | Profile | Scope, Legacy Sources & Cycle Breaks | Status |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **D3.1** | `IdeamMaterials` | `ideam_presentation` | `Standard` | Port dynamic material property tweening, Materializer directory scanner, Material Themes (unified with `Theme3DResource`), and 6 shader/material tasks + XML docs. | Not Started |
| **D3.2** | `IdeamLighting` | `ideam_presentation` | `Standard` | Port `LightmapSwapper`, `LightSource3D`, and DOD lighting/GI tasks paired with foundation `rd_*` GPU compute bridges + XML docs. | Not Started |
| **D3.3** | `IdeamCinematography` | `ideam_presentation` | `Standard` | Port `CameraShadow3D`, `frustum_query_logic`, `directional_query_logic`, and DOD multi-camera rig / optional spline rail hooks + XML docs. | Not Started |
| **D3.4** | `IdeamVFX` | `ideam_presentation` | `Standard` | Stand up `src/ideam_presentation/{core,godot}/vfx/` absorbing 11 particle, trail-ribbon, and field/PDE tasks + authoring tools + XML docs. | Not Started |
| **D3.5** | `IdeamAudio` | `ideam_presentation` | `Standard` | Port `AudioStreamManager` and 7 audio DSP/spatial/spectrum tasks; expose optional registry hooks for `IdeamMesh` occlusion & `IdeamCymatics` + XML docs. | Not Started |

---

## Stage E — Tier 3 Narrative & AI (`ideam_narrative_ai`)

### E1 — Linguistics & Minds
| ID | Sub-Milestone | Pack | Profile | Scope, Legacy Sources & Cycle Breaks | Status |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **E1.1** | `IdeamLinguistics` | `ideam_narrative_ai` | `Standard` | Port `src/legacy/{core,godot}/linguistics/` decoupled from `procgen_common.h` via foundation `seed_stream.h` + XML docs. | Not Started |
| **E1.2** | `IdeamMinds` | `ideam_narrative_ai` | `Standard` | Port `src/legacy/{core,godot}/minds/` (`InformationMatrixDOD` & agent minds) + XML docs. | Not Started |

### E2 — Narratives & Communications
| ID | Sub-Milestone | Pack | Profile | Scope, Legacy Sources & Cycle Breaks | Status |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **E2.1** | `IdeamNarratives` | `ideam_narrative_ai` | `Standard` | Port `src/legacy/godot/narratives/` into `{core,godot}/narratives/` cleanly downward atop `linguistics` and `ideam_runtime_sim`'s `games` condition interface + XML docs. | Not Started |
| **E2.2** | `IdeamCommunications` | `ideam_narrative_ai` | `Standard` | Port `src/legacy/{core,godot}/communications/` downward atop `linguistics`, `minds`, and `games` (soft hook to `splines`) + XML docs. | Not Started |

---

## Active Notes & Session Handoffs
- **Next up:** `B5.1` (`Memory Visualizers & IdeamMemoryPlugin` in `ideam_foundation` — `Standard`).
- **Notes:** `B4.2` ported Project Tools & Plugin Dependency Lifecycle (`93 registered classes, 93 XML docs, 0 errors, 0 warnings`): pure C++26 DOD `core/project_tools/plugin_dependency_graph.h` (`PluginTier`, `alignas(16)` `PluginDependencyEdgePOD` / `PluginNodeStatePOD`, Kahn topological sort, `compute_enable_closure()`, `compute_disable_cascade()`, `validate_active_set()`), `PluginDependencyEntry` & `PluginDependencyManifest` (pre-seeded with the canonical 6-pack & domain DAG), `IdeamProjectContributionRegistry` (hosting manifest/hook/template contributions + central `PluginDependencyManifest`), `ProjectScriptSpec`, `ProjectResourceSpec`, `ProjectSceneNodeSpec`, `ProjectSceneSpec`, `ProjectSettingPatch`, `ProjectModuleManifest`, `ProjectBlueprintResource`, headless `ProjectScaffoldEngine`, and `#ifdef TOOLS_ENABLED` lazy-`_ready()` `ClassPickerDialog`, `ProjectBlueprintEditor`, `ProjectWorkspace` (`ObjectID`-safe shared window + modernized `res://addons/ideam_foundation/...` theme path), and `IdeamProjectPlugin` (inheriting `IdeamEditorPlugin`, observing `SceneTree` `node_added` / `node_removed` with cascade warnings, confirmation dialogs, `Ideam/Audit Plugin Dependencies`, and `EditorInterface` cascade toggling). `B4.1` ported `IdeamEditorPlugin` and `IdeamEditorInspectorPlugin` under `#ifdef TOOLS_ENABLED` and `MODULE_INITIALIZATION_LEVEL_EDITOR` (`79 registered classes, 79 XML docs, 0 errors, 0 warnings`) and re-parented `IdeamVRPlugin` and `IdeamTutorialsPlugin` onto `IdeamEditorPlugin`. `B3.2` ported the Tutorials Runtime & Framework (`77 registered classes, 77 XML docs, 0 errors, 0 warnings`). `B3.1b` added the performance-focused XR/spatial divergence suite (`65 registered classes, 65 XML docs, 0 errors, 0 warnings`). `B3.1` ported XR/VR substrate, `B2.3` ported cycle-free gizmos, and `B2.2` ported `ToolWorkspace` & `SmartToolBase`.
- **Deferred (Post-Stage E):** Stages 5 (Hard/Soft Edges & Digital Inking) and 6 (Unified 4-Domain SDF Integration) from the prior plan remain intentionally deferred until `E2.2` is complete.
