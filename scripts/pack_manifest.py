"""Single source of truth for Ideam for Godot multi-DLL pack architecture.

Used by SConstruct, per-pack SConscripts, scripts/check_docs_sync.py, and
scripts/generate_registries.py to keep the build DAG, DLL boundaries, and
documentation verification permanently synchronized.
"""

from __future__ import annotations

PACK_ORDER = [
    "ideam_foundation",
    "ideam_spatial",
    "ideam_presentation",
    "ideam_runtime_sim",
    "ideam_worldgen",
    "ideam_narrative_ai",
]

PACK_SPECS = {
    "ideam_foundation": {
        "tier": 0,
        "deps": [],
        "export_macro": "IDEAM_FOUNDATION_API",
        "exports_define": "IDEAM_FOUNDATION_EXPORTS",
        "entry_symbol": "ideam_foundation_library_init",
        "description": "Tier 0 root ABI: DOD Memory, Graphs, Core Tasks, GPU Compute, Utilities, UI/Controls, 5-Tier Tools, Gizmos, XR/MR/VR, Tutorials framework, Editor & Project Tools.",
        "core_domains": [
            "memory",
            "graphs",
            "tasks",
            "compute",
            "utilities",
            "primitives",
            "streaming",
        ],
        "godot_domains": [
            "memory",
            "primitives",
            "graphs",
            "tasks",
            "ui",
            "controls",
            "tools",
            "gizmos",
            "vr",
            "tutorials",
            "editor",
            "project_tools",
        ],
        # Core subdirs explicitly allowed to include godot-cpp bridge headers
        "core_godot_bridges": [
            "memory",
            "graphs",
            "tasks",
            "compute",
        ],
    },
    "ideam_spatial": {
        "tier": 1,
        "deps": ["ideam_foundation"],
        "export_macro": "IDEAM_SPATIAL_API",
        "exports_define": "IDEAM_SPATIAL_EXPORTS",
        "entry_symbol": "ideam_spatial_library_init",
        "description": "Tier 1 spatial authoring: Geometry, Mesh, Splines, Surfaces, Tiles, Design, Images, Animation, and Characters.",
        "core_domains": [
            "geometry",
            "mesh",
            "splines",
            "surfaces",
            "tiles",
            "design",
            "images",
            "animation",
            "characters",
        ],
        "godot_domains": [
            "geometry",
            "mesh",
            "splines",
            "surfaces",
            "tiles",
            "design",
            "images",
            "animation",
            "characters",
        ],
        "core_godot_bridges": [],
        "external_sources": [
            "src/external/tactile/tiling.cpp",
        ],
    },
    "ideam_presentation": {
        "tier": 2,
        "deps": ["ideam_foundation", "ideam_spatial"],
        "export_macro": "IDEAM_PRESENTATION_API",
        "exports_define": "IDEAM_PRESENTATION_EXPORTS",
        "entry_symbol": "ideam_presentation_library_init",
        "description": "Tier 2 real-time visuals & audio: Materials, Lighting, Cinematography, VFX, and Audio.",
        "core_domains": [
            "materials",
            "lighting",
            "cinematography",
            "vfx",
            "audio",
        ],
        "godot_domains": [
            "materials",
            "lighting",
            "cinematography",
            "vfx",
            "audio",
        ],
        "core_godot_bridges": [],
    },
    "ideam_runtime_sim": {
        "tier": 2,
        "deps": ["ideam_foundation", "ideam_spatial"],
        "export_macro": "IDEAM_RUNTIME_SIM_API",
        "exports_define": "IDEAM_RUNTIME_SIM_EXPORTS",
        "entry_symbol": "ideam_runtime_sim_library_init",
        "description": "Tier 2 runtime simulation & gameplay: Physics, Navigation, Networking, and Games.",
        "core_domains": [
            "physics",
            "navigation",
            "networking",
            "games",
        ],
        "godot_domains": [
            "physics",
            "navigation",
            "networking",
            "games",
        ],
        "core_godot_bridges": [],
    },
    "ideam_worldgen": {
        "tier": 2,
        "deps": ["ideam_foundation", "ideam_spatial"],
        "export_macro": "IDEAM_WORLDGEN_API",
        "exports_define": "IDEAM_WORLDGEN_EXPORTS",
        "entry_symbol": "ideam_worldgen_library_init",
        "description": "Tier 2 procedural worlds & earth systems: Procedural Generation, WFC, Geomorphology, Climatology, Ecology, Cymatics, Quantum Darwinism, and World Streaming.",
        "core_domains": [
            "procedural_generation",
            "wave_function_collapse",
            "geomorphology",
            "climatology",
            "ecology",
            "cymatics",
            "quantum_darwinism",
            "world_streaming",
        ],
        "godot_domains": [
            "procedural_generation",
            "wave_function_collapse",
            "geomorphology",
            "climatology",
            "ecology",
            "cymatics",
            "quantum_darwinism",
            "world_streaming",
        ],
        "core_godot_bridges": [],
    },
    "ideam_narrative_ai": {
        "tier": 3,
        "deps": ["ideam_foundation", "ideam_runtime_sim"],
        "export_macro": "IDEAM_NARRATIVE_AI_API",
        "exports_define": "IDEAM_NARRATIVE_AI_EXPORTS",
        "entry_symbol": "ideam_narrative_ai_library_init",
        "description": "Tier 3 narrative, linguistics & agents: Linguistics, Minds, Narratives, and Communications.",
        "core_domains": [
            "linguistics",
            "minds",
            "narratives",
            "communications",
        ],
        "godot_domains": [
            "linguistics",
            "minds",
            "narratives",
            "communications",
        ],
        "core_godot_bridges": [],
    },
}


def normalize_pack_name(name: str) -> str:
    cleaned = name.strip().lower()
    if cleaned in PACK_SPECS:
        return cleaned
    prefixed = f"ideam_{cleaned}"
    if prefixed in PACK_SPECS:
        return prefixed
    raise ValueError(
        f"Unknown pack '{name}'. Valid packs: {', '.join(PACK_ORDER)} (or 'all')."
    )


def resolve_pack_closure(requested: list[str]) -> list[str]:
    """Return requested packs plus all transitive upstream dependencies in topological order."""
    if not requested or "all" in [r.strip().lower() for r in requested]:
        return list(PACK_ORDER)

    needed: set[str] = set()

    def visit(pack: str) -> None:
        if pack in needed:
            return
        for dep in PACK_SPECS[pack]["deps"]:
            visit(dep)
        needed.add(pack)

    for raw in requested:
        if raw.strip():
            visit(normalize_pack_name(raw))

    return [p for p in PACK_ORDER if p in needed]
