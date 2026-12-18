# **Ideam for Godot 4.7 — Project Overhaul, DOD-First Architecture & Documentation Plan**

# **1\. Executive Overview & Governing Axioms**

This living master plan guides the architectural reset, piece-by-piece clean-room rebuild, and three-tier documentation overhaul of **Ideam for Godot** (targeting Godot 4.7 and C++26, formerly Ideam Core Extension 4.7). Rather than continuing to bolt new features onto a single monolithic extension, this effort rebuilds the ecosystem inside a clean Pack-First, 6-DLL monorepo centered around our Data-Oriented Design (DOD) core—Memory, Graphs, and Tasks—while elevating our Tools framework into a task-driven, plugin-modular platform.

**Legacy Codebase Baseline (Audit Snapshot of Original Monolith):**

* **Source Footprint:** 2,072 C++ files (\~410K lines total: 547 headers and 424 source files in legacy `src/core/`; 403 headers and 402 source files in legacy `src/godot/`).  
* **Godot Class Surface:** 483 registered Godot classes (`GDREGISTER_*` entries in legacy `src/register_types.cpp`).  
* **Documentation Coverage:** 368 XML class files in legacy `doc_classes/` (\~115 registered classes undocumented; existing entries such as `CharacterModeler.xml` drifted from current implementations) and 1 standalone architecture document (`docs/Ideam_Core_Extension_Architecture.md`).  
* **Task Registry Footprint:** 466 auto-generated sub-registry `.cpp` files (99 in `transform_reg/`, 13 in `metadata_reg/`, 37 in `query_reg/`, and 317 across `src/core/tasks/domains/*/registration/`), driving MSVC `/bigobj` and `/PDBPAGESIZE:32768` requirements.  
* **Core-to-Godot Coupling:** 920 of the 922 `godot_cpp` references inside legacy `src/core/` were isolated to `src/core/tasks/` (plus 2 in `src/core/memory/`). All other `src/core/<domain>/` libraries were already decoupled from `godot_cpp`.

**Governing Axioms (Priority Order):**

