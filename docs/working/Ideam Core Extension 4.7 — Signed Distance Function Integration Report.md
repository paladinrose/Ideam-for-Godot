# **Signed Distance Function Integration Across Ideam Core Extension 4.7**

Your GDExtension already has half an SDF engine—unifying Geometry, Splines, Tiles, and Design through a shared SDF field compiler and GPU bridge unlocks both watertight 3D modeling and live Godot 4.5 shaders.

Rather than building an isolated SDF plugin, the highest-leverage addition to Ideam\_Core\_Extension\_4\_7 is a unified SDF field compiler and GPU bridge. Because your C++26 Data-Oriented Design (DOD) substrate already ships `SDFMath<T>`, 16-byte postfix CSG bytecode (CSGSplineOpPod), and Godot 4.5 RenderingDevice SSBO and `Texture3DRD` bridges, Geometry, Splines, Tiles, and Design can feed both watertight mesh extraction and live raymarched shaders from a single representation.

| Key Domain / Feature | Architecture Status | Target Pipeline Capabilities | GPU Transport Layer |
| :---- | :---- | :---- | :---- |
| **4 Unified Domains** | Shared GLM \+ C++26 DOD memory substrate | Unifies Geometry, Splines, Tiles, and Design domains | `TaskGraphDOD` Interop |
| **16-Byte Postfix Ops** | `CSGSplineOpPod` is strictly `alignas(16)` | Native `std430` SSBO-ready for live GPU evaluation | `RDStorageBufferSync` |
| **3 Existing GPU Bridges** | Active in `TaskGraphDOD` | `Texture2DRD`, `Texture3DRD`, and SSBO synchronization | `RDTexture2DRDBridge` |
| **7 Analytic Primitives** | Defined in `FormScaffoldCore` | Direct mapping from Loomis primitives to closed-form 3D SDF math | Primitive Stream SSBO |

# **1\. Existing DOD Primitives Eliminate Most of the SDF Plumbing**

Auditing `src/core/` and `src/godot/` reveals that Ideam\_Core\_Extension\_4\_7 is unusually well-positioned for Signed Distance Function workflows. Most Godot extensions struggle to bridge CPU authoring data to GPU shaders without serialization stalls. Your MemoryManagerDOD already owns a godot::RenderingDevice\* handle, and TaskGraphDOD already includes RDStorageBufferSyncTransformLogic, RDTexture2DRDBridgeTransformLogic (supporting both Texture2DRD and Texture3DRD), RDComputePipelineDispatchTransformLogic, ShaderMaterialParamSyncTransformLogic, and MeshSurfaceExportTransformLogic.

What is missing is the unifying layer: SDFMath\<T\> and SDFGrid2DResource currently live in 2D Geometry, CSGSplineTree3D evaluates triangle-soup leaves on the CPU, Tiles operate purely on explicit polygons and graphs, and Design solves boxes and sockets without volumetric blending. Connecting these four domains through a shared SDF evaluation contract unlocks capabilities neither polygonal modeling nor standalone shaders can achieve alone.

## **Four-Domain Readiness & Dual-Pipeline Matrix**

| Domain | Existing Hooks in Repo | Modeling Possibility | Shader Possibility | GPU Transport |
| :---- | :---- | :---- | :---- | :---- |
| **Geometry** | `SDFMath<T>`, `SDFGrid2DResource`, `SDFJumpFloodEDTTransformLogic`, `SDFMarchingCubesExtractTransformLogic`, `VoronoiMath2D`, `TensorFieldMath2D` | 3D Dual Contouring (Hermite QEF) for sharp creases; 3D JFA voxelization; Chladni relief baking; SDF-guided anisotropic remeshing | `Texture2DRD`/`3DRD` distance atlases; analytic `fwidth()` 2D CAD AA; Voronoi F1/F2 bevels; world-space SDF soft shadows & AO | `RDTexture2DRDBridge` (`R32F` / `RGBA32F`) |
| **Splines** | `CSGSplineTree3D` (`CSGSplineOpPod`), `SplineCageVolume3D`, `Spline1D..4D`, `ParallelTransport3D`, `op_spline_bevel_union` | Analytic Bezier/capsule-chain SDFs replacing triangle-soup leaves; `Spline1D` custom fillet profiles; `Spline4D` W-channel variable radius & blend | Direct GPU stack-based postfix raymarching of `CSGSplineOpPod`; Bishop-frame curvilinear \$(s, r, \\theta)\$ UVs; `Spline4D` HSVA color-by-distance | `RDStorageBufferSync` (`std430` SSBO) |
| **Tiles** | `IsohedralTiling2D` (17 groups, 81 Tactile IH), `HyperbolicTiling2D` (`MobiusSU11POD`), `SphericalGoldbergPolyhedron`, `TilingSeamStitcher2D` | Fundamental-domain 3D SDF relief stamping; 4th stitch mode `SDF_SMOOTH_BLEND`; Goldberg hex-prism planet carving & beveling | Infinite zero-geometry wallpaper & Poincaré disk shaders via exact reflection/\$SU(1,1)\$ folds; Eikonal flow-field foam & rune shaders | Uniform / SSBO symmetry folds \+ LUT |
| **Design** | `FormScaffoldCore` (7 Loomis primitives), `ProportionRulerGraph`, `MetamorphicCore`, `BlueprintCore`, `StructureLayoutSolver`, `Style3DResource` | Watertight Loomis SDF skins auto-rigged to `ScaffoldBoneExportEntry`; topology-free `MetamorphicCore` biomass grafts; exact 3D wall aperture cutouts | Semantic material blending via `vec2(d, style_id)` \+ smooth-union factor \$h\$; socket wear/AO masks; live 4-ft architectural section-cut shaders | SSBO primitive stream \+ `ShaderMaterialParamSync` |

