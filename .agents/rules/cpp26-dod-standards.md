---
trigger: glob
globs: "src/**/*.h, src/**/*.hpp, src/**/*.cpp"
description: "C++26 DOD architecture standards, cross-DLL ABI rules, and editor gating for Ideam for Godot."
---
# Ideam C++26 DOD & Cross-DLL ABI Standards

1. **Layer Isolation:** `src/<pack>/core/` must have ZERO `godot_cpp` includes (only whitelisted `ideam_foundation` bridges: `memory`, `graphs`, `tasks`, `compute`). Prefer forward declarations in headers; always use `#pragma once`.
2. **Cross-DLL ABI:** Keep hot math/SIMD/DOD view helpers inline in headers; only coarse batch entry points cross DLL boundaries. Never `new` in one DLL and `delete` in another. Export public cross-DLL symbols with `IDEAM_<PACK>_API` from `src/<pack>/export.h`.
3. **DOD Contracts:** Hot POD structs require explicit `alignas(16)` or `alignas(64)` plus `static_assert(std::is_trivially_copyable_v<T>)` and `sizeof` checks. No virtual dispatch or heap allocations in inner loops.
4. **Editor Gating:** Wrap all editor UI, inspectors, gizmo editors, and visualizers in `#ifdef TOOLS_ENABLED` and register at `MODULE_INITIALIZATION_LEVEL_EDITOR`.
5. **Task Placement:** Domain-specific task logics belong in `src/<pack>/core/<domain>/`, never in `ideam_foundation/core/tasks/`. Collapse redundant template permutations onto canonical SIMD layouts (`float32`, `int32`, `uint32`, `float64`, `vec2/3/4`).
6. **Doxygen:** Document every public class, struct, method, enum, and POD alignment/thread-safety contract in headers (`@brief`, `@param`, `@return`, `@note`).
