# Visualization performance

**Requirements:** RES-VIS-078..080, RES-VIS-092 (`docs/requirements/visualization.md`).
**Decision:** ADR-000271, ADR-000275 (benchmarks). **Code:** `src/core/visualization/Performance` (budgets, level of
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
(256^3), triangles (4 000 000), streamlines (1 000 lines, 200 000 points) and GPU bytes
(1 GB) a view draws. Above a budget the view draws every n-th particle or glyph
(`decimate`, `decimateGlyphs`, the particle view's display limit), samples a volume
every n-th voxel on all axes (`volumeResolution`, the volume layer's budget), or seeds
streamlines every n-th sample (`seedsAcross`) and cuts each line at its share of the
points (`FlowOptions::maximumPoints`) - a streamline layer's work, about 3 microseconds
per point, is then bounded whatever the dataset's size (REQ-CHAT-20261203-003). The
notice is part of the layer's legend and the diagnostics: "every 4th particle drawn:
250 000 of 1 000 000 (budget 250 000)", "flow within the budget: streamlines: point
budget 200000: 961 of 961 lines end at their share of 207 points". Draft, normal and high quality set the ray steps per voxel, the sphere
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


## Benchmarks of increasing size

`VisualizationBenchmark.DatasetsOfIncreasingSize` (run with `RESONANT_VIS_BENCHMARK=1`;
`RESONANT_VIS_BENCHMARK_OUT` writes the JSON report), on the machine and renderer above,
viewport 256 x 256 pixels, 2026-11-29. Synthetic datasets; each case adds one layer, draws
a first frame (with its upload), then 5 to 10 frames to completion (`glFinish`), then changes
the colour scale and draws again (the interaction latency). Counts above the default budgets
are decimated and the layer's notes say so: the 1 000 000 particles are within the particle
budget (2 000 000) and all drawn as spheres; the 512 x 512 arrows exceed the glyph budget
(250 000) and every 2nd is drawn (131 072).

| Technique | Dataset | Items drawn | Preparation (s) | First frame (s) | Frame (ms, fps) | GPU (ms) | Layer GPU bytes | Process memory | Scale change (s) |
|---|---|---:|---:|---:|---:|---:|---:|---|---:|
| colour map | 128 x 128 grid | 16 384 | 0.000 | 0.067 | 4.6 (218.5) | 1.1 | 80 kB | 161 MB -> 166 MB | 0.003 |
| colour map | 512 x 512 grid | 262 144 | 0.008 | 0.008 | 1.9 (526.6) | 0.3 | 1 MB | 166 MB -> 170 MB | 0.001 |
| colour map | 2048 x 2048 grid | 4 194 304 | 0.122 | 0.043 | 1.4 (728.1) | 0.3 | 20 MB | 170 MB -> 206 MB | 0.001 |
| volume | 64^3 grid | 262 144 | 0.007 | 0.226 | 60.0 (16.7) | 61.2 | 1 MB | 190 MB -> 196 MB | 0.118 |
| volume | 128^3 grid | 2 097 152 | 0.200 | 0.123 | 76.6 (13.1) | 50.9 | 8 MB | 196 MB -> 212 MB | 0.066 |
| volume | 256^3 grid | 16 777 216 | 0.841 | 0.217 | 55.3 (18.1) | 21.3 | 64 MB | 212 MB -> 340 MB | 0.059 |
| particles | 10000 particles | 10 000 | 0.005 | 0.027 | 14.5 (68.9) | 6.0 | 352 kB | 340 MB -> 343 MB | 0.018 |
| particles | 100000 particles | 100 000 | 0.009 | 0.074 | 63.6 (15.7) | 46.9 | 3 MB | 343 MB -> 410 MB | 0.089 |
| particles | 1000000 particles | 1 000 000 | 0.065 | 0.467 | 366.5 (2.7) | 304.1 | 34 MB | 410 MB -> 668 MB | 0.335 |
| glyphs | 64 x 64 arrows | 4 096 | 0.000 | 0.043 | 28.6 (35.0) | 7.9 | 128 kB | 646 MB -> 646 MB | 0.038 |
| glyphs | 256 x 256 arrows | 65 536 | 0.003 | 0.402 | 402.3 (2.5) | 379.1 | 2 MB | 646 MB -> 646 MB | 0.395 |
| glyphs | 512 x 512 arrows | 131 072 | 0.013 | 0.784 | 688.8 (1.5) | 454.8 | 4 MB | 646 MB -> 646 MB | 0.553 |

Read with the renderer in mind: on llvmpipe every fragment is shaded by the CPU, so
fill-heavy techniques (sphere impostors, glyph meshes, ray-marched volumes) are slow and a
discrete GPU would change the picture completely; planar colour maps, which are one
texture lookup per fragment, are fast even here. No performance is claimed beyond these
measurements.
