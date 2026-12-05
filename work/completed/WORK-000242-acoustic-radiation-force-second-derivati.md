# WORK-000242: Acoustic radiation force: second derivatives of the free-field transfer and the Gor'kov force on small spheres with validity checks (Prompt 40 stage 4a)

**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-11-30-acoustic-radiation-force-promp-req-chat-20261130-013.md
**Requirements:** RES-VMF-030, RES-VMF-031, RES-VMF-032, RES-VMF-033
**Test-Run:** 20261204T232820-1134821
**Decision:** ADR-000293
**Evidence:** VER-000249

## Scope

Prompt 40 stage 4a. Two parts:
- The acoustics domain gains second derivatives of the free-field transfer
  (exact for omnidirectional sources) and plane-wave superpositions.
- A coupling adapter computes Gor'kov's potential, force and trap stiffness on
  small spheres with their contrast factors. It evaluates its validity (k a,
  the viscous boundary layer against the radius, travelling-wave dominance,
  sphericity, exact second derivatives) and refuses configurations outside it.
  References: the one-dimensional standing-wave closed form and the trap
  stiffness.

## Implementation

- `src/core/acoustics/Propagation.h/.cpp`: `TransferDerivatives`;
  `PropagationModel::derivatives()` (none by default);
  `FreeFieldModel::derivatives()` in closed form (Laplacian = gamma^2 G). A
  directional source is held at its directivity value and flagged not exact.
- `src/core/acoustics/FieldEvaluator.h/.cpp`: `FieldDerivatives`,
  `FieldEvaluator::derivatives()` summing the sources (near-source points
  flagged), `velocityFromGradient()`.
- `src/core/acoustics/PlaneWaveField.h/.cpp` (new): `PlaneWaveEvaluator` with
  exact derivatives; `standingPlaneWave()`.
- `src/core/coupling/AcousticRadiationForce.h/.cpp` (new): carrier fluids
  (air with Sutherland's viscosity, water), nominal particles (EPS bead,
  polystyrene, fused silica, stated as illustrative), contrast factors,
  `RadiationForceModel`. The model gives the validity values with each check
  and its limit, `accepts()`, `checkRegion()`, the travelling-wave check, the
  potential, the force, the stiffness (central differences of the exact force,
  stated step) and King's scattering estimate (reported, never added).
- `tests/core/test_reference_results.cpp`: the reference
  `coupling.acoustic-radiation-force` is registered (closed form).
- Documentation:
  - requirements RES-VMF-030..033 (`docs/requirements/matter_fabricator.md`)
    and their row in `docs/requirements/requirements.txt`;
  - `docs/physics/ACOUSTIC_RADIATION_FORCE.md` (new);
  - `docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md` (section 4.4 status,
    the capability table);
  - `docs/verification/REFERENCE_RESULTS.md`;
  - `docs/physics/FORCE_AND_MOMENTUM.md`;
  - `docs/materials/FIELD_MATERIAL_INTERACTIONS.md` (A1);
  - `docs/architecture/FIELD_PROGRAMMABLE_MATTER_ARCHITECTURE.md`;
  - `IMPLEMENTATION_STATUS.md`;
  - `docs/README.md`.

## Tests

`tests/core/test_radiation_force.cpp` (new):
- `FieldDerivatives.TheSecondDerivativesOfAMonopoleAreTheClosedFormAndSatisfyHelmholtz`
- `FieldDerivatives.ASuperpositionMatchesFiniteDifferencesAndDirectionalSourcesAreNotExact`
- `FieldDerivatives.TwoCounterPropagatingPlaneWavesAreTheStandingWave`
- `RadiationForce.ContrastFactorsFollowTheirDefinitionsAndThePublishedValues`
- `RadiationForce.TheOneDimensionalStandingWaveMatchesTheClosedForm`
  (registered reference)
- `RadiationForce.TheTrapStiffnessIsEightPiACubedPhiKSquaredEac`
- `RadiationForce.TwoDistantOpposedMonopolesGiveTheStandingWaveForce`
- `RadiationForce.ConfigurationsOutsideTheValidityAreRefusedWithTheReason`
- `RadiationForce.ATravellingWaveIsRefusedAndItsForceEstimateIsKingsResult`

All 9 cases and `ReferenceResults.*` passed in the track's build of
2026-12-04. The t2 of the tree merged with master is linked below.

## Regression impact and documentation

The acoustics additions are additive: `transfer()`, `sample()` and the
velocity are unchanged, and the new virtuals default to "not offered". No
existing model's results change. The reference registry gains one entry. The
documentation is listed above.

## Limitations

- No viscous or thermal boundary-layer corrections (refused instead).
- No large or non-spherical particles.
- No acoustic streaming or secondary forces.
- No image sources of a rigid wall and no trap finding (stage 4b and later).
- The force in a full-wave (FDTD) field is not computed.

## Traceability

REQ-CHAT-20261130-013 -> RES-VMF-030, RES-VMF-031, RES-VMF-032, RES-VMF-033 -> WORK-000242 -> evidence (pending)

## Transitions

- 2026-12-04T17:34:50.876496+00:00 created in active by agent-dev-20261204122642-76a903
- 2026-12-05T04:42:43.309960+00:00 active -> completed by agent-dev-20261204122642-76a903