# **2\. Geometry: Upgrade 2D Grids and Marching Tetrahedra Into Sharp-Feature 3D Volumes**

Geometry is already your SDF foundation. `src/core/geometry/sdf_math.h` provides exact 2D and 3D primitives, quadratic polynomial smooth booleans (op\_smooth\_union, op\_smooth\_subtraction, op\_smooth\_intersection), op\_spline\_bevel\_union, Chladni standing-wave nodal fields, and Marching Squares. In `src/core/tasks/domains/geometry/transform_logic/`, you already have Felzenszwalb-Huttenlocher Separable EDT plus Jump Flooding (SDFJumpFloodEDTTransformLogic) and a 3D Marching Tetrahedra extractor (SDFMarchingCubesExtractTransformLogic).

## **Modeling Extensions**

* **3D Dual Contouring & Surface Nets:** Your own speculative notes in `sdf_math.h` call out Hermite QEF Dual Contouring. Adding it beside `SDFMarchingCubesExtractTransformLogic` preserves sharp 90-degree architectural corners and chamfered edges that Marching Tetrahedra inevitably rounds off.  
* **3D Jump Flood EDT for Arbitrary Meshes:** Extending `SDFJumpFloodEDTTransformLogic` from 2D (`Spatial2DStrategy`) to 3D (`Spatial3DStrategy`) lets any imported Godot mesh or closed `Polygon2DResource` extrusion become a signed volume in \$O(N \\log N)\$ compute passes.  
* **SDF-Guided Tensor & Voronoi Sculpting:** `TensorField2DResource` already exposes `set_sdf_source()`. Pairing signed distance gradients with `TensorFieldMath2D` aligns procedural masonry, grain, or hyperstreamline ribs along exact silhouette contours, while `VoronoiMath2D` F2-F1 cell-border distances carve organic fracture and foam cavities.

## **Shader Extensions**

* **Zero-Copy Distance Atlases:** Stream `GEOM_SDF_GRID_FLOAT32` into Godot's `Texture2DRD` and `Texture3DRD` via `RDTexture2DRDBridgeTransformLogic`. Spatial and canvas shaders can sample exact world-space distances for resolution-independent outlines, soft contact shadows, and ambient occlusion.  
* **Analytic Anti-Aliased 2D Rendering:** Drive `SDFGrid2DCanvas`, `BlueprintCanvas2D`, and `CymaticMap` overlays with screen-space derivative AA (`smoothstep(-w, w, d)` where `w = fwidth(d)`), keeping Chladni nodal curves razor-sharp at any zoom level.  
* **Voronoi & Chladni Displacement Shaders:** Evaluate `evaluate_chladni_wave_2d` and Voronoi edge distances directly in fragment or vertex shaders for reactive cymatic water ripples, force-field interference, and procedural cracked-stone normal maps without baking high-poly meshes.

## **Relative Leverage vs. Build Effort Across Top SDF Capabilities**

