# Resonant

**Explore the world through frequency and vibration.**

Everything around us vibrates: sound gathers in the focus of a dish, a bell rings
in its partials, radio waves cross the room, sound can even push sand into shapes.
Resonant is an exploratory studio for those waves: place sources, structures and
materials in a 3D scene, run real physics, watch the field and the energy move,
then change one thing and see what happens. Every result names its model and limits.

![Sound from an emitter focused by a parabolic reflector, calculated by the full-wave solver](docs/images/full-wave-reflector-focus.png)

## What you can explore

* **Sound, vibration and radio** — arrays and focusing, reflectors, lenses and
  waveguides, full-wave acoustics; beams, plates and solids with their modes;
  antennas and phased arrays; Maxwell's equations on a grid.
* **Matter by design** — architected and graded materials, metamaterial lenses,
  structures that reconfigure, materials whose state changes how they guide a
  wave, and the Matter Fabricator Studio, where sound arranges particles.
* **Light** — lenses and mirrors found by inverse design that write a word or a picture in light;
  **LumaForge**, a second program, turns a target image into an optic you can make (`docs/lumaforge/README.md`).
* **Energy you can follow** — an energy ledger for every result; coupled physics
  (a microwave heats a slab, the heat changes its loss); the Electric Bell, from
  a struck hand bell to volts; a resonant energy harvester.
* **Systems that adapt, compute and cooperate** — resonators that retune
  themselves, programmable structures, computing with waves, networks of nodes.
* **The Living Wave Engine** — an ultrasonic burst crossing a graded material, its energy flow drawn as it moves.
* **The laboratory** — measurements (CSV, Touchstone) compared with a model,
  calibrated and checked on a fresh run; outputs start only when you allow it.
* **Script it, extend it, connect it** — Python, workflows, plugins, an
  automation API (gRPC, MCP) for programs and AI assistants; offline help, F1.

`IMPLEMENTATION_STATUS.md` is the honest record; `docs/release/CHANGELOG.md` lists what is new.

## Twenty-three demonstrations

