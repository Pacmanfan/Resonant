# Visualization techniques

**Requirements:** `docs/requirements/visualization.md` (RES-VIS). **Data model:**
`docs/visualization/DATA_MODEL.md`. Each technique reads datasets of the data
model and states its own limits; the state of each is in
`IMPLEMENTATION_STATUS.md` (Universal scientific visualization).

| Technique | Data | Physical uses | Limits | Cost | Code and example |
|---|---|---|---|---|---|
| Colour maps, scales and legends | any real scalar (a phase, a level, a magnitude, a component, categories) | every colour-mapped display | linear interpolation between a map's stops in sRGB; ticks are nice values of the scale | negligible (a 256-entry table) | `visualization/ColorMap`; `VisualizationScalar.*` |
| Colour-mapped grids and surfaces | real scalar on a planar grid (point or cell values) or a triangle / quadrilateral mesh | pressure and intensity maps, heat maps, density maps, stress on surfaces, phase maps | planar grids only (volumes: slices or the volume layer); unlit; nearest point values on meshes are not drawn | one texture or vertex upload per frame of data; scale changes upload 768 floats | `render/ScalarFieldLayer`; `ScalarFieldRender.*` |
| Contour lines and filled contours | real scalar with linear interpolation on a planar grid or a triangle / quadrilateral mesh | isobars, isotherms, level lines of any field | lines straight between edge crossings inside a grid cell (bilinear level sets are curved); filled bands piecewise linear inside a grid cell; no volumes (isosurfaces) | linear in the cells times the levels | `visualization/Contours`; `VisualizationScalar.TheContoursOfALinearFieldAreItsExactLevelLines` |
| Density maps | a particle population | number, mass, charge or energy density of particles | a histogram per cell (nearest-grid-point), no smoothing; particles outside the grid are counted and left out | linear in the particles | `visualization/DensityMap`; `VisualizationScalar.DensityMapsCountParticlesPerCellAndSayWhatTheyLeftOut` |
| Vector glyphs (arrows, cones, lines, ribbons, axes) | real vector at points of a grid, mesh or point set; a real scalar to colour by | velocity, intensity, Poynting vector, E and H at an instant, displacement, principal directions (axes) | lengths proportional to magnitude with a stated scale (or fixed, direction only); phasors need an instant; resampling on meshes locates points by brute force | one instanced draw per field; GPU memory 32 bytes per glyph | `visualization/Glyphs`, `render/GlyphLayer`; tests/core/test_visualization_vectors.cpp |
