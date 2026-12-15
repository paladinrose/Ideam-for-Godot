#!/usr/bin/env python
"""Master SConstruct for Ideam for Godot (Godot 4.7, C++26, 6-Pack Multi-DLL)."""

import os
import sys

# Ensure repository root is importable for scripts/pack_manifest.py
sys.path.insert(0, os.path.abspath("."))

from scripts.pack_manifest import resolve_pack_closure
from scripts.scons_pack_helpers import link_unified_ideam_library

# Inherit the base environment from godot-cpp v10+, explicitly targeting Godot 4.7
env = SConscript("godot-cpp/SConstruct", {"api_version": "4.7"})

# --- BUILD PROFILE ARGUMENTS ---
def _arg_bool(name: str, default: bool) -> bool:
    val = ARGUMENTS.get(name, "yes" if default else "no").strip().lower()
    return val in ("1", "true", "yes", "on")


build_compiledb = _arg_bool("compiledb", False) or bool(env.get("compiledb", False))

# --- SCONS INCREMENTAL BUILD SPEEDUPS ---
# Check file timestamps before MD5-hashing content, and cache #include dependency scans.
# Disable implicit_cache during compiledb=yes so SCons's compilation_db target_scanner
# always discovers newly added .cpp files instead of reusing a stale cached scan.
Decider("MD5-timestamp")
if not build_compiledb:
    SetOption("implicit_cache", 1)


# Pack selection: packs=all (default) or comma-separated (e.g. packs=ideam_foundation,spatial)
packs_arg = ARGUMENTS.get("packs", "all").strip()
requested_packs = [p.strip() for p in packs_arg.split(",") if p.strip()]
target_packs = resolve_pack_closure(requested_packs)

# Docs ON by default for CLI runs; pass build_docs=no for fast dev iteration.
build_docs = _arg_bool("build_docs", True)
env["ideam_build_docs"] = build_docs

# Enable TOOLS_ENABLED for editor and template_debug builds (Godot Editor loads
# the debug DLL via .gdextension), while keeping template_release strictly stripped.
if env["target"] in ("editor", "template_debug"):
    if "TOOLS_ENABLED" not in env.get("CPPDEFINES", []):
        env.Append(CPPDEFINES=["TOOLS_ENABLED"])

# Fast link ON for debug/editor builds, OFF for release builds.
fast_link = _arg_bool("fast_link", env["target"] != "template_release")

# SIMD ISA target: avx2 (default on x86) | sse2 | avx512 | native | neon | default
is_x86 = env.get("arch", "x86_64") in ("x86_64", "x86_32")
default_simd = "avx2" if is_x86 else "neon"
simd_mode = ARGUMENTS.get("simd", default_simd).strip().lower()
vec_report = _arg_bool("vec_report", False)
strict_ieee = _arg_bool("strict_ieee", False)
env.Append(CPPDEFINES=[f"IDEAM_STRICT_IEEE={1 if strict_ieee else 0}"])

# ThinLTO / Whole-Program Optimization on release builds
lto_arg = ARGUMENTS.get("lto", "auto").strip().lower()
use_lto = (lto_arg == "yes") or (
    lto_arg == "auto" and env["target"] == "template_release" and not fast_link
)

# --- COMPILER & LANGUAGE STANDARDS (C++26) ---
if env.get("is_msvc", False):
    for flag_var in ("CXXFLAGS", "CCFLAGS"):
        if flag_var in env:
            env[flag_var] = [f for f in env[flag_var] if f != "/std:c++17"]
    # /Zc:__cplusplus sets __cplusplus accurately for C++26;
    # _ENABLE_EXTENDED_ALIGNED_STORAGE supports alignas(64) PODs in STL algorithms.
    env.Append(CXXFLAGS=["/std:c++latest", "/Zc:__cplusplus", "/bigobj"])
    env.Append(CPPDEFINES=["_ENABLE_EXTENDED_ALIGNED_STORAGE"])
    if strict_ieee:
        env.Append(CXXFLAGS=["/fp:precise"])
    if use_lto:
        env.Append(CXXFLAGS=["/GL"])
        env.Append(LINKFLAGS=["/LTCG"])