| Capability | Primary Track | Leverage (0–10) | Build Effort (0–10) | Key Existing Reuse |
| :---- | :---- | :---- | :---- | :---- |
| **`CSGSplineOpPod` GPU SSBO** | Shaders | 9.2 | 2.8 | `CSGSplineOpPod`, `RDStorageBufferSync` |
| **Loomis \+ Metamorphic SDF** | Modeling | 9.4 | 4.0 | `FormScaffoldCore`, `MetamorphicCore` |
| **Wallpaper & Poincaré Folds** | Shaders | 8.6 | 3.6 | `SymmetryMath2D`, `MobiusSU11POD` |
| **3D Dual Contouring (QEF)** | Modeling | 8.8 | 7.2 | `SDFMarchingCubesExtractTransformLogic` |
| **Semantic Material Blend** | Shaders | 8.2 | 3.2 | `Theme3DResource`, `Style3DResource` |
| **Blueprint Aperture Cutouts** | Modeling | 7.6 | 3.0 | `BlueprintCore`, `ApertureCutoutPod` |
| **`Texture3DRD` Atlas Bridge** | Shaders | 7.4 | 2.4 | `RDTexture2DRDBridgeTransformLogic` |
| **Goldberg Planet SDF Carve** | Modeling | 7.0 | 4.6 | `SphericalGoldbergPolyhedron` |

# **3\. Splines: Turn 16-Byte Postfix CSG Bytecode Into Live GPU Sculpting**

`src/core/splines/csg_spline_3d.h` is the quiet centerpiece of your extension's SDF potential. `CSGSplineTree3D<T>` already compiles arbitrary `SceneTree` hierarchies of `SplineCageVolume3D`, swept Spline3D tubes, and mesh proxies into a flat postfix instruction stream of CSGSplineOpPod—strictly 16 bytes, alignas(16), with zero heap allocations in the hot loop.

## **Modeling: From Triangle-Soup Leaves to Analytic Spline SDFs**

Today, `CSGSplineLeaf3D` evaluates SPLINE\_CAGE leaves against pre-sampled triangle lists and SWEPT\_TUBE leaves against sampled polylines. Upgrading leaf evaluation to analytic quadratic/cubic Bezier distance kernels—and feeding `Spline4D`'s \$w\$ channel as a continuous per-point radius or blend weight—eliminates faceted tube artifacts and makes smooth organic junctions (shoulder-to-thorax, branch-to-trunk) resolution-independent.

You can also wire Spline1DResource directly into `SDFMath::op_spline_bevel_union()`. Instead of a fixed circular fillet, an artist edits a 1D equalizer curve in Spline1DControl to sculpt stepped architectural moldings, chamfered weld beads, or scalloped creature ridges along every CSG intersection seam.

## **Shaders: Direct Postfix Raymarching & Bishop-Frame UVs**

Because `CSGSplineOpPod` is already 16-byte aligned, you can upload `ops_` and leaf descriptors straight to a Godot 4.5 SSBO via RDStorageBufferSyncTransformLogic and run an identical 16-deep float stack evaluator inside a GLSL compute or spatial raymarching shader. At ray hit points, evaluating `ParallelTransport3D`'s twist-free Bishop frames yields natural curvilinear coordinates (arc\_length \$s\$, radial \$r\$, azimuth \$\\theta\$)—letting scales, bark, or fabric wrap seamlessly around raymarched tubes without UV seams, while `Spline4DResource` drives smooth HSVA/RGBA color ramps by distance or curvature.

# **4\. Tiles: Non-Euclidean Domain Folding for Infinite Shaders and Procedural Relief**

Your Tiles domain covers all three constant-curvature geometries: Euclidean (`IsohedralTiling2D` spanning 17 IUCr Wallpaper Groups and 81 Tactile IH01..IH93 types), Hyperbolic (HyperbolicTiling2D with exact \$SU(1,1)\$ MobiusSU11POD isometries on the Poincaré disk), and Spherical (SphericalGoldbergPolyhedron GP(\$f\$,0) hex/12-pentagon planets). In SDF mathematics, symmetry groups are not just mesh generators—they are domain-folding operators.

## **Euclidean Wallpaper Folds**

* **Modeling:** Fold any 3D query point into a single fundamental domain via `SymmetryMath2D` before evaluating a sculpted relief SDF. One prototile stamp carves an entire masonry wall, ornamental ceiling, or `TilingSurfaceNode3D` spline ribbon without duplicating geometry.  
* **Shaders:** Mirror the 17 wallpaper groups' reflection, glide, and rotation folds in GLSL to evaluate exact `edge_splines_` SDFs at infinite zoom with zero texture tiling artifacts or mipmap seams.

## **Hyperbolic Poincaré Disk**

* **Modeling:** Use `PoincareGeodesicArcPOD` circle-inversion SDFs to carve recessed Escher-like hyperbolic reliefs or beveled game boards whose edge width stays visually constant under hyperbolic scaling.  
* **Shaders:** Port `MobiusSU11POD` reflection loops (6–12 iterations) into a fragment shader. Every pixel folds into the central \${p, q}\$ tile in microseconds, enabling live interactive hyperbolic recentering (`mobius_focus_`) and non-Euclidean portal/floor shaders with zero vertex density explosion near \$\|z\| \\to 1\$.

