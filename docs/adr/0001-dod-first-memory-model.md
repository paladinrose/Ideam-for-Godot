# ADR 0001: DOD-First Memory Model & Single Master Arena Ownership

## Status
Accepted

## Context
Ideam for Godot splits its ecosystem across 6 tiered GDExtension DLLs while running high-throughput SIMD and GPU Compute TaskGraphs across pack boundaries.

## Decision
1. `ideam_foundation` exclusively owns `MemoryManagerDOD` allocations and frees.
2. Downstream DLLs operate in-place on raw views, spans, and integer handles into that master arena—never allocating in one DLL and freeing in another.
3. Hot POD structs enforce `alignas(16)` / `alignas(64)` and `static_assert(std::is_trivially_copyable_v<T>)`.
4. Hot per-element math/view helpers remain header-only inline; only coarse batch entry points cross DLL boundaries.
