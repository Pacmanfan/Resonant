# LumaForge example library

The examples LumaForge's gallery shows (REQ-CHAT-20261206-013, RES-LUMA-016). `catalog.json`
lists them with what a card shows: name, category, description, difficulty, light source,
optical type, what the example teaches, a thumbnail and its project folder. Each example is a
LumaForge project in the folder form (`<id>/lumaforge.json`, `notes.md` and its files; see
[docs/lumaforge/PROJECT_FORMAT.md](../../docs/lumaforge/PROJECT_FORMAT.md)).

Opening an example gives an untitled copy with a new id: the original is never changed, and
saving the copy asks for a new place.

An entry whose `status` is `in-preparation` has no project yet. The gallery shows it with its
`statusNote` and it cannot be opened. A finished example holds its calculated design, its
forward simulation and its metrics, never a picture standing in for them.

Eight examples are finished: Light Writes a Word, A Picture Made of Light, The Solar Signature,
Laser Light Sculptor, The Reflective Signature and Many Places at Once (REQ-CHAT-20261206-018),
One Object, Two Images (one optic designed for two sun angles) and Chromatic Light (with its
colour analysis) (REQ-CHAT-20261206-019). `starter-luma` is a starting configuration, not a
finished example: the first four steps are set and nothing is calculated.

A finished example's entry also holds:

- `recipe`: the service operations that make it (the workflow steps, the design options, the
  studies kept with it (`studies`: `colour`, `robustness`) and the notes file in `sources/`);
- `expected`: the versioned metrics it was made with and their tolerances.

`thumbnails/<id>.png` is drawn from the example's validated simulation. The finished project
folders, the thumbnails and the `folder`, `thumbnail`, `status` and `expected` fields are
written by the builder, never by hand:

```bash
lumaforge --build-examples examples/lumaforge [--example <id>]
```

The tests check every stored example against its expectation and rebuild each from its recipe
(`tests/lumaforge/test_lumaforge_examples.cpp`); the model tests also load this catalogue and
open every example that is ready (`tests/lumaforge/test_lumaforge_model.cpp`). See
[docs/lumaforge/EXAMPLES.md](../../docs/lumaforge/EXAMPLES.md).