## **Goldberg Planets & Seam Blending**

* **Modeling:** Convert `GoldbergCell3DPOD` hex/pentagon prisms into beveled spherical SDFs, then subtract craters, canyons, or river channels smoothly across cell boundaries. Add an `SDF_SMOOTH_BLEND` fourth mode to `TilingSeamStitcher2D` to smoothly morph elevation and profile across mismatched tile regions.  
* **Shaders:** Feed `TilingNavigation2D`'s Eikonal wavefront arrival times and `BarycentricSubSplatPOD` weights into SDF distance-field shaders for shoreline foam, magical territory borders, and animated tactical range rings.

![][image3]  
*Domain folding evaluates Euclidean, hyperbolic, and spherical tile SDFs from a single fundamental cell. Left to right: Euclidean IsohedralTiling2D interior distance contours, hyperbolic {p, q} Poincaré disk geodesic inversions (HyperbolicTiling2D), and spherical GP(f,0) beveled hex/pentagon cells (SphericalGoldbergPolyhedron).*

# **5\. Design: Where SDF Turns Semantic Scaffolds and Body-Horror Mutations Into Living Geometry**

Of all four domains, Design has the most natural, immediate synergy with SDFs. Your FormScaffoldCore, MetamorphicCore, BlueprintCore, and ParametricAssemblyCore already describe forms parametrically and semantically—SDF simply removes the polygonal bottleneck when those forms fuse, mutate, or get cut open.

## **Three High-Impact Design Synergies**

* **Metamorphic Topology Without Mesh Tears:** `MetamorphicCore` already defines `META_OP_CSG_BIOMASS_GRAFT` with a `csg_smooth_k` parameter and Hermite `mutation_phase` in \$\[0..1\]\$. Evaluating a creature's scaffold as an SDF lets `META_OP_RADIAL_PROLIFERATION`, `META_OP_CHAIN_EXTRUSION`, and `META_OP_BRANCH_ERUPTION` split limbs, erupt tendrils, and fuse tumors smoothly at runtime—something traditional rigged triangle meshes cannot do without pre-authored blendshapes.  
* **Semantic Material Blending via CSS 3D Cascade:** Extend your SDF evaluator from scalar float \$d\$ to `struct SDFSample { float d; uint mat_a; uint mat_b; float blend; }`, driven by `Theme3DResource` and `Style3DResource`. Inside `op_smooth_union`, the polynomial factor \$h\$ automatically drives smooth shader transitions—blending skin into chitin, stone into plaster, or rust into steel right across the physical fillet where two semantic parts meet.  
* **Socket-Aware Wear & Live Section Cuts:** Because `StructureLayoutSolver` tracks every `SocketPod` and `BlueprintCore` enforces a 1.2192m (4-foot) architectural cut plane, shaders can sample SDF proximity to sockets for automatic ambient occlusion, grime, or weld-seam highlights—and slice entire 3D buildings cleanly along an animated SDF half-space plane for live interactive architectural cutaways.

## **Mapping Every Loomis Scaffold Primitive and Design Kernel to 3D SDFs**

Because `FormScaffoldCore` builds creatures and characters from seven low-DoF analytic volumes bound to `ProportionRulerGraph`, converting a scaffold into a watertight, auto-rigged SDF base mesh requires zero artist retopology. Each primitive evaluates in closed form, blends via op\_smooth\_union, and inherits skinning weights directly from its nearest ScaffoldBoneExportEntry socket.

