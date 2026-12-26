# Ideam for Godot 4.7 — Playground Dogfooding & Master Roadmap Tracker

> **Purpose:** This living tracker brings the extension's foundational workflow primitives, SDF architecture, domain upgrades, and in-Godot dogfooding into one concrete sequence.
>
> **The Real Goal of the Playground** *(VR Alchemist's Lab + Adjacent Town Square)* is not just a tech demo—it is a hands-on vehicle to:
> - **A.** Play with our own tools in Godot and discover what works, what doesn't, what's lacking, and what's unnecessary.
> - **B.** Map out and validate **Tier 1 Domain Tools** (`DomainToolInterface`), **Tier 2 Bridge Tools** (`BridgeContractRegistry`), and **Tier 3 Smart Tools** (`SmartToolBase`).
> - **C.** Map out **Tier 4 Workflow Orchestrators** (`WorkflowOrchestrator`) once we see how tools combine in practice.
> - **D.** Create an ideal interactive space for gathering playtester feedback.

---

## 0. Ground-Truth Baseline (Already Complete — Do Not Redo)

Snapshot verified against the repository on `2026-12-20`:
- **6-Pack Monorepo Overhaul:** Complete. All 6 packs (`ideam_foundation`, `ideam_spatial`, `ideam_presentation`, `ideam_runtime_sim`, `ideam_worldgen`, `ideam_narrative_ai`) and all 33 plugins/domains are implemented in `src/ideam_*/` and passing strict XML doc sync (`564/564`) and headless smoke checks.
- **Tasks & Memory Core Upgrades (Phases 1–3):** Complete in C++ (`SConstruct` SIMD & `vec_report` flags, `WorkerThreadPool` wave dispatch + `supports_parallel_range()`, `FreeBlock` sub-allocator + `free_buffer()`/`resize_buffer()`/`compact_step()`, `Tier1CommandType` commands).
- **Workbench Stabilization (Formerly M0 — Complete `2026-12-20`):**
  - Circular `Resource` audit & `IdeamResourceLink` migration across all 6 packs + metadata ID warning fix.
  - `ToolWorkspace` layout/scrollbar unification (`MemoryProfiler`, `GraphComposer`, `ProjectWorkspace`, and `Project > Tools` windows).
  - Live session error cleanup (`MemoryProfiler` gauge/schema serialization, `NarrativesComposer`, `CharacterModeler` + `IdeamGizmoSession` close use-after-frees, `ProportionContainer3D` scene-reload recursion, and `FormScaffoldResource::_on_node_cage_changed` signal binding).
  - `Narratives` integer-ID tag lists + `NarrativeMetadataResource` lookup tables + `NarremeTagListEditorProperty` title-based UX.
- **Still Deferred / Optional:** Tasks & Memory Phase 4 (editor fragmentation/rebase counters + `TaskGraphEdit` static lints) and SDF Phase 3 (3D Dual Contouring QEF + 3D JFA voxelizer)—pull in opportunistically as needed.

---

## 1. Milestone Sequence Overview

| ID | Milestone | Core Goal | Status |
| :--- | :--- | :--- | :--- |
| **M1** | **Foundational Workflow & Constraint Primitives** | Land the 11 domain-agnostic Tier 0 resources/solvers + byte-sized Tier 0 `TaskGraphDOD` logics in `ideam_foundation` (+ Tier 1 `StagedClusterNode3D`), lean Tier 1 Domain Tool editors, fluid Tier 3 Smart Tool controllers, and fluid Tier 2 `ProjectTools` constraint manifests. | `Complete (2026-12-21)` |
| **M2** | **Unified SDF Core, 2D Vector IR & Multi-Rep VR Pipeline** | Land central 2D/3D SDF & Vector IRs (with appendable CSG/surface-mark deltas), Forward+ `DEPTH`+PBR shaders, 4-tier Multi-Representation LOD (Impostors/HLOD → Mesh → Paged Vector Tile Cache → Live SDF) + Physics/Lighting wave sync, domain emitters, and the 16×16 Icon Editor *before* dogfooding. | `Complete (2026-12-21)` |
| **M2.5** | **Visual Graphics, SDF & Palette Authoring Tools** | Add familiar, visual-first editors and custom inspectors for all four M2/SDF authoring gaps: non-destructive `SDFFieldResource` layer stack + 3D viewport gizmos/toolbar/sculpt brush, visual `PaletteBudgetResource` swatch & HSV clamp inspector, `OctahedralImpostorAtlas` baker & turntable inspector, and editor-creatable `PagedVectorTileCache` (`Resource`) + Atlas Slot Grid & mini-Illustrator 2D Vector Editor. | `Automated Complete (2026-12-22)` |
| **M3** | **VR Lab Shell, Project Bootstrap & Tactile Toys** | Dogfood `ProjectBootstrapWorkflow` (`IdeamProjectTools`) to scaffold project constraints, then build a playable VR lab room with physical + live CSG-carvable SDF + vector-stainable + `ElasticCycle`-driven alchemical toys. | `Not Started` |
| **M4** | **"Predictably Procedural" Lab + Town Square** | Extend `ParametricAssemblyRecipeResource` with user-authored Shell + Veneer slots and wire the 4-tier `ProceduralPlaceWorkflow` (Macro & Strata → `StagedCluster` & `SpatialZone` Reservations → Simulation & Perturbation → Contrast/Weathering & Nav). | `Not Started` |
| **M5** | **Character Style Guide & Procedural Cast** | Wire `CharacterCastWorkflow` combining stratified `BudgetDistributionResource` quotas, `ConstraintMatrixResource`, `ParametricModifierSchema`, `PaletteBudgetResource`, and `CharacterWorkflowOrchestrator` to spawn 6–10 cohesive, rigged townsfolk. | `Not Started` |
| **M6** | **Living Routines, Disruptive Chaos & Feedback** | Upgrade `Narratives` (cyclic `Plot`/`Incident`), `Communications` (interruption/recovery escalation), and `Minds` (data-driven Emotion & Sense registries + tiered cache-friendly POD buckets), then wire `LivingSquareWorkflow` + Goal D feedback loop. | `Not Started` |

---

## 2. Detailed Milestone Checklists

### M1 — Foundational Workflow & Constraint Primitives *(Complete `2026-12-21`)*
Implement the domain-agnostic mechanical primitives distilled from `docs/working/Ideam for Godot Workflows(1).md` under the **Foundational-by-Default Rule** (promote to Tier 0 `ideam_foundation` unless provably single-domain).

- [x] **M1.1 — Core Distribution, Constraint, Modifier & Chromatic Contracts (`ideam_foundation`):** *(Complete `2026-12-21`)*
  - [x] `BudgetDistributionResource`: Arbitrary `N` named categories normalizing to `100%`, carrying focus/detail tier + semantic tags; supports **both** exact stratified batch quotas and pure weighted seeded sampling.
  - [x] `ConstraintMatrixResource`: N-axis categorical intersection grid mapping cells to tag admission/rejection gates + bounded parameter envelopes (`min`/`default`/`max`).
  - [x] `ParametricModifierSchema`: Hybrid schema + typed dictionary handshake for named boolean flags and bounded scalar dials (project-wide or local).
  - [x] `PaletteBudgetResource`: Embeds `BudgetDistributionResource` for swatch/role weighting + per-tier HSV/Value/Saturation clamp envelopes + focal/hero bypass + pure C++ `clamp_color()` math.
- [x] **M1.2 — Elastic Cycles & Dial-Modulated Responses (`ideam_foundation`):** *(Complete `2026-12-21`)*
  - [x] `ElasticCycleResource`: 4-phase interruptible cyclic state machine (`Ambient → Hook → ElasticBeat → Recover`) with interrupt sensitivity, cooldown/reset timer, and escape-hatch condition hooks.
  - [x] `ResponseCatalogResource`: Composes `ConstraintMatrixResource` + `BudgetDistributionResource` + named dial vector modulation (`ParametricModifierSchema` handshake) and acknowledgment/register filtering.
- [x] **M1.3 — Spatial Zones, Stratification, Perturbation, Accumulation & Causal Staging (`ideam_foundation` + Tier 1 `ideam_spatial`):** *(Complete `2026-12-21`)*
  - [x] `SpatialZone` + `SpatialInterferenceSolver`: Priority reservation layers (`is_point_reserved()`), multi-channel interference (`ACOUSTIC`, `VISUAL`, `TRAFFIC`, `EXCLUSION`, `QUIET_ZONE`), sightline cones/frustums (`query_sightline_clear()`), quiet-zone density/contrast falloff multipliers, and aperture-framing alignment checks.
  - [x] `SpatialStratificationResource`: Arbitrary `N` bands along any axis (`X`, `Y`, `Z`, `Radial`, `PathT`) with scale compression curves, per-band semantic roles/tags, and optional `BudgetDistributionResource` detail shares (covers both forced perspective / vertical strata and radial macro-meso-micro readability).
  - [x] `PerturbationProfileResource`: Seeded bounded position/rotation/scale irregularity operator respecting clearance/exclusion masks.
  - [x] `SurfaceAccumulationProfile`: Directional vector + contact-height falloff + crevice/edge bias accumulation layers (rain streaks, ground splash, soot, snow, wear).
  - [x] `StagedClusterResource` (Tier 0) + `StagedClusterNode3D` (Tier 1 `ideam_spatial/design`): Arbitrary ordered causal/temporal phases (e.g., `Setup → Trigger → Aftermath`) bound to `Socket3D` anchors + `IdeamResourceLink` payloads + optional `SpatialZone`.
- [x] **M1.4 — Byte-Sized Tier 0 Task Logics & Tooling Integration (5-Tier Aligned; Tier 2/3 Kept Fluid):** *(Complete `2026-12-21`)*
  - [x] Implement composable Tier 0 `MetadataLogic`/`QueryLogic`/`TransformLogic` tasks (`<= 4` buffers per `MemoryGrantPOD`, implementing `execute_range()` for `WorkerThreadPool` 64-element slicing where embarrassingly parallel): `SpatialZoneInterferenceQueryLogic`, `SpatialStratificationMetadataLogic`, `PerturbationTransformLogic`, `BudgetQuotaSamplerTransformLogic`, and `PaletteClampTransformLogic`.
  - [x] Lean **Tier 1 Domain Tool** controls (`DomainToolInterface`) for inspecting/authoring the new resources cleanly inside workspaces.
  - [x] Fluid **Tier 3 Smart Tool** controllers (`SmartToolBase` + `SmartToolProfile`): `BudgetQuotaSamplerSmartTool`, `PaletteCohesionSmartTool`, `SpatialPlacementSmartTool`, and `StagedClusterDirectorSmartTool`.
  - [x] Fluid **Tier 2 Project Tools** `ProjectModuleManifest` contributions (`IdeamProjectContributionRegistry`) across packs to scaffold starter folders, `@ref:`-wired constraint `.tres` assets, starter `StagedClusterNode3D` / shell scenes, and `ElasticCycle` script templates (constraints & skeletons only, never finished content).
- [x] **M1 Done Gate:** `scripts/agy_build.ps1 -Pack all` succeeds, `check_docs_sync.py --pack all --strict` is 0/0 (`584/584`), headless smoke check + unit/headless regression tests (`test_m1_1`–`test_m1_4`) for all 11 primitives and tooling layers pass cleanly.

---

### M2 — Unified SDF Core, 2D Vector IR & Multi-Rep VR Pipeline *(Before Dogfooding)*
Implement the unified 2D/3D SDF & Vector IRs from `docs/working/Ideam Core Extension 4.7 — Signed Distance Function Integration Report.md` **together with** the DOD Multi-Representation LOD / Impostor / Paged Vector Tile pipeline *before* playground asset generation so VR frame budgets, procedural fabrics, and live destruction are battle-tested from day one.

- [x] **M2.1 — Unified 2D/3D SDF & Vector IR + Forward+ Bridge (SDF Phase 1):** *(Complete `2026-12-21`)*
  - [x] Generalize `CSGSplineOpPod` into a 32-byte GPU-aligned `SDFInstructionPOD` (2D/3D primitives, smooth booleans, domain folds, `style_slot_id`) supporting **immutable base op-ranges + appendable per-instance CSG delta slices** (live carving, dents, erosion without recompiling base assets).
  - [x] Define contiguous 32B/64B `VectorPathOpPod` / `VectorGraphicResource` (Bézier/arc segments from `Spline2D`, 2D primitives, `CSG2D` booleans, `PaletteBudgetResource`-bound fill/stroke slots) with **appendable per-instance surface-mark overlays** (scratches, scorch marks, potion splashes, fabric motifs) compiling into the shared SSBO / `RDStorageBufferSync` pipeline.
  - [x] Add `SDFFieldCompiler` accepting Geometry, Splines, Tiles, and Design inputs into a single bytecode stream.
  - [x] Create `ideam_sdf_core.gdshaderinc` mirroring `SDFMath<T>` primitives & combinators with **Godot 4.7 Forward+ proxy-box `DEPTH` + full PBR outputs** (`ALBEDO`, `NORMAL`, `ROUGHNESS`, `METALLIC`, projected `DEPTH`) so raymarched SDFs clip, shadow, and light identically with polygons (plus `ideam_weathering.gdshaderinc` consuming M1's `SurfaceAccumulationProfile` + `PaletteBudgetResource`).
  - [x] Wire `RDStorageBufferSyncTransformLogic` + `RDTexture2DRDBridgeTransformLogic` to stream SSBOs and `Texture2DRD`/`Texture3DRD` distance/vector atlases.
- [x] **M2.2 — Multi-Representation LOD, Impostors, Paged Vector Tile Cache & Cross-Domain Wave Sync:** *(Complete `2026-12-21`)*
  - [x] **Wave 1 Classifier (`MetadataTask`, Tier 0/1):** Implement `RenderTierClassifierMetadataLogic` (VR stereo screen-size + hysteresis + damage flags) writing `lod_levels[]` (`0 = Impostor/HLOD`, `1 = LowPoly`, `2 = HighPoly + Vector Tile`, `3 = Live SDF Raymarch`) and `group_masks[]` (`DIRTY_SDF_DELTA`, `DIRTY_VECTOR_SURFACE`, `NEEDS_PHYSICS_REBAKE`, `HERO_LIGHT_PRIORITY`) onto the shared Tier 0 `MemoryBufferSelectionPOD`—decoupling sibling Tier 2 packs with zero cross-pack `#include`s.
  - [x] **Tier 0 Impostors & HLOD Bridge:** Add Octahedral Impostor atlas baker + `ImpostorAnglePackTransformLogic` (`<= 4` buffers, `execute_range()`) feeding directly into existing `WS5..WS7` (`HLODClusterAggregate`, `InstanceFrustumCull`, `InstanceBatchPack`) and `MultiMeshBufferSyncTransformLogic`.
  - [x] **Tier 2 Paged Vector Tile Cache (SVT Stepping Stone):** Build an on-demand 2D Vector Tile cache backed by `MemoryManagerDOD`'s existing `PAGED` buffer API (`commit_page`, `evict_page`, `pin_page`, `mark_page_dirty`) + `VectorTileDirtyEvalTransformLogic` → CPU/Compute rasterizer → `RDTexture2DRDBridgeTransformLogic` (`Texture2DRD` atlas), supporting live `PaletteBudgetResource` recoloring, `IsohedralTiling2D` fabric/wallpaper folding, and `IdeamImages` PBR height/normal/roughness derivation (with a clean hook to upgrade to GPU visibility-feedback SVT later if open-world scale demands it).
  - [x] **Tier 3 SDF Delta & Cross-Domain Physics/Lighting Wave Hooks:** Add `SDFDeltaCompactTransformLogic` (SSBO delta pack), `SDFColliderRebakeBudgetQueryLogic` (rate-limited `NEEDS_PHYSICS_REBAKE` gate feeding `CollisionShapeMeshSync` / `JoltConvexAndHeightmapShapeSync` or analytic SDF probes so VR never hitches), and `HERO_LIGHT_PRIORITY` integration into `LightImportanceCullQueryLogic` + `LightStd430PackTransformLogic`.
- [x] **M2.3 — Core Domain SDF Emitters, Clean Geometric SVG Subset I/O & 16×16 Icon Editor (SDF Phase 2 Core):** *(Complete `2026-12-21`)*
  - [x] Add representation-tier-aware `SDFVolumeNode3D` supporting seamless `BakedMesh ↔ LiveSDF` transitions and editor raymarch preview + `ArrayMesh`/collider baking.
  - [x] Add closed-form SDF emitters for the 7 `FormScaffoldCore` Loomis primitives + `MetamorphicCore` phase rules (unlocks M5 characters & alchemy mutations) and `BlueprintCore` / `ApertureCutoutPod` SDF wall/door/window cutouts (unlocks M4 architecture).
  - [x] Add Euclidean `IsohedralTiling2D` wallpaper domain-fold shader support + `Theme3DResource` / `Style3DResource` / `PaletteBudgetResource` semantic material blending (`SDFSample` blend across smooth-union fillets).
  - [x] Implement clean geometric `.svg` subset import/export (`<path>` M/L/Q/C/A/Z, `<rect>`, `<circle>`, `<ellipse>`, `<polygon>`, solid/gradient fills, strokes, `viewBox`; out-of-scope: full W3C CSS cascades, SVG `<filter>` graphs, `<text>` layout, DOM scripting) and a lean **Tier 1 Domain Tool** (`DomainToolInterface`) **16×16 Snap-Grid Godot Icon Editor**.
- [x] **M2 Done Gate:** Verified `2026-12-21`: `scripts/agy_build.ps1 -Pack all` succeeds, `check_docs_sync.py --pack all --strict` passes (`592/592`, 0 errors/warnings), headless smoke check is `ok: true`, `test_m2_1_sdf_vector_ir.gd`, `test_m2_2_multi_rep_lod.gd`, and `test_m2_3_emitters_svg_icon_editor.gd` all pass (`M2_DONE_GATE_WAVE_MS=0.071`), and `res://scenes/tests/m2_multi_rep_vr_playground.tscn` initializes all 4 tiers cleanly with live `PaletteBudgetResource` swapping and 16×16 snapped `.svg` export.

*(SDF Phase 3 — 3D Hermite QEF Dual Contouring & 3D JFA EDT voxelizer — and GPU visibility-feedback Sparse Virtual Texturing remain deferred until needed.)*

---

### M2.5 — Visual Graphics, SDF & Palette Authoring Tools *(Before M3)*
Close the four visual authoring gaps surfaced during `SDFVolumeNode3D` dogfooding (`2026-12-22` Agent Bridge note), modeling UX after familiar graphics programs (**Womp / MagicaCSG / Blender**, **Photoshop Layers**, **Coolors / Adobe Color**, and **Illustrator / Inkscape / Aseprite**) on top of our existing `ToolWorkspace`, `GeometryComposer`, `IdeamGizmoSession`, and `EditorInspectorPlugin` infrastructure.

- **Tools Exercised / Built:** `SDFFieldResource`, `SDFVolumeNode3D`, `GeometryComposer`, `IdeamGizmoSession`, `PaletteBudgetResource`, `PrimitiveBudgetInspectorControl`, `OctahedralImpostorAtlas`, `PagedVectorTileCache`, `VectorIconEditorControl`, and `EditorInspectorPlugin` registrations across `ideam_foundation` and `ideam_spatial`.
- [x] **M2.5.1 — Non-Destructive `SDFFieldResource` Layer Stack & Visual 3D/Workspace SDF Authoring:** *(Complete `2026-12-22`)*
  - [x] Add a serialized non-destructive **CSG Layer/Op Stack** to `SDFFieldResource` (ordered primitives, domain folds, and domain-emitter links such as `FormScaffold` / `Blueprint` / `Spline3D`) that automatically recompiles into `SDFBytecodeStream` on edit, while keeping `delta_ops_` as a separate **Live Runtime Deltas** section (with **Clear Deltas** and **Bake Deltas into Base** actions).
  - [x] Wire `IdeamGizmoSession` 3D viewport editing for `SDFVolumeNode3D`: click-to-select owning SDF layer on the raymarched surface, drag handles for **Position** / **Dimensions** / **Smooth Blend `k`** / **Rounding**, and wireframe cages around subtracted ("carve") primitives so negative shapes remain visible and selectable.
  - [x] Add a Blender/Womp-style **3D Viewport Top Toolbar** when an `SDFVolumeNode3D` is selected: quick-add primitives (`Sphere`, `Box`, `RoundBox`, `Capsule`, `Cylinder`, `Torus`, `Ellipsoid`), combine mode toggle (`Add` / `Carve` / `Intersect`) + `Smooth k` slider, one-click domain modifiers (`Mirror X/Y/Z`, `Repeat`, `Shell`), **Sculpt / Carve Brush Mode** (raycast-stamp live CSG deltas), view/diagnostics switcher (`Auto` / `Live SDF` / `Baked Mesh` / `Impostor` + 2D slice/isoline overlay), and **Bake Mesh / Bake Collider / Bake Impostor** buttons.
  - [x] Build a Photoshop/MagicaCSG-style **CSG Outliner / Layer Panel** (drag-to-reorder, eye hide/mute, combine icon, shape name, material/palette swatch dot, smooth `k` badge, and contextual mini-inspector) docked via Inspector and full-size inside `GeometryComposer`.
- [x] **M2.5.2 — Visual `PaletteBudgetResource` Swatch & Tier-Clamp Editor + Custom Inspector:** *(Complete `2026-12-22`)*
  - [x] Upgrade `PrimitiveBudgetInspectorControl` (or paired `PaletteBudgetEditorControl`) into a visual swatch & clamp editor modeled after Coolors / Photoshop Swatches / Adobe Color: interactive horizontal **Proportion Bar** with draggable dividers (`70% | 20% | 10%` or N categories), clickable **Swatch Cards** (`ColorPickerButton`, role name, tier tag, percentage, add/remove), **dual-thumb min/max HSV / Value / Saturation clamp bars** over live gradient strips, a **Squint Test** luminance grayscale toggle, and a live *"Input Color → Clamped Output"* preview strip.
  - [x] Register a custom `EditorInspectorPlugin` so the visual editor renders directly inside Godot's Inspector whenever a `PaletteBudgetResource` is selected (including inline inside `SDFVolumeNode3D`).
- [x] **M2.5.3 — `OctahedralImpostorAtlas` Properties, Baker & Turntable Inspector:** *(Complete `2026-12-22`)*
  - [x] Expose serialized properties on `OctahedralImpostorAtlas` (`grid_dim`, `tile_size_px`, `hemisphere_only`, and optional `source_sdf_field` reference).
  - [x] Register a custom `EditorInspectorPlugin` featuring a one-click **Bake Atlas** button, side-by-side **Albedo / Normal+Depth sheet preview**, and a click-drag **3D turntable preview** to verify angle blending in place.
- [x] **M2.5.4 — Editor-Creatable `PagedVectorTileCache` (`Resource`) + Atlas Slot Grid & Mini-Illustrator 2D Vector Editor:** *(Complete `2026-12-22`)*
  - [x] Promote `PagedVectorTileCache` to inherit `godot::Resource` (or introduce a serializable `PagedVectorTileAtlasResource` wrapper assigned on `SDFVolumeNode3D`) storing atlas config and tile registrations (`VectorGraphicResource`, `WallpaperTilingResource`, `PaletteBudgetResource`) while keeping `MemoryManagerDOD` / `RenderingDevice` runtime state transient, so it is creatable and saveable directly from Godot's Inspector.
  - [x] Add a custom **Atlas Slot Grid** `EditorInspectorPlugin` (`atlas_cols × atlas_rows`) showing each tile's rendered preview, resident/pinned/dirty badge, and a one-click **Edit Vector Tile** button opening the tile in the 2D Vector Editor.
  - [x] Wrap `VectorIconEditorControl` inside `GeometryComposer` as a cohesive mini-Illustrator / Inkscape / Aseprite 2D companion: **Left Tool Strip** (Select, Rect, Circle, Polygon, Line, Bézier Pen, Eyedropper), **Right Layers + Palette Swatch Picker**, and **Top Grid/Snap + SVG Import/Export** bar.
- [x] **M2.5 Done Gate:** Verified `2026-12-22`: `scripts/agy_build.ps1 -Pack all` succeeded, `check_docs_sync.py --pack all --strict` is 0/0 (`610/610`), headless smoke check is `ok: true`, `test_m1_1` + `test_m2_1`–`test_m2_3` + `test_m2_5_1`–`test_m2_5_4` all pass with zero leaked `ObjectDB` instances, and live in-editor testing of `SDFVolumeNode3D` confirmed undo/redo across both scene-saved and external resources, load/save persistence, and clean Godot shutdown.

---

### M2.6 — SDF Spline Lathing & Vector-to-Texture Convenience Tools
Add axial revolution (lathing) of 2D/3D/4D splines into live 3D SDF volumes (ideal for M3's flasks, cauldrons, and chalices) plus two small UI convenience tweaks for vector-to-texture authoring.

- [x] **M2.6.1 — SDF Spline Lathing (`OP_DOMAIN_REVOLVE` + `PRIM_POLYLINE_2D_REF`):** *(Complete `2026-12-22`)* Add `OP_DOMAIN_REVOLVE` (Y/X/Z axis, radial offset, cosine fluting with Lipschitz bound) and `PRIM_POLYLINE_2D_REF` (uniform & variable-thickness `Spline3D`/`Spline4D` profiles) to `SDFBytecodeStream` and `ideam_sdf_core.gdshaderinc`, mirrored `r >= 0` solid polygon seam-free mode, `SDFFieldResource::LAYER_SOURCE_SPLINE_LATHE` with live source-change reactivity and presets (`Flask`, `Cauldron`, `Chalice`, `Bottle`), `SDFFieldEditorControl` / `SDFVolumeViewportToolbar` UI, and `SDFVolumeGizmo` preview/handles.
- [x] **M2.6.2 — `VectorGraphicEditorControl` Spline2D Import & PNG Export:** *(Complete `2026-12-22`)* Add `VectorGraphicResource::add_spline_2d_fitted()`, `import_spline_2d_file()`, and `export_png_file()` (`FORMAT_RGBA8`) with toolbar controls (`+ Spline2D` and `Export PNG` + resolution selector).
- [x] **M2.6.3 — `PagedVectorTileAtlasEditorControl` PBR Texture Set Export:** *(Complete `2026-12-22`)* Add `PagedVectorTileCache::export_pbr_png_set()` writing `<base>_albedo.png`, `<base>_normal.png`, and `<base>_roughness.png` with a one-click `Export PBR` button.
- [x] **M2.6 Done Gate:** Verified `2026-12-22`: `scripts/agy_build.ps1 -Pack all` succeeded (`BUILD SUCCEEDED: all`), `check_docs_sync.py --pack all --strict` is 0/0 (`610/610`), headless smoke check is `ok: true`, and `test_m2_6_sdf_lathe_and_vector_export.gd` (+ `test_m2_5_1_sdf_authoring.gd` and `test_m2_5_4_paged_tile_and_vector_editor.gd` regressions) all passed with zero leaks/errors.

---

### M3 — VR Lab Shell, Project Bootstrap & Tactile Toys
Get into VR quickly with a cleanly bootstrapped project, a playable alchemist's workshop, and 2–3 deeply tactile, fun-to-mess-with toys.

- **Tools Exercised In-Godot:** `ProjectWorkspace` (`ProjectBootstrapWorkflow`), `IdeamVR`, `IdeamPhysics`, `IdeamMesh`, `IdeamMaterials` (`MaterializerWorkspace`), `IdeamImages` (`ImageProcessorWorkspace`), `IdeamLighting`, `IdeamAudio`, `IdeamVFX`, `IdeamCymatics`, plus M1's `ElasticCycleResource` / `PaletteBudgetResource` and M2's `SDFVolumeNode3D`.
- [ ] **M3.1 — Project Bootstrap & VR Rig:** Run `ProjectBootstrapWorkflow` (`IdeamProjectTools`) to scaffold the playground's folders, `PaletteBudgetResource`, and global `ParametricModifierSchema` dials. Stand up walkable VR player rig in the lab shell with reliable hand grabbing, pouring/tossing, and physics interaction.
- [ ] **M3.2 — Core Lab Toys (2–3):**
  - [ ] **Bubbling Cauldron:** Driven by `ElasticCycleResource` (`Ambient Simmer → Reagent Hook → Reaction Beat → Recover`) + `IdeamCymatics` nodal ripples + `IdeamVFX` steam/sparks + `IdeamAudio` reactive bubbling + `IdeamLighting` dynamic glow.
  - [ ] **SDF Morphing Reagent / Destructible Test Block Toy:** Interactive `SDFVolumeNode3D` object that blends, mutates, or takes live append-only CSG carves/erosion (e.g., corrosive potion eating chunks out of a block) with budgeted physics sync.
  - [ ] **Grabbable Flasks, Workbench & Ingredients:** Authored/textured via `IdeamImages` + `MaterializerWorkspace` + M2's 2D vector surface marks (potion splashes & scorch marks appended to the workbench's vector layer) obeying the project `PaletteBudgetResource`, ready to toss out the window into the square later.
- [ ] **M3.3 — Dogfooding Pass:** Record friction, Domain/Smart Tool candidates, and Workflow refinements in Section 4.

---

### M4 — "Predictably Procedural" Lab + Town Square
Turn the static blockout into a seeded procedural environment that guarantees the same playable context every launch while rearranging layout, architecture, and props.

- **Tools Exercised In-Godot:** `DesignComposer` (`BlueprintCore`, `StructureLayoutSolver`, `ParametricAssemblyRecipeResource`), `GeometryComposer`, `SurfacesComposer`, `IdeamSplines`, `IdeamTiles` (`IsohedralTiling2D`), `ProceduralComposer`, `IdeamWaveFunctionCollapse`, `IdeamNavigation`, plus M1's `SpatialZone`/`SpatialInterferenceSolver`, `SpatialStratificationResource`, `PerturbationProfileResource`, `StagedClusterNode3D`, and `SurfaceAccumulationProfile`.
- [ ] **M4.1 — User-Authored Shell + Veneer Recipes:** Extend `ParametricAssemblyRecipeResource` beyond built-in C++ presets to support user-authored Structural Shell + Swappable Veneer Socket definitions dressed by `Theme3DResource`.
- [ ] **M4.2 — Guaranteed Feature Contract:** Define the non-negotiable scene manifest:
  - *Lab:* 1 workbench (with VR standing clearance), 1 cauldron, 1 reagent shelf, 1 doorway + 1 open window facing the square.
  - *Town Square:* 1 central focal point / "Weenie" landmark, 3–4 activity stations (stalls, benches, noticeboard), 1 walkable perimeter loop, valid nav coverage.
- [ ] **M4.3 — 4-Tier `ProceduralPlaceWorkflow` (`WorkflowOrchestrator`):**
  1. *Tier 1 — Macro Layout, Sightlines & Strata:* `BlueprintCore` + `StructureLayoutSolver` + `Socket3D` invariants + `SpatialStratificationResource` (forced-perspective upper stories + vertical street/mid/roofline bands).
  2. *Tier 2 — Intent Over Simulation (Reservations):* Stamp `StagedClusterNode3D` vignettes and `SpatialZone` exclusion aprons, sightline cones, and `QUIET_ZONE` negative-space buffers.
  3. *Tier 3 — Procedural Simulation & Organic Grid-Break:* `WFC` + `IdeamTiles` + `ParametricAssemblyRecipeResource` + `Ecology` fill all unreserved legal space, modulated by `PerturbationProfileResource` (canted buildings, curved alley exits, natural prop jitter).
  4. *Tier 4 — Contrast, Weathering & Nav Bake:* Apply `PaletteBudgetResource` (focal pop vs. damped transition zones) + `SurfaceAccumulationProfile` (top-down rain streaks, bottom-up street grime) and bake `IdeamNavigation`.
- [ ] **M4.4 — Multi-Seed Verification & Dogfooding Pass:** Test 5+ distinct seeds to verify every launch is playable, navigable, and visually fresh; update Section 4 logs.

---

### M5 — Character Style Guide & Procedural Cast
Codify what a **game-wide Character Style** means in Ideam using M1's constraint primitives, then populate the town square.

- **Tools Exercised In-Godot:** `CharacterModeler` (`CharacterWorkflowOrchestrator` + `CharacterScaffoldSmartTool`, `CharacterTopologySmartTool`, `CharacterFeatureSmartTool`), `IdeamAnimation` (IK, skinning, spring bones), `IdeamMaterials` (`MaterialThemeResource`), `IdeamImages` (palette LUTs), `IdeamTiles` (fabric motifs), M1's `BudgetDistributionResource` / `ConstraintMatrixResource` / `ParametricModifierSchema` / `PaletteBudgetResource`, and M2's Loomis/Metamorphic SDF.
- [ ] **M5.1 — Define the 5-Layer Character Style Recipe:**
  1. *Proportions & Silhouette:* `ProportionRulerGraph` + `FormScaffoldCore` archetype ranges gated by `ConstraintMatrixResource` (Demographic Matrix: e.g., `Tier × LifeStage`) and weighted by `BudgetDistributionResource` (stratified quotas, e.g., 70/20/10 or custom N-way splits).
  2. *Surface & Form Language:* Smooth-union `k` / bevel/edge treatment across Loomis SDF primitives.
  3. *Apparel & Presentation Modifiers:* Socket-mounted modular pieces (`Socket3D` + `CharacterApparelResource`) configured via `ParametricModifierSchema` (Cultural Tells: fastened/open, sleeve state, wear tier).
  4. *Color, Material & Pattern:* `PaletteBudgetResource` (Squint Test HSV/value clamps + hero/outlier bypass) + `MaterialThemeResource` + palette LUTs + tile motifs.
  5. *Motion & Voice Signature:* `IdeamAnimation` posture/spring-bone bias + `IdeamLinguistics` naming/speech flavor.
- [ ] **M5.2 — `CharacterCastWorkflow` (`WorkflowOrchestrator`):** Spawn 6–10 distinct, visually cohesive, rigged cartoon townsfolk from one Style Guide + world seed using `BudgetQuotaSamplerSmartTool` + `PaletteCohesionSmartTool` + `CharacterWorkflowOrchestrator`.
- [ ] **M5.3 — Dogfooding Pass:** Update Section 4 logs.

---

### M6 — Living Routines, Disruptive Chaos & Playtester Feedback
Bring the square to life so disrupting townsfolk from the lab (or walking out into the square) is immediately hilarious, reactive, and legible—and instrument the playground for Goal D.

- **Tools Exercised In-Godot:** `NarrativesComposer`, `IdeamMinds` (`InformationMatrixDOD`, `AgentMindResource`), `IdeamGames`, `IdeamCommunications` (`DiscourseResource`, `UtteranceResource`), `IdeamLinguistics`, `IdeamTasks` (DOD sim ticks), `IdeamTutorials`, plus M1's `ElasticCycleResource`, `ResponseCatalogResource`, `StagedClusterNode3D`, and `SpatialZone`.
- [ ] **M6.1 — Core Narrative/AI Domain Upgrades (Identified During Workflow Synthesis):**
  - [ ] **`IdeamNarratives` Looping Support:** Expand `Plot` & `Incident` to natively support cyclic/repeatable loops and reset policies alongside one-shot progression.
  - [ ] **`IdeamCommunications` Interruption & Recovery:** Restore and expand interruption handling in `DiscourseResource` / `UtteranceResource` (both interrupt and recover phases), emitting interruption signals so repeated interruptions can escalate annoyance and feed directly back into recovery behavior.
  - [ ] **`IdeamMinds` Data-Driven Emotions & Senses (DOD POD Refactor):** Replace hardcoded `fear`/`guilt`/`curiosity`/etc. trait fields and hardcoded senses on `AgentMindResource` / `MindDOD` with user-extensible Emotion & Sense ID registries (similar to `NarrativeMetadataResource` / `InformationMatrix`) backed by **tiered, cache-friendly fixed-size POD buckets** (e.g., `64B` / `128B` / `256B` `(uint16_t id, float weight)` pods mirroring DOD memory grants) so users can author alien emotions and imaginary senses with zero hardcoded enums.
- [ ] **M6.2 — Author 3–4 Disruptable Routines & Causal Vignettes:** Pair looping `Plot`/`Incident` routines with `ElasticCycleResource` (`Ambient → Hook → ElasticBeat → Recover`) and `StagedClusterNode3D` (`Setup → Trigger → Aftermath`)—e.g., *Fruit Vendor tending cart*, *Sweeper sweeping cobblestones*, *Gossiping pair at the fountain*, *Courier delivering a crate to the lab*.
- [ ] **M6.3 — Disruption Rules & `LivingSquareWorkflow` (`WorkflowOrchestrator`):**
  - Wire VR actions (throwing flasks, splashing potions, knocking over props, ringing a bell) via `IdeamGames` into structured stimuli/Incidents.
  - Connect `ResponseCatalogResource` (modulated by named `ParametricModifierSchema` dials: grounded ↔ cartoon, chaos escalation) + `SpatialZone` acoustic/visual spacing + `IdeamMinds` + interruptible `IdeamCommunications` + `IdeamLinguistics` reactive barks.
- [ ] **M6.4 — Playtester Feedback Loop (Goal D):** Add lightweight onboarding (`IdeamTutorials`) and a simple in-VR way for playtesters to flag fun moments, confusion, or bugs.
- [ ] **M6.5 — Dogfooding Pass:** Consolidate Section 4 into a prioritized post-playground build list.

---

### M7 — Post-Playground Extension Consolidation, Undo/Redo Audit & Cohesive Theming *(Final Polish Passes)*
Run three targeted extension-wide passes once higher-tier tools, workflows, and domain relationships are fully up and running across all 6 packs:

- [ ] **M7.1 — Pass A: Shared Control & Widget Consolidation (`ideam_foundation`):**
  - Audit all Tier 1–5 tools to identify recurring controls and control groups used across multiple domains, and promote them into reusable `ideam_foundation` widgets (e.g., standard Move/Rotate/Scale transform controls, icon-based 2D & 3D shape primitive palettes, shared outliner/toolbar building blocks).
- [ ] **M7.2 — Pass B: Extension-Wide `IdeamUndoRedo` & Strict MVC Audit:**
  - Audit every mutable node and resource across all 6 packs to verify mutations live on the core data object, schedule through `IdeamUndoRedo` (adapting cleanly to editor vs. runtime contexts, with atomic transactions for continuous drags/strokes), and drive tool visuals strictly from data-object signals—documenting any deliberate, well-reasoned exceptions.
- [ ] **M7.3 — Pass C: Coordinated Tool Iconography & Control Themes:**
  - Saved intentionally for last—once shared foundation icons, programmatic/logical tool extensions, and cross-domain groupings are known, author a clean, legible, tightly coordinated set of Godot `Theme` resources and shared icon sets across every Ideam workspace and tool.

---

### Stretch / Non-Critical-Path Packs *(Post-M6)*
Keep out of the critical path until M6 is fun, then slot in cleanly where they add delight:
- `IdeamClimatology` / `IdeamGeomorphology` / `IdeamEcology` — sky, weather, and surrounding hills/foliage backdrop.
- `IdeamCinematography` — spectator / desktop mirror camera for VR playtesting & recording.
- `IdeamWorldStreaming` — if the town expands beyond the square.
- `IdeamNetworking` — co-op alchemist + apprentice chaos.
- `IdeamQuantumDarwinism` — experimental emergent variation / rumor propagation.

---

## 3. Architecture & Deep Concept Design Scratchpad

### Governing Design Rules
- **Foundational-by-Default Rule:** A tool or mechanism stays domain-specific **only** if we can prove no other extant tool across domain bounds will use it *and* we can be reasonably certain no future tool in other domains will use it either. Otherwise, promote it to `ideam_foundation` (Tier 0).
- **5-Tier Tool Taxonomy (Verified Against `src/ideam_foundation/godot/tools/`):**
  - **Tier 1 — Domain Tools (`DomainToolInterface`, `godot::Control`):** Direct editors/inspectors interfacing with specific resources or nodes to author/inspect that domain's data.
  - **Tier 2 — Bridge Tools (`BridgeContractRegistry` / `ToolWorkspace`):** Cross-plugin workspaces accepting decoupled `BridgeContribution`s, running post-execute hooks, and emitting `BridgeHandoffReceipt`s (e.g., `ProjectWorkspace`, `DesignComposer`, `CharacterModeler`).
  - **Tier 3 — Smart Tools (`SmartToolBase` + `SmartToolProfile`, `RefCounted`):** Profile-driven operational controllers resolving layered preferences (`WorkflowProfile` override > `user_profile` > `default_profile`) to run reusable automated operations.
  - **Tier 4 — Workflow Orchestrators (`WorkflowOrchestrator` + `WorkflowProfile`):** Multi-plugin pipelines chaining BridgeTools, SmartTools, and `TaskGraphDOD` waves with scoped profile overrides and `BridgeHandoffReceipt` handoffs.
  - **Tier 5 — Agent Tools (`SemanticStyleRubric` / `SemanticCoverageReport`):** Rubric-driven coverage heatmaps and agentic orchestration over Tier 4 Workflows.

### Byte-Sized Cross-Domain Task Decomposition Rules (`TaskGraphDOD` & 6-Pack DAG)
- **Sibling-Pack Decoupling via Tier 0 Selection Metadata:** Tier 2 sibling packs (`ideam_worldgen`/`WorldStreaming`, `ideam_presentation`/`Lighting`, `ideam_runtime_sim`/`Physics`) never `#include` each other. Instead, they coordinate through Tier 0 `MemoryBufferSelectionPOD` parallel metadata (`lod_levels[]` for representation tiers `0..3` and `group_masks[]` for dirty/rebake/priority flags) plus Tier 0/1 POD buffers.
- **Grant Budget (`<= 4` Buffers per Logic):** Keep each `MetadataLogic`, `QueryLogic`, and `TransformLogic` within the 9-cache-line `MemoryGrantPOD` (`TMemoryGrant<4>`) budget to avoid heavy grants, prevent false `MemoryGraphDOD` write-collisions, and maximize concurrent `WorkerThreadPool` wave execution.
- **Range-Parallel Hot Paths:** Heavy per-entity, per-tile, or per-op `TransformLogic` structs implement `execute_range<T_View, T_Strategy>(ctx, view, start, count)` so `TaskGraphDOD` automatically slices work into 64-element cache-aligned chunks.
- **Standard 4-Wave Frame Pattern:**
  1. *Wave 1 (`MetadataTask`, CPU Parallel):* Classify entities → write `lod_levels[]` + `group_masks[]`.
  2. *Wave 2 (`QueryTask`, CPU Parallel):* Frustum/distance/LOD/bitmask queries fork zero-copy per-tier `MemoryBufferSelectionPOD` views.
  3. *Wave 3 (`TransformTask` CPU + `COMPUTE_GPU`, Disjoint Parallel Fan-Out):* Impostor/HLOD pack, MultiMesh batch pack, Paged Vector Tile dirty rasterize, SDF CSG delta SSBO pack, budgeted Physics collider rebake, and Lighting importance/SSBO pack run concurrently on disjoint output buffers.
  4. *Wave 4 (`GODOT_REFLECTION` / Main-Thread Commit):* `RenderingServer::multimesh_set_buffer`, `Texture2DRD` binds, `PhysicsServer3D` shape swaps, and `LightServerBatchSync`.

### Consolidated Tier 0 Foundational Primitives (M1)
| Primitive | Mechanical Role |
| :--- | :--- |
| `BudgetDistributionResource` | Arbitrary `N` categories normalizing to `100%`; stratified batch quotas + weighted seeded sampling |
| `ConstraintMatrixResource` | N-axis intersection grid → tag admission/rejection gates + bounded parameter envelopes |
| `ParametricModifierSchema` | Hybrid schema + typed dictionary handshake for named bool flags & bounded scalar dials |
| `PaletteBudgetResource` | Embeds `BudgetDistributionResource` + per-tier HSV/Value/Contrast clamps + focal bypass |
| `ElasticCycleResource` | 4-phase interruptible cyclic state machine (`Ambient → Hook → ElasticBeat → Recover`) |
| `ResponseCatalogResource` | Composes `ConstraintMatrixResource` + `BudgetDistributionResource` + named dial vector modulation |
| `SpatialZone` + `SpatialInterferenceSolver` | Priority reservations, multi-channel interference, sightline cones, quiet-zone density/contrast damping, aperture framing |
| `SpatialStratificationResource` | Arbitrary `N` bands along `X`/`Y`/`Z`/`Radial`/`PathT` + scale compression + per-band tags + `BudgetDistributionResource` |
| `PerturbationProfileResource` | Seeded bounded regularity-breaking jitter respecting clearance masks |
| `SurfaceAccumulationProfile` | Directional vector + contact height + crevice accumulation mask parameters |
| `StagedClusterResource` (+ Tier 1 `StagedClusterNode3D`) | Ordered causal phases (`Setup`/`Trigger`/`Aftermath` or custom) + per-phase `Socket3D` bindings + `SpatialZone` |

---

## 4. Living Dogfooding Logs (Goals A, B, C, D)

### A. Tool Friction & Gap Log
| Date | Milestone | Plugin / Tool | What Worked Well | What Broke / Felt Clunky | Missing or Unneeded |
| :--- | :--- | :--- | :--- | :--- | :--- |
| 2026-12-15 | Pre-M0 | `MemoryProfiler` | Auto-populated TaskGraph internal buffers | Layout/scrollbars broken; gauge triangulation error; initial schema not persisted | Fixed in M0 (unified onto `ToolWorkspace`) |
| 2026-12-15 | Pre-M0 | `Narratives` | `IdeamResourceLink` persisted across reload | Circular refs on other Resources; inspector warning on long metadata ID | Fixed in M0 (`NarrativeMetadataResource` + int-ID tag lists) |
| 2026-12-16 | Pre-M0 | `CharacterModeler` | — | 4 errors on open with new `LoomisCharacterNode3D` | Fixed in M0.4 |
| 2026-12-20 | M0 | `CharacterModeler` / `Design` | Live open/close, spline cage edit, scene reload, and clean Godot unload all green | `IdeamGizmoSession`/`CharacterModeler` close UAFs; `ProportionContainer3D` reload recursion; unbound `FormScaffoldResource::_on_node_cage_changed` | All 3 fixed & verified during M0 Done Gate |
| 2026-12-22 | M2 | `SDFVolumeNode3D` & Companion Resources | `m2_multi_rep_vr_playground.tscn` runs cleanly in-editor across all 4 tiers | `SDFFieldResource` presents no user controls; `OctahedralImpostorAtlas` presents no user controls; `PagedVectorTileCache` cannot be created in the editor (`RefCounted`); `PaletteBudgetResource` needs a visual swatch/tier-clamp control + custom inspector | Tracked & scheduled as **M2.5 — Visual Graphics, SDF & Palette Authoring Tools** before M3 |
| 2026-12-22 | M2.5 | `SDFGpuBridge` / `SDFVolumeNode3D` / `OctahedralImpostorAtlas` / `ideam_agent_bridge` | Visual CSG authoring, carving, palette swatches, and impostor baking work end-to-end; clean editor shutdown with no leaked resources | Carve + clear deltas triggered repeated `RenderingDevice` `Attempted to free invalid ID` errors (22 → 33); `bake_collision_shape` passed indexed verts to `ConcavePolygonShape3D::set_faces`; synchronous `memdelete` in UI row rebuilds; `new_octahedral_impostor_atlas.tres` was 2.8 MB (`FORMAT_RGBAF` text); offline Agent Bridge dropped session logs on exit; live re-test (`12:49`) confirmed zero RD errors and `13:45` confirmed `Ctrl+S` auto-saves external `.tres`, but found edits didn't show `*` unsaved indicator and Carve strokes lacked `Ctrl+Z` undo | Fixed `ImageTexture` 1D lookup tables + detach-before-free RD RIDs, `mesh->get_faces()`, impostor `grid_dim`/`impostor_radius` shader parity, `queue_free()` + `_exit_tree()` disconnects, `FORMAT_RGBA8` + `save_binary_res()` / `Save .res` button, `.agent_tmp/last_session_logs.json` persistence, lazy `PaletteBudgetResource::swatch_distribution_`, foundational `ToolRegistry` dirty-external-resource tracker (`EditorInterface::mark_scene_as_unsaved()` + `IdeamEditorPlugin::_save_external_data()`), and data-owned `IdeamUndoRedo` + atomic transactions on `SDFFieldResource` (incl. `recorded_deltas_`) & `PaletteBudgetResource`. **Policy:** keep human-authored specs as `.tres`; save baked/pixel-heavy resources as compressed binary `.res`. |

### B. Tier 1 Domain Tool & Tier 3 Smart Tool Candidates
| Candidate Name | Tool Tier | Domain(s) | Repeatable Pain Point It Solves | Target | Status |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `BudgetDistributionEditor` / `PaletteBudgetEditor` | Tier 1 (`DomainToolInterface`) | `Foundation` | Authoring normalized N-category splits and chroma/contrast clamp envelopes | M1 / M2.5 | Complete (`2026-12-22`, M2.5.2 visual inspector & widgets) |
| `ConstraintMatrixEditor` / `ResponseCatalogEditor` | Tier 1 (`DomainToolInterface`) | `Foundation` | Grid editing of N-axis tag gates, parameter bounds, and dial-modulated responses | M1 | Planned |
| `SpatialZone` / `StagedClusterEditor` | Tier 1 (`DomainToolInterface`) | `Foundation` / `Design` | Authoring priority exclusion aprons, sightline cones, quiet zones, and causal phases | M1 | Planned |
| `SDFFieldLayerEditor` / `SDFVolumeGizmo` | Tier 1 (`DomainToolInterface` + `IdeamGizmoSession`) | `Geometry` / `Design` | Non-destructive CSG layer stack, 3D viewport gizmos/carve cages, toolbar, sculpt brush, and slice preview | M2.5 | Complete (`2026-12-22`, M2.5.1) |
| `OctahedralImpostorInspector` | Tier 1 (`EditorInspectorPlugin`) | `Mesh` / `Geometry` | Baking octahedral atlases from `SDFFieldResource`, viewing Albedo/Normal+Depth sheets, and turntable preview | M2.5 | Complete (`2026-12-22`, M2.5.3) |
| `PagedVectorTileAtlasInspector` | Tier 1 (`EditorInspectorPlugin`) | `Geometry` / `Tiles` | Creating/editing paged vector tile atlases with slot preview grid, status badges, and quick-edit launch | M2.5 | Complete (`2026-12-22`, M2.5.4) |
| `VectorGraphicEditor` / `IconEditor` | Tier 1 (`DomainToolInterface`) | `Images` / `Geometry` / `Splines` | Authoring DOD 2D vector textures and Godot 16×16 snap-grid `.svg` icons (upgraded with tool strip, layers, and palette picker in `GeometryComposer`) | M2 / M2.5 | Complete (`2026-12-22`, M2.5.4) |
| `BudgetQuotaSamplerSmartTool` | Tier 3 (`SmartToolBase`) | `Foundation` | Profile-driven stratified quota & weighted sampling against `BudgetDistributionResource` + `ConstraintMatrixResource` | M1 | Planned |
| `PaletteCohesionSmartTool` | Tier 3 (`SmartToolBase`) | `Foundation` / `Materials` / `Images` | Profile-driven chroma/contrast clamping & weathering alignment across themes/LUTs/subtrees | M1 | Planned |
| `SpatialPlacementSmartTool` | Tier 3 (`SmartToolBase`) | `Foundation` / `Design` | Profile-driven spatial interference solving, sightline/aperture checks, stratification, and bounded perturbation | M1 | Planned |
| `StagedClusterDirectorSmartTool` | Tier 3 (`SmartToolBase`) | `Foundation` / `Narratives` / `Games` | Profile-driven causal phase transitions, `ElasticCycleResource` ticks, and dial-modulated response selection | M1 | Planned |

### C. Tier 4 Workflow Tool Candidates (`WorkflowOrchestrator` Backlog)
| Candidate Name | Chained Domains / Tools | End-to-End Authoring Pipeline | Priority | Status |
| :--- | :--- | :--- | :--- | :--- |
| `ProjectBootstrapWorkflow` | `ProjectWorkspace` + all domain `ProjectModuleManifest`s | One-click scaffolding of project constraint bible, registries, and skeletons | High (M3) | Planned |
| `ProceduralPlaceWorkflow` | `Design` + `WFC` + `Tiles` + `ProceduralGen` + `Ecology` + `Materials` + `Navigation` | 4-tier seeded place generation (Macro/Strata → Reservations → Simulation/Perturbation → Contrast/Weathering/Nav) | High (M4) | Planned |
| `CharacterCastWorkflow` | `Characters` + `Design` + `Materials` + `Images` + `Tiles` + `Animation` | Stratified cast generation from 5-layer Character Style Guide + `CharacterWorkflowOrchestrator` | High (M5) | Planned |
| `LivingSquareWorkflow` | `Narratives` + `Minds` + `Communications` + `Games` + `Linguistics` + `Design` | Interruptible, dial-modulated streetmosphere routines + causal vignettes + spatial hot-spot spacing | High (M6) | Planned |

### D. Playtester Feedback Log
| Date | Tester | Build / Seed | Highlight / Fun Moment | Confusion / Friction | Action Item |
| :--- | :--- | :--- | :--- | :--- | :--- |
| *(Log starting in M6)* | | | | |
