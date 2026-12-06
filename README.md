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
* **Energy you can follow** — an energy ledger for every result; coupled physics
  (a microwave heats a slab, the heat changes its loss); the Electric Bell, from
  a struck hand bell to volts; a resonant energy harvester.
* **Systems that adapt, compute and cooperate** — resonators that retune
  themselves, programmable structures, computing with waves, networks of nodes.
* **The Living Wave Engine** — an ultrasonic burst crossing a graded material,
  its energy flow drawn as it moves.
* **The laboratory** — measurements (CSV, Touchstone) compared with a model,
  calibrated and checked on a fresh run; outputs start only when you allow it.
* **Script it, extend it, connect it** — Python, workflows, plugins, an
  automation API (gRPC, MCP) for programs and AI assistants; offline help, F1.

`IMPLEMENTATION_STATUS.md` is the honest record; `docs/release/CHANGELOG.md` lists what is new.

## Twenty-three demonstrations

Demo Studio runs each live, narrates it, checks its numbers and records it as a
video (`docs/demos/DEMO_CATALOG.md`; the videos: `docs/demos/DEMO_VIDEOS.md`).

| | | | | | |
|---|---|---|---|---|---|
| [<img src="demos/assets/demo-a-overview/thumbnail.png" width="128" alt="A. Resonant overview">](docs/demos/DEMO_CATALOG.md#a-resonant-overview)<br>A. Resonant overview | [<img src="demos/assets/demo-b-acoustic-focusing/thumbnail.png" width="128" alt="B. Acoustic focusing">](docs/demos/DEMO_CATALOG.md#b-acoustic-focusing)<br>B. Acoustic focusing | [<img src="demos/assets/demo-c-passive-focusing/thumbnail.png" width="128" alt="C. Passive acoustic focusing">](docs/demos/DEMO_CATALOG.md#c-passive-acoustic-focusing)<br>C. Passive acoustic focusing | [<img src="demos/assets/demo-d-mechanical-resonance/thumbnail.png" width="128" alt="D. Mechanical resonance">](docs/demos/DEMO_CATALOG.md#d-mechanical-resonance)<br>D. Mechanical resonance | [<img src="demos/assets/demo-e-rf-antennas/thumbnail.png" width="128" alt="E. RF antenna engineering">](docs/demos/DEMO_CATALOG.md#e-rf-antenna-engineering)<br>E. RF antenna engineering | [<img src="demos/assets/demo-f-inverse-design/thumbnail.png" width="128" alt="F. Inverse design">](docs/demos/DEMO_CATALOG.md#f-inverse-design)<br>F. Inverse design |
| [<img src="demos/assets/demo-g-experimental-correlation/thumbnail.png" width="128" alt="G. Experimental correlation">](docs/demos/DEMO_CATALOG.md#g-experimental-correlation)<br>G. Experimental correlation | [<img src="demos/assets/demo-h-python-automation/thumbnail.png" width="128" alt="H. Python automation">](docs/demos/DEMO_CATALOG.md#h-python-automation)<br>H. Python automation | [<img src="demos/assets/demo-i-electric-bell/thumbnail.png" width="128" alt="I. The Electric Bell">](docs/demos/DEMO_CATALOG.md#i-the-electric-bell)<br>I. The Electric Bell | [<img src="demos/assets/demo-j-energy-focusing-metamaterial/thumbnail.png" width="128" alt="J. The Energy-Focusing Metamaterial">](docs/demos/DEMO_CATALOG.md#j-the-energy-focusing-metamaterial)<br>J. The Energy-Focusing Metamaterial | [<img src="demos/assets/demo-k-architected-matter/thumbnail.png" width="128" alt="K. Architected Matter">](docs/demos/DEMO_CATALOG.md#k-architected-matter)<br>K. Architected Matter | [<img src="demos/assets/demo-l-experiment-to-model/thumbnail.png" width="128" alt="L. From Experiment to Model">](docs/demos/DEMO_CATALOG.md#l-from-experiment-to-model)<br>L. From Experiment to Model |
| [<img src="demos/assets/demo-m-energy-ledger/thumbnail.png" width="128" alt="M. The Energy Ledger">](docs/demos/DEMO_CATALOG.md#m-the-energy-ledger)<br>M. The Energy Ledger | [<img src="demos/assets/demo-n-resonant-pendulum/thumbnail.png" width="128" alt="N. The Resonant Pendulum">](docs/demos/DEMO_CATALOG.md#n-the-resonant-pendulum)<br>N. The Resonant Pendulum | [<img src="demos/assets/demo-o-energy-harvester/thumbnail.png" width="128" alt="O. The Resonant Energy Harvester">](docs/demos/DEMO_CATALOG.md#o-the-resonant-energy-harvester)<br>O. The Resonant Energy Harvester | [<img src="demos/assets/demo-p-adaptive-resonator/thumbnail.png" width="128" alt="P. The Adaptive Resonator">](docs/demos/DEMO_CATALOG.md#p-the-adaptive-resonator)<br>P. The Adaptive Resonator | [<img src="demos/assets/demo-q-matter-that-reconfigures/thumbnail.png" width="128" alt="Q. Matter That Reconfigures">](docs/demos/DEMO_CATALOG.md#q-matter-that-reconfigures)<br>Q. Matter That Reconfigures | [<img src="demos/assets/demo-r-computing-with-waves/thumbnail.png" width="128" alt="R. Computing With Waves">](docs/demos/DEMO_CATALOG.md#r-computing-with-waves)<br>R. Computing With Waves |
| [<img src="demos/assets/demo-s-material-that-changes-its-mind/thumbnail.png" width="128" alt="S. A Material That Changes Its Mind">](docs/demos/DEMO_CATALOG.md#s-a-material-that-changes-its-mind)<br>S. A Material That Changes Its Mind | [<img src="demos/assets/demo-t-programmable-physical-computer/thumbnail.png" width="128" alt="T. The Programmable Physical Computer">](docs/demos/DEMO_CATALOG.md#t-the-programmable-physical-computer)<br>T. The Programmable Physical Computer | [<img src="demos/assets/demo-u-cooperative-physical-network/thumbnail.png" width="128" alt="U. A Cooperative Physical Network">](docs/demos/DEMO_CATALOG.md#u-a-cooperative-physical-network)<br>U. A Cooperative Physical Network | [<img src="demos/assets/demo-v-living-wave-engine/thumbnail.png" width="128" alt="V. The Living Wave Engine">](docs/demos/DEMO_CATALOG.md#v-the-living-wave-engine)<br>V. The Living Wave Engine | [<img src="demos/assets/demo-w-vibrational-matter-fabricator/thumbnail.png" width="128" alt="W. The Vibrational Matter Fabricator">](docs/demos/DEMO_CATALOG.md#w-the-vibrational-matter-fabricator)<br>W. The Vibrational Matter Fabricator |  |

## Get started

On Linux, extract the release ZIP and start `resonant` in it — nothing to install.
To build it yourself (C++20, Qt 6, Eigen 3.4, OpenGL 4.5; see `BUILDING.md`):

```sh
git clone https://github.com/Pacmanfan/Resonant.git && cd Resonant
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build/release
./build/release/src/app/resonant examples/mechanics/b-vibrating-plate.resonant
./build/release/src/app/resonant --run-demo demo-i-electric-bell --demo-video --demo-output videos
```

## How it grows

Resonant is built with a development-control system for coding agents.
**Requests** are records under `requests/`; **claims** give one agent each
request and every path it edits; **gated completion** admits a change only
with its requirement, tests, evidence and documentation; **workers** and
**agent coordination** add unattended sessions, messages and live panels
(web control panel, terminal dashboard, Qt control panel).

```bash
python3 scripts/devsys.py doctor      # environment and configuration
python3 scripts/devsys.py status      # claims, inbox, processing, work by state
python3 scripts/create_request.py --source chat --text "what you want"
python3 scripts/devsys.py workers start
python3 scripts/msg.py panels         # where the panels are right now
```

## Documents

* `docs/README.md` — the map; `docs/vision/SHAPE_FUNCTION_ENERGY.md` (where it is heading), `DECISIONS.md`.
* `AGENTS.md` — the rules every agent follows;
  `docs/process/agent-coordination.md` — roster, messages and panels.
