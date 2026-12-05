# The fabrication record and the stability after the field is removed

**Status:** current (REQ-CHAT-20261130-016, Prompt 40 stage 6, RES-VMF-007, RES-VMF-043, RES-VMF-045,
RES-VMF-046, ADR-000293, in the frame of field-programmable matter engineering: RES-FPM-007, RES-FPM-011,
RES-FPM-013, ADR-000287).
Code: `src/core/coupling/FabricationRecord.h` (the record), `src/core/coupling/FieldRemoval.h` (the stability
after removal), and `fabricationRecord` in `src/core/coupling/AcousticAssembly.h` (the acoustic adapter's
record). Tests: `tests/core/test_fabrication_record.cpp`. Every number below is printed by those tests.

An assembled arrangement is **not a material**. Stage 5 (`ACOUSTIC_ASSEMBLY.md`) moves particles into a
pattern held by the field. This stage writes down what was made, and with what. It also calculates what
happens to the pattern when the field goes, and refuses to call it more than it is.

## 1. One fabrication architecture

There is one fabrication and consolidation architecture: the frame of Prompt 41
(`docs/architecture/FIELD_PROGRAMMABLE_MATTER_ARCHITECTURE.md` section 10). This stage adds no second one.
The frame's **fabrication record** has four parts, and their names and meaning are the stable interface:

| Part | Holds (acoustic assembly) |
|---|---|
| **feedstock** | the particle material, count and shape; radius, density, compressibility, the contrast factors f1, f2 and Phi, the contact restitution; the carrier's density, sound speed and viscosity |
| **field program** | one step per phase of the program, each with the frame's operation, its results at its end (particles within tolerance, the largest error, the largest speed), the model that computed it, its validity and the energy the sources radiate in it |
| **consolidation** | "none modelled", with the statement that no mechanism has a model and the arrangement is not bonded |
| **final structure** | the particles' positions at the end of the last hold, their materials and radii, the packing fraction where computed, the label, the stability after removal (section 3), the provenance |

The operations are the frame's O1 to O10 (section 3 of its architecture), plus "field removal" for the
steps that take the field away:

| Phase | Operation |
|---|---|
| capture, hold, hold reconfigured | O2 positioning and spatial organization |
| move, reconfigure | O1 transport |
| ramp down, field off | field removal |

**Evidence origins.** Every value carries its origin and its source (RES-FPM-013), and the three origins
are never mixed:

- **stated:** from a reference or a catalogue. The feedstock is stated, and the contrast factors are
  derived from stated values.
- **simulated:** from a Resonant model, with its validity. The program's results and the final structure
  are simulated.
- **measured:** from a laboratory dataset. Nothing here is measured.

An origin that is none of the three is refused when read.

**Layering.** The record's parts are physics-free. The acoustic content (the sources, the drives and
the trajectories) stays with the adapter that computed it, `coupling::runAssembly`, and the record names
that adapter. Until a consolidation mechanism has a model, the record lives with the milestone that
computes its program, in `src/core/coupling`. No process kind is added to `matter/Manufacturing`.

**Files.** The record is written and read as `resonant.fabrication-record` version 1. It is checked when
built and again when read. Its process state is a `materialstate` record of kind "process" (RES-FPM-007):
- the particle positions, a **reversible** variable (held only while the field acts);
- the steps as history;
- the label and stability as summary;
- nothing committable, because there is no consolidated material.

The check (`FabricationRecord.AnAssemblyIsRecordedInTheFourPartsAndReadsBack`) uses the single bead of
`ACOUSTIC_ASSEMBLY.md` section 4: carried to its target, held, and released at once.

- **Steps:** four, with the operations O2, O1, O2 and field removal.
- **Energy:** the steps' energies sum to 0.94445 J, the run's control energy.
- **Feedstock:** the contrast factors are those of the radiation model.
- **Labels:** the structure is a temporary arrangement held by the field, and the consolidation is none
  modelled.
- **Files:** the record and its process state read back unchanged.

## 2. No consolidation mechanism without its model (RES-VMF-046)

`consolidationFor("none")` gives the record's consolidation:

> No consolidation is performed: no consolidation mechanism has a validated model in Resonant
> (photopolymer cure, sintering, binding, gelation, polymerization and drying are research-only,
> RES-FPM-011). The arrangement is not bonded.

Every named mechanism is refused: photopolymer cure, photopolymerization, thermal cure, sintering,
binding, binder, gelation, polymerization, crosslinking, drying, welding, ultrasonic welding,
electrodeposition and compaction are refused as research-only, and any other name as not modelled.

A record is refused, when built and when read, if it claims what has no model:

- a consolidation other than "none modelled";
- a structure labelled permanent, consolidated, bonded or a stable material;
- an arrangement that leaves its tolerance without the field, labelled as anything but a "temporary
  arrangement held by the field";
- a bonding, sintering, curing or consolidation step (O7 to O10);
- an operation outside the frame's;
- a step that names no model.

The check is `FabricationRecord.NoConsolidationMechanismWithoutItsModel`. It refuses each of these with
its message, for example "refused: the consolidation 'sintering' has no model; the record's
consolidation is "none modelled" (RES-FPM-011)".

## 3. The stability after the field is removed (RES-VMF-043)

The stability is **calculated, not asserted** (`coupling/FieldRemoval`). With the field off, the
particles move under the forces of the particle dynamics (`PARTICLE_DYNAMICS.md`): their buoyant
weight, the added mass, the drag (Stokes with Schiller and Naumann's finite-Reynolds correction) and the
contacts. The decay is computed in two ways:

- `arrangementDecay`: from an assembly run that continues with the field off (stage 5);
- `fieldRemovalDecay`: for an arrangement released where the field leaves it, with or without walls.

Reported:

- **the mode:** a fall in air, sedimentation in a liquid, a rise when lighter than the carrier, or
  neutrally buoyant;
- **when each particle leaves its tolerance** about its target, and when the arrangement does: when its
  first particle leaves;
- **the one-dimensional reference:** the same forces along gravity, from where and how fast the particle
  was when the field went off, over the distance to the edge of its tolerance. It is overdamped, at the
  terminal speed, when the dynamics are;
- **Stokes's settling speed** 2 (rho_p - rho_f) g a^2 / (9 mu), and the **terminal speed** at which the
  corrected drag balances the buoyant weight;
- **the shape's deviation** after the best rigid alignment when the arrangement leaves. Identical
  particles falling together keep their shape while they lose their place.

**Labels.** An arrangement that leaves is **temporary (held by the field)**. One that stays for the
computed time is "stable for the computed time after the field is off (not bonded: no consolidation is
modelled)". Such an arrangement rests on a support or another particle, or is neutrally buoyant, and
remains separate particles.

**Checks:**

| Case | Computed | Reference |
|---|---|---|
| four expanded polystyrene beads (1 mm) at the corners of a 4 mm square, at rest, in air, tolerance 0.5 mm | leaves after 10.816 ms (frames 0.027 ms apart), all four together; shape deviation 0; inertial | an independent one-dimensional integration with the same drag law: 10.789 ms; the library's reference 10.789 ms |
| the same beads resting on an acrylic floor | within the tolerance for the 20 ms computed; labelled stable for that time, not bonded | free, they would leave after 10.79 ms |
| four polystyrene spheres of 50 um radius in water, 0.5 mm apart, tolerance 10 um | leaves after 35.92 ms (frames 0.183 ms apart); overdamped | the tolerance over the terminal speed: 35.81 ms |

In air the terminal speed of the beads (0.321 m/s) is well below Stokes's (0.715 m/s): at that speed the
Reynolds number is not small. In water the spheres' terminal speed is 2.7926e-4 m/s against Stokes's
2.8283e-4 m/s, at a Reynolds number of 0.028. With inertia, the one-dimensional sedimentation lags the
overdamped one by 0.844 ms; the response time (m + m_a) / (6 pi mu a) is 0.859 ms.

The single bead of stage 5 leaves its tolerance 11.5 ms after the field is off, against the reference's
11.08 ms, with frames 0.5 ms apart.

**Not modelled** (stated in every record):

- hydrodynamic interaction between the particles: a cluster sediments faster than one particle, and
  hindered settling is slower;
- Brownian motion;
- convection and streaming in the carrier.

## 4. VMA-1

The VMA-1 study (`ACOUSTIC_ASSEMBLY.md` section 6) carries its fabrication record (`record`):

- **feedstock:** eight expanded polystyrene beads in air;
- **field program:** seven steps;
- **consolidation:** none modelled;
- **final structure:** the reconfigured cube, a temporary arrangement held by the field. Its stability
  is that of step 9: the cube leaves its tolerance at the first frame after the field is off (5 ms; the
  frames are 5 ms apart; the one-dimensional reference is 4.44 ms), its shape then deviating by
  0.039 mm after the best rigid alignment.

Step 10 of the study gives the consolidation from the record.

## 5. Limits

- **Consolidation.** No consolidation mechanism has a model. A structure is never called permanent, and
  no strength or function is claimed (RES-VMF-007).
- **Packing.** The packing fraction is not computed for an assembly: the particles are held apart, an
  open arrangement rather than a packing.
- **Size distribution.** Every particle of a run is the same, so the feedstock records one radius and
  states that there is no size distribution.
- **Evidence.** No value is measured. A prediction becomes evidence only through a laboratory
  measurement with an error budget (RES-FPM-013).
