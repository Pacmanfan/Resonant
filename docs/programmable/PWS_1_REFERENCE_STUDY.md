# PWS-1, the Programmable Acoustic Wave Structure

**Requirements:** `docs/requirements/programmable_structures.md` RES-PGM-041..044
**Decision:** ADR-000258
**Code:** `src/core/coupling/Pws1.h`, `src/core/coupling/ProgrammableLaboratory.h`; the evaluation `referenceStudy` of `ProgrammableStructureService`
**Example:** `examples/programmable/pws-1.resonant`
**Demonstration:** `demos/sequences/demo-q-matter-that-reconfigures.json`
**Tests:** `tests/core/test_pws1.cpp`, `tests/core/test_programmable_laboratory.cpp`, `tests/app/test_demo_studio.cpp`
**Status:** current (stage 9 of Prompt 35)

PWS-1 is the reference application of programmable structures: one physical
structure that changes its acoustic response by mechanical reconfiguration.
It uses only supported capabilities - the description of stages 1 and 2, the
transitions of stage 3, the frame model of stage 4, the plane-wave network of
stage 5, the energy accounting of stage 7 - and every number of its study is
computed from them.

## The design

Illustrative dimensions and actuator characteristics, stated here and in the
structure's description; not those of a built device. Air at 20 degC.

| Part | Description |
|---|---|
| channels | square, 40 mm inside, 2 mm aluminium walls (`mat-aluminum`): an inlet 0.3 m, a junction, the through branch (0.05 m to its gate, then four 0.1 m sections) and the side branch (0.05 m to its gate, then 0.4 m); each bolted to the frame |
| frame | 2 kg, on rubber mounts (20 kN/m, 5 N s/m) to the ground |
| gates | a 2 mm steel plate (`mat-steel`) per branch on a prismatic joint across the channel, 0 to 40 mm; the open area is S - W q; guide friction 0.2 N |
| drives | one linear drive per gate: 20 N, 0.1 m/s, 1 m/s^2, 60 % efficiency, 0.5 W holding, 0.2 W standby |
| resonators | three side Helmholtz resonators at 0.15, 0.25 and 0.35 m along the through branch: neck radius 6 mm, length 10 mm; cavity radius 20 mm, length 30 mm |
| covers | bistable solenoid covers over the resonators' necks: 0.05 s and 0.1 J per cover switch, 0.1 W standby |

The three configurations are engineering objectives:

| Configuration | Intent | State |
|---|---|---|
| A `direct` | a relatively unobstructed path to the through exit | through gate withdrawn, side gate closed, resonators covered |
| B `attenuate` | the resonators' interaction reduces transmission around their resonance | as A, the resonators open |
| C `redirect` | the propagation path changed to the side exit | through gate closed, side gate withdrawn, resonators covered |

## The study

`pws1Study(structure, materials, settings)` (the service evaluation
`referenceStudy`; settings: source amplitude 20 Pa, the band 400 to 1200 Hz in
81 frequencies, an operating interval of 60 s) reports per configuration:

| Item | From |
|---|---|
| geometry | the gate plates' positions, the joint coordinates, the sealed resonators, the geometry revision |
| connectivity | the topology metrics of the connection graph |
| materials | the channels' and plates' library materials, the material revision |
| boundary conditions | the source and anechoic ports, the model's notes, the mounts |
| resonance | the resonators' lumped resonance and quality (`manipulators.helmholtz` without free-field radiation) |
| wave | band means of the transmission per port, reflection and absorption; the transmission at the resonance; the largest power-balance residual; the cut-off; the curves (plane-wave network) |
| cell stop bands (B) | the periodic resonator cell's stop bands (Bloch-Floquet) |
| energy distribution | the operating ledger at the resonance over the interval with its first-law check |
| structural response | each closed gate plate under the largest pressure difference across it in the band: a 40 mm steel strip, simply supported in its guide, uniformly loaded - deflection, stress, first bending frequency (finite-element frame) |
| holding power | the drives' holding and every actuator's standby power in the configuration |
| limitations, fidelity | stated with every result |

and for the transitions A -> B -> C -> A: feasibility with the reasons,
fidelity, duration (to the settled target), actuator work, electrical input,
switching energy, the energy residual, the frame's transient on its mounts
(peak displacement, the energy left ringing), the band transmission before
and after, and the limitations. `reachable` says whether every configuration
is reached under the modelled constraints. The manifest records the
application version, the schema, the design key and revisions, the settings,
the port definitions and the models; the study is deterministic.

## Demo Q, Matter That Reconfigures

| Scene | Shows | Computed by |
|---|---|---|
| 1 Static structure | configuration A as a fixed duct with a junction and its transmission | the plane-wave network |
| 2 Architected matter | one cell of the resonator-lined duct as a periodic medium: attenuation per metre and stop bands | Bloch-Floquet transfer matrix |
| 3 Adaptive resonator | Demo P's retuning loop: the resonance follows a drifting excitation, the structure does not change | the Adaptive Systems panel (ARS-1's example) |
| 4 Programmable structure | components, joints, drives, connections and their states, the state in the scene | the description |
| 5 Configuration A | the reference study, A placed in the scene, its transmission | the study, the network |
| 6 Physical transition | A -> B: the covers' solenoids switch; its duration and energy, and the ledger | the transition (switch characteristics) and the accounting |
| 7 Configuration B | B against A by its physical differences; B's transmission against A's | the comparison, the network |
| 8 Configuration C | the gates half-way and at the end of the simulated B -> C motion; C against A; the side exit | the rigid-body transition, the network |
| 9 Comparison | the study table; the closed plates and the mount transient | the study |
| 10 Conclusion | one structure, three functions | (explanatory) |

The covers are switches with a stated time and energy: scene 6 is captioned
as idealized. The mechanical motion with the drives is scene 8.

## The Experimental Laboratory

Three laboratory models compare measurements with the structure's models:

| Model | Observable | Axis |
|---|---|---|
| `programmable.transmission` | transmitted / incident power to a port | frequency (Hz) |
| `programmable.joint-trajectory` | a joint's coordinate through the simulated transition | time (s) from the transition's start |
| `programmable.transition-energy` | the transition's electrical and switching energy (J) | - |

A measurement records the configuration state of its acquisition
(`acquisitionState`, `acquisitionTransition`: the acquisition's `programmable`
object; in an imported file the metadata lines `structure`, `configuration`,
`geometry revision`, `transition: <from> -> <to>`). A comparison is refused
when the record does not say, or says another configuration, transition or
geometry. The model link `programmable-structure` fingerprints the design and
the saved configurations. Calibration, validation, synthetic, simulated and
measured data stay separate as the laboratory keeps them; a synthetic dataset
verifies the method and is never evidence.

PWS-1 has not been built: nothing of it is measured, and it is not
experimentally validated.

## Limitations

* Plane waves below the channels' first cross mode; lumped Helmholtz
  resonators; a gate's opening is a circular orifice of the same area centred
  in the duct (its shape and position are not modelled).
* The covers are switch characteristics (stated time and energy), not
  simulated motions; the drives follow the planned motion as rigid bodies; the
  mount transient is one-way (the frame's motion does not act back on the
  drives).
* A closed plate is a strip in bending over the channel's width; its edges'
  support in the guide is idealized as simple support.
* Illustrative dimensions and actuators; a simulation, nothing measured.
