#!/usr/bin/env python3
"""Verify 3-tier documentation lock-step for Ideam for Godot.

Checks per pack (or all packs):
  1. Every GDREGISTER_* class in src/<pack>/ has a matching
     src/<pack>/doc_classes/<Class>.xml file.
  2. Each XML file has non-empty <brief_description> and <description>.
  3. Flags orphaned XML files whose class is no longer registered in that pack.

Usage:
    python scripts/check_docs_sync.py
    python scripts/check_docs_sync.py --pack ideam_foundation --strict
"""

from __future__ import annotations

import argparse
import os
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), "..")))
from scripts.pack_manifest import PACK_ORDER, normalize_pack_name

GDREGISTER_RE = re.compile(
    r"GDREGISTER_(?:CLASS|ABSTRACT_CLASS|VIRTUAL_CLASS|INTERNAL_CLASS|RUNTIME_CLASS)\s*\(\s*([^)]+?)\s*\)"
)


def extract_registered_classes(pack_dir: Path) -> set[str]:
    classes: set[str] = set()
    for path in pack_dir.rglob("*.cpp"):
        if "gen" in path.parts:
            continue
        text = path.read_text(encoding="utf-8", errors="ignore")
        for match in GDREGISTER_RE.finditer(text):
            raw = match.group(1).strip()
            # Strip C++ namespaces (e.g. ideam::godot_ext::MyClass -> MyClass)
            cls_name = raw.split("::")[-1].strip()
            if cls_name:
                classes.add(cls_name)
    return classes


def check_pack(root: Path, pack: str) -> tuple[int, int]:
    pack_dir = root / "src" / pack
    doc_dir = pack_dir / "doc_classes"
    registered = extract_registered_classes(pack_dir)
    xml_files = {p.stem: p for p in doc_dir.glob("*.xml")} if doc_dir.exists() else {}

    errors = 0
    warnings = 0

    missing = sorted(registered - set(xml_files.keys()))
    orphaned = sorted(set(xml_files.keys()) - registered)

    for cls in missing:
        print(f"[MISSING XML] {pack}: {cls} is registered but missing doc_classes/{cls}.xml")
        errors += 1

    for cls in orphaned:
        print(f"[ORPHAN XML]  {pack}: doc_classes/{cls}.xml has no matching GDREGISTER_* entry")
        warnings += 1

    for cls, xml_path in sorted(xml_files.items()):
        try:
            tree = ET.parse(xml_path)
            xml_root = tree.getroot()
        except ET.ParseError as exc:
            print(f"[INVALID XML] {pack}: {xml_path.name}: {exc}")
            errors += 1
            continue

        brief = (xml_root.findtext("brief_description") or "").strip()
        desc = (xml_root.findtext("description") or "").strip()
        if not brief:
            print(f"[EMPTY BRIEF] {pack}: doc_classes/{xml_path.name} missing <brief_description>")
            warnings += 1
        if not desc:
            print(f"[EMPTY DESC]  {pack}: doc_classes/{xml_path.name} missing <description>")
            warnings += 1

    print(
        f"Pack '{pack}': {len(registered)} registered classes, "
        f"{len(xml_files)} XML docs, {errors} errors, {warnings} warnings."
    )
    return errors, warnings


def main() -> int:
    parser = argparse.ArgumentParser(description="Check Godot XML doc parity across Ideam packs.")
    parser.add_argument("--pack", default="all", help="Pack name or 'all'.")
    parser.add_argument("--strict", action="store_true", help="Treat warnings as errors.")
    args = parser.parse_args()

    root = Path(__file__).resolve().parent.parent
    packs = PACK_ORDER if args.pack.lower() == "all" else [normalize_pack_name(args.pack)]

    total_errors = 0
    total_warnings = 0
    for pack in packs:
        e, w = check_pack(root, pack)
        total_errors += e
        total_warnings += w

    if total_errors > 0 or (args.strict and total_warnings > 0):
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
