---
trigger: glob
globs: "src/**/doc_classes/*.xml, docs/**/*.md"
description: "Godot 4.7 XML class reference parity and Diátaxis documentation rules."
---
# Godot 4.7 XML & Docs Parity
- Every `GDREGISTER_*` class in `src/<pack>/` must have a matching `src/<pack>/doc_classes/<Class>.xml` with non-empty `<brief_description>` and `<description>` using valid Godot BBCode (`[ClassName]`, `[method foo]`, `[param bar]`, `[member baz]`, `[b]`, `[code]`).
- **Legacy XML Reference (`legacy_doc_classes/`):** Consult the matching `legacy_doc_classes/<Class>.xml` (read-only; never bulk-scan) to check legacy inheritance, exposed methods/members/signals, and `DOD NOTE` architectural intent. **Never copy legacy XMLs verbatim**—many contain auto-generated `type="Variant"` placeholders, generic boilerplate descriptions (`Executes ...` / `Configures ...`), Markdown backticks instead of Godot BBCode, and obsolete pre-rebuild module/class names.
- Confirm `_bind_methods()` properties, hints, defaults, signals, and enums match the new XML verbatim with zero legacy class/UI references.
- Verify with `python scripts/check_docs_sync.py --pack <pack>` before finishing.