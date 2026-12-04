# Starter structures for engineered acoustic waves

Eight starter structures for engineered wave propagation (REQ-CHAT-20261128-090,
RES-META-012). Each is a functional structure with its analysis. Open one and
use the **Functional Structures** panel (Analyze), or `FunctionalStructureService`
from Python or the API. `catalog.json` lists, for each structure:

- its physical principle;
- its model fidelity;
- the frequency range it applies to;
- its assumptions;
- the behaviour to expect;
- what validates it.

`WaveStructureLibrary.*` (`tests/core/test_wave_structure_library.cpp`) runs every analysis and checks the
catalogue against closed forms. Material values are the library's illustrative ones.

A structure is called a metamaterial only when it shows a defensible
engineered-wave effect. The two resonator arrays qualify: they stop sound at
a resonance of a cell much smaller than the wavelength. The graded-index lens
qualifies too: sub-wavelength cells set its index. The others are named for
what they are: a phononic crystal, a Bragg mirror, a defect and a waveguide of
a phononic crystal.

| Structure | Project (structure) | Principle and expected behaviour | Fidelity, range | Validation |
|---|---|---|---|---|
| Simple periodic acoustic medium | `wave_structures/a-sonic-crystal.resonant` (`sc-crystal`) | aluminium rods (8 mm) on a 20 mm square lattice in air: Bragg scattering opens a complete gap from 8.6 to 11.0 kHz; long waves at 276 m/s. A phononic crystal, not a metamaterial | modal (plane-wave Bloch); 0-28 kHz, infinite crystal, rods as a dense fluid | Rayleigh's multipole formula for the long-wave speed; the plane-wave model's reference values |
| Layered acoustic structure | `wave_structures/b-layered-stack.resonant` (`ls-stack`; the infinite medium `ls-medium`) | eight periods of water (4 mm) and acrylic (6 mm): stop band 77.6-126.3 kHz, under 2e-5 of the power through near 102 kHz. A Bragg mirror | analytical (transfer matrices); 10-300 kHz, normal incidence | Rytov's relation, Wood's rule, transfer matrices written in the test |
| Helmholtz-resonator array | `metamaterials/b-resonator-duct.resonant` (`fs-resonator-duct`) | a 63 cm^3 resonator every 50 mm on a 50 mm duct: resonance 466 Hz, stop band 459-594 Hz (negative bulk modulus), far below the Bragg frequency of 3.43 kHz. A locally resonant metamaterial | reduced-order (lumped resonators on a plane-wave duct); up to the duct's first cross mode (about 4 kHz) | Ingard's end corrections; f0 sqrt(1 + V / (S a)) |
| Membrane-resonator array | `wave_structures/c-membrane-duct.resonant` (`md-array`) | a 10 cm^2 wall membrane (400 Hz) every 50 mm on a 40 mm square duct: long waves at 220 m/s; negative retrieved bulk modulus 392-612 Hz, the stop band of the periodic duct. A locally resonant metamaterial | analytical (shunted transfer matrices, retrieval); 52-1202 Hz, the membrane's first mode | the Bloch relation of the shunted duct (390.9-615.0 Hz); the long-wave limit |
| Graded acoustic structure | `wave_structures/d-graded-stack.resonant` (`gs-graded`; reference `gs-uniform`) | the layered cell, its period graded from 13 to 7 mm over twelve cells: under a tenth of the power through from 69 to 159 kHz, the uniform reference only 77-127 kHz. A graded (chirped) Bragg mirror | analytical (transfer matrices); 10-300 kHz | transfer matrices written in the test; Rytov's band of each cell |
| Defect-containing periodic structure | `wave_structures/e-point-defect.resonant` (`pd-defect`) | the sonic crystal with its middle rod removed: one state at 9.97 kHz inside the gap, a fifth of the energy in the empty cell. A defect of a phononic crystal | modal (5 x 5 supercell); the host gap | the full-wave ring-down of the same defect (`Localization.*`) |
| Acoustic focusing structure | `metamaterials/f-energy-focusing-lens.resonant` (`efm-lens`) | EFM-1 of Demonstration J: a graded rod lens raises the energy density at its focus about threefold at 5 kHz. A gradient-index metamaterial | transient spatial (2D full-wave to the steady state); 2-8.5 kHz | the design relation and the run's energy audit (`EnergyFocusingMetamaterial.*`) |
| Waveguide structure | `wave_structures/f-line-defect-guide.resonant` (`lg-guide`) | the sonic crystal with one row removed: guided bands inside the gap, the first even, 72 % of the energy in the channel. A phononic-crystal waveguide | modal (supercell seven rows wide); the host gap | `Waveguides.*` |

Not covered by these starter structures:

- in-line membranes across a duct (negative effective density): the shunt
  model holds wall membranes only;
- leakage of a guide or a defect through a finite crystal: the full-wave
  experiment computes it, these models do not;
- elastic (shear) waves: the solids here are fluids with their longitudinal
  speed;
- three-dimensional crystals.
