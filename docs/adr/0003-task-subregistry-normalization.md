# ADR 0003: Task Domain Redistribution & Canonical Sub-Registry Normalization

## Status
Accepted

## Context
The legacy monolithic extension accumulated 151 task logic headers inside `src/core/tasks/` and 466 auto-generated sub-registry `.cpp` files expanding full Cartesian template type matrices. This caused severe compile/link times, forced `/bigobj` and `/PDBPAGESIZE:32768`, and introduced circular dependencies (`tasks <-> characters`, `tasks <-> games`).

## Decision
1. **Domain-Agnostic Foundation Core:** `src/ideam_foundation/core/tasks/` retains only the core `TaskGraphDOD` execution runtime and genuinely domain-agnostic data, graph, utility, and query primitives (42 core logic headers), while the 10 `rd_*` GPU bridges live in `src/ideam_foundation/core/compute/`. All domain-specific task logics move into their permanent packs (`mesh`, `images`, `animation`, `physics`, `audio`, `materials`, `vfx`, `cinematography`, `games`, etc.).
2. **Canonical SIMD Type Set:** Replace full C++ type-permutation sub-registries with a compact canonical internal layout set (`float32`, `int32`, `uint32`, `float64`, `vec2`, `vec3`, `vec4`), converting lightweight Godot `Variant` types at the boundary and using runtime descriptor structs where only stride or element count varies.
3. **Pack-Scoped Registry Generation:** `scripts/generate_registries.py` scans each pack independently and emits compact per-pack registration tables rather than hundreds of monolithic sub-registry `.cpp` files.
