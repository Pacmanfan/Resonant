# Visualization performance

**Requirements:** RES-VIS-078..080 (`docs/requirements/visualization.md`).
**Decision:** ADR-NNNNNN. **Code:** `src/core/visualization/Performance` (budgets, level of
detail, statistics), `src/render/GpuDiagnostics` (GPU timer, GPU memory, capabilities),
the render layers. **Tests:** `tests/core/test_visualization_performance.cpp`,
`tests/app/test_gpu_performance.cpp`.

## The graphics stack, audited before choosing anything new

| Layer | What it is | Decision |
|---|---|---|
| API | OpenGL 4.5 Core through Qt 6 (`QOpenGLFunctions_4_5_Core`, `QOpenGLWidget`, offscreen surfaces for tests) | kept: instancing, 3D textures, timer queries, direct state access and texture buffers are all core in 4.5 |
| Rendering | `render::Renderer` with `RenderLayer`s (grid, meshes, lines, the field and volume layers of the Living Wave Engine, and the visualization layers) | every technique is a layer; nothing is drawn by the widget |
| Shaders | `ShaderLibrary`, sources compiled at initialization | kept |
| Compute | the CPU (Eigen) for extraction (isosurfaces, contours, streamlines, LIC); `src/core/compute` for the solvers | the extraction stays on the CPU, in the core, where it is tested against closed forms; the GPU draws |
| New dependencies | none | VTK, OSPRay, Vulkan or a compute API would duplicate what the layers do and add a second stack to test |

## Where the GPU does the work

| Technique | GPU | Memory per item |
|---|---|---|
| Volumes | one 3D texture, ray marching with a 256-entry transfer table, 8^3 bricks for empty-space skipping | 4 bytes per sample (uploaded from the dataset when it stores floats) |
| Particles | one instanced draw of camera-facing quads (sphere impostors at their true depth) | 36 bytes |
| Vector glyphs | one instanced draw of a small mesh per shape | 32 bytes |
| Tensor glyphs | one instanced draw (icosphere or three cylinders) | 60 bytes |
| Surfaces and isosurfaces | triangle meshes in the mesh layer; colour-mapped surfaces per fragment through a table | vertices once; a scale change uploads 3 kB |
| Planar fields and LIC | one texture of values (filtered by the data's interpolation) mapped per fragment | 4 bytes per sample and a mask byte |
| Transparency | blending in stack order, opaque first; translucent volumes last | - |

A new frame of the same geometry replaces values in place; a change of colour scale,
map or camera uploads only the colour table (`ScalarFieldRender.*`, `GlyphRender.*`).

## Budgets, level of detail, quality

`visualization::Budget` holds the most particles (2 000 000), glyphs (250 000), voxels
(256^3), triangles (4 000 000) and GPU bytes (1 GB) a view draws. Above a budget the
view draws every n-th particle or glyph (`decimate`, `decimateGlyphs`, the particle
view's display limit) or samples a volume every n-th voxel on all axes
(`volumeResolution`, the volume layer's budget), and the notice is part of the layer's
legend and the diagnostics: "every 4th particle drawn: 250 000 of 1 000 000 (budget
250 000)". Draft, normal and high quality set the ray steps per voxel, the sphere
tessellation, the LIC resolution and the isosurface sampling, and say so.

## Diagnostics

`FrameStats` gathers the frame rate over a moving window, the CPU time of a frame, the GPU
time (timer queries, read a frame later so the pipeline never stalls), the GPU memory
where the driver reports it (`GL_NVX_gpu_memory_info`, `GL_ATI_meminfo`), the process's
resident memory, each layer's dimensions, items, GPU bytes and preparation time, and the
active layer count; `summary()` writes them as one line. What a GPU does not report is
said ("GPU memory not reported by the driver"), never shown as zero.

## Fallbacks

`gpuCapabilities` lists what the visualization relies on - timer queries, a memory
report, 3D textures of 512 samples per side, instancing - with what is done without each;
`fallbackNotices` states the ones missing. A lower-quality picture is never substituted
silently.

## Measured

The measurements below are of this repository's test machine, from the GPU tests'
`[ MEASURED ]` lines; they are not claims about other hardware. Benchmarks of increasing
size are Part XX's (REQ-CHAT-20261128-032).

The GPU tests run under a virtual display (`xvfb-run`), which renders with Mesa's
software rasterizer: `OpenGL 4.5 (Core Profile) Mesa 25.2.8 / llvmpipe (LLVM 20.1.2,
256 bits)`, on an Intel Core Ultra 7 255H (16 threads), with other builds and test runs
of the repository going on at the same time (load average 7 to 10). The machine's
discrete GPU is not used by the virtual display, so these are software-rendering
numbers. Mesa reports `GL_NVX_gpu_memory_info` for llvmpipe (system memory), so "GPU
memory" here is what the driver says, not a graphics card's.

| Test | Measured |
|---|---|
| 1 000 000 particles drawn as points within a 250 000 budget (every 4th) and 300 000 line glyphs within a 100 000 budget (every 3rd), 256 x 256 pixels | 7.8 frames per second; 128.5 ms per frame on the CPU, 100.9 ms on the GPU (timer queries); the two layers hold 12 MB; the process 579 MB |
| GPU memory, capabilities | reported through `GL_NVX_gpu_memory_info`; no capability missing (timer queries, memory report, 3D textures of 512 per side, instancing) |