else:
    env.Append(
        CXXFLAGS=[
            "-std=c++26",
            "-fvisibility=hidden",
            "-fvisibility-inlines-hidden",
        ]
    )
    if not strict_ieee:
        env.Append(CXXFLAGS=["-ffp-contract=fast"])
    if env["platform"] == "windows":
        env.Append(CXXFLAGS=["-Wa,-mbig-obj"])
    if use_lto:
        is_clang = "clang" in str(env.get("CXX", "")).lower()
        lto_flag = "-flto=thin" if is_clang else "-flto"
        env.Append(CXXFLAGS=[lto_flag])
        env.Append(LINKFLAGS=[lto_flag])

# --- SIMD & VECTORIZATION REPORT FLAGS ---
if is_x86:
    if env.get("is_msvc", False):
        if simd_mode == "avx2":
            env.Append(CXXFLAGS=["/arch:AVX2"])
        elif simd_mode == "avx512":
            env.Append(CXXFLAGS=["/arch:AVX512"])
        if vec_report:
            env.Append(CXXFLAGS=["/Qvec-report:2"])
    else:
        if simd_mode == "avx2":
            env.Append(CXXFLAGS=["-mavx2", "-mfma"])
        elif simd_mode == "avx512":
            env.Append(CXXFLAGS=["-mavx512f", "-mavx512dq", "-mavx512vl", "-mfma"])
        elif simd_mode == "native":
            env.Append(CXXFLAGS=["-march=native"])

        if vec_report:
            if "clang" in str(env.get("CXX", "")).lower():
                env.Append(
                    CXXFLAGS=[
                        "-Rpass=loop-vectorize",
                        "-Rpass-missed=loop-vectorize",
                        "-Rpass-analysis=loop-vectorize",
                    ]
                )
            else:
                env.Append(
                    CXXFLAGS=[
                        "-fopt-info-vec-optimized",
                        "-fopt-info-vec-missed",
                    ]
                )

# --- LINKER TUNING ---
if env["platform"] == "windows" and env.get("is_msvc", False):
    if fast_link:
        env.Append(
            LINKFLAGS=[
                "/INCREMENTAL:NO",
                "/PDBPAGESIZE:32768",
                "/OPT:NOREF",
                "/OPT:NOICF",
            ]
        )
    else:
        env.Append(
            LINKFLAGS=[
                "/INCREMENTAL:NO",
                "/PDBPAGESIZE:32768",
                "/OPT:REF",
                "/OPT:ICF",
            ]
        )

# --- COMPILATION DATABASE (compile_commands.json for VS Code / clangd / clang-tidy) ---
if build_compiledb:
    if "CompilationDatabase" not in env.get("BUILDERS", {}):
        env.Tool("compilation_db")
    env["COMPILATIONDB_PATH_FILTER"] = ""

# --- TOPOLOGICAL MULTI-PACK BUILD -> UNIFIED GDEXTENSION LIBRARY ---
built_packs = {}
all_targets = []

for pack_name in target_packs:
    pack_objs = SConscript(
        f"src/{pack_name}/SConscript",
        exports={"env": env, "built_packs": built_packs},
    )
    built_packs[pack_name] = pack_objs
    Alias(pack_name, pack_objs)

unified_lib = link_unified_ideam_library(env, target_packs, built_packs)
all_targets.append(unified_lib)
Alias("ideam", unified_lib)

if build_compiledb:
    db_node = env.File("#compile_commands.json")
    if not db_node.has_builder():
        db_node = env.CompilationDatabase("#compile_commands.json")
    env.AlwaysBuild(db_node)
    env.NoCache(db_node)
    Alias("compiledb", db_node)
    all_targets.append(db_node)

Default(all_targets)
