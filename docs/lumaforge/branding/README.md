# LumaForge logo and icon concepts

Ten concepts for the LumaForge mark and application icon, for the owner to choose from
(REQ-CHAT-20261206-030; branding is part of LumaForge's own identity, RES-LUMA-002). None of
them is adopted yet: the application still draws its current mark, `LumaMark`
(`src/lumaforge/app/LumaMark.cpp`), which concept 1 refines.

Every concept uses LumaForge's dark palette (`src/lumaforge/app/LumaTheme.cpp`): the ground
`#0b1020`, light cyan `#38d6ff`, warm amber `#ffc861` and white `#f4f7ff`, with a spectrum where
a concept splits light into colours. Each concept has three files in `concepts/`:

- `NN-name-mark.svg`: the mark on the dark ground;
- `NN-name-mark-light.svg`: the mark drawn for a light ground;
- `NN-name-icon.svg`: the application icon, the mark on a rounded dark tile (256 px).

Three of them draw real optics rather than an impression of it: the Caustic Cup curve is the
caustic of parallel light reflected in a circle (half a nephroid); the Zone Plate radii grow as
the square root of the zone number, as in a Fresnel zone plate; the Rainbow Grating fans the
first diffraction order of a 1.6 micrometre grating by the grating equation.

| | Concept | The idea | Why it fits | At 16 px |
|---|---|---|---|---|
| ![Focal Lens](concepts/01-focal-lens-icon.svg) | 1. Focal Lens | Three parallel rays, a biconvex lens, one warm focus. | Continuity with today's icon; the plainest statement of what optics does. | Clear |
| ![Caustic Cup](concepts/02-caustic-cup-icon.svg) | 2. Caustic Cup | A ring with the bright cusp curve that light makes inside a cup. | The caustic is what LumaForge designs, in a shape people know from their coffee. | Needs a simpler variant |
| ![Anvil Spark](concepts/03-anvil-spark-icon.svg) | 3. Anvil Spark | A beam strikes an anvil and leaves as a fan of colours. | Says Forge first: light as the material, the anvil as the workshop. | Clear |
| ![Zone Plate](concepts/04-zone-plate-icon.svg) | 4. Zone Plate | A Fresnel zone plate around an amber focus. | Points at flat lenses and diffractive optics (LumaForge Prompt 2); reads as a lens or a target. | Rings merge into a disc |
| ![Rainbow Grating](concepts/05-rainbow-grating-icon.svg) | 5. Rainbow Grating | A white beam hits a grating and fans into its first-order colours. | Structural colour and the rainbow-signature demonstration in one glyph. | Needs a simpler variant |
| ![Optical Vortex](concepts/06-optical-vortex-icon.svg) | 6. Optical Vortex | Three arms winding round a dark core: the phase spiral of a vortex beam. | Dynamic and distinctive; the dark centre is the physics. | Mostly clear |
| ![Ray Monogram](concepts/07-ray-monogram-icon.svg) | 7. Ray Monogram | An L in glass and an F drawn by a light ray, sharing one frame. | A lettermark that still says light; strongest as a favicon. | Clear |
| ![Sun and Plate](concepts/08-sun-and-plate-icon.svg) | 8. Sun and Plate | Sunlight through a sculpted plate writes an L of light below it. | The whole product story: a source, a shaped surface, the light it makes. | Needs a simpler variant |
| ![Crystal Path](concepts/09-crystal-path-icon.svg) | 9. Crystal Path | A hexagonal crystal with a ray reflecting inside it and leaving warm. | Faceted and engineered: total internal reflection as precise control. | Needs a simpler variant |
| ![Molten Drop](concepts/10-molten-drop-icon.svg) | 10. Molten Drop | A drop of molten glass with a focus star inside it. | Create Form: glass from the forge that already concentrates light; the warmest option. | Clear |

"At 16 px" is how the icon reads at true size (title bars, taskbars, file lists). A concept
marked for a simpler variant keeps its full drawing at 32 px and above and needs a reduced
drawing at 16 px, as the current `LumaMark` already does (its compact mode draws fewer,
thicker rays).

## After a choice

The chosen concept replaces the drawing in `LumaMark::paint` (both its full and compact forms),
so the window icon, the home screen and the About dialog change together; the icon set
(16 to 256 px) comes from the same drawing. The wordmark in the concept sheets sets "Luma"
light and "Forge" bold; the application keeps its own font.