1. **DOD First:** Treat the legacy extension as a working roadmap and tighten every subsystem around the DOD memory backend (`MemoryManagerDOD`, `IdeamGraphDOD`, `TaskGraphDOD`). Automate hardware complexity—cache-line alignment (`alignas(64)`), SIMD ISA targeting (`sse2`, `avx2`, `avx512`, `neon`), word/page alignment, and value-type byte sizes—via disciplined build profiles and VS Code tooling. Every other goal is secondary to preserving a high-performance, SIMD- and GPU-friendly DOD backend.  
2. **KISS (Keep It Simple, Stupid):** Identify the highest-frequency workflows, clarify their core intent, strip out redundant ceremony, and decouple seldom-used features from hot paths and core headers.  
3. **DRY (Don't Repeat Yourself):** Consolidate duplicated mesh uploaders, gizmo redraw plumbing, inspector boilerplate, task registration glue, and math utilities into shared, well-documented common libraries.

**Scope & Sequencing Note:**  
Stages 5 (Hard/Soft Edges & Digital Inking) and 6 (Unified 4-Domain SDF Integration) from the prior Architecture-First Implementation Plan are intentionally deferred until this core overhaul, pack migration, task domain cleanup, and documentation foundation are complete. Stages 1–4 (`ToolWorkspace`/Inspector, Gizmos/Splines, CharacterModeler refactor, VR workflow) will be executed in alignment with the updated Tier 3 `WorkflowOrchestrator` and Plugin Dependency architecture defined below.

# **2\. Core Architectural Pillars & Strategic Goals**

## **2.1 DOD-Forward Tooling & Hardware-Aware Environment**

* **VS Code & Multi-Architecture Build Infrastructure (Skeleton Established):** The new `Ideam for Godot/` monorepo ships with `Ideam_for_Godot.code-workspace`, `.vscode/` (`tasks.json`, `launch.json`, `c_cpp_properties.json`, `settings.json`), and a modular `SConstruct` \+ `scripts/pack_manifest.py` \+ `scripts/scons_pack_helpers.py` pipeline. It supports selective pack builds (`packs=all|<pack>`), OS/target/SIMD matrices (`avx2`, `sse2`, `avx512`, `native`, `neon`), `strict_ieee=yes`, `lto=yes`, vectorization audit reports (`vec_report=yes`), fast-dev builds (`build_docs=no fast_link=yes`), and `compiledb=yes` generation. Local Godot 4.7 binaries reside in `executable/` and debug directly against `godot-project/`.  
* **Smart Hardware-Aware Memory Initialization:** Upgrade `MemoryManagerDOD` and its Godot initialization wrappers to query host hardware characteristics at startup (total physical RAM, available free RAM, CPU logical core count for `WorkerThreadPool`, cache-line size, and `RenderingDevice` GPU memory/compute limits) and automatically scale the master memory arena and pool budgets—with clean user overrides for low-memory targets or heavy authoring sessions.  
* **Native WorkerThreadPool & Compute Shader Alignment:** Ensure DOD views, POD buffers, and SSBO staging layouts align natively to CPU cache lines (64-byte) and GPU `std430` rules so tasks move seamlessly between single-threaded CPU, `WorkerThreadPool` parallel dispatch, and `RenderingDevice` compute shaders.

## **2.2 Cleaner Task Domains & Sub-Registry Rationalization**

* **Distribute Core Tasks Into Proper Domains:** Move domain-specific logic out of legacy `src/core/tasks/{transform_logic,metadata_logic,query_logic}/` into their owning packs and domains (`src/<pack>/core/<domain>/`). Only genuinely domain-agnostic primitives (e.g., generic buffer copy, sort, scatter, bitset compaction, graph routing, and generic RD/`WorkerThreadPool` execution primitives) remain in `src/ideam_foundation/core/tasks/`.  
* **Tame Template & Sub-Registry Explosion:** Replace the 466 auto-generated sub-registry `.cpp` files from legacy `generate_registries.py` with the pack-aware `scripts/generate_registries.py` pipeline. Collapse redundant C++ type permutations onto a compact canonical set of SIMD-friendly internal layouts (`float32`, `int32`, `uint32`, `float64`, `vec2/3/4`) with lightweight conversion at the Godot `Variant` boundary, and replace compile-time template parameters with runtime descriptor structs where only stride or element count varies.

## **2.3 Task-Driven 5-Tier Tool Architecture**

* **Task-Ready Domain "Lego Blocks":** Within every Domain Tool (Tier 1), identify the discrete, composable user operations that should be exposed as Task-Graph-ready nodes/steps—without forcing every internal helper method into a task logic struct.  
* **Elevate Multi-Domain Tools to Tier 3 Workflow Orchestrators:** Reclassify multi-domain studios such as `CharacterModeler` from mischaracterized Domain Tools into Tier 3 `WorkflowOrchestrator` implementations that compose Tier 2 `SmartToolBase` components across domains (Splines, Surfaces, Geometry, Design, Characters). Extract any purely character-specific authoring operations into isolated Character Domain Tools.  
* **Expose Authoring Pipelines as Task Graphs:** Represent multi-layer assembly pipelines (such as `CharacterModeler`'s Scaffolds \-\> Topologies \-\> Features hierarchy) using the same `TaskGraphDOD` pattern so users can inspect, modify, and extend authoring workflows non-destructively.

## **2.4 Full Godot DOD Support**

* **Comprehensive Engine Coverage:** Systematically catalog Godot Node and Resource types where DOD batching provides real value (e.g., `Node3D`/`Transform3D`, `MeshInstance3D`/`ArrayMesh`/`MultiMesh`, `Skeleton3D`, `PhysicsBody3D`/`CollisionShape3D`, `GPUParticles3D`, `AudioStreamPlayer`/`AudioBus`, `Image`/`Texture2DRD`, `ShaderMaterial`, `Control`/UI telemetry).  
* **Dual-Master Discipline:** Maintain friendly, idiomatic Godot OOP Nodes and Resources at the surface for scene-tree interoperability while backing bulk computation, simulation, and procedural generation with zero-overhead DOD buffers and `TaskGraphHost` bridges.

# **3\. Plugin Dependency Map (Audited Legacy Baseline)**

*Baseline Scope Note: This map captures the ground-truth C++ `#include` dependencies across all 31 active modules in the legacy repository (25 Godot plugins with `ideam_*_plugin.h` entry points plus 6 shared foundation modules: `controls`, `gizmos`, `security`, `tools`, `ui`, `utilities`). Use this matrix as the checklist for breaking cycles during the clean-room port into the 6-pack skeleton.*

## **3.1 Key Architectural Takeaways From the Audit**

* **Clean Universal Substrate:** Almost every domain plugin depends on `memory`, `tasks`, `graphs`, `utilities`, `tools`, and `editor` (plus `gizmos`/`controls` for spatial/UI tools). This confirms `memory` \+ `graphs` \+ `tasks` \+ shared UI/Tools/Gizmos/XR/Tutorials form an unambiguous Tier 0 foundation (`ideam_foundation`).  
* **Natural Domain Clusters Already Exist:** Even before cleanup, the real include graph clusters naturally into three largely independent upper branches:  
  * **Spatial & Authoring (`ideam_spatial`):** `geometry` \-\> `splines`, `tiles`, `surfaces` \-\> `design` \-\> `characters`  
  * **Worldgen & Simulation (`ideam_worldgen`):** `geomorphology` \-\> `climatology`, `ecology`; `procedural_generation` \-\> `wave_function_collapse` \-\> `quantum_darwinism`; `cymatics` (standalone on foundation)  
  * **Narrative, Minds & Gameplay (`ideam_runtime_sim` / `ideam_narrative_ai`):** `linguistics` \+ `minds` \-\> `narratives`, `games`, `communications`  
* **12 Direct Circular Dependencies Identified:** All 12 are surgical and small (9 of the 12 are caused by just 1 to 3 `#include` lines). Breaking these back-edges as files are ported enforces a strict DAG across all 6 DLLs.

## **3.2 Complete Audited Domain & Plugin Dependency Matrix**

| Tier | Module / Plugin | Legacy Files | Domain Dependencies (Non-Foundation) | Foundation & Shared Links |
| :---- | :---- | :---- | :---- | :---- |
| Tier 0 (Foundation UI/Utils) | utilities, security, ui | 8 | None | Root utilities & primitives |
| Tier 0 (Foundation UI/Utils) | controls | 26 | None | ui, utilities |
| Tier 0 (Foundation UI/Utils) | tools (5-Tier Framework) | 25 | None | controls, utilities |
| Tier 0 (Foundation UI/Utils) | gizmos | 12 | design (1 — cycle back-edge) | tools |
| Tier 0 (Foundation UI/Utils) | editor | 4 | None | tools, gizmos, utilities |
| Tier 0 (Foundation UI/Utils) | project\_tools | 14 | None | tools, editor, utilities |
| Tier 1 (DOD Core) | memory | 94 | None | graphs (6 — co-dependent), controls, tools, editor, utilities, security |
| Tier 1 (DOD Core) | graphs | 18 | None | memory (4 — co-dependent), editor, controls |
| Tier 1 (DOD Core) | tasks | 360 | characters (2 — cycle), games (1 — cycle) | memory (804), graphs, controls, tools, utilities, editor |
| Tier 2 (Base Domains) | geometry | 97 | splines (2 — cycle), tiles (1 — cycle) | memory, tasks, graphs, tools, controls, gizmos, editor, utilities |
| Tier 2 (Base Domains) | geomorphology | 46 | None | memory, tasks, tools, gizmos, editor, utilities |
| Tier 2 (Base Domains) | cymatics | 40 | None | memory, tasks, tools, controls, gizmos, editor |
| Tier 2 (Base Domains) | procedural\_generation | 49 | linguistics (3 — cycle) | memory, tasks, graphs, tools, editor, utilities |
| Tier 2 (Base Domains) | linguistics | 49 | procedural\_generation (2 — cycle) | memory, tasks, graphs, editor, utilities |
| Tier 3 (Composite Domains) | splines | 143 | geometry (29), surfaces (3 — cycle), characters (1 — cycle) | memory, tasks, graphs, gizmos, tools, editor, utilities |
| Tier 3 (Composite Domains) | surfaces | 35 | splines (10), geometry (1), design (1 — cycle) | tools, gizmos, editor, utilities |
| Tier 3 (Composite Domains) | tiles | 83 | geometry (38), splines (18) | memory, tasks, graphs, tools, gizmos, editor, utilities |
| Tier 3 (Composite Domains) | climatology | 44 | geomorphology (2) | memory, tasks, tools, gizmos, editor |
| Tier 3 (Composite Domains) | ecology | 44 | geomorphology (2) | memory, tasks, tools, gizmos, editor |
| Tier 3 (Composite Domains) | wave\_function\_collapse | 31 | procedural\_generation (12) | memory, tasks, graphs, tools, editor, utilities |
| Tier 3 (Composite Domains) | minds | 53 | None | memory, tasks, graphs, editor, utilities |
| Tier 3 (Composite Domains) | games | 152 | splines (2), narratives (1 — cycle), project\_tools (1) | memory, tasks, graphs, controls, editor, utilities |
| Tier 4 (Top-Level & Packs) | design | 71 | splines (5), surfaces (1 — cycle), geometry (1), procedural\_generation (1), linguistics (1), characters (1 — cycle) | memory, tasks, tools, gizmos, editor, utilities |
| Tier 4 (Top-Level & Packs) | characters | 67 | design (9), surfaces (3), linguistics (2), splines (1) | memory, tasks, tools, gizmos, editor, utilities |
| Tier 4 (Top-Level & Packs) | quantum\_darwinism | 44 | procedural\_generation (10), wave\_function\_collapse (4) | memory, tasks, graphs, tools, editor, utilities |
| Tier 4 (Top-Level & Packs) | narratives | 92 | linguistics (3), games (1 — cycle) | memory, tasks, graphs, tools, editor, utilities |
| Tier 4 (Top-Level & Packs) | communications | 39 | linguistics (5), minds (3), splines (3), games (1) | memory, tasks, graphs, editor, utilities |
| Tier 4 (Top-Level & Packs) | vr | 12 | games (1 — upward link to decouple) | controls, tools, gizmos, editor, utilities |
| Tier 4 (Top-Level & Packs) | tutorials | 23 | linguistics (1 — upward link to decouple) | tools, controls, graphs, editor, utilities |

## **3.3 Audited Circular Dependencies & Recommended DAG Fixes**

| Cycle Pair | Legacy Offending Back-Edge File(s) | Severity | Recommended Clean Break |
| :---- | :---- | :---- | :---- |
| tasks \<-\> characters (16 vs 2\) | `core/tasks/transform_logic/omni_rotation_constraint_transform_logic.h` and `physical_animator_pd_synchronizer_transform_logic.h` include `core/characters/character_common.h` | Easy (2 files) | Move both task logics into `ideam_spatial/core/animation/`. |
| tasks \<-\> games (61 vs 1\) | `core/tasks/transform_logic/gauge_batch_telemetry_transform_logic.h` includes `godot/games/ui/game_property_gauge.h` | Easy (1 file) | Move into `ideam_runtime_sim/core/games/` (or decouple via `ideam_foundation` controls gauge interface). |
| geometry \<-\> splines (2 vs 29\) | `godot/geometry/editor/geometry_editor_inspector_base.cpp` and `geometry_resource.cpp` include `godot/splines/ideam_splines_plugin.h` | Easy (2 files) | Route editor/inspector discovery through `ToolRegistry` instead of including downstream plugin headers. |
| geometry \<-\> tiles (1 vs 38\) | `godot/geometry/editor/geometry_editor_inspector_base.cpp` includes `godot/tiles/ideam_tiles_plugin.h` | Easy (1 file) | Route editor/inspector discovery through `ToolRegistry`. |
| design \<-\> characters (9 vs 1\) | `godot/design/metamorphic_container_3d.cpp` includes `core/characters/loomis_ideal_male_builder.h` | Easy (1 file) | Move the character demo/preset hook into `characters` or register via factory/registry. |
| splines \<-\> characters (1 vs 1\) | `core/tasks/domains/splines/transform_logic/spline_physics_rope_bridge_transform_logic.h` includes `core/characters/character_common.h` | Easy (1 file) | Extract shared joint/constraint POD structs out of `character_common.h` into a shared physics/geometry common header. |
| gizmos \<-\> design (2 vs 1\) | `godot/gizmos/ideam_gizmo_style_resolver.cpp` includes `godot/design/style_3d_resource.h` | Easy (1 file) | Move `Theme3DResource`/`Style3DResource` (or a minimal base style interface) down into `ideam_foundation/godot/controls/` or `tools/`. |
| splines \<-\> surfaces (3 vs 10\) | `core/splines/csg_spline_3d.h`, `spline_cage_3d.h`, and `godot/splines/spline_3d/csg_spline_node_3d.h` include `surface_common.h` / `surface_network_resource.h` | Moderate (3 files) | Move core `SurfaceQuadMesh3D` POD/mesh container (`surface_common.h`) down into `ideam_spatial/core/mesh/` (or `geometry/`) so both `splines` and `surfaces` depend downward. |
| design \<-\> surfaces (1 vs 1\) | `core/design/form_scaffold.h` \-\> `surface_common.h`; `godot/surfaces/spline_collider_builder.h` \-\> `form_scaffold_resource.h` | Moderate (2 files) | Resolved automatically by moving `surface_common.h` to `mesh`/`geometry` and keeping collider building in `design` (or using a neutral scaffold interface). |
| games \<-\> narratives (1 vs 1\) | `godot/games/gameplay/gameplay_rule.h` \-\> `narratives/helpers/gameplay_condition.h`; `narrative_task_host.cpp` \-\> `data_oriented_game.h` | Easy (2 files) | Enforce `ideam_narrative_ai` \-\> `ideam_runtime_sim` direction: move the shared condition interface into `ideam_runtime_sim/godot/games/` (or `ideam_foundation`). |
| linguistics \<-\> procedural\_generation (2 vs 3\) | `linguistics_common.h` and `linguistic_object_profiler.h` include `procgen_common.h`; `procedural_generation` includes `sememe_resource.h` & `metadata_linguistics_manager.h` | Moderate (2 files) | Extract seeded RNG/sampling helpers out of `procgen_common.h` into `ideam_foundation/core/utilities/`, and connect optional linguistic metadata hooks via `ToolRegistry` / foundation interfaces so `ideam_worldgen` never hard-links `ideam_narrative_ai`. |
| memory \<-\> graphs (4 vs 6\) | `ideam_graph_dod.h` / `ideam_graph_resource.h` and `memory_manager_dod` / `memory_graph` cross-include each other | Architectural (Keep Together) | Intentional tight co-dependence (`MemoryGraphDOD` \+ `MemoryManagerDOD`): permanently co-located in `ideam_foundation`. |

## **3.4 Plugin Enable/Disable Lifecycle Rules (To Implement)**

* **Dependency Declaration:** Each plugin registers its hard dependencies (required to enable) and optional integrations (activated automatically if present) in a central dependency manifest.  
* **Enable Cascade:** Enabling a plugin (e.g., `IdeamSplines`) checks its transitive dependencies (`IdeamGeometry`, Foundation) and prompts to enable any disabled parents first.  
* **Disable Cascade Warning:** Disabling a foundational plugin (e.g., `IdeamGeometry`) computes reverse-topological dependents and displays an explicit confirmation listing every plugin that will also be disabled (`IdeamSplines`, `IdeamSurfaces`, `IdeamTiles`, `IdeamDesign`, `IdeamCharacters`).

# **4\. Pack-First Repository Layout & Multi-DLL Architecture**

To eliminate monolithic link bottlenecks, enable per-pack plugin loading, and allow SIMD-specialized builds (`avx2`, `avx512`, `sse2`, `neon`) without paying the \~80–150 MB godot-cpp glue duplication cost of 25+ micro-DLLs, Ideam for Godot uses a Pack-First single-monorepo layout split into 6 tiered core libraries.

Crucially, both XR/MR/VR (vr) and the Tutorials framework (tutorials) are first-class Tier 0 citizens directly inside `ideam_foundation`:

* **First-Class 2D / 3D / XR Paradigm:** XR/MR/VR sits at the foundation level on equal footing with 2D and 3D so every downstream DLL and plugin natively supports XR authoring and XR gameplay.  
* **Foundational Tutorials Framework, Distributed Tutorial Assets:** The Tutorials runtime/framework lives in `ideam_foundation` alongside `tools`, while bulky tutorial content and assets ship inside each owning pack's `godot-project/addons/<pack>/resources/` folder.

## **4.1 Finalized 6-Pack Multi-DLL Architecture**

| Library (DLL / Shared Lib) | DAG Tier | Included Modules & Domains | Upstream DLL Dependencies | Typical Usage & SIMD Priority |
| :---- | :---- | :---- | :---- | :---- |
| `ideam_foundation` | Tier 0 (Root) | `memory`, `graphs`, `tasks` (\~30 core primitives \+ scheduler), `compute` (10 `rd_*` GPU bridges), `utilities` (absorbing 1-file `security` \+ serialization), `ui`, `controls`, `tools` (5-Tier Framework), `gizmos`, `vr` (First-Class XR/MR/VR substrate), `tutorials` (Tutorials framework), `editor` (`#ifdef TOOLS_ENABLED`), `project_tools` | None (Root ABI & single DOD arena owner) | Always loaded. Highest SIMD priority (`avx2`/`avx512`/`neon`). First-class 2D/3D/XR & integrated help/tutorial foundation. |
| `ideam_spatial` | Tier 1 | `geometry`, `mesh` (new — `SurfaceQuadMesh3D` & `SurfaceMeshUpload`), `splines`, `surfaces`, `tiles`, `design`, `images` (new), `animation` (new), `characters` (Tier 3 `WorkflowOrchestrator`) | `ideam_foundation` | Core 2D/3D modeling, rigging, image synthesis & authoring. Highest SIMD priority. |
| `ideam_presentation` | Tier 2 | `materials` (Materializer, Material Themes, dynamic shader params), `lighting` (`LightmapSwapper`, `LightSource3D`, DOD GI), `cinematography` (`CameraShadow3D`, frustum/director rigs), `vfx` (particles, ribbons, fluid/PDE fields), `audio` (`AudioStreamManager`, DSP, ray-traced acoustics) | `ideam_foundation, ideam_spatial` | Real-time visuals, audio & rendering polish. High SIMD / GPU Compute priority. |
| `ideam_runtime_sim` | Tier 2 | `physics` (Jolt/XPBD/collision/raycasts), `navigation` (flow fields, crowds, navmesh DOD), `networking` (hardware-agnostic wire schema, delta sync, rollback), `games` | `ideam_foundation, ideam_spatial` | Core runtime gameplay, multiplayer & simulation. High SIMD priority (with optional `strict_ieee=yes` deterministic mode for networking). |
| `ideam_worldgen` | Tier 2 | `procedural_generation`, `wave_function_collapse`, `geomorphology`, `climatology`, `ecology`, `cymatics`, `quantum_darwinism`, `world_streaming` (new — chunk streaming, HLOD, MultiMesh instancing) | `ideam_foundation, ideam_spatial` | Procedural worlds, earth systems & open-world streaming. Unloaded in non-worldgen projects. |
| `ideam_narrative_ai` | Tier 3 | `linguistics`, `minds`, `narratives`, `communications` | `ideam_foundation, ideam_runtime_sim (soft hooks to ideam_spatial)` | RPGs, agents, dialogue & narrative simulations. Unloaded in pure action/tool projects. |

*Note on Cross-Pack Optional Integrations: Whenever a higher-tier pack optionally integrates with a sibling pack (for example, `ideam_presentation`'s `IdeamAudio` pairing with `ideam_worldgen`'s `IdeamCymatics`, or `IdeamWorldStreaming` syncing with `IdeamNetworking`), connect them through `ideam_foundation`'s `ToolRegistry` / `TaskRegistry` or clean C++ abstract interfaces rather than hard link-time DLL dependencies.*

## **4.2 Pack-First Repository Layout & Build Enforcement**

The new `Ideam for Godot/` repository enforces pack boundaries and `core/` vs. `godot/` isolation directly at compile time:

* **Top-Level Structure:**  
  * `.vscode/` — Standardized VS Code `tasks.json`, `launch.json`, `c_cpp_properties.json`, and `settings.json` (plus root `Ideam_for_Godot.code-workspace`).  
  * `executable/` — Local Godot 4.7 editor and console executables (gitignored).  
  * `godot-cpp/` — Godot 4.7 C++ bindings (compiled once and linked by all 6 packs).  
  * `godot-project/addons/<pack>/` — Contains `<pack>.gdextension`, `lib/` (compiled `.dll`/`.lib`/`.so`/`.framework` output), and `resources/` (pack-local themes, tutorials, icons, and assets).  
  * `scripts/` — `pack_manifest.py` (single source of truth for pack DAG, export macros, domains, and core bridges), `scons_pack_helpers.py`, `check_docs_sync.py`, and `generate_registries.py`.  
  * `docs/` — Diátaxis documentation (`tutorials/`, `how-to/`, `reference/`, `explanation/`, `adr/`).  
  * `src/external/` — Shared third-party vendor headers (`glm/`, `FastNoiseLite.h`).  
  * `src/<pack>/` — Self-contained pack root containing `SConscript`, `export.h`, `register_types.{h,cpp}`, `doc_classes/` (compiled exclusively into that pack's editor DLL), `core/<domain>/`, and `godot/<domain>/`.  
* **Compiler-Enforced Boundaries (`scripts/scons_pack_helpers.py`):**  
  * Each pack's `SConscript` only adds `#src/<pack>`, `#src/external`, and declared upstream `#src/<dep>` paths to `CPPPATH`. Attempting to `#include` a higher-tier or sibling pack header fails compilation immediately.  
  * Pure `core/` translation units compile with a cloned environment that strips all `godot-cpp` include paths—only explicitly whitelisted bridge folders (`memory`, `tasks`, `compute` inside `ideam_foundation`) receive `godot-cpp` headers.  
  * On Windows/MSVC, `scons_pack_helpers.py` overrides `godot-cpp`'s default by setting `pack_env["no_import_lib"] = False` so MSVC always emits `.lib` import libraries alongside each `.dll`, allowing downstream packs to link cleanly without `LNK1107` errors.

## **4.3 Cross-DLL Performance, Memory & ABI Rules**

Running a `TaskGraphDOD` across 3–4 DLLs incurs **0% inner-loop performance penalty** and **0 bytes of DOD arena duplication** provided every library obeys these five rules:

* **Golden Rule — Header-Only Hot Helpers, Batch-Only DLL Boundaries:** Never call an exported cross-DLL function inside a per-element loop (the compiler cannot inline across DLL boundaries, which blocks SIMD vectorization). Keep tiny math, SIMD, and DOD view/iterator helpers inline in shared headers; only coarse batch entry points (`INativeTask::execute()`, arena alloc/free, registry lookup) cross DLL boundaries (\~1–3 ns per task node).  
* **Single Master Arena Ownership (Windows CRT Safety):** `ideam_foundation` exclusively owns `MemoryManagerDOD` allocations and frees. Downstream DLLs operate directly in-place on raw views/spans/handles into that single arena—never `new` in one DLL and `delete` in another.  
* **Stable Cross-DLL ABI Types:** Pass POD structs (with `static_assert(std::is_trivially_copyable_v<T>)`), integer handles, RIDs, raw pointer+length spans, and stable C++ interfaces across DLL boundaries. Avoid transferring ownership of STL containers (`std::vector`, `std::string`) or raw `godot::Ref<T>` internals across DLL boundaries.  
* **Explicit Symbol Export Macros & Hidden Visibility:** Every pack defines its own `src/<pack>/export.h` macro (`IDEAM_FOUNDATION_API`, `IDEAM_SPATIAL_API`, `IDEAM_PRESENTATION_API`, `IDEAM_RUNTIME_SIM_API`, `IDEAM_WORLDGEN_API`, `IDEAM_NARRATIVE_AI_API`) controlled by per-pack `IDEAM_<PACK>_EXPORTS` defines in `SConscript`, paired with `-fvisibility=hidden -fvisibility-inlines-hidden` on GCC/Clang.  
* **Editor vs. Runtime Stripping:** Gate all authoring UI (`ToolWorkspace` subclasses, inspectors, gizmo editors, tutorial editors) and `GodotCPPDocData` behind `#ifdef TOOLS_ENABLED` and `MODULE_INITIALIZATION_LEVEL_EDITOR` so `template_release` game exports ship lean runtime-only binaries.

## **4.4 Clean-Room Rebuild Sequence (Piece-by-Piece Migration)**

With the 6-pack skeleton already built and linking cleanly in Godot 4.7, we rebuild the codebase **bottom-up, one domain slice at a time**, applying the 7-point rubric (Section 7\) and writing lock-step Doxygen \+ XML docs as each slice lands:

1. **Stage A — Tier 0 Core (`ideam_foundation`):** Port `utilities` (absorbing `security`), `memory` (with hardware-aware initialization), `graphs`, `compute`, and the lean \~30-file core `tasks` runtime \+ compact `scripts/generate_registries.py`. Verify clean build and unit/smoke tests.  
2. **Stage B — Tier 0 Godot Framework (`ideam_foundation`):** Port `ui`, `controls` (absorbing base `Theme3DResource`/`Style3DResource` interface), `tools` (5-tier framework), `gizmos` (cycle-free), `vr` (decoupled from `games`), `tutorials` (decoupled from `linguistics`), `editor`, and `project_tools`. Lock the Tier 0 ABI.  
3. **Stage C — Tier 1 Spatial & Authoring (`ideam_spatial`):** Stand up `mesh` (with shared `SurfaceQuadMesh3D` & `SurfaceMeshUpload`) and `geometry`, then port `splines`, `surfaces`, `tiles`, `design`, `images`, `animation`, and `characters` (refactored as a Tier 3 `WorkflowOrchestrator`).  
4. **Stage D — Tier 2 Independent Packs (`ideam_worldgen`, `ideam_runtime_sim`, `ideam_presentation`):** Port `ideam_worldgen` (plus `world_streaming`), `ideam_runtime_sim` (`physics`, `navigation`, `networking`, `games`), and `ideam_presentation` (`materials`, `lighting`, `cinematography`, `vfx`, `audio`) in parallel or priority order, distributing legacy core tasks straight into their permanent homes.  
5. **Stage E — Tier 3 Narrative & AI (`ideam_narrative_ai`):** Port `linguistics`, `minds`, `narratives`, and `communications` cleanly atop `ideam_foundation` and `ideam_runtime_sim`.

## **4.5 Old-to-New Directory Migration Map (Quick Reference)**

Use this lookup table throughout the multi-week rebuild to map every legacy folder and file from *Ideam Core Extension 4.7* to its exact destination in *Ideam for Godot*.

### **Project Root, Tooling & Addon Paths**

| Legacy Path (Ideam\_Core\_Extension\_4\_7) | New Path (Ideam for Godot) | Notes |
| :---- | :---- | :---- |
| `Ideam_Core_Extension.code-workspace` | `Ideam_for_Godot.code-workspace` | Renamed for new project root |
| `SConstruct` | `SConstruct` \+ `src/<pack>/SConscript` | Modularized via `scripts/pack_manifest.py` & `scripts/scons_pack_helpers.py` |
| `generate_registries.py` | `scripts/generate_registries.py` | Pack-aware compact registry generator |
| `modernize_headers.py` | `scripts/` (retire or move if needed) | One-off migration script; superseded by `.clang-format`/`.clang-tidy` |
| `doc_classes/*.xml` | `src/<pack>/doc_classes/*.xml` | Scoped per pack so each editor DLL embeds only its own docs |
| `docs/Ideam_Core_Extension_Architecture.md` | `docs/{tutorials,how-to,reference,explanation,adr}/` | Reorganized into Diátaxis \+ ADRs |
| `src/register_types.{h,cpp}` | `src/<pack>/register_types.{h,cpp}` | Split into 6 pack entry points \+ per-domain registration units |
| `src/external/` | `src/external/` | Unchanged (`glm/`, `FastNoiseLite.h`) |
| `godot-project/addons/ideam_core_extension/` | `godot-project/addons/<pack>/` | 6 addon folders, each with `<pack>.gdextension`, `lib/`, and `resources/` |
| `executable/` | `executable/` | Unchanged (local Godot 4.7 editor & console binaries) |

### **Legacy `src/core/` & `src/godot/` Domain Mapping**

| Legacy src/core/ & src/godot/ Path | Target Pack | New Destination Path(s) | Migration Notes |
| :---- | :---- | :---- | :---- |
| `core/memory/, godot/memory/` | `ideam_foundation` | `src/ideam_foundation/core/memory/`, `src/ideam_foundation/godot/memory/` | Whitelisted core-to-Godot bridge; owns master arena |
| `core/graphs/, godot/graphs/` | `ideam_foundation` | `src/ideam_foundation/core/graphs/`, `src/ideam_foundation/godot/graphs/` | Permanently co-located with memory |
| `core/tasks/, godot/tasks/` | `ideam_foundation (+ distributed)` | `src/ideam_foundation/{core,godot}/tasks/` \+ `core/compute/` \+ owning packs | Keep \~30 domain-agnostic primitives in tasks/; move 10 rd\_\* GPU bridges to core/compute/; distribute domain tasks per Section 5 |
| `core/security/` | `ideam_foundation` | `src/ideam_foundation/core/utilities/` | Fold 1-file collision.h / hashing into foundation utilities |
| `godot/utilities/` | `ideam_foundation` | `src/ideam_foundation/godot/utilities/` (and `core/utilities/` for pure C++ helpers) | Add pure C++ RNG/sampling helpers extracted from procgen\_common.h |
| `core/ui/, godot/controls/` | `ideam_foundation` | `src/ideam_foundation/core/ui/` (or `godot/ui/`), `src/ideam_foundation/godot/controls/` | Absorb base Theme3DResource/Style3DResource interface |
| `godot/tools/` | `ideam_foundation` | `src/ideam_foundation/godot/tools/` | 5-Tier Tool Framework (ToolRegistry, ToolWorkspace, etc.) |
| `godot/gizmos/` | `ideam_foundation` | `src/ideam_foundation/godot/gizmos/` | Break design cycle via base style interface in controls/tools |
| `godot/vr/` | `ideam_foundation` | `src/ideam_foundation/godot/vr/` | Elevated to Tier 0; decouple 1 upward include to games |
| `core/tutorials/, godot/tutorials/` | `ideam_foundation` | `src/ideam_foundation/core/tutorials/` (or `godot/tutorials/`) | Framework in Tier 0; decouple 1 upward include to linguistics; bulky assets go in owning pack's addons/\<pack\>/resources/ |
| `godot/editor/, godot/project_tools/` | `ideam_foundation` | `src/ideam_foundation/godot/editor/`, `src/ideam_foundation/godot/project_tools/` | Gate editor-only code strictly under \#ifdef TOOLS\_ENABLED |
| `core/geometry/, godot/geometry/` | `ideam_spatial` | `src/ideam_spatial/{core,godot}/geometry/` | Route inspector discovery through ToolRegistry (breaks splines/tiles cycles) |
| *(New / Legacy Port)* | `ideam_spatial` | `src/ideam_spatial/{core,godot}/mesh/` | Hosts SurfaceQuadMesh3D, SurfaceMeshUpload, and \~30 mesh\_\* tasks |
| `core/splines/, godot/splines/` | `ideam_spatial` | `src/ideam_spatial/{core,godot}/splines/` | Depends downward on mesh & geometry |
| `core/surfaces/, godot/surfaces/` | `ideam_spatial` | `src/ideam_spatial/{core,godot}/surfaces/` | Depends downward on mesh, geometry, splines |
| `core/tiles/, godot/tiles/` | `ideam_spatial` | `src/ideam_spatial/{core,godot}/tiles/` | Depends downward on geometry, splines |
| `core/design/, godot/design/` | `ideam_spatial` | `src/ideam_spatial/{core,godot}/design/` | Remove upward include to loomis\_ideal\_male\_builder.h |
| *(New from core tasks)* | `ideam_spatial` | `src/ideam_spatial/{core,godot}/images/` | Absorbs 16 image\_\* tasks \+ Tier 3 Image Processor workspace |
| *(New from core tasks)* | `ideam_spatial` | `src/ideam_spatial/{core,godot}/animation/` | Absorbs 10 IK/skinning/constraint tasks (breaks tasks \<-\> characters cycle) |
| `core/characters/, godot/characters/` | `ideam_spatial` | `src/ideam_spatial/{core,godot}/characters/` | Refactor CharacterModeler into Tier 3 WorkflowOrchestrator |
| *(New / Legacy Ports)* | `ideam_presentation` | `src/ideam_presentation/{core,godot}/{materials,lighting,cinematography,vfx,audio}/` | Legacy ports \+ 24+ redistributed tasks (shader\_\*, audio\_\*, particle\_\*, frustum\_\*) |
| `godot/games/` | `ideam_runtime_sim` | `src/ideam_runtime_sim/{core,godot}/games/` | Absorbs gauge\_batch\_telemetry \+ shared gameplay condition interface |
| *(New / Legacy Port)* | `ideam_runtime_sim` | `src/ideam_runtime_sim/{core,godot}/{physics,navigation,networking}/` | Legacy Physics port (12 tasks) \+ new Navigation & Networking domains |
| `core/procedural_generation/, godot/procedural_generation/` | `ideam_worldgen` | `src/ideam_worldgen/{core,godot}/procedural_generation/` | Extract RNG helpers to ideam\_foundation/core/utilities/ |
| `core/wave_function_collapse/, godot/wave_function_collapse/` | `ideam_worldgen` | `src/ideam_worldgen/{core,godot}/wave_function_collapse/` | Depends on procedural\_generation |
| `core/geomorphology/, godot/geomorphology/` | `ideam_worldgen` | `src/ideam_worldgen/{core,godot}/geomorphology/` | Base earth-systems domain inside ideam\_worldgen |
| `core/climatology/, godot/climatology/` | `ideam_worldgen` | `src/ideam_worldgen/{core,godot}/climatology/` | Depends on geomorphology |
| `core/ecology/, godot/ecology/` | `ideam_worldgen` | `src/ideam_worldgen/{core,godot}/ecology/` | Depends on geomorphology |
| `core/cymatics/, godot/cymatics/` | `ideam_worldgen` | `src/ideam_worldgen/{core,godot}/cymatics/` | Optional acoustic integration with IdeamAudio via foundation registry |
| `core/quantum_darwinism/, godot/quantum_darwinism/` | `ideam_worldgen` | `src/ideam_worldgen/{core,godot}/quantum_darwinism/` | Depends on procedural\_generation & wave\_function\_collapse |
| *(New Expansion)* | `ideam_worldgen` | `src/ideam_worldgen/{core,godot}/world_streaming/` | Chunk streaming, HLOD, and batched MultiMesh instancing |
| `core/linguistics/, godot/linguistics/` | `ideam_narrative_ai` | `src/ideam_narrative_ai/{core,godot}/linguistics/` | Decoupled from procgen\_common.h via foundation RNG utilities |
| `core/minds/, godot/minds/` | `ideam_narrative_ai` | `src/ideam_narrative_ai/{core,godot}/minds/` | Agent minds & InformationMatrixDOD |
| `godot/narratives/` | `ideam_narrative_ai` | `src/ideam_narrative_ai/{core,godot}/narratives/` | Depends cleanly downward on linguistics & games |
| `core/communications/, godot/communications/` | `ideam_narrative_ai` | `src/ideam_narrative_ai/{core,godot}/communications/` | Depends on linguistics, minds, games |

# **5\. New Plugins, Legacy Ports & Core Task Redistribution**

This section defines the full roster of legacy plugins being migrated into **Ideam for Godot**, new domains spun out of legacy `src/core/tasks/`, and strategic Godot-aligned expansion plugins. Redistributing these domain tasks shrinks src/ideam\_foundation/core/tasks/ from 151 files down to roughly 30 purely domain-agnostic primitives (generic sort, scatter, bitset, DSU, partition, predicate/range queries, and bridge adapters) while automatically breaking several circular dependencies identified in Section 3\.

## **5.1 Legacy Plugins to Port & Modernize (6 Plugins)**

| Plugin | Target Pack | Legacy Features to Preserve | Existing Core Tasks Absorbed | New DOD-First Role & Architectural Impact |
| :---- | :---- | :---- | :---- | :---- |
| `IdeamMesh` | `ideam_spatial` | Core mesh foundation (old scripts preserved as a first-class domain) | \~30 tasks: `mesh_*` (stream pack/unpack, deform, UV projection, vertex color, scatter, hole-punch boolean, Laplacian curvature, attribute/skin/vertex region commits, surface import/export, bounds sync), `multi_mesh_buffer_sync`, `normal_recalc`, `tangent_recalc`, `face_center_and_area`, `edge_split_tear`, `planar_mesh_slice`, `quadric_mesh_decimate`, `voronoi_mesh_fracture`, `armor_spall_peel`, `bounds_extraction`, `lod_metadata`, `mesh_connected_islands`, `geodesic_ring`, `mesh_edge_strain`, `ray_triangle_intersect`, `backface_and_silhouette`, `swept_sphere_surface` | Becomes the shared mesh substrate beneath Splines, Surfaces, Design, and Characters. Hosting `SurfaceQuadMesh3D` and `SurfaceMeshUpload` here breaks both the `splines` \<-\> `surfaces` and `design` \<-\> `surfaces` cycles. |
| `IdeamPhysics` | `ideam_runtime_sim` | Legacy physics utilities & extensions worth revisiting and unifying | 12 tasks: `collision_shape_mesh_sync`, `euler_integration`, `boundary_constraint`, `jolt_convex_and_heightmap_shape_sync`, `jolt_joint_motor_and_limit_sync`, `physics_batch_raycast_and_shape_cast`, `physics_body_state_batch_sync`, `physics_impulse_and_force_batch`, `xpbd_vertex_soft_body`, `physics_collision_layer_and_island_metadata`, `physics_broadphase_overlap`, `physics_kinetic_energy_and_sleep` | Feature-rich DOD physics, Jolt, and XPBD soft-body foundation. Hosting shared joint/constraint PODs breaks the `splines` \<-\> `characters` cycle (`spline_physics_rope_bridge`). |
| `IdeamAudio` | `ideam_presentation` | `AudioStreamManager` (voice-pooled 1D/2D/3D audio stream coordination, per-type stream limits, target `Node`/`Node2D`/`Node3D` source points, looping, playlists, bus management) | 7 tasks: `audio_bus_volume_and_effect_sync`, `audio_generator_procedural_pcm`, `audio_polyphonic_stream_trigger`, `audio_spectrum_analyzer_capture`, `spatial_audio_attenuation_and_doppler`, `audio_frequency_octave_band_metadata`, `audio_peak_and_onset_transient` | Unified DOD audio DSP, voice pooling, and landing pad for advanced acoustic features (e.g., ray-traced audio pairing with `IdeamMesh` occlusion/reflection and `IdeamCymatics`). |
| `IdeamMaterials` | `ideam_presentation` | Dynamic material property tweening, **Materializer** tool (directory scanner matching PBR map naming conventions to build/save configured materials), and **Material Theme** concept (UI-Theme-style theming for Materials) | 6 tasks: `global_shader_parameter_sync`, `instance_shader_param_batch`, `shader_data_texture_pack`, `shader_material_param_sync`, `material_variant_bucket_metadata`, `shader_parameter_epsilon_dirty` | DOD-backed dynamic material & shader parameter management. Materializer pairs with `IdeamImages`; Material Themes unify with `Theme3DResource`/`Style3DResource` to break the `gizmos` \<-\> `design` cycle. |
| `IdeamLighting` | `ideam_presentation` | `LightmapSwapper` (swapping premade scene lightmap sets as lighting conditions change) and `LightSource3D` (gamified multi-light switch grouping with lightmap awareness and clean signals) | New DOD lighting task roster (paired with foundation `rd_*` GPU bridges and `IdeamMaterials`) | Deep DOD exploration of lighting & GI: batched light-bank state/flicker/color-temp updates, dynamic lightmap & SH probe blending, shadow-caster LOD culling, and future SDF/GI bridges. |
| `IdeamCinematography` | `ideam_presentation` | `CameraShadow3D` (secondary 3D/XR camera shadowing a primary camera with additive/multiplicative position & rotation offsets for 3D skyboxes, portals, etc.) | `frustum_query_logic`, `directional_query_logic` \+ new DOD camera tasks | DOD multi-camera rig evaluation, frustum/occlusion culling, spline camera rails (optional integration with `IdeamSplines`), and director shot-graph orchestration. |

## **5.2 New High-Priority Domains Surfaced From Core Tasks (3 Plugins)**

| Plugin | Target Pack | Existing Core Tasks Absorbed | Planned Godot Tooling | Architectural Impact |
| :---- | :---- | :---- | :---- | :---- |
| `IdeamImages` | `ideam_spatial` | 16 tasks: all 15 `image_*` transform logics (`bilateral_denoise`, `channel_extract`, `channel_pack`, `histogram_equalize`, `mipmap_downsample`, `morphological_filter`, `normal_from_heightmap`, `normalize_scalar`, `palette_lut`, `raw_export`, `raw_import`, `seamless_tile_blend`, `spatial2d_export`, `spatial2d_import`, `texture_2d_server_update`) \+ `image_gradient_magnitude_query` | Tier 3 Image Processor workspace (analogous to `CharacterModeler`) \+ Image Domain Tools; feeds textures directly into `IdeamMaterials`'s Materializer. | Cleanly owns all CPU/GPU 2D image processing and texture synthesis pipelines. |
| `IdeamAnimation` | `ideam_spatial` | 10 tasks: `blend_shape_evaluate`, `cpu_linear_blend_skinning`, `fabrik_chain_ik`, `forward_kinematics_chain`, `two_bone_ik`, `spring_bone_chain`, `skeleton_pose_bridge`, `omni_rotation_constraint`, `physical_animator_pd_synchronizer`, `bone_influence_group_mask_metadata` | DOD rigging, IK, skinning, and procedural motion tools consumed by `IdeamCharacters`, `IdeamVR`, and `IdeamGames`. | Moving `omni_rotation_constraint` and `physical_animator_pd_synchronizer` here immediately breaks the `tasks` \<-\> `characters` cycle. |
| `IdeamVFX` | `ideam_presentation` | 11 tasks: `gpu_particles_emit_bridge`, `particle_emitter_claim`, `particle_field_advection`, `particle_lifetime_and_curve`, `particle_trail_ribbon_generate`, `particle_camera_depth_bucket_metadata`, `particle_lifetime_cull_query`, plus field/PDE sims (`vector_field_curl_noise`, `grid_density_splat`, `surface_heat_ablation`, `surface_wave_pde`) | GPU/CPU particle, trail-ribbon, and field-simulation authoring tools integrating with `IdeamMaterials`, `IdeamLighting`, and `IdeamSplines`. | Separates high-throughput visual/fluid simulation from core task infrastructure. |

## **5.3 Strategic Godot & DOD Expansion Plugins (3 Plugins)**

| Plugin | Target Pack | Primary Responsibility | Key DOD & Cross-Hardware Considerations | Natural Integrations |
| :---- | :---- | :---- | :---- | :---- |
| `IdeamNetworking` | `ideam_runtime_sim` | Multiplayer state synchronization, Godot `MultiplayerAPI` / ENet / WebRTC DOD bridge, interest management, and prediction/rollback support. | **Hardware-Agnostic Wire Schema:** Never transmit raw `MemoryBufferPOD` memory across the wire—peers may differ in CPU architecture (x86 AVX2/AVX-512 vs. ARM NEON), `alignas(64)` padding, endianness, master arena size, and FMA floating-point rounding. Provide canonical packed/quantized wire schemas, dirty-bitset delta compression, `NetworkEntityID` \<-\> `LocalDODIndex` remapping, contiguous POD rollback ring buffers, and optional `strict_ieee=yes` / fixed-point simulation channels. | Foundation (`memory`, `tasks`, hashing), `IdeamGames`, `IdeamPhysics`, `IdeamCinematography`, `IdeamWorldStreaming`. |
| `IdeamNavigation` | `ideam_runtime_sim` | Godot `NavigationServer` DOD bridge, flow fields, crowd steering/flocking (Boids/ORCA), influence maps, and hierarchical pathfinding. | Contiguous spatial grids and wavefront buffers over `WorkerThreadPool` so hundreds/thousands of agents pathfind without per-node Godot tree overhead. | `IdeamGraphs` (`graph_shortest_path_wavefront`), `IdeamMesh`, `IdeamTiles`, `IdeamMinds`, `IdeamGames`. |
| `IdeamWorldStreaming` | `ideam_worldgen` | Real-time open-world chunk streaming, HLOD, spatial partitioning, and batched `MultiMesh`/`Transform3D` instancing pools. | Bridges massive procedural worlds into 60+ FPS gameplay by keeping off-screen/distant chunks in compact DOD buffers and streaming Godot scene nodes/`MultiMesh`es strictly within active frustum/distance bands. | `IdeamGeomorphology`, `IdeamClimatology`, `IdeamEcology`, `IdeamTiles`, `IdeamMesh`, `IdeamCinematography`, `IdeamNetworking`. |

## **5.4 Foundation Consolidations (KISS & DRY)**

* **Keep GPU Compute (`rd_*` — 10 tasks) Inside `ideam_foundation/core/compute/`:** Because Images, VFX, Lighting, Mesh, Spatial, and Worldgen all depend on `RenderingDevice` bridges (`rd_storage_buffer_sync`, `rd_compute_pipeline_dispatch`, `rd_texture_2drd_bridge`, etc.), keeping them as a first-class GPU Compute sub-layer in `ideam_foundation` keeps the dependency graph shallow.  
* **Fold 1-File `security` Into `ideam_foundation/core/utilities/`:** Consolidate hashing, integrity, and binary POD serialization helpers into `ideam_foundation` rather than maintaining a 1-file standalone domain (directly serving both save-game serialization and `IdeamNetworking` packet integrity).  
* **Lean Core `src/ideam_foundation/core/tasks/` (\~30 Files):** After distributing domain tasks above (and moving `gauge_batch_telemetry` to Games/Controls), core tasks retains only pure execution machinery and domain-agnostic data/graph/query primitives.

# **6\. Master Documentation Overhaul Plan (3-Tier Lock-Step Standard)**

Our goal is a single-source-of-truth documentation pipeline where in-file C++ docs, standalone repository docs, and per-pack Godot in-editor XML docs stay permanently synchronized.

## **6.1 Layer 1 — In-File C++ Documentation (Doxygen Standard)**

* **Standard:** Doxygen docblocks (`/** ... */` or `///`) with `@brief`, `@param`, `@return`, `@note`, `@pre`, `@post`, and `@warning` on all public classes, structs, methods, enums, and free functions in `.h`/`.hpp` files.  
* **DOD-Specific Annotations:** Every POD struct and task logic struct must document its memory alignment (`alignas`), byte size / `static_assert(sizeof(...))` expectations, thread-safety / `WorkerThreadPool` reentrancy, and whether it touches `RenderingDevice` or Godot main-thread APIs.  
* **Implementation Comments (`.cpp`):** Explain *why* (algorithmic invariants, cache-line packing, GPU barrier ordering, edge-case workarounds), never *what* obvious code is doing.  
* **Tooling (Established):** Root `Doxyfile` is configured to scan all 6 `src/ideam_*/` packs, emit XML \+ HTML into `docs/reference/doxygen/`, and warn on undocumented public symbols (`WARN_IF_UNDOCUMENTED = YES`).

## **6.2 Layer 2 — Dedicated Repository Documentation (Diátaxis \+ ADRs)**

The `docs/` directory is organized using the **Diátaxis framework**:

* `docs/tutorials/` — Learning-oriented step-by-step walkthroughs (aligned with `IdeamTutorials`).  
* `docs/how-to/` — Goal-oriented recipes (e.g., creating a DOD task, adding a Domain Tool, configuring SIMD builds, adding a plugin dependency).  
* `docs/reference/` — Auto-generated C++ API reference (Doxygen XML piped into Sphinx \+ Breathe or MkDocs Material) so API tables are never hand-maintained.  
* `docs/explanation/` — Deep architectural guides (evolving legacy `Ideam_Core_Extension_Architecture.md` into modular domain explainers).  
* `docs/adr/` — Numbered **Architecture Decision Records** (`0001-dod-first-memory-model.md` and `0002-tiered-dll-split.md` are already in place; add `0003-task-subregistry-normalization.md` and subsequent ADRs as major decisions land).

## **6.3 Layer 3 — In-Godot Class Reference (`src/<pack>/doc_classes/*.xml`)**

* **Standard:** Godot 4.7 Class Reference XML format using valid Godot BBCode (`[ClassName]`, `[method foo]`, `[param bar]`, `[member baz]`, `[b]`, `[code]`), stored per pack under `src/<pack>/doc_classes/` so each editor DLL compiles only its own XML docs with zero duplication.  
* **Close the Coverage Gap:** Generate missing XML stubs for undocumented classes as each domain is migrated using Godot's `--doctool` flag, and bring stale files (like `CharacterModeler.xml`) back into lock step with current bindings.  
* **Automated Lock-Step Verification (Established):** `scripts/check_docs_sync.py` (wired into VS Code's `Ideam: Check Documentation Sync` task) verifies per pack that:  
  1. Every `GDREGISTER_*` class in `src/<pack>/` has a corresponding `src/<pack>/doc_classes/<Class>.xml` with non-empty `<brief_description>` and `<description>`.  
  2. Orphaned XML files whose classes were renamed or removed are flagged.  
  3. Future extension: check `_bind_methods()` parity against XML entries and optionally sync `@brief`/`@param` text from header Doxygen blocks into XML templates.

## **6.4 Phased Documentation Rollout Order**

Documentation rolls out in lock step with the clean-room rebuild sequence:

1. **Phase 1 — Foundation Core (`ideam_foundation`):** `utilities`, `memory`, `graphs`, `compute`, `tasks`.  
2. **Phase 2 — Foundation Framework, XR & Tutorials (`ideam_foundation`):** `ui`, `controls`, `tools`, `gizmos`, `vr`, `tutorials`, `editor`, `project_tools`.  
3. **Phase 3 — Spatial & Authoring (`ideam_spatial`):** `mesh`, `geometry`, `splines`, `surfaces`, `tiles`, `design`, `images`, `animation`, `characters`.  
4. **Phase 4 — Worldgen, Runtime Sim & Presentation (`ideam_worldgen`, `ideam_runtime_sim`, `ideam_presentation`):** all Tier 2 packs and legacy ports.  
5. **Phase 5 — Narrative & AI (`ideam_narrative_ai`):** `linguistics`, `minds`, `narratives`, `communications`.

# **7\. File-by-File Cleanup & Documentation Rubric**

Use this standardized 7-point rubric whenever porting, refactoring, and documenting any file (`.h`, `.hpp`, `.cpp`, and paired src/\<pack\>/doc\_classes/\*.xml). A file is only marked Done when all applicable criteria pass.

| \# | Rubric Criterion | What to Check & Action to Take | Pass Gate |
| :---- | :---- | :---- | :---- |
| 1 | Layer & Dependency Hygiene | Verify `src/<pack>/core/` files have zero unintended `godot_cpp` includes (compiler-enforced; only whitelisted `ideam_foundation` bridge folders may include `godot_cpp`). Replace unnecessary `#include` directives in headers with forward declarations. Ensure `#pragma once` and clean namespace scoping (`ideam::core`, `ideam::godot_ext`). | Compiles standalone cleanly within its pack's `SConscript`; minimal header include fan-out; no circular or upward pack dependencies. |
| 2 | DOD & Hardware Alignment | Check hot POD structs for `alignas(16)` / `alignas(64)` and `static_assert(std::is_trivially_copyable_v<T>)` / `sizeof` guards. Ensure loops over DOD views are SIMD-friendly (contiguous SoA access, no virtual dispatch inside inner loops, no per-element heap allocations). | POD invariants enforced at compile time; zero avoidable heap churn or cache-hostile indirection in hot paths. |
| 3 | KISS & DRY Refactoring | Identify duplicated helpers (e.g., mesh upload, gizmo redraw, property widgets, math clamping) and extract them to shared domain or foundation utilities. Trim dead code, unused variables, commented-out blocks, and overly complex branches. | Zero copy-pasted logic blocks; clear single responsibility per class/file. |
| 4 | Task-Readiness & Registry Footprint | For Domain Tools, verify reusable user operations are cleanly factored so they can be exposed as Task Graph steps. For Task Logic structs, verify they live in their owning pack/domain (not `ideam_foundation/core/tasks/`) and do not trigger unnecessary template type-matrix explosion. | Clean separation between pure domain logic, task wrapper, and Godot UI; minimal template bloat. |
| 5 | In-File Doxygen Documentation | Add/update file header `@file` summary and Doxygen docblocks (`@brief`, `@param`, `@return`, `@note`, `@warning`) on every public type, method, enum, and POD field. Document alignment, thread-safety, and ownership contracts. | Zero Doxygen warnings for the file; every public API and DOD invariant documented. |
| 6 | Godot Binding & XML Parity | For Godot-exposed classes, confirm `_bind_methods()` properties, hints, defaults, signals, and enums match `src/<pack>/doc_classes/<Class>.xml` verbatim. Ensure descriptions reflect current architecture (no legacy class/UI references) and use valid Godot BBCode. | Passes `--doctool` diff check and `python scripts/check_docs_sync.py --pack <pack>` with zero missing or stale entries. |
| 7 | Build, Visibility & Static Analysis | Verify zero compiler warnings under C++26 (`/W4` or `-Wall -Wextra`). Ensure Editor-only UI/gizmo/inspector code is gated behind `#ifdef TOOLS_ENABLED` and public cross-DLL symbols use the pack's `IDEAM_<PACK>_API` macro from `export.h`. | Clean build in both `template_debug` and `template_release` targets with zero warnings. |

# **8\. Project-Wide Cleanup, Standards & New-File Checklist**

## **8.1 Project-Wide Housekeeping Initiatives**

* **Build & VS Code Standardization (Done in Skeleton):** `.vscode/tasks.json`, `launch.json`, `c_cpp_properties.json`, `settings.json`, and `Ideam_for_Godot.code-workspace` are committed with Fast Dev (All / Pick Pack), Full Dev \+ Docs \+ CompileDB, Release AVX2 \+ LTO, Release SSE2 Portable, SIMD Vectorization Audit, Doc Sync Check, and Registry Dry Run presets.  
* **Formatting & Linting Baseline (Done in Skeleton):** Root `.clang-format`, `.clang-tidy`, `.editorconfig`, `.gitignore`, `.geminiignore`, and `Doxyfile` are established.  
* **Compiler, Linker & Load-Time Slimming:**  
  * *Done in Skeleton:* Per-pack `IDEAM_<PACK>_API` export macros, `-fvisibility=hidden -fvisibility-inlines-hidden` on GCC/Clang, `no_import_lib = False` for MSVC cross-DLL linking, ThinLTO/`/GL` \+ `/LTCG` on release builds, and per-pack `GodotCPPDocData` compilation.  
  * *Next Up:* Add a Precompiled Header (PCH) in `SConstruct` for heavy stable headers (`godot-cpp`, `<vector>`, `<cstdint>`, core `glm`) as source volume grows, and ensure all editor-only authoring UI is strictly gated behind `MODULE_INITIALIZATION_LEVEL_EDITOR` and `#ifdef TOOLS_ENABLED`.  
* **Modular Class Registration:** Each pack owns `src/<pack>/register_types.{h,cpp}`, dispatching to per-domain registration units in topological order.  
* **Shared Utility Consolidation:** Execute high-value DRY consolidations as domains are ported (starting with `MemoryManagerDOD` hardware-init helpers, unified `IdeamGizmoSession` redraw invalidation, `ToolWorkspace` inspector/dock slots, and shared `SurfaceMeshUpload`).

## **8.2 "Before You Commit Any New File" Checklist**

Apply these non-negotiable standards to every new or ported file moving forward so technical debt never creeps back in:

1. **Correct Pack & Layer Placement:** Pure C++26 math/data/POD logic goes in `src/<pack>/core/<domain>/` with zero `godot_cpp` includes (unless inside a whitelisted `ideam_foundation` bridge); Godot Nodes, Resources, and UI go in `src/<pack>/godot/<domain>/`; task logic structs go in their owning pack/domain (never dumped into foundation tasks).  
2. **Header Hygiene:** Use `#pragma once`, prefer forward declarations over transitive `#include`s, and keep heavy third-party headers (`glm` extensions, `FastNoiseLite.h`) out of public headers whenever possible.  
3. **DOD Contract Upfront:** Every new POD or buffer layout includes explicit `alignas(...)`, `static_assert` size/triviality checks, and clear ownership semantics (who allocates, who frees, which thread/RD context reads/writes).  
4. **Docs Written at Creation Time:** Write Doxygen docblocks in the `.h` file and create/update the matching `src/<pack>/doc_classes/<Class>.xml` (plus any relevant `docs/adr/` or `docs/how-to/` entry) in the same commit—never "later."  
5. **Registration & Editor Gating:** Register new Godot classes in their pack's domain registration unit at the narrowest required initialization level (`SCENE` vs. `EDITOR`), wrapping editor-only tools in `#ifdef TOOLS_ENABLED`.  
6. **Pack & Plugin Dependency Compliance:** Do not `#include` headers from another pack or domain unless that dependency is declared in `scripts/pack_manifest.py` and the Plugin Dependency Map.  
7. **Tool Tier Clarity:** Clearly classify any new tool as Tier 1 (Domain Tool), Tier 2 (Smart Tool), Tier 3 (Workflow Orchestrator), Bridge, or Agent—and identify which operations should be Task-Graph-ready before writing UI code.

# **9\. Rebuild Progress Tracker**

This living tracker records completed drops and upcoming milestones across all five stages of the clean-room Pack-First rebuild of **Ideam for Godot 4.7**.

## **Stage 0 — Project Skeleton & Build Infrastructure**

| ID | Milestone / Drop | Target Pack(s) | Scope & Key Deliverables | Status |
| :---- | :---- | :---- | :---- | :---- |
| 0.1 | Pack-First Monorepo Skeleton | All 6 Packs | Root `SConstruct`, `scripts/pack_manifest.py`, `scripts/scons_pack_helpers.py` (MSVC `.lib` import libs & `core/` isolation), 6 `.gdextension` manifests, `.vscode/` tasks/launch/IntelliSense, `.clang-format`, `.clang-tidy`, `Doxyfile`, `scripts/check_docs_sync.py`, ADRs `0001` & `0002`. | Complete |

## **Stage A — Tier 0 Core (ideam\_foundation DOD Substrate)**

| ID | Milestone / Drop | Target Pack(s) | Scope & Key Deliverables | Status |
| :---- | :---- | :---- | :---- | :---- |
| A1 | Utilities & Security | `ideam_foundation` | Folded `security` into `core/utilities/` (`bitset_collision.h`, `hash_and_serialization.h`, `seed_stream.h`); ported `IdeamUndoRedo`, `NodeRetargeter`, `SignalConnector` with DRY lookup helpers, modular registration, and full XML doc parity (3 classes). | Complete |
| A2 | DOD Memory & Graphs Core | `ideam_foundation` | Ported `MemoryManagerDOD`, `MemoryGraphDOD`, `IdeamGraphDOD`, PODs, and all 14 header-only `views/*.h`; added `HardwareMemoryProfilePOD` & hardware-aware arena initialization with user overrides. | Complete |
| A3 | GPU Compute Bridges | `ideam_foundation` | Extracted all 10 `rd_*` `RenderingDevice` bridges into `core/compute/`; added `compute_common.h` (`std430`/cache-line alignment & dispatch helpers) and `i_native_task.h` / `*_logic_traits.h` prerequisites. | Complete |
| A4 | Lean Core Tasks & Registry Tooling | `ideam_foundation` | Ported `TaskGraphDOD` runtime \+ 42 domain-agnostic core task logics (trimmed from 151); upgraded pack-aware `scripts/generate_registries.py` (52 foundation logics discovered); wrote ADR `0003-task-subregistry-normalization.md`. | Complete |
| A5 | Runtime Godot Wrappers & Wiring | `ideam_foundation` | Ported 21 runtime Memory/Graphs/Tasks `Resource`/`Node` wrappers \+ pack-extensible `IdeamTaskRegistry` & `TaskManifest`; wired modular registration & XML parity (24 classes total); fixed `.gdextension` dependency syntax and `ClassDB` default-resource warnings for clean Godot 4.7 boot. | Complete |

## **Stage B — Tier 0 Godot Framework (ideam\_foundation UI, Tools, XR & Editor)**

| ID | Milestone / Drop | Target Pack(s) | Scope & Key Deliverables | Status |
| :---- | :---- | :---- | :---- | :---- |
| B1 | UI, Controls & Base Styling | `ideam_foundation` | Port `ui` and `controls` (including `HeatmapGrid`, `CircularGauge`, `SelectionList`, 3D controls, `ThemeRegistry`/`ThemeSelector`, and base `Theme3DResource`/`Style3DResource` interface to break the `gizmos <-> design` cycle); restore `heatmap_grid_buffer_sync`. | Not Started |
| B2 | 5-Tier Tools Framework & Gizmos | `ideam_foundation` | Port `tools` (`ToolDescriptor`, `ToolContext`, `ToolRegistry`, `ToolWorkspace`, `BridgeContract`, `SmartToolBase`, `WorkflowProfile`) and cycle-free `gizmos` (with unified `IdeamGizmoSession` redraw invalidation). | Not Started |
| B3 | First-Class XR/MR/VR & Tutorials Framework | `ideam_foundation` | Port `vr` (decoupled from `games`) and `tutorials` runtime/framework (decoupled from `linguistics`), keeping bulky tutorial assets in owning packs' `addons/<pack>/resources/`. | Not Started |
| B4 | Editor Core & Project Tools | `ideam_foundation` | Port `editor` (`IdeamEditorPlugin`, `IdeamEditorInspectorPlugin`) and `project_tools` (`IdeamProjectPlugin`, contribution registry, plugin dependency manifest & enable/disable cascade rules), gated under `#ifdef TOOLS_ENABLED`. | Not Started |
| B5 | Memory, Graphs & Tasks Visualizers & Editors | `ideam_foundation` | Port `#ifdef TOOLS_ENABLED` visualizers (`MemoryProfiler`, `MemoryRibbon`, `AoS`/`SoA`/`Ring`/`SparseSet`/`TiledSoA` visualizers), `GraphEdit` / `GraphNode` authoring UIs, inspectors, and `IdeamMemoryPlugin` / `IdeamGraphsPlugin` / `IdeamTasksPlugin`. Lock Tier 0 ABI. | Not Started |

## **Stage C — Tier 1 Spatial & Authoring (ideam\_spatial)**

| ID | Milestone / Drop | Target Pack(s) | Scope & Key Deliverables | Status |
| :---- | :---- | :---- | :---- | :---- |
| C1 | Mesh Foundation & Geometry Core | `ideam_spatial` | Stand up `mesh` (`SurfaceQuadMesh3D`, shared `SurfaceMeshUpload`, \~30 `mesh_*` tasks) and port `geometry` (routing inspector discovery through `ToolRegistry` to break `splines`/`tiles` cycles). | Not Started |
| C2 | Splines, Surfaces & Tiles | `ideam_spatial` | Port `splines`, `surfaces`, and `tiles` cleanly downward atop `mesh` and `geometry` (zero circular dependencies). | Not Started |
| C3 | Images & Animation Domains | `ideam_spatial` | Stand up `images` (16 `image_*` tasks \+ Tier 3 Image Processor workspace) and `animation` (10 IK/skinning/constraint tasks, breaking `tasks <-> characters`). | Not Started |
| C4 | Design & Characters (WorkflowOrchestrator) | `ideam_spatial` | Port `design` (decoupled from `characters`) and `characters` (refactoring `CharacterModeler` into a Tier 3 `WorkflowOrchestrator` with TaskGraph authoring pipelines). | Not Started |

## **Stage D — Tier 2 Independent Packs (ideam\_worldgen, ideam\_runtime\_sim, ideam\_presentation)**

| ID | Milestone / Drop | Target Pack(s) | Scope & Key Deliverables | Status |
| :---- | :---- | :---- | :---- | :---- |
| D1 | World Generation & Earth Systems | `ideam_worldgen` | Port `procedural_generation`, `wave_function_collapse`, `geomorphology`, `climatology`, `ecology`, `cymatics`, `quantum_darwinism`, and new `world_streaming` (chunk streaming, HLOD, MultiMesh instancing). | Not Started |
| D2 | Runtime Simulation & Gameplay | `ideam_runtime_sim` | Port `physics` (12 Jolt/XPBD tasks), `games` (with `gauge_batch_telemetry` & shared condition interface), and stand up `navigation` (flow fields/crowds) and `networking` (hardware-agnostic wire schema, delta sync, rollback). | Not Started |
| D3 | Presentation, Visuals & Audio | `ideam_presentation` | Port legacy `materials` (Materializer & Material Themes), `lighting` (`LightmapSwapper`, `LightSource3D`, DOD GI), `cinematography` (`CameraShadow3D`, frustum/director rigs), `vfx` (11 particle/field/PDE tasks), and `audio` (`AudioStreamManager`, 7 DSP/acoustic tasks). | Not Started |

## **Stage E — Tier 3 Narrative & AI (ideam\_narrative\_ai)**

| ID | Milestone / Drop | Target Pack(s) | Scope & Key Deliverables | Status |
| :---- | :---- | :---- | :---- | :---- |
| E1 | Linguistics & Minds | `ideam_narrative_ai` | Port `linguistics` (decoupled from `procgen_common.h` via foundation `seed_stream.h`) and `minds` (`InformationMatrixDOD` & agent minds). | Not Started |
| E2 | Narratives & Communications | `ideam_narrative_ai` | Port `narratives` and `communications` cleanly downward atop `ideam_foundation` and `ideam_runtime_sim`. | Not Started |