| Design Primitive / Kernel | Exact or Analytic 3D SDF Formulation | Modeling & Shader Payoff |
| :---- | :---- | :---- |
| **`PRIMITIVE_SLICED_SPHERE`** | `op_intersection(sd_sphere, sd_plane_pair(side_shave_ratio))` \+ smooth-unioned jaw/muzzle wedge | Instant Loomis cranium & snout variations driven by `ProportionRulerGraph`; sharp temporal planes preserved via Dual Contouring |
| **`PRIMITIVE_EGG_ELLIPSOID`** | Scaled ellipsoid SDF with Y-domain taper warp (`egg_taper`) for thoracic keel fullness | Seamless smooth-union with pelvis wedge and shoulder discs; curvature gradient drives subsurface scattering thickness in shaders |
| **`PRIMITIVE_TAPERED_CAPSULE`** | Exact `sd_round_cone` \+ asymmetric sine/cubic radial bulge at `asymmetry_high_u` | Eliminates "sausage limbs" analytically; smooth-unions across knee/elbow joints without rigid crease artifacts |
| **`PRIMITIVE_WEDGE_BOX & DISC`** | Tapered rounded `sd_box_3d` (`top_taper_x/z`) and capped cylinder SDF | Clean pelvis, palm, foot, and scapula blocks; rounded chamfer radius directly controls edge highlight sharpness |
| **`PRIMITIVE_GESTURE_SPINE & CAGE`** | Swept `CSGSplineTree3D` capsule-chain / Bezier SDF along `line_of_action_` Bishop frames | Live contrapposto twist and posture updates re-evaluate SDF skin without breaking topology |
| **`BlueprintCore & ApertureCutoutPod`** | Extruded `sd_oriented_box_2d` walls minus exact 3D door/window/archway SDF cutouts | Watertight architectural shells with beveled jambs; zero brittle 3D polygon boolean sliver triangles; live 4-ft cutaway shaders |
| **`ParametricAssemblyRecipe`** | Composite OBB/radial SDF primitives modulated by `dream_morph_factor` domain warping | Smoothly morphs furniture and props between Euclidean and surreal dream-warped geometry while keeping `Socket3D` contacts intact |

*"Do not choose between SDF meshes and SDF shaders—compile once into a 32-byte GPU-aligned bytecode stream, bake static geometry with Dual Contouring, and raymarch dynamic mutations live."*

# **6\. Recommended Tool Architecture: A Three-Phase Build Plan**

To fit cleanly into your `IdeamEditorPlugin` lateral handshake ecosystem and `TaskGraphDOD` pipeline, structure the new tool as a shared SDF Compilation & GPU Bridge layer (either as an expansion of IdeamGeometry \+ IdeamSurfaces or a dedicated IdeamSDF module registering into GeometryComposer and DesignComposer). Keep one canonical math source of truth: every primitive and combinator in `sdf_math.h` should have a bit-compatible twin in a reusable ideam\_sdf\_core.gdshaderinc include file.

For runtime performance in Godot 4.5, adopt a hybrid rendering strategy. Use pure raymarching (inside bounding proxy boxes driven by a ShaderMaterial) for infinite tile surfaces, Chladni/Voronoi effects, and rapidly mutating `MetamorphicCore` assets where re-meshing every frame would bottleneck. Use compute-accelerated Texture3DRD baking plus Dual Contouring / Marching Tetrahedra to export standard ArrayMesh \+ ConcavePolygonShape3D colliders for static architecture, rigged Loomis characters, and physics props.

## **Three-Phase Implementation Roadmap**

| Phase | Core C++26 & DOD Additions | Godot 4.5 Nodes & Shaders | Immediate Unlock |
| :---- | :---- | :---- | :---- |
| **Phase 1 · Unified IR & GPU Mirror** | Generalize `CSGSplineOpPod` into a 32-byte `SDFInstructionPOD` (primitives, `smin`, domain folds, `style_slot_id`); add `SDFFieldCompiler` accepting Geometry, Splines, Tiles, and Design inputs | Create `ideam_sdf_core.gdshaderinc` mirroring `SDFMath<T>`; wire `RDStorageBufferSyncTransformLogic` \+ `RDTexture2DRDBridgeTransformLogic` to push SSBOs and `Texture2DRD`/`3DRD` | Live GPU raymarching of existing `CSGSplineNode3D` trees, AA 2D SDF canvases, and infinite wallpaper/Poincaré shaders |
| **Phase 2 · Domain Builders & Bakers** | Add closed-form SDF emitters for all 7 `FormScaffoldCore` primitives, `MetamorphicCore` phase rules, `BlueprintCore` wall/aperture cutouts, and `IsohedralTiling2D` relief stamps | Build `SDFVolumeNode3D` with dual mode (Raymarch Preview vs. Bake ArrayMesh); bind `Theme3DResource` material blending via `ShaderMaterialParamSyncTransformLogic` | Watertight Loomis character base meshes, smooth body-horror mutations, and zero-sliver architectural cutouts |
| **Phase 3 · Sharp Extraction & 3D EDT** | Implement 3D Dual Contouring / Surface Nets (Hermite QEF solver) alongside `SDFMarchingCubesExtractTransformLogic`; extend `SDFJumpFloodEDTTransformLogic` to 3D `Spatial3DStrategy` | Add compute-shader 3D JFA voxelizer (`RDComputePipelineDispatchTransformLogic`), sparse brick-map culling for large worlds, and SDF-driven `TilingSeamStitcher2D` blending | Crisp hard-surface CAD modeling, arbitrary mesh-to-SDF conversion, and world-scale SDF shadows/AO |
