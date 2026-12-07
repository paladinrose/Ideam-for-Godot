#!/usr/bin/env python3
"""Pack-aware DOD Task Registry generator for Ideam for Godot.

Implements ADR 0003:
  - Scans each pack's `core/` tree for `*_transform_logic.h`, `*_metadata_logic.h`,
    and `*_query_logic.h` headers.
  - Classifies each logic header by kind (`transform`, `metadata`, `query`) and
    extracts its primary C++ logic struct name.
  - Targets the compact canonical SIMD-friendly type set (`float32`, `int32`,
    `uint32`, `float64`, `vec2`, `vec3`, `vec4`) instead of full Cartesian
    template matrices.

Usage:
    python scripts/generate_registries.py --pack all --dry-run
    python scripts/generate_registries.py --pack ideam_foundation --emit-manifest
"""

from __future__ import annotations

import argparse
import json
import os
import re
import sys
from dataclasses import asdict, dataclass
from pathlib import Path

sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), "..")))
from scripts.pack_manifest import PACK_ORDER, normalize_pack_name

CANONICAL_SIMD_TYPES = (
    "float",
    "double",
    "int32_t",
    "uint32_t",
    "godot::Vector2",
    "godot::Vector3",
    "godot::Vector4",
)

STRUCT_RE = re.compile(
    r"^\s*struct\s+(?:alignas\([^)]+\)\s+)?(?:IDEAM_[A-Z_]+_API\s+)?(?:alignas\([^)]+\)\s+)?([A-Za-z_][A-Za-z0-9_]*(?:TransformLogic|MetadataLogic|QueryLogic))\b",
    re.MULTILINE,
)


@dataclass
class TaskLogicEntry:
    pack: str
    kind: str
    struct_name: str
    header_rel: str


def classify_kind(filename: str) -> str | None:
    if filename.endswith("_transform_logic.h"):
        return "transform"
    if filename.endswith("_metadata_logic.h"):
        return "metadata"
    if filename.endswith("_query_logic.h"):
        return "query"
    return None


def scan_pack_tasks(root: Path, pack: str) -> list[TaskLogicEntry]:
    pack_root = root / "src" / pack
    pack_core = pack_root / "core"
    if not pack_core.exists():
        return []

    entries: list[TaskLogicEntry] = []
    for path in sorted(pack_core.rglob("*_logic.h")):
        kind = classify_kind(path.name)
        if not kind:
            continue
        text = path.read_text(encoding="utf-8", errors="ignore")
        match = STRUCT_RE.search(text)
        struct_name = match.group(1) if match else path.stem
        rel = path.relative_to(pack_root).as_posix()
        entries.append(
            TaskLogicEntry(
                pack=pack,
                kind=kind,
                struct_name=struct_name,
                header_rel=rel,
            )
        )
    return entries


def main() -> int:
    parser = argparse.ArgumentParser(description="Scan and generate compact per-pack DOD task registries.")
    parser.add_argument("--pack", default="all", help="Pack name or 'all'.")
    parser.add_argument("--dry-run", action="store_true", help="List discovered task logics without writing files.")
    parser.add_argument(
        "--emit-manifest",
        action="store_true",
        help="Write `src/<pack>/gen/task_registry_manifest.json` for discovered packs.",
    )
    args = parser.parse_args()

    root = Path(__file__).resolve().parent.parent
    packs = PACK_ORDER if args.pack.lower() == "all" else [normalize_pack_name(args.pack)]

    for pack in packs:
        entries = scan_pack_tasks(root, pack)
        by_kind = {k: sum(1 for e in entries if e.kind == k) for k in ("transform", "metadata", "query")}
        print(
            f"[{pack}] {len(entries)} task logics "
            f"(transform={by_kind['transform']}, metadata={by_kind['metadata']}, query={by_kind['query']})"
        )
        if args.dry_run:
            for e in entries:
                print(f"  - [{e.kind:9s}] {e.struct_name} ({e.header_rel})")
        elif args.emit_manifest and entries:
            out_dir = root / "src" / pack / "gen"
            out_dir.mkdir(parents=True, exist_ok=True)
            manifest_path = out_dir / "task_registry_manifest.json"
            payload = {
                "pack": pack,
                "canonical_types": list(CANONICAL_SIMD_TYPES),
                "entries": [asdict(e) for e in entries],
            }
            manifest_path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
            print(f"  Wrote {manifest_path.relative_to(root)}")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
