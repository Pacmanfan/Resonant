# The LumaForge project format

A LumaForge project is a single `.lumaforge` file: a standard ZIP archive (stored entries,
UTF-8 names) holding one JSON document and the files it lists. The same content can be saved as
a folder (**File > Save as Folder**); LumaForge opens both. The example library uses folders.

```text
my-design.lumaforge
  lumaforge.json            the project document
  notes.md                  the project's notes and observations
  target/original.<ext>     an imported target image (when there is one)
  results/<id>/...          the newest forward simulation's files
  designs/<id>/...          the newest design's grids and the inverse solver's report
  fabrication/<id>/report.json  the fabrication report of each export of physical geometry
  measurements/<experiment>/<id>-<name>          a measurement file, its bytes unchanged
  experiments/<experiment>/predicted/<view>.f64  a picture an experiment's prediction keeps
  experiments/<experiment>/analysis/<id>-error.f64  a reconstruction analysis's error map
```

Later versions add `target/processed.f64`. The exported mesh files themselves are written where
you choose; the project keeps their record and report.

## The document

```json
{
  "format": "lumaforge-project",
  "schemaVersion": 2,
  "application": {"name": "LumaForge", "version": "0.1.0"},
  "software": {"resonantCore": "0.1.0", "opticalEngine": "...", "opticalSceneFormat": "resonant.optical-scene v1", "serviceApi": 1},
  "project": {"id": "...", "name": "...", "createdUtc": "...", "modifiedUtc": "...", "origin": ""},
  "kind": "freeform",
  "workflow": {"confirmed": [1, 2]},
  "target": {"kind": "text", "mode": "binary", "text": "LUMA", "weight": "bold", "pattern": "", "image": "", "imageName": "", "fit": "contain",
             "definition": {}, "width": 0.2, "height": 0.2, "processing": []},
  "light": {"preset": "sunlight", "parameters": {}, "sources": []},
  "projection": {"preset": "flat-screen", "distance": 1.0, "size": 0.2, "advanced": {}},
  "design": {"architecture": "recommended", "material": "pmma", "goal": "balanced", "quality": "design", "advanced": {}},
  "fabrication": {"workflow": "none", "advanced": {}},
  "assembly": {}, "history": [], "exports": [],
  "diffractive": {}, "experiments": [], "calibrations": [], "fabricationEngineering": {},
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
- `target.kind` is `none`, `text`, `pattern`, `image` or `custom`; `mode` `binary` or
  `grayscale`; `weight` the text's (light, regular, bold, black); `fit` how an image fills the
  target (`contain` or `stretch`); `definition` a custom target as an optical engine target
  specification of kind `shapes`, `points` or `values` (metres); `width` is the projected
  image's width (kept equal to `projection.size`) and `height` follows the target's
  proportions; `processing` the recorded steps, in order (`{"op": "grayscale" | "crop" |
  "rotate" | "flip" | "resize" | "aspect" | "invert" | "brightness" | "contrast" | "gamma" |
  "threshold", ...}`, see `target.operations` in [the service interface](API.md)), each
  checked when the project is read.
- `light.parameters` holds the preset parameters you changed, by id, in SI units (a custom
  source: `{"source": <the engine's source description>}`); `design.advanced` may hold
  `opticWidth`, `opticHeight`, `thickness` (m) and `seed`, and the design's objectives, which
  replace the goal's: `weightNcc`, `weightSsim`, `weightRmse`, `weightEfficiency` (0 to 10),
  `smoothing` (0 to 100), `maxSlope` (a slope, 0 to 5; 0 none), `maxSag` (m, reported against),
  `floor` (the target's floor, 0 to 0.5 of its peak) and `corrections` (rounds after the
  first, 0 to 10); `conditions` (up to three further light conditions for one optic: `{"id",
  "name", "light": {preset parameters, SI}, "target": {"kind": "text" | "pattern" | "custom",
  ...}, "weight"}`) and `conditionWeight` (the project's own light's weight); and with the
  material `custom`, `customMaterial` (`{"name", "index", "absorption"}`: the refractive index,
  1.2 to 2.6, and the absorption per metre at 550 nm). `light.sources` lists further lights,
  each `{"preset", "parameters"}`, simulated with the first. `projection.advanced` may hold a
  curved surface's `surfaceRadius` (m).
- `assembly` is empty until a design exists (the optic is then the unshaped blank), or the
  optical assembly: `{"id", "name", "components": [{"id", "name", "kind", "material",
  "position", "axis", "up", "width", "height", "thickness", "front", "back", ...}]}`, the
  shared engine's `OpticalAssembly`, each face flat or a height field.
- `history` lists the forward simulations: `{"kind": "forward-simulation", "id",
  "createdUtc", "quality", "fidelity", "seed", "rays", "configurationHash", "blank",
  "assembly", "screen", "summary", "notes", "files"}`. `summary` is the optical engine's own
  (fidelity, seed, rays, uncertainty, energy ledger, assumptions). `configurationHash` is the
  SHA-256 of the traced scene without the thread count and without the scene's id and name
  (the project's), so a copy of the project keeps its simulations current. The newest simulation keeps
  `results/<id>/irradiance.f64` (little-endian doubles, W/m²) and `results/<id>/paths.json`
  (recorded ray segments); older ones keep their record without the files.
- `history` also lists the designs: `{"kind": "design", "id", "createdUtc", "method",
  "architecture", "quality", "fidelity", "goal", "seed", "inputHash", "validated",
  "simulation", "settings", "grid", "image", "surface", "solver", "analysis", "notes",
  "seconds", "files"}`. `inputHash` is the SHA-256 of what determines the design (the target and
  its file, the light, the projection and the design settings except the quality); a different
  hash marks the design as from an earlier configuration. `simulation` is the id of the
  independent forward simulation that validated it (recorded as a forward simulation too).
  `surface` names the shaped face (`back` for a plate: its exit face; `front` for a mirror)
  with its nodes, size, relief (`sag`), `maxSlope` and thicknesses; `solver` lists each round
  (similarity, structural similarity, light in the image, score, seconds) and the chosen one;
  `analysis` holds the verdict, every measure with its rating and meaning, the tolerance cases,
  the suggestions and the limitations. The newest design keeps `designs/<id>/target.f64`,
  `predicted.f64`, `validated.f64` (W/m²), `difference.f64` and `heights.f64` (m), little-endian
  doubles, and `designs/<id>/report.json` (the inverse solver's report); older designs keep
  their record without the files. The designed optic itself is the project's `assembly`. A
  multi-condition design (`method` `multi-condition`) also lists `conditions`: each light's
  `id`, `name`, `weight`, `share` of the aperture, `ncc`, `ssim`, `efficiency`, `ownFraction`
  and `nccAgainst` (its picture against every light's target), with the further lights'
  `condition-<k>-target.f64` and `condition-<k>-validated.f64`.
- `history` also keeps the studies you kept from the experiment workspace: `{"kind": "study",
  "study": "sweep" | "robustness" | "colour", "id", "createdUtc", ...}` with the study's numbers
  (no pictures).
- `fabrication.workflow` is `none`, `negative-mold` or `positive-master`;
  `fabrication.advanced` holds the fabrication options you changed, by the fabrication
  subsystem's names, in SI units (`subdivisions`, `shrinkage`, `moldWall`, `moldBase`,
  `overflowChannels`, `coverPosts`, `supportBase`, `registrationKeys`, `moldBox`, ...); an
  unknown option or an invalid value is refused when it is set.
- `exports` lists the exports of physical geometry: `{"kind": "physical-geometry", "id",
  "createdUtc", "generatedUtc", "workflow", "component", "blank", "designHash",
  "geometryValid", "scale", "directory", "files": [{"name", "role", "format", "units",
  "bytes", "sha256", "readBack", "closed"}], "report", "options"}`. `report` names the
  report's file in the project (`fabrication/<id>/report.json`, a
  `resonant.fabrication-report`); `designHash` is the SHA-256 of the optic's description, so an
  export stays traceable to the design it came from.

## The diffractive kinds (schema version 2)

- `kind` says what the project designs: `freeform` (a refractive or reflective optic, the
  guided workflow of the sections above), `diffractive` (a diffractive surface,
  [Designing a diffractive surface](DIFFRACTIVE_DESIGNER.md)), `hologram` (a computer-generated
  hologram, designed in the same designer, REQ-CHAT-20261206-025) and `hybrid` (a Hybrid Optical
  Assembly, [Hybrid optical assemblies](HYBRID.md), REQ-CHAT-20261206-026).
- `diffractive` is a diffractive project's design, in SI units and radians:

  ```json
  "diffractive": {
    "goal": "split",
    "source": {"wavelength": 6.33e-7, "beam": "plane", "beamWaist": 0.0004, "incidence": 0.0},
    "conditions": {"mode": "transmission", "material": "pmma", "environmentIndex": 1.0, "aperture": 0.001},
    "target": {"deflection": 0.1745, "focalLength": 0.05, "beams": 3, "separation": 0.0698, "charge": 2,
               "shape": {"kind": "ring", "radius": 0.0006, "width": 0.0012, "height": 0.0006, "length": 0.0012,
                         "thickness": 0.0001, "angle": 0.0, "count": 9, "spacing": 0.0006},
               "algorithm": "auto", "samples": 128},
    "levels": 8, "customStructure": false,
    "structure": {"primitive": "binary-relief", "period": 9.07e-6, "...": "..."},
    "designKey": "",
    "process": "photolithography"
  }
  ```

  `structure` is the engine's diffractive structure (`optics/DiffractiveStructure`): a
  primitive with its parameters, children for the reliefs and composites. A value that is out of
  range is refused when the project opens, naming the field.

  The vortex goal uses `target.charge`: the topological charge, −20..20 and not 0. The
  beam-shape goal uses these fields:
  - `target.shape`: the shape in the lens's focal plane, in metres and radians. Its kind is
    `ring`, `top-hat`, `rectangle`, `line` or `spots`;
  - `target.algorithm`: `auto`, `gerchberg-saxton` or `adjoint-gradient`;
  - `target.samples`: the element's cells a side, even, 32..256;
  - `target.iterations` (written only when set): the inverse design's iterations, 5..2000, set in
    the [Advanced Workspace](ADVANCED_WORKSPACE.md). Absent or 0, each design keeps its own
    default (a beam shaper 80, a hologram 60, two pictures 120 to 160). A preview takes at most
    40 (a hologram 30). It applies to the `image`, `hologram` and `two-images` goals too.

  A designed beam shaper's `structure` is a `phase-map` of those cells. `designKey` is the
  fingerprint of the problem that phase was designed for. When the light, the lens, the shape,
  the levels, the cells, the algorithm or the iterations change, the key no longer matches and
  the next calculation designs the phase again. A design without `target.iterations` keeps the
  key it had before the field existed. Fields a version-2 project written before these goals
  does not have take their defaults.

  The `image` and `hologram` goals use `target.algorithm` and `target.samples` as above, and
  `target.hologram`:

  ```json
  "hologram": {"picture": {"kind": "builtin", "name": "portrait"}, "width": 0.45, "height": 0.45,
               "centreX": 0.0, "centreY": 0.0, "encoding": "phase", "plane": "lens", "distance": 1.0,
               "initial": "quadratic", "seed": 1}
  ```

  - `picture`: what the light draws. It is `{"kind": "builtin", "name": "portrait" | "moon" |
    "star" | "heart" | "arrow" | "logo"}`, or any target of the shared target pipeline:
    `text`, `image` (a file), `svg` or `shapes`. It may also be `{"kind": "values", "nx",
    "ny", "values", "name"}`: a picture carried in the design itself, as an image file read
    by the designer becomes, so the project does not depend on the file.
  - `width`, `height`, `centreX` and `centreY` are shares of the reconstruction window's side
    (the picture inside it, in (0, 1]).
  - `encoding`: `phase`, `complex` or `amplitude`. The `image` goal is always `phase`. An
    amplitude hologram's picture lies in one quadrant, at least 1.5 times its size from the
    axes.
  - `plane`: `lens` (the lens's focal plane; `target.focalLength`) or `fresnel` (at
    `distance` metres, no nearer than N dx²/λ / (1 − 2s), with s the picture's reach from the
    axis as a share of the window). The `image` goal is always `lens`.
  - `initial` (`quadratic` or `random`) and `seed` (≥ 1): the starting phase, and the random
    start's or a complex hologram's seed.

  A designed hologram's `structure` is a `phase-map`. A complex or an amplitude hologram adds
  `phaseMap.amplitude`, the cells' transmission amplitude in [0, 1]; such a structure is a
  modulator or a mask, never a relief.

  The `two-images` goal uses `target.hologram` for the first picture (its plane, size and
  start) and `target.twoImages` for the second condition:

  ```json
  "twoImages": {"condition": "angle", "picture": {"kind": "builtin", "name": "star"},
                "angle": 0.02094, "wavelength": 5.32e-7, "distance": 2.0, "depth": 0.0}
  ```

  - `condition`: `angle` (lit at −angle/2, then at +angle/2, in a lens's focal plane),
    `wavelength` (the design's wavelength, then `wavelength`) or `distance` (the hologram's
    Fresnel distance, then `distance`);
  - `picture`: the second picture, as `hologram.picture`;
  - `depth`: the relief's phase depth in waves at the design wavelength (0: one wave, or four
    for two wavelengths).

  Its designed `structure` is a `phase-map`, as a hologram's.

  The `structural-colour` goal uses the design's `colour`:

  ```json
  "colour": {"kind": "grating", "period": 1.2e-6, "orientation": 0.0, "profile": "sinusoidal",
             "depth": 1.2e-7, "coating": "aluminium", "illuminant": "sunlight",
             "lightAngle": 0.5236, "viewAngle": 0.0, "sourceSize": 0.08727}
  ```

  - `kind`: `grating` or `thin-film`; `depth` is the grating's relief depth or the film's
    thickness;
  - `profile`: `sinusoidal`, `binary` or `blazed`;
  - `coating`: a reflective grating's coating, or the film's material;
  - `illuminant`: `sunlight`, `white-led`, `halogen-lamp` or `laser-532`;
  - `lightAngle`, `viewAngle` and `sourceSize` (the source's angular radius) in radians.
- `diffractive` is a hybrid project's assembly, in SI units and radians:

  ```json
  "diffractive": {
    "name": "Grating and lens",
    "light": {"kind": "laser", "wavelength": 6.33e-7, "power": 0.001, "waist": 0.0003,
              "diameter": 0.002, "angle": 0.0},
    "components": [
      {"id": "plate", "name": "Binary grating", "kind": "plate", "distance": 0.05, "diameter": 0.01,
       "material": "pmma", "period": 4e-5, "orientation": 0.0, "profile": "binary",
       "phaseDepth": 3.14159, "levels": 4, "designWavelength": 6.33e-7, "tilt": 0.0},
      {"id": "lens", "name": "Lens, f = 100 mm", "kind": "lens", "distance": 0.06, "diameter": 0.006,
       "material": "n-bk7", "focalLength": 0.1, "thickness": 0.003}
    ],
    "screen": {"distance": 0.16, "size": 0.008, "cells": 256},
    "model": "auto"
  }
  ```

  - `light.kind`: `laser`, `sunlight`, `white-led` or `halogen-lamp`. A laser uses
    `wavelength` and `waist` (its 1/e² radius); a broadband light uses `diameter` (collimated).
  - `components`: exactly one `plate` (a linear grating; `profile` `binary`, `sinusoidal`,
    `blazed` or `multilevel` with `levels`) and any number of converging `lens`es, each at its
    `distance` from the light's start.
  - `model`: `auto` (wave for a laser, rays otherwise), `rays` or `wave`.
- `calibrations` holds the project's process calibrations (REQ-CHAT-20261206-027,
  [Fabrication engineering](FABRICATION_ENGINEERING.md)), each one device, process and material
  with its revision and its measurements in SI units and radians:

  ```json
  "calibrations": [
    {"id": "fiber-laser-20w-1064-fiber-laser-stainless-steel", "name": "20 W fiber laser on stainless steel",
     "device": "fiber-laser-20w-1064", "process": "fiber-laser", "material": "stainless-steel",
     "revision": 2, "date": "2026-12-07", "note": "",
     "measurements": [{"quantity": "minFeature", "value": 3.5e-5, "artifact": "line-ladder",
                       "method": "optical microscope", "by": "", "note": "", "date": "2026-12-07"}],
     "history": [{"revision": 1, "date": "2026-12-06", "measurements": ["..."]}]}
  ]
  ```

  A measurement's `quantity` is one of `minFeature`, `minGap`, `minDepth`, `depthStep`,
  `positioning`, `depthRepeatability`, `roughness`, `heatAffected`, `maxDepth`, `maxSlope`,
  `depthPerPass` and `spotSize`.
- `fabricationEngineering` holds the project's copies of library profiles and its choice; each
  copy replaces the built-in or user profile of the same id while the project is open:

  ```json
  "fabricationEngineering": {
    "devices": [{"id": "fiber-laser-20w-1064", "version": "2", "changed": "spot from the manual",
                 "changedOn": "2026-12-07", "history": ["..."], "parameters": ["..."]}],
    "processes": [], "materials": [], "chains": [],
    "selection": {"process": "fiber-laser", "device": "fiber-laser-20w-1064", "material": "stainless-steel",
                  "chain": "pdms-polyurethane",
                  "job": {"format": "svg-hatch", "hatchSpacing": 2e-6, "depthPerPass": 0.0, "levels": 8, "alternate": true}}
  }
  ```

  Every copy is validated as its kind's profile when the project opens; a section other than
  these five is refused. It is absent (or empty) when nothing was chosen; older documents open
  with it empty, so no schema version is added.
- `experiments` holds the project's physical experiments and calibration runs
  ([The Laboratory](LABORATORY.md), REQ-CHAT-20261206-028), each an object:

  ```json
  {"id": "exp-1a2b3c4d", "kind": "design", "name": "Grating, coupon 1", "revision": 3,
   "status": "analyzed", "createdUtc": "...", "modifiedUtc": "...", "summary": "analysis a1 (orders)",
   "design": {"project": "...", "projectName": "...", "kind": "diffractive", "goal": "grating",
              "revision": "...", "fingerprint": "<sha256>", "snapshot": {"...": "the design as it was"}},
   "source": {"wavelength": 6.33e-7, "...": "..."},
   "simulation": {"configuration": {"function": "simulateDiffractive", "...": "..."}, "fingerprint": "<sha256>"},
   "process": "uv-laser", "device": {"id": "uv-laser-generic", "version": null, "origin": "library"},
   "material": "pmma", "calibration": {"id": "...", "revision": 2},
   "prediction": {"simulation": {"figure": {}, "orders": []}, "views": [{"id": "far-field", "nx": 185, "ny": 185,
                  "dx": 0.5, "xLabel": "...", "axis": "direction", "file": "experiments/exp-1a2b3c4d/predicted/far-field.f64"}],
                  "statements": [], "createdUtc": "..."},
   "fabricationDate": "2026-12-07", "processSettings": {"power": 0.8}, "conditions": {"distance": 0.02},
   "job": {}, "notes": "",
   "measurements": [{"id": "m1", "kind": "image", "file": "measurements/exp-1a2b3c4d/m1-orders.pgm",
                     "originalName": "orders.pgm", "sha256": "...", "bytes": 224015, "provenance": "measured",
                     "pixelPitch": 5e-6, "channel": "luminance", "role": "measurement", "summary": {}}],
   "photographs": [], "analyses": [{"id": "a1", "kind": "orders", "inputs": ["m1"], "settings": {},
                    "result": {}, "comparison": {}, "statements": [], "files": {}}],
   "measured": {"grating period along x": {"value": 3.64e-6, "unit": "m", "analysis": "a1"}},
   "history": [{"revision": 1, "...": "the earlier state, whole"}]}
  ```

  A calibration run (`"kind": "calibration"`, id `cal-...`) keeps instead its `artifact`, its
  `run` (the parameters as made, the steps measured), its `deviation` analysis and the
  calibration revisions it was `applied` to. Every change appends the previous state to
  `history`; nothing in an experiment is edited in place. Older documents open with it empty.

A diffractive design's revisions record its kind and design; a freeform design's revisions are
unchanged by version 2.

## Versions

`schemaVersion` is the document's version. A newer document than this LumaForge reads is
refused with a clear message. Older documents are migrated step by step through RESONANT's
project migration (`migrateDocument`). Version 2 (REQ-CHAT-20261206-023) adds `kind`,
`diffractive`, `experiments` and `calibrations`; a version 1 document opens as a `freeform`
project with the other three empty, its design, revisions and fingerprints unchanged (every
example of the library is opened this way by the tests). Saving writes version 2.
