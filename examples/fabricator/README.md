# Matter Fabricator Studio examples

Open them and use **Panels > Matter Fabricator Studio** (`help/src/ui/matter-fabricator-studio.md`,
`docs/physics/MATTER_FABRICATOR_STUDIO.md`). Every result is calculated when an experiment is run; the
projects hold the experiments' settings, not results.

| Project | Shows | Assumptions and limits |
|---|---|---|
| `vma-1.resonant` | VMA-1, the reference study of acoustic assembly (project extension `matterFabricator`): eight expanded polystyrene beads of 0.5 mm radius assembled from a disordered start into the corners of a cube of side one wavelength (8.58 mm) between two opposed 16 x 16 arrays of 40 kHz elements (10.5 mm pitch, 60 mm apart, 3 Pa at 1 m), then turned an eighth of a turn about the vertical; the target design `vma-1-cube` and the experiment `vma-1`; the arrays drawn as two labelled boxes | the settings are the reference study's cube attempt (`coupling/AcousticAssembly` `vma1CubeSettings`, `docs/physics/ACOUSTIC_ASSEMBLY.md`; the test `MatterFabricator.TheVma1ExampleIsTheReferenceStudysCube`): point sources, the Gor'kov force of small spheres, drag, contact; the drive designed at every update; consolidation not modelled, the cube held by the field only. A run takes one to two minutes |
| `studio.resonant` | the Studio's other experiments with their defaults: a 300 x 200 x 1 mm steel plate, simply supported, driven at its fifth mode at 60 g with 3000 grains for 20 s; the reference singing bowl holding 40 mm of water, sung in its second harmonic at 0.8 of the first onset; three beads moved from a line into a ring by two 6 x 6 arrays; two target designs (a line and a ring of three); a bench drawn for orientation | the Chladni plate, singing bowl, bowl water and assembly models (`docs/physics/CHLADNI_PATTERNS.md`, `SINGING_BOWL.md`, `BOWL_WATER.md`, `ACOUSTIC_ASSEMBLY.md`); handbook material values; droplets, the Faraday pattern above its onset, collisions between grains and acoustic streaming are not calculated |
