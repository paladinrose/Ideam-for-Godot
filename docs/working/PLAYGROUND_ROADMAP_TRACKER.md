# Ideam for Godot 4.7 — Playground Dogfooding & Master Roadmap Tracker

> **Purpose:** This living tracker brings the extension's remaining technical work, deep architectural experiments, and in-Godot dogfooding into one concrete sequence.
>
> **The Real Goal of the Playground** *(VR Alchemist's Lab + Adjacent Town Square)* is not just a tech demo—it is a hands-on vehicle to:
> - **A.** Play with our own tools in Godot and discover what works, what doesn't, what's lacking, and what's unnecessary.
> - **B.** Map out a large swath of **Smart Tools** (`SmartToolBase`) to fill out the toolbox.
> - **C.** Map out **Workflow Tools** (`WorkflowOrchestrator`) once we see how tools combine in practice.
> - **D.** Create an ideal interactive space for gathering playtester feedback.

---

## 0. Ground-Truth Baseline (Already Complete — Do Not Redo)

Snapshot verified against the repository on `2026-12-16`:
- **6-Pack Monorepo Overhaul:** Complete. All 6 packs (`ideam_foundation`, `ideam_spatial`, `ideam_presentation`, `ideam_runtime_sim`, `ideam_worldgen`, `ideam_narrative_ai`) and all 33 plugins/domains are implemented in `src/ideam_*/` and passing headless smoke checks.
- **Tasks & Memory Core Upgrades (Phases 1–3):** Complete in C++ (`SConstruct` SIMD & `vec_report` flags, `WorkerThreadPool` wave dispatch + `supports_parallel_range()`, `FreeBlock` sub-allocator + `free_buffer()`/`resize_buffer()`/`compact_step()`, `Tier1CommandType` commands).
- **Still Deferred / Optional:** Tasks & Memory Phase 4 (editor fragmentation/rebase counters + `TaskGraphEdit` static lints) and SDF Phase 3 (3D Dual Contouring QEF + 3D JFA voxelizer)—pull in opportunistically as needed.

---

## 1. Milestone Sequence Overview

| ID | Milestone | Core Goal | Status |
| :--- | :--- | :--- | :--- |
| **M0** | **Stabilize the Workbench** | Clear `todo.txt` circular-resource traps and `user_notes.jsonl` tool/layout/session bugs before authoring assets. | `Next Up` |
| **M1** | **Unified SDF Core Capabilities** | Land central SDF IR, GPU shader mirror, and core domain emitters *before* generating playground assets so nothing gets invalidated later. | `Not Started` |
| **M2** | **VR Lab Shell & Tactile Toys** | Build a playable VR lab room with physical + SDF-powered alchemical toys, audio, lighting, VFX, and cymatics. | `Not Started` |
| **M3** | **"Predictably Procedural" Lab + Town Square** | Replace static blockout with the seeded solver pipeline (guaranteed functional contract, fresh arrangement every launch). | `Not Started` |
| **M4** | **Character Style Guide & Procedural Cast** | Define the 5-layer Character Style recipe and spawn 6–10 cohesive, rigged cartoon townsfolk with modular apparel. | `Not Started` |
| **M5** | **Living Routines, Disruptive Chaos & Feedback** | Wire up `Narratives`, `Minds`, `Games`, `Communications`, and `Linguistics` for fun-to-disrupt behaviors + playtester feedback loop. | `Not Started` |

---

## 2. Detailed Milestone Checklists

### M0 — Stabilize the Workbench *(Start Next Session Here)*
Clear every blocker surfaced in `docs/working/todo.txt` and `godot-project/.agent_tmp/user_notes.jsonl` so in-Godot dogfooding is friction-free.

- [x] **M0.1 — Circular Resource Audit (`todo.txt`):** Audit all `Resource` subclasses across all 6 packs for cyclic references (Godot's `"Recursion detected. Unable to assign resource to property."`) and replace back-references with `IdeamResourceLink` (matching Narratives' `Character`/`Plot`/`Prop` pattern).
- [x] **M0.2 — `IdeamResourceLink` Metadata ID Warning (`user_notes` #13–14):** Handle or suppress Godot Inspector's metadata ID length warning cleanly so reflective Ideam tools never choke on it.
- [x] **M0.3 — Tool Window Sizing, Scrollbars & Layout Unification (`user_notes` #5–8, #10):**
  - [x] Refactor `MemoryProfiler` onto the shared `ToolWorkspace` layout/scrolling system (greedy center work panel forcing sidebars to min size, working horizontal/vertical scrollbars, bottom workspace expanding properly).
  - [x] Fix `GraphComposer` (`TaskGraphEdit`) collapsing to minimum size instead of expanding horizontally and vertically.
  - [x] Fix `ProjectWorkspace` contents compressing to the top inside an oversized window.
  - [x] Standardize `ScrollContainer` / minimum-size behavior across all `Project > Tools` windows.
- [x] **M0.4 — Live Session Errors (`user_notes` #3–5, #11, #15–16):**
  - [x] Fix `MemoryProfiler` circular-gauge triangulation errors on uninitialized `MemoryManagerResource` and when switching buffers.
  - [x] Fix `MemoryManagerResource` managed buffer schema serialization so buffers appear on initial open without needing to open `TaskGraphResource` first.
  - [x] Fix the 2 errors firing on every `Project > Tools > Narratives Composer` open.
  - [x] Fix the 4 errors triggered after creating a `LoomisCharacterNode3D`, adding a character resource, and opening `CharacterModeler`.
  - [x] Verify the recurring window error (`user_notes` #3, #12) is resolved consistently across tool popups.
- [x] **M0.5 — Narratives Data Model Polish (`user_notes` #9):** Integer-ID lists + reusable `NarrativeMetadataResource` lookup tables + title-based Inspector UX for `Narreme` Traits & Narrative Groups:
  - [x] Create reusable `NarrativeMetadataResource` storing stable monotonic `int32_t` ID -> `String` title lookup tables for Traits and Narrative Groups (strictly acyclic — zero references to `Narreme`).
  - [x] Migrate `Narreme` to hold `Ref<NarrativeMetadataResource> metadata` and `PackedInt32Array` `traits` / `narrative_groups`, with ID/title helpers and fast-path + cross-table title-fallback comparison methods (`score_similarity()`, `matches_trait_from()`, `matches_narrative_group_from()`, `count_shared_traits()`, `count_shared_narrative_groups()`).
  - [x] Support optional default `NarrativeMetadataResource` propagation on `Narrative` (propagating `Narrative`'s `metadata` to unassigned roster narremes on init/add/set, plus `apply_default_metadata_to_roster()`).
  - [x] Feed real `Narreme` trait & narrative group IDs/titles into `DataOrientedNarrative` -> `NarrativeDOD` 128-bit trait bitmasks (`trait_bitmask_lo/hi`) and 64-bit group masks (`group_mask`).
  - [x] Add title-based `NarremeTagListEditorProperty` in `NarrativesInspector` for authoring/toggling/creating/removing `traits` and `narrative_groups` by title (plus `NarrativeMetadataResource` inspection support).
  - [x] Register new classes, author/update XML docs, build `ideam_narrative_ai` + `all`, verify `check_docs_sync.py --strict` and headless scene + editor smoke checks.
- [ ] **M0 Done Gate:** All affected packs build cleanly via `scripts/agy_build.ps1`, `check_docs_sync.py` passes, headless smoke check is green, and a manual Godot pass opens `MemoryProfiler`, `GraphComposer`, `ProjectWorkspace`, `NarrativesComposer`, and `CharacterModeler` with zero errors.

---

### M1 — Unified SDF Core Capabilities *(Before Asset Generation)*
Implement the central SDF capabilities from `docs/working/Ideam Core Extension 4.7 — Signed Distance Function Integration Report.md` so alchemy toys, Loomis characters, architectural cutouts, and tile shaders can build on a stable representation from day one.

- [ ] **M1.1 — Unified IR & GPU Mirror (SDF Phase 1):**
  - [ ] Generalize `CSGSplineOpPod` into a 32-byte GPU-aligned `SDFInstructionPOD` (primitives, smooth booleans, domain folds, `style_slot_id`).
  - [ ] Add `SDFFieldCompiler` accepting Geometry, Splines, Tiles, and Design inputs into a single bytecode stream.
  - [ ] Create `ideam_sdf_core.gdshaderinc` mirroring `SDFMath<T>` primitives & combinators.
  - [ ] Wire `RDStorageBufferSyncTransformLogic` + `RDTexture2DRDBridgeTransformLogic` to stream SSBOs and `Texture2DRD`/`Texture3DRD` distance atlases.
- [ ] **M1.2 — Core Domain Builders & Hybrid Rendering (SDF Phase 2 Core):**
  - [ ] Add `SDFVolumeNode3D` with dual mode: **Raymarch Preview** (live dynamic/mutating props & potions) and **Bake `ArrayMesh` + Collider** (static architecture, rigged characters, physics props).
  - [ ] Add closed-form SDF emitters for the 7 `FormScaffoldCore` Loomis primitives + `MetamorphicCore` phase rules (unlocks M4 characters & weird alchemy mutations).
  - [ ] Add `BlueprintCore` / `ApertureCutoutPod` SDF wall/door/window cutouts (unlocks M3 lab & town square architecture).
  - [ ] Add Euclidean `IsohedralTiling2D` wallpaper domain-fold shader support (unlocks M2/M3 tiled floors, walls, banners, and magic circles).
  - [ ] Bind `Theme3DResource` / `Style3DResource` semantic material blending (`SDFSample` blend across smooth-union fillets).
- [ ] **M1 Done Gate:** A minimal test scene in Godot renders both a live raymarched SDF object (e.g., morphing alchemical blob / CSG spline) and a baked `ArrayMesh` from the same `SDFVolumeNode3D` pipeline with zero shader/bridge errors.

*(Deferred to later if needed: SDF Phase 3 — 3D Hermite QEF Dual Contouring and 3D Jump Flood EDT compute voxelizer.)*

---

### M2 — VR Lab Shell & Tactile Toys
Get into VR quickly with a playable alchemist's workshop and 2–3 deeply tactile, fun-to-mess-with toys.

- **Tools Exercised In-Godot:** `IdeamProjectTools`, `IdeamVR`, `IdeamPhysics`, `IdeamMesh`, `IdeamMaterials` (`MaterializerWorkspace`), `IdeamImages` (`ImageProcessorWorkspace`), `IdeamLighting`, `IdeamAudio`, `IdeamVFX`, `IdeamCymatics`, plus M1's `SDFVolumeNode3D`.
- [ ] **M2.1 — VR Rig & Grab/Throw Loop:** Use `IdeamProjectTools` to create directory and file scaffolding for project. Stand up walkable VR player rig in the lab shell with reliable hand grabbing, pouring/tossing, and physics interaction.
- [ ] **M2.2 — Core Lab Toys (2–3):**
  - [ ] **Bubbling Cauldron:** `IdeamCymatics` nodal ripples + `IdeamVFX` steam/sparks + `IdeamAudio` reactive bubbling + `IdeamLighting` dynamic cauldron glow.
  - [ ] **SDF Morphing Reagent / Clay / Potion Toy:** Interactive `SDFVolumeNode3D` object that blends, mutates, or reacts when reagents are combined or shaken.
  - [ ] **Grabbable Flasks & Ingredients:** Authored/textured via `IdeamImages` + `MaterializerWorkspace`, ready to toss out the window into the square later.
- [ ] **M2.3 — Dogfooding Pass:** Record friction, Smart Tool candidates, and Workflow candidates in Section 4.

---

### M3 — "Predictably Procedural" Lab + Town Square
Turn the static blockout into a seeded procedural environment that guarantees the same playable context every launch while rearranging layout, architecture, and props.

- **Tools Exercised In-Godot:** `DesignComposer` (`BlueprintCore`, `StructureLayoutSolver`, `ParametricAssemblyRecipe`), `GeometryComposer`, `SurfacesComposer`, `IdeamSplines`, `IdeamTiles` (`IsohedralTiling2D`), `ProceduralComposer`, `IdeamWaveFunctionCollapse`, `IdeamNavigation`.
- [ ] **M3.1 — Guaranteed Feature Contract:** Define the non-negotiable scene manifest:
  - *Lab:* 1 workbench (with VR standing clearance), 1 cauldron, 1 reagent shelf, 1 doorway + 1 open window facing the square.
  - *Town Square:* 1 central focal point (fountain/well), 3–4 activity stations (stalls, benches, noticeboard), 1 walkable perimeter loop, valid nav coverage.
- [ ] **M3.2 — Solver Pipeline:** Wire `BlueprintCore` + `StructureLayoutSolver` + `Socket3D` for topological invariants, `WFC` + `IdeamTiles` for floor/wall/roof variation, and `ParametricAssemblyRecipe` for seeded furniture/prop placement.
- [ ] **M3.3 — Navigation & Verification:** Bake/update `IdeamNavigation` over the generated square and test 5+ distinct seeds to verify every launch is playable and visually fresh.
- [ ] **M3.4 — Dogfooding Pass:** Update Section 4 logs.

---

### M4 — Character Style Guide & Procedural Cast
Explore and codify what a **game-wide Character Style** means in Ideam, then use it to populate the town square.

- **Tools Exercised In-Godot:** `CharacterModeler` (`CharacterWorkflowOrchestrator` + `CharacterScaffoldSmartTool`, `CharacterTopologySmartTool`, `CharacterFeatureSmartTool`), `IdeamAnimation` (IK, skinning, spring bones), `IdeamMaterials` (Material Themes), `IdeamImages` (palette LUTs), `IdeamTiles` (fabric motifs), M1's Loomis/Metamorphic SDF.
- [ ] **M4.1 — Define the 5-Layer Character Style Recipe:**
  1. *Proportions & Silhouette:* `ProportionRulerGraph` + `FormScaffoldCore` archetype ranges (e.g., *Stocky Merchant*, *Lanky Courier*, *Plump Baker*, *Hunched Elder*).
  2. *Surface & Form Language:* Smooth-union `k` / bevel/edge treatment across Loomis primitives.
  3. *Apparel & Accessories:* Socket-mounted modular pieces (`Socket3D`: hats, aprons, cloaks, pouches, brooms/baskets).
  4. *Color, Material & Pattern:* `Theme3DResource` + Material Themes + palette LUTs + tile motifs.
  5. *Motion & Voice Signature:* `IdeamAnimation` posture/spring-bone bias + `IdeamLinguistics` naming/speech flavor.
- [ ] **M4.2 — Procedural Cast Generator:** Spawn 6–10 distinct, visually cohesive, rigged cartoon townsfolk from one Style Guide + world seed.
- [ ] **M4.3 — Dogfooding Pass:** Update Section 4 logs (especially `CharacterModeler` Smart Tool / Workflow opportunities).

---

### M5 — Living Routines, Disruptive Chaos & Playtester Feedback
Bring the square to life so disrupting townsfolk from the lab (or walking out into the square) is immediately hilarious, reactive, and legible—and instrument the playground for Goal D.

- **Tools Exercised In-Godot:** `NarrativesComposer`, `IdeamMinds` (`InformationMatrixDOD`, `AgentMindResource`), `IdeamGames` (`GameplayRule`, `GameEntity`, `GameAgent`), `IdeamCommunications`, `IdeamLinguistics`, `IdeamTasks` (DOD sim ticks), `IdeamTutorials` (onboarding & feedback prompts).
- [ ] **M5.1 — Author 3–4 Disruptable Routines (`IdeamNarratives`):** e.g., *Fruit Vendor tending cart*, *Sweeper sweeping the cobblestones*, *Gossiping pair at the fountain*, *Courier delivering a crate to the lab*.
- [ ] **M5.2 — Disruption Rules (`IdeamGames`):** Wire VR actions (throwing flasks, splashing potions, knocking over props, ringing a bell) into structured Incidents & world-state changes.
- [ ] **M5.3 — Reactive Brains & Barks (`IdeamMinds` + `IdeamCommunications` + `IdeamLinguistics`):** Agents perceive Incidents, update beliefs/emotions, abandon/adapt routines, and fire reactive comic barks/chatter.
- [ ] **M5.4 — Playtester Feedback Loop (Goal D):** Add lightweight onboarding (`IdeamTutorials`) and a simple way for playtesters to flag fun moments, confusion, or bugs.
- [ ] **M5.5 — Dogfooding Pass:** Consolidate Section 4 into a prioritized Smart Tool & Workflow Tool build list.

---

### Stretch / Non-Critical-Path Packs *(Post-M5)*
Keep out of the critical path until M5 is fun, then slot in cleanly where they add delight:
- `IdeamClimatology` / `IdeamGeomorphology` / `IdeamEcology` — sky, weather, and surrounding hills/foliage backdrop.
- `IdeamCinematography` — spectator / desktop mirror camera for VR playtesting & recording.
- `IdeamWorldStreaming` — if the town expands beyond the square.
- `IdeamNetworking` — co-op alchemist + apprentice chaos.
- `IdeamQuantumDarwinism` — experimental emergent variation / rumor propagation.

---

## 3. Deep Concept Design Scratchpad

*(Capture evolving design insights here as we discover them in practice.)*

- **"Predictably Procedural" Invariants:**
  - *TBD during M3*
- **Character Style Guide Schema:**
  - *TBD during M4*
- **Disruption-to-Reaction Loop (`Games` -> `Minds` -> `Narratives` -> `Communications`):**
  - *TBD during M5*

---

## 4. Living Dogfooding Logs (Goals A, B, C, D)

### A. Tool Friction & Gap Log
| Date | Milestone | Plugin / Tool | What Worked Well | What Broke / Felt Clunky | Missing or Unneeded |
| :--- | :--- | :--- | :--- | :--- | :--- |
| 2026-12-15 | Pre-M0 | `MemoryProfiler` | Auto-populated TaskGraph internal buffers | Layout/scrollbars broken; gauge triangulation error; initial schema not persisted | Needs unification with `ToolWorkspace` layout |
| 2026-12-15 | Pre-M0 | `Narratives` | `IdeamResourceLink` persisted across reload | Circular refs on other Resources; inspector warning on long metadata ID | Audit all Resources (`todo.txt`); consider int-ID tables for Narreme traits/groups |
| 2026-12-16 | Pre-M0 | `CharacterModeler` | — | 4 errors on open with new `LoomisCharacterNode3D` | Fix in M0.4 |

### B. Smart Tool Candidates (`SmartToolBase` Backlog)
| Candidate Name | Domain(s) | Repeatable Pain Point It Solves | Priority | Status |
| :--- | :--- | :--- | :--- | :--- |
| *(Log as discovered in M2–M5)* | | | | |

### C. Workflow Tool Candidates (`WorkflowOrchestrator` Backlog)
| Candidate Name | Chained Domains / Tools | End-to-End Authoring Pipeline | Priority | Status |
| :--- | :--- | :--- | :--- | :--- |
| *(e.g., Character Style Studio)* | `Characters` + `Design` + `Materials` + `Images` + `Tiles` + `Animation` | Author & preview a 5-layer Character Style Guide and spawn test casts | High (M4) | Idea |
| *(e.g., Procedural Place Studio)* | `Design` + `WFC` + `Tiles` + `ProceduralGen` + `Navigation` | Define a Guaranteed Feature Contract and preview seeded layouts | High (M3) | Idea |

### D. Playtester Feedback Log
| Date | Tester | Build / Seed | Highlight / Fun Moment | Confusion / Friction | Action Item |
| :--- | :--- | :--- | :--- | :--- | :--- |
| *(Log starting in M5)* | | | | |
