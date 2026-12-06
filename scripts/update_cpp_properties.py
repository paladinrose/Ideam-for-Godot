#!/usr/bin/env python3
"""Synchronize .vscode/c_cpp_properties.json (and optionally compile_commands.json)
with the active 6-pack Ideam for Godot workspace while excluding src/legacy/.

Usage:
    python scripts/update_cpp_properties.py --dry-run
    python scripts/update_cpp_properties.py
    python scripts/update_cpp_properties.py --refresh-compiledb
    python scripts/update_cpp_properties.py --pack ideam_foundation --refresh-compiledb
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), "..")))
from scripts.pack_manifest import PACK_ORDER, normalize_pack_name

CONFIG_NAME = "Ideam for Godot 4.7 (Windows MSVC, C++26)"
HEADER_SUFFIXES = {".h", ".hpp"}
GODOT_CPP_SUBDIRS = ("include", "gen/include", "gdextension")


def count_pack_files(pack_dir: Path) -> tuple[int, int]:
    """Count active .cpp and .h/.hpp files under a pack root, skipping gen/."""
    cpp_count = 0
    header_count = 0
    if not pack_dir.exists():
        return cpp_count, header_count

    for current_root, dirs, files in os.walk(pack_dir):
        if "gen" in dirs:
            dirs.remove("gen")
        for fname in files:
            suffix = os.path.splitext(fname)[1].lower()
            if suffix == ".cpp":
                cpp_count += 1
            elif suffix in HEADER_SUFFIXES:
                header_count += 1
    return cpp_count, header_count


def build_c_cpp_properties(root: Path) -> tuple[dict, list[tuple[str, int, int]]]:
    """Build the VS Code c_cpp_properties.json payload and per-pack file stats."""
    include_paths: list[str] = []
    browse_paths: list[str] = []
    pack_stats: list[tuple[str, int, int]] = []

    external_dir = root / "src" / "external"
    if external_dir.is_dir():
        include_paths.append("${workspaceFolder}/src/external")
        browse_paths.append("${workspaceFolder}/src/external")

    for pack in PACK_ORDER:
        pack_dir = root / "src" / pack
        if pack_dir.is_dir():
            rel_ws = f"${{workspaceFolder}}/src/{pack}"
            include_paths.append(rel_ws)
            browse_paths.append(rel_ws)
            cpp_count, header_count = count_pack_files(pack_dir)
            pack_stats.append((pack, cpp_count, header_count))

    for subdir in GODOT_CPP_SUBDIRS:
        target_dir = root / "godot-cpp" / subdir
        if target_dir.is_dir():
            include_paths.append(f"${{workspaceFolder}}/godot-cpp/{subdir}/**")
            browse_paths.append(f"${{workspaceFolder}}/godot-cpp/{subdir}")

    payload = {
        "configurations": [
            {
                "name": CONFIG_NAME,
                "compileCommands": "${workspaceFolder}/compile_commands.json",
                "includePath": include_paths,
                "browse": {
                    "path": browse_paths,
                    "limitSymbolsToIncludedHeaders": True,
                },
                "defines": [
                    "DEBUG_ENABLED",
                    "TOOLS_ENABLED",
                    "HOT_RELOAD_ENABLED",
                    "_ENABLE_EXTENDED_ALIGNED_STORAGE",
                ],
                "cStandard": "c17",
                "cppStandard": "c++26",
                "intelliSenseMode": "${default}",
            }
        ],
        "version": 4,
    }
    return payload, pack_stats


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Sync .vscode/c_cpp_properties.json with active Ideam packs."
    )
    parser.add_argument(
        "--pack",
        default="all",
        help="Pack name or 'all' (used when --refresh-compiledb invokes SCons).",
    )
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="Print planned summary without modifying files or invoking SCons.",
    )
    parser.add_argument(
        "--refresh-compiledb",
        action="store_true",
        help="Also run SCons with compiledb=yes to refresh compile_commands.json.",
    )
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    pack_arg = args.pack.strip()
    target_pack = "all" if pack_arg.lower() == "all" else normalize_pack_name(pack_arg)

    root = Path(__file__).resolve().parent.parent
    props_path = root / ".vscode" / "c_cpp_properties.json"

    payload, pack_stats = build_c_cpp_properties(root)
    rendered = json.dumps(payload, indent=4) + "\n"

    existing = props_path.read_text(encoding="utf-8") if props_path.exists() else ""
    changed = existing != rendered

    print(f"Synced {len(pack_stats)} active pack(s) (src/legacy excluded):")
    total_cpp = 0
    total_hdr = 0
    for pack, cpp_count, header_count in pack_stats:
        total_cpp += cpp_count
        total_hdr += header_count
        print(f"  - {pack}: {cpp_count} .cpp, {header_count} .h/.hpp")
    print(f"Total active pack files: {total_cpp} .cpp, {total_hdr} .h/.hpp")

    if args.dry_run:
        status = "would update" if changed else "already up to date"
        print(f"[DRY RUN] {props_path.relative_to(root).as_posix()}: {status}")
        return 0

    if changed:
        props_path.parent.mkdir(parents=True, exist_ok=True)
        props_path.write_text(rendered, encoding="utf-8", newline="\n")
        print(f"Updated {props_path.relative_to(root).as_posix()}")
    else:
        print(f"{props_path.relative_to(root).as_posix()} is already up to date")

    if args.refresh_compiledb:
        db_path = root / "compile_commands.json"
        before_mtime_ns = db_path.stat().st_mtime_ns if db_path.exists() else None

        cmd = [
            "scons",
            "platform=windows",
            "target=template_debug",
            f"packs={target_pack}",
            "build_docs=no",
            "fast_link=yes",
            "compiledb=yes",
            "--implicit-deps-changed",
            "compiledb",
        ]
        print(f"Refreshing compile_commands.json: {' '.join(cmd)}")
        result = subprocess.run(cmd, cwd=root)
        if result.returncode != 0:
            return result.returncode

        if not db_path.exists():
            print("ERROR: compile_commands.json was not created by SCons.", file=sys.stderr)
            return 1

        stat = db_path.stat()
        if before_mtime_ns is not None and stat.st_mtime_ns == before_mtime_ns:
            print(
                "ERROR: compile_commands.json timestamp did not change (SCons skipped rewriting it).",
                file=sys.stderr,
            )
            return 1

        try:
            entries = json.loads(db_path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError) as exc:
            print(f"ERROR: failed to parse compile_commands.json: {exc}", file=sys.stderr)
            return 1

        ideam_entries = sum(
            1
            for entry in entries
            if "src/ideam_" in str(entry.get("file", "")).replace("\\", "/").lower()
        )
        print(
            f"Refreshed compile_commands.json: {len(entries):,} total entries "
            f"({ideam_entries} Ideam pack files, {stat.st_size:,} bytes)"
        )
        if ideam_entries == 0:
            print(
                "ERROR: compile_commands.json contains 0 Ideam pack entries.",
                file=sys.stderr,
            )
            return 1
        return 0

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
