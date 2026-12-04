# ADR 0002: Pack-First 6-DLL Tiered Architecture

## Status
Accepted

## Context
A monolithic GDExtension incurs severe link-time bottlenecks (`/bigobj`, massive PDBs) and forces every project to load all domains. Conversely, 25+ micro-DLLs would duplicate `godot-cpp` glue across dozens of binaries.

## Decision
Organize `src/` using a **Pack-First** layout across 6 tiered DLLs:
- **Tier 0:** `ideam_foundation`
- **Tier 1:** `ideam_spatial`
- **Tier 2:** `ideam_presentation`, `ideam_runtime_sim`, `ideam_worldgen`
- **Tier 3:** `ideam_narrative_ai`

Each pack stages its compiled library into `godot-project/addons/<pack>/lib/` alongside its `.gdextension` manifest and pack-local resources, and enforces its upstream DAG via `scripts/pack_manifest.py` and per-pack `SConscript` include paths.
