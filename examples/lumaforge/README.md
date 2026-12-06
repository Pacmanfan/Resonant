# LumaForge example library

The examples LumaForge's gallery shows (REQ-CHAT-20261206-013, RES-LUMA-016). `catalog.json`
lists them with what a card shows: name, category, description, difficulty, light source,
optical type, what the example teaches, a thumbnail and its project folder. Each example is a
LumaForge project in the folder form (`<id>/lumaforge.json`, `notes.md` and its files; see
[docs/lumaforge/PROJECT_FORMAT.md](../../docs/lumaforge/PROJECT_FORMAT.md)).

Opening an example gives an untitled copy with a new id: the original is never changed, and
saving the copy asks for a new place.

An entry whose `status` is `in-preparation` has no project yet. The gallery shows it with its
`statusNote` and it cannot be opened. The eight examples of the LumaForge plan are listed this
way until the phase that can calculate them; a finished example holds its calculated design,
its forward simulation and its metrics, never a picture standing in for them.

`starter-luma` is a starting configuration, not a finished example: the first four steps are
set and nothing is calculated.

The model tests load this catalogue and open every example that is ready
(`tests/lumaforge/test_lumaforge_model.cpp`).
