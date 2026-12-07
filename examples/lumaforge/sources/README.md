# Sources of the LumaForge examples

What the example recipes in `../catalog.json` are made from (REQ-CHAT-20261206-018). The
builder (`lumaforge --build-examples`) reads these files; the finished projects keep their own
copies, so changing a file here changes an example only when it is built again.

| File | Used by | What it is |
|---|---|---|
| `moon.png` | A Picture Made of Light | a 256 x 256 grey full moon with seas and craters, drawn by `make_moon.py` |
| `make_moon.py` | | draws `moon.png` from fixed numbers (`python3 make_moon.py`; numpy and Pillow) |
| `sun-symbol.svg` | The Solar Signature | a disc with twelve rays, written by hand |
| `star.svg` | The Reflective Signature | a five-pointed star, written by hand |
| `<example id>.md` | each finished example | the notes: what it shows, how to explore it, how to change it |

The builder appends an **As calculated** section to each example's notes with the numbers of
its design, so the notes never disagree with the design they describe. All of these files were
made for LumaForge; none is taken from elsewhere.