Demo Studio runs each live, narrates it, checks its numbers and records it as a video
(`docs/demos/DEMO_CATALOG.md`). **[Watch them in the video gallery](https://pacmanfan.github.io/Resonant/)**:
select a picture below to play one; the MP4 files are on the [release page](https://github.com/Pacmanfan/Resonant/releases/tag/demo-videos-2026-12-06).

| | | | | | |
|---|---|---|---|---|---|
| [<img src="demos/assets/demo-a-overview/thumbnail.png" width="128" alt="Play A. Resonant overview">](https://pacmanfan.github.io/Resonant/#demo-a-overview)<br>[A. Resonant overview](docs/demos/DEMO_CATALOG.md#a-resonant-overview) | [<img src="demos/assets/demo-b-acoustic-focusing/thumbnail.png" width="128" alt="Play B. Acoustic focusing">](https://pacmanfan.github.io/Resonant/#demo-b-acoustic-focusing)<br>[B. Acoustic focusing](docs/demos/DEMO_CATALOG.md#b-acoustic-focusing) | [<img src="demos/assets/demo-c-passive-focusing/thumbnail.png" width="128" alt="Play C. Passive acoustic focusing">](https://pacmanfan.github.io/Resonant/#demo-c-passive-focusing)<br>[C. Passive acoustic focusing](docs/demos/DEMO_CATALOG.md#c-passive-acoustic-focusing) | [<img src="demos/assets/demo-d-mechanical-resonance/thumbnail.png" width="128" alt="Play D. Mechanical resonance">](https://pacmanfan.github.io/Resonant/#demo-d-mechanical-resonance)<br>[D. Mechanical resonance](docs/demos/DEMO_CATALOG.md#d-mechanical-resonance) | [<img src="demos/assets/demo-e-rf-antennas/thumbnail.png" width="128" alt="Play E. RF antenna engineering">](https://pacmanfan.github.io/Resonant/#demo-e-rf-antennas)<br>[E. RF antenna engineering](docs/demos/DEMO_CATALOG.md#e-rf-antenna-engineering) | [<img src="demos/assets/demo-f-inverse-design/thumbnail.png" width="128" alt="Play F. Inverse design">](https://pacmanfan.github.io/Resonant/#demo-f-inverse-design)<br>[F. Inverse design](docs/demos/DEMO_CATALOG.md#f-inverse-design) |
| [<img src="demos/assets/demo-g-experimental-correlation/thumbnail.png" width="128" alt="Play G. Experimental correlation">](https://pacmanfan.github.io/Resonant/#demo-g-experimental-correlation)<br>[G. Experimental correlation](docs/demos/DEMO_CATALOG.md#g-experimental-correlation) | [<img src="demos/assets/demo-h-python-automation/thumbnail.png" width="128" alt="Play H. Python automation">](https://pacmanfan.github.io/Resonant/#demo-h-python-automation)<br>[H. Python automation](docs/demos/DEMO_CATALOG.md#h-python-automation) | [<img src="demos/assets/demo-i-electric-bell/thumbnail.png" width="128" alt="Play I. The Electric Bell">](https://pacmanfan.github.io/Resonant/#demo-i-electric-bell)<br>[I. The Electric Bell](docs/demos/DEMO_CATALOG.md#i-the-electric-bell) | [<img src="demos/assets/demo-j-energy-focusing-metamaterial/thumbnail.png" width="128" alt="Play J. The Energy-Focusing Metamaterial">](https://pacmanfan.github.io/Resonant/#demo-j-energy-focusing-metamaterial)<br>[J. The Energy-Focusing Metamaterial](docs/demos/DEMO_CATALOG.md#j-the-energy-focusing-metamaterial) | [<img src="demos/assets/demo-k-architected-matter/thumbnail.png" width="128" alt="Play K. Architected Matter">](https://pacmanfan.github.io/Resonant/#demo-k-architected-matter)<br>[K. Architected Matter](docs/demos/DEMO_CATALOG.md#k-architected-matter) | [<img src="demos/assets/demo-l-experiment-to-model/thumbnail.png" width="128" alt="Play L. From Experiment to Model">](https://pacmanfan.github.io/Resonant/#demo-l-experiment-to-model)<br>[L. From Experiment to Model](docs/demos/DEMO_CATALOG.md#l-from-experiment-to-model) |
| [<img src="demos/assets/demo-m-energy-ledger/thumbnail.png" width="128" alt="Play M. The Energy Ledger">](https://pacmanfan.github.io/Resonant/#demo-m-energy-ledger)<br>[M. The Energy Ledger](docs/demos/DEMO_CATALOG.md#m-the-energy-ledger) | [<img src="demos/assets/demo-n-resonant-pendulum/thumbnail.png" width="128" alt="Play N. The Resonant Pendulum">](https://pacmanfan.github.io/Resonant/#demo-n-resonant-pendulum)<br>[N. The Resonant Pendulum](docs/demos/DEMO_CATALOG.md#n-the-resonant-pendulum) | [<img src="demos/assets/demo-o-energy-harvester/thumbnail.png" width="128" alt="Play O. The Resonant Energy Harvester">](https://pacmanfan.github.io/Resonant/#demo-o-energy-harvester)<br>[O. The Resonant Energy Harvester](docs/demos/DEMO_CATALOG.md#o-the-resonant-energy-harvester) | [<img src="demos/assets/demo-p-adaptive-resonator/thumbnail.png" width="128" alt="Play P. The Adaptive Resonator">](https://pacmanfan.github.io/Resonant/#demo-p-adaptive-resonator)<br>[P. The Adaptive Resonator](docs/demos/DEMO_CATALOG.md#p-the-adaptive-resonator) | [<img src="demos/assets/demo-q-matter-that-reconfigures/thumbnail.png" width="128" alt="Play Q. Matter That Reconfigures">](https://pacmanfan.github.io/Resonant/#demo-q-matter-that-reconfigures)<br>[Q. Matter That Reconfigures](docs/demos/DEMO_CATALOG.md#q-matter-that-reconfigures) | [<img src="demos/assets/demo-r-computing-with-waves/thumbnail.png" width="128" alt="Play R. Computing With Waves">](https://pacmanfan.github.io/Resonant/#demo-r-computing-with-waves)<br>[R. Computing With Waves](docs/demos/DEMO_CATALOG.md#r-computing-with-waves) |
| [<img src="demos/assets/demo-s-material-that-changes-its-mind/thumbnail.png" width="128" alt="Play S. A Material That Changes Its Mind">](https://pacmanfan.github.io/Resonant/#demo-s-material-that-changes-its-mind)<br>[S. A Material That Changes Its Mind](docs/demos/DEMO_CATALOG.md#s-a-material-that-changes-its-mind) | [<img src="demos/assets/demo-t-programmable-physical-computer/thumbnail.png" width="128" alt="Play T. The Programmable Physical Computer">](https://pacmanfan.github.io/Resonant/#demo-t-programmable-physical-computer)<br>[T. The Programmable Physical Computer](docs/demos/DEMO_CATALOG.md#t-the-programmable-physical-computer) | [<img src="demos/assets/demo-u-cooperative-physical-network/thumbnail.png" width="128" alt="Play U. A Cooperative Physical Network">](https://pacmanfan.github.io/Resonant/#demo-u-cooperative-physical-network)<br>[U. A Cooperative Physical Network](docs/demos/DEMO_CATALOG.md#u-a-cooperative-physical-network) | [<img src="demos/assets/demo-v-living-wave-engine/thumbnail.png" width="128" alt="Play V. The Living Wave Engine">](https://pacmanfan.github.io/Resonant/#demo-v-living-wave-engine)<br>[V. The Living Wave Engine](docs/demos/DEMO_CATALOG.md#v-the-living-wave-engine) | [<img src="demos/assets/demo-w-vibrational-matter-fabricator/thumbnail.png" width="128" alt="Play W. The Vibrational Matter Fabricator">](https://pacmanfan.github.io/Resonant/#demo-w-vibrational-matter-fabricator)<br>[W. The Vibrational Matter Fabricator](docs/demos/DEMO_CATALOG.md#w-the-vibrational-matter-fabricator) |  |

## Get started

On Linux, download the ZIP of the [latest release](https://github.com/Pacmanfan/Resonant/releases/latest) (built and verified on Ubuntu 24.04), check and extract it, and start `resonant` or `lumaforge` in it — nothing to install. To build it yourself (C++20, Qt 6, Eigen 3.4, OpenGL 4.5; see `BUILDING.md`):

```sh
git clone https://github.com/Pacmanfan/Resonant.git && cd Resonant
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build/release
./build/release/src/app/resonant examples/mechanics/b-vibrating-plate.resonant
./build/release/src/app/resonant --run-demo demo-i-electric-bell --demo-video --demo-output videos
```

## How it grows

Resonant is built with a development-control system for coding agents. **Requests** are
records under `requests/`; **claims** give one agent each request and every path it edits;
**gated completion** admits a change only with its requirement, tests, evidence and
documentation; **workers** and **agent coordination** add unattended sessions, messages and
live panels (web control panel, terminal dashboard, Qt control panel).

```bash
python3 scripts/devsys.py doctor      # environment and configuration
python3 scripts/devsys.py status      # claims, inbox, processing, work by state
python3 scripts/create_request.py --source chat --text "what you want"
python3 scripts/devsys.py workers start
python3 scripts/msg.py panels         # where the panels are right now
```

## Documents

* `docs/README.md` — the map; `docs/vision/SHAPE_FUNCTION_ENERGY.md` (where it is heading), `DECISIONS.md`.
* `AGENTS.md` — the rules every agent follows; `docs/process/agent-coordination.md` — roster, messages and panels.
* `NOTICE` — Resonant is free software under the GNU Lesser General Public License, version 3 (`LICENSE`, `licenses/GPL-3.0.txt`).
