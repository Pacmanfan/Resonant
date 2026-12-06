# The LumaForge project format

A LumaForge project is a single `.lumaforge` file: a standard ZIP archive (stored entries,
UTF-8 names) holding one JSON document and the files it lists. The same content can be saved as
a folder (**File > Save as Folder**); LumaForge opens both. The example library uses folders.

```text
my-design.lumaforge
  lumaforge.json            the project document
  notes.md                  the project's notes and observations
  target/original.<ext>     an imported target image (when there is one)
```

Later versions add `target/processed.f64`, `results/`, `geometry/` and `exports/`.

## The document

```json
{
  "format": "lumaforge-project",
  "schemaVersion": 1,
  "application": {"name": "LumaForge", "version": "0.1.0"},
  "software": {"resonantCore": "0.1.0", "opticalEngine": "...", "opticalSceneFormat": "resonant.optical-scene v1", "serviceApi": 1},
  "project": {"id": "...", "name": "...", "createdUtc": "...", "modifiedUtc": "...", "origin": ""},
  "workflow": {"confirmed": [1, 2]},
  "target": {"kind": "text", "mode": "binary", "text": "LUMA", "pattern": "", "image": "", "imageName": "", "width": 0.2, "height": 0.2, "processing": []},
  "light": {"preset": "sunlight", "parameters": {}, "sources": []},
  "projection": {"preset": "flat-screen", "distance": 1.0, "size": 0.2, "advanced": {}},
  "design": {"architecture": "recommended", "material": "pmma", "goal": "balanced", "quality": "design", "advanced": {}},
  "fabrication": {"workflow": "none", "advanced": {}},
  "assembly": {}, "history": [], "exports": [],
  "revisions": [],
  "files": [{"path": "target/original.png", "bytes": 1234, "sha256": "..."}],
  "extensions": {}
}
```

- Lengths are in metres. Preset, material and quality ids are validated when a project is
  read; a project with an unknown value is refused with the reason, never half-read.
- `origin` is empty for a new design, `example:<id>` for a copy of an example and
  `duplicate:<project id>` for a duplicate.
- `revisions` hold snapshots of the design sections (target, light, projection, design,
  fabrication, assembly) with a summary and a parent, so they can be compared and restored.
- Every file in `files` must be present with its size and SHA-256; a changed or missing file
  makes the project unreadable rather than silently different. Files the document does not
  list are ignored and reported.
- `extensions` keeps data a later version or a plug-in adds.

## Versions

`schemaVersion` is the document's version. A newer document than this LumaForge reads is
refused with a clear message. Older documents are migrated step by step through RESONANT's
project migration (`migrateDocument`); version 1 is the first.
