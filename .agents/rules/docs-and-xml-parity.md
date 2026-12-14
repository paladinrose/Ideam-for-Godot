---
trigger: glob
globs: "src/**/doc_classes/*.xml, docs/**/*.md"
description: "Godot 4.7 XML class reference parity and Diátaxis documentation rules."
---
# Godot 4.7 XML & Docs Parity

- Every `GDREGISTER_*` class in `src/<pack>/` must have a matching `src/<pack>/doc_classes/<Class>.xml` with non-empty `<brief_description>` and `<description>` using valid Godot BBCode (`[ClassName]`, `[method foo]`, `[param bar]`, `[member baz]`, `[b]`, `[code]`).
- Confirm `_bind_methods()` properties, hints, defaults, signals, and enums match the XML verbatim.
- `legacy_doc_classes/<Class>.xml` may be consulted as a read-only debugging reference to compare legacy APIs and `DOD NOTE` intent, but never copied verbatim into `src/<pack>/doc_classes/`.
- Verify parity after editing Godot-exposed classes with:
  `python scripts/check_docs_sync.py --pack <pack>`
