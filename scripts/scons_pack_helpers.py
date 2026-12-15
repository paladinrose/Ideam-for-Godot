"""Shared SCons build helper for Ideam for Godot 6-pack unified GDExtension build.

Enforces:
  1. Compiler-enforced pack DAG boundaries (only declared upstream packs in CPPPATH).
  2. Pure C++26 core/ isolation (strips godot-cpp include paths from non-bridge core/ units).
  3. Per-pack GodotCPPDocData compilation with unique per-pack chunk names.
  4. Single unified GDExtension library link into godot-project/addons/ideam/lib/ so Godot 4.7
     registers all packs under one GDExtensionClassLibraryPtr and one godot-cpp instance.
"""

from __future__ import annotations

import os
from scripts.pack_manifest import PACK_SPECS


def _is_godot_cpp_path(path_obj) -> bool:
    s = str(path_obj).replace("\\", "/").lower()
    return "godot-cpp" in s


def _is_core_bridge(rel_path: str, bridges: list[str]) -> bool:
    norm = rel_path.replace("\\", "/")
    if not norm.startswith("core/"):
        return False
    parts = norm.split("/")
    return len(parts) >= 2 and parts[1] in bridges


def _strip_debug_flags(env) -> None:
    if env.get("is_msvc", False):
        for flag_var in ("CXXFLAGS", "CCFLAGS"):
            if flag_var in env:
                env[flag_var] = [f for f in env[flag_var] if f not in ("/Zi", "/Z7")]


def build_ideam_pack(base_env, pack_name: str, built_packs: dict):
    """Compile a single Ideam pack's object units under strict DAG include isolation."""
    spec = PACK_SPECS[pack_name]
    pack_src_dir = f"src/{pack_name}"

    for dep in spec["deps"]:
        if dep not in built_packs:
            raise RuntimeError(
                f"Pack '{pack_name}' depends on '{dep}', which has not been built yet."
            )

    pack_env = base_env.Clone()

    # 1. Unified build + scoped pack define
    pack_env.Append(CPPDEFINES=["IDEAM_UNIFIED_BUILD", spec["exports_define"]])

    # 2. Compiler-enforced DAG include paths:
    #    - Own pack root (allows #include "core/...", #include "godot/...", #include "export.h")
    #    - Shared third-party headers (src/external)
    #    - Declared upstream pack roots
    cpp_paths = [
        f"#{pack_src_dir}",
        "#src/external",
    ]
    for dep in spec["deps"]:
        cpp_paths.append(f"#src/{dep}")
    pack_env.Append(CPPPATH=cpp_paths)

    # 3. Separate environment for pure C++26 core/ files (strips godot-cpp include paths)
    pure_core_env = pack_env.Clone()
    pure_core_env["CPPPATH"] = [
        p for p in pure_core_env.get("CPPPATH", []) if not _is_godot_cpp_path(p)
    ]

    # 4. Discover and compile source files within this pack
    objects = []
    abs_pack_dir = base_env.Dir(f"#{pack_src_dir}").abspath
    bridges = spec.get("core_godot_bridges", [])

    for root, dirs, files in os.walk(abs_pack_dir):
        if "gen" in dirs:
            dirs.remove("gen")
        dirs.sort()
        for fname in sorted(files):
            if not fname.endswith(".cpp") or fname.endswith(".gen.cpp"):
                continue
            full_abs = os.path.join(root, fname)
            rel_to_pack = os.path.relpath(full_abs, abs_pack_dir).replace("\\", "/")
            scons_path = f"#{pack_src_dir}/{rel_to_pack}"

            if rel_to_pack.startswith("core/") and not _is_core_bridge(rel_to_pack, bridges):
                objects.append(pure_core_env.SharedObject(scons_path))
            else:
                objects.append(pack_env.SharedObject(scons_path))

    for ext_rel in spec.get("external_sources", []):
        ext_norm = ext_rel.replace("\\", "/").lstrip("/")
        objects.append(pure_core_env.SharedObject(f"#{ext_norm}"))

    # 5. Per-pack GDExtension In-Editor XML Documentation (Godot 4.3+)
    build_docs = pack_env.get("ideam_build_docs", True)
    if (
        build_docs
        and pack_env["target"] in ("editor", "template_debug")
        and hasattr(pack_env, "GodotCPPDocData")
    ):
        doc_xmls = sorted(
            pack_env.Glob(f"#{pack_src_dir}/doc_classes/*.xml"),
            key=lambda n: str(n),
        )
        if doc_xmls:
            doc_env = pack_env.Clone()
            _strip_debug_flags(doc_env)
            chunk_size = 64
            for i in range(0, len(doc_xmls), chunk_size):
                chunk = doc_xmls[i : i + chunk_size]
                target_cpp = f"#{pack_src_dir}/gen/doc_data_{pack_name}_{i // chunk_size:02d}.gen.cpp"
                doc_cpp = doc_env.GodotCPPDocData(target_cpp, source=chunk)
                objects.append(doc_env.SharedObject(doc_cpp))

    return objects


def link_unified_ideam_library(base_env, target_packs: list[str], built_packs: dict):
    """Link all selected packs + master dispatcher into one unified Ideam GDExtension library."""
    out_dir = "#godot-project/addons/ideam/lib/"
    link_env = base_env.Clone()
    pack_defines = ["IDEAM_UNIFIED_BUILD"] + [
        f"IDEAM_PACK_{pack_name.upper()}" for pack_name in target_packs
    ]
    link_env.Append(CPPDEFINES=pack_defines)
    link_env.Append(CPPPATH=["#src"])

    master_obj = link_env.SharedObject("#src/register_types.cpp")
    all_objects = [master_obj]
    for pack_name in target_packs:
        all_objects.extend(built_packs[pack_name])

    if link_env["platform"] == "macos":
        lib_path = "{out}ideam.{plat}.{tgt}.framework/ideam.{plat}.{tgt}".format(
            out=out_dir,
            plat=link_env["platform"],
            tgt=link_env["target"],
        )
        return link_env.SharedLibrary(lib_path, source=all_objects)
    if link_env["platform"] == "ios":
        suffix = ".simulator.a" if link_env.get("ios_simulator", False) else ".a"
        lib_name = "ideam.{plat}.{tgt}{suf}".format(
            plat=link_env["platform"],
            tgt=link_env["target"],
            suf=suffix,
        )
        return link_env.StaticLibrary(out_dir + lib_name, source=all_objects)

    return link_env.SharedLibrary(
        "{out}ideam{suf}{ext}".format(
            out=out_dir,
            suf=link_env["suffix"],
            ext=link_env["SHLIBSUFFIX"],
        ),
        source=all_objects,
    )