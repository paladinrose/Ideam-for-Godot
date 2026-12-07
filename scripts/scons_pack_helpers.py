"""Shared SCons build helper for Ideam for Godot multi-DLL packs.

Enforces:
  1. Compiler-enforced pack DAG boundaries (only declared upstream packs in CPPPATH).
  2. Pure C++26 core/ isolation (strips godot-cpp include paths from non-bridge core/ units).
  3. Scoped DLL symbol export macros (IDEAM_<PACK>_EXPORTS).
  4. Per-pack GodotCPPDocData compilation (zero XML duplication across DLLs).
  5. Staging directly into godot-project/addons/<pack>/lib/.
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


def _select_link_artifact(env, built_nodes):
    """Extract the linkable library node (.lib on MSVC, .so/.dylib/.a otherwise)."""
    if hasattr(built_nodes, "__iter__") and not isinstance(built_nodes, (str, bytes)):
        nodes = list(built_nodes)
    else:
        nodes = [built_nodes]

    if env["platform"] == "windows" and env.get("is_msvc", False):
        for node in nodes:
            if str(node).lower().endswith(".lib"):
                return node
        raise RuntimeError(
            "MSVC import library (.lib) was not produced in SharedLibrary outputs: "
            f"{[str(n) for n in nodes]}"
        )
    return nodes[0]


def build_ideam_pack(base_env, pack_name: str, built_packs: dict):
    """Build a single Ideam GDExtension pack DLL/shared library."""
    spec = PACK_SPECS[pack_name]
    pack_src_dir = f"src/{pack_name}"
    out_dir = f"#godot-project/addons/{pack_name}/lib/"

    pack_env = base_env.Clone()

    # Override godot-cpp's Windows default so MSVC emits & tracks the .lib import library
    # required for downstream packs to link against this DLL.
    if pack_env["platform"] == "windows":
        pack_env["no_import_lib"] = False

    # 1. Scoped DLL export define for THIS pack only
    pack_env.Append(CPPDEFINES=[spec["exports_define"]])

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

    # 3. Link against declared upstream packs
    dep_artifacts = []
    for dep in spec["deps"]:
        if dep not in built_packs:
            raise RuntimeError(
                f"Pack '{pack_name}' depends on '{dep}', which has not been built yet."
            )
        link_artifact = _select_link_artifact(pack_env, built_packs[dep])
        dep_artifacts.append(link_artifact)

        # On Linux/macOS, add relative RPATH so sibling addon libs resolve cleanly
        if pack_env["platform"] == "linux":
            pack_env.Append(LINKFLAGS=[f"-Wl,-rpath,$ORIGIN/../../{dep}/lib"])
        elif pack_env["platform"] == "macos":
            pack_env.Append(LINKFLAGS=[f"-Wl,-rpath,@loader_path/../../{dep}/lib"])

    if dep_artifacts:
        pack_env.Append(LIBS=dep_artifacts)

    # 4. Separate environment for pure C++26 core/ files (strips godot-cpp include paths)
    pure_core_env = pack_env.Clone()
    pure_core_env["CPPPATH"] = [
        p for p in pure_core_env.get("CPPPATH", []) if not _is_godot_cpp_path(p)
    ]

    # 5. Discover source files within this pack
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
            full_abs = os.path.join(root, file := fname)
            rel_to_pack = os.path.relpath(full_abs, abs_pack_dir).replace("\\", "/")
            scons_path = f"#{pack_src_dir}/{rel_to_pack}"

            if rel_to_pack.startswith("core/") and not _is_core_bridge(rel_to_pack, bridges):
                objects.append(pure_core_env.SharedObject(scons_path))
            else:
                objects.append(pack_env.SharedObject(scons_path))

    for ext_rel in spec.get("external_sources", []):
        ext_norm = ext_rel.replace("\\", "/").lstrip("/")
        objects.append(pure_core_env.SharedObject(f"#{ext_norm}"))

    # 6. Per-pack GDExtension In-Editor XML Documentation (Godot 4.3+)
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
                target_cpp = f"#{pack_src_dir}/gen/doc_data_{i // chunk_size:02d}.gen.cpp"
                doc_cpp = doc_env.GodotCPPDocData(target_cpp, source=chunk)
                objects.append(doc_env.SharedObject(doc_cpp))

    # 7. Emit SharedLibrary / Framework / StaticLibrary into addons/<pack>/lib/
    if pack_env["platform"] == "macos":
        lib_path = "{}{}.{}.{}.framework/{}.{}.{}".format(
            out_dir,
            pack_name,
            pack_env["platform"],
            pack_env["target"],
            pack_name,
            pack_env["platform"],
            pack_env["target"],
        )
        library = pack_env.SharedLibrary(lib_path, source=objects)
    elif pack_env["platform"] == "ios":
        suffix = ".simulator.a" if pack_env.get("ios_simulator", False) else ".a"
        lib_name = "{}.{}.{}{}".format(
            pack_name, pack_env["platform"], pack_env["target"], suffix
        )
        library = pack_env.StaticLibrary(out_dir + lib_name, source=objects)
    else:
        library = pack_env.SharedLibrary(
            "{}{}{}{}".format(
                out_dir, pack_name, pack_env["suffix"], pack_env["SHLIBSUFFIX"]
            ),
            source=objects,
        )

    return library