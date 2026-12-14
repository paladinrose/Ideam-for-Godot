---
name: ideam-feature-dev
description: Standard workflow for adding, modifying, or fixing C++26 DOD features and Godot bindings across the 6 Ideam packs. Use when implementing new capabilities, extending existing domains, or fixing bugs in src/.
---
# Ideam Feature & Bugfix Workflow

Follow this workflow when adding or modifying features in `src/<pack>/`:

## 1. Confirm Pack Tier & Boundaries
1. Check `.agents/rules/pack-dag.md` (and `scripts/pack_manifest.py`) to confirm the target pack and allowed upstream dependencies.
2. Route any optional cross-pack communication through `ToolRegistry`, `IdeamTaskRegistry`, `IdeamProjectContributionRegistry`, or soft `ClassDB` hooks.

## 2. Implement Under C++26 DOD Standards
1. Place pure C++26 DOD logic in `src/<pack>/core/<domain>/` (zero `godot_cpp` includes outside whitelisted `ideam_foundation` bridges) and Godot Nodes/Resources/UI in `src/<pack>/godot/<domain>/`.
2. Enforce `.agents/rules/cpp26-dod-standards.md` (`alignas(16/64)`, `static_assert(std::is_trivially_copyable_v<T>)`, `IDEAM_<PACK>_API`, `#ifdef TOOLS_ENABLED`, Doxygen headers).
3. Wire registration in `src/<pack>/register_types.cpp` (via the domain's `*_registration.{h,cpp}`) and run `python scripts/generate_registries.py` if adding or modifying task logics.
4. Create or update matching `src/<pack>/doc_classes/<Class>.xml` per `.agents/rules/docs-and-xml-parity.md`.

## 3. Build & Verify (Respect 2-Retry Cap)
1. Build the target pack:
   `powershell -ExecutionPolicy Bypass -File scripts/agy_build.ps1 -Pack <pack_name>`
   - **Hard cap:** At most 2 fix cycles (1 initial fix + 1 retry). If it still fails, stop and report the exact compiler error and hypothesis.
2. Verify Godot XML doc parity:
   `python scripts/check_docs_sync.py --pack <pack_name>`
3. Smoke-test extension loading (or inspect live in the editor via `ideam-godot-bridge`):
   `powershell -ExecutionPolicy Bypass -File scripts/launch_godot.ps1 -Mode headless-check`
