# The Acoustic Radiation Force on Small Spheres

**Status:** current (REQ-CHAT-20261130-013, Prompt 40 stage 4a; RES-VMF-030..033;
ADR-000293). Level 2, reduced order. The architecture is in
`docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md` section 4.4.

## What is computed

- **The field's second derivatives** (`src/core/acoustics`, RES-VMF-030).
  - `FreeFieldModel::derivatives()` gives the transfer of a point source
    with its gradient and its matrix of second derivatives in closed form.
    With g(r) = exp(-gamma r) / r and gamma = alpha + j k:

    grad G = g' n,   d2G/dx_i dx_j = g'' n_i n_j + (g' / r) (delta_ij - n_i n_j),

    where g' = -(gamma + 1/r) g and g'' = ((gamma + 1/r)^2 + 1/r^2) g, so the
    Laplacian is gamma^2 G (the Helmholtz equation).
  - This is exact for an omnidirectional source. For a directional source,
    the directivity's angular derivatives are not included, and the result
    says it is not exact.
  - `FieldEvaluator::derivatives()` sums the sources. Inside a source's
    near-source limit, no derivatives are given and the sample is flagged.
  - `PlaneWaveEvaluator` is a superposition of plane waves with exact
    derivatives. `standingPlaneWave()` builds P0 cos(k s) from two
    counter-propagating waves of amplitude P0 / 2.
- **Gor'kov's potential and force** (`src/core/coupling/AcousticRadiationForce`,
  RES-VMF-031). Take a sphere of radius a, density rho_p and compressibility
  kappa_p in a carrier fluid (the acoustic medium with its viscosity), where
  kappa_0 = 1 / (rho_0 c_0^2). Then:

  U = V_p (f1 kappa_0 <p^2> / 2 - 3 f2 rho_0 <|v|^2> / 4),   F = -grad U,
  f1 = 1 - kappa_p / kappa_0,   f2 = 2 (rho_p - rho_0) / (2 rho_p + rho_0),   Phi = f1 / 3 + f2 / 2.

  - With peak phasors, <p^2> = |P|^2 / 2 and <|v|^2> = |V|^2 / 2, where
    V = -grad P / (j omega rho_0).
  - The force uses grad |P|^2 = 2 Re(conj(P) grad P) and
    grad |V|^2 = 2 Re(H conj(grad P)) / (omega rho_0)^2.
  - The trap stiffness is the Hessian of U, by central differences of the
    exact force. The step is one 2000th of the wavelength, which gives a
    relative error of about (2 k h)^2 / 6.
  - Where particles collect follows from U and is never assumed.
- **The neglected scattering force**, reported, never added. A small sphere
  in a travelling plane wave of intensity I feels pi a^2 Y I / c_0, with
  Y = (4/9) (k a)^4 (f1^2 + f1 f2 + 3/4 f2^2) (King 1934 for a rigid sphere).
  Each sample reports this estimate along the local active intensity.

## Validity (RES-VMF-032)

Every configuration is evaluated. Anything outside the validity is refused
with the reason and the value:

| Check | Limit (stated, `RadiationForceLimits`) | Why |
|---|---|---|
| k a | at most 0.4 | the small-particle expansion of Gor'kov's potential |
| viscous boundary layer delta = sqrt(2 nu / omega) | at most 0.1 a | outside it the viscous correction is required; it is not implemented |
| sphericity | aspect ratio within 5 % of 1 | the contrast factors are those of a sphere |
| the field | exact second derivatives (omnidirectional sources, plane waves), the model's frequency and medium | an approximate Hessian would give an approximate force without saying so |
| travelling-wave dominance, over a region | largest scattering estimate at most 0.1 of the largest gradient force | the scattering force is not part of U |

## Nominal particles and fluids

These are stated and illustrative, not a measured batch. The carriers are air
(`airCarrier`, Sutherland's viscosity at the given temperature) and water
(`waterCarrier`, 1.002 mPa s at 20 degC). The particles are:

- an expanded polystyrene bead: 25 kg/m^3, a closed-cell foam with E = 5 MPa,
  nu = 0.1;
- polystyrene: 1050 kg/m^3, c_l = 2350 m/s, nu = 0.35;
- fused silica: 2200 kg/m^3, E = 73 GPa, nu = 0.17.

A solid's compressibility is 1/K = 3 (1 - 2 nu) / E.

## References and tests (RES-VMF-033)

| Reference | Test |
|---|---|
| One-dimensional standing wave p = P0 cos(k z) cos(omega t): U = V_p E_ac (f1 cos^2 kz - 3/2 f2 sin^2 kz), F_z = 4 pi a^3 Phi k E_ac sin(2 k z), E_ac = P0^2 / (4 rho_0 c_0^2) | `RadiationForce.TheOneDimensionalStandingWaveMatchesTheClosedForm` (registered: `coupling.acoustic-radiation-force`, RES-REL-006) |
| Trap stiffness 8 pi a^3 \|Phi\| k^2 E_ac at the trap | `RadiationForce.TheTrapStiffnessIsEightPiACubedPhiKSquaredEac` |
| The same force from two distant opposed point sources (the free-field second derivatives) | `RadiationForce.TwoDistantOpposedMonopolesGiveTheStandingWaveForce` |
| Contrast factors from their definitions and published values | `RadiationForce.ContrastFactorsFollowTheirDefinitionsAndThePublishedValues` |
| Second derivatives of a monopole: the closed form, the Helmholtz equation, finite differences of a superposition | `FieldDerivatives.*` |
| Refusals outside the validity; King's estimate in a travelling wave | `RadiationForce.ConfigurationsOutsideTheValidityAreRefusedWithTheReason`, `RadiationForce.ATravellingWaveIsRefusedAndItsForceEstimateIsKingsResult` |

## Not computed

- viscous and thermal boundary-layer corrections;
- particles that are not small (partial-wave or full-wave scattering);
- non-spherical particles;
- acoustic streaming;
- secondary (Bjerknes) forces between particles;
- the field shifted by the particles.

Particle trajectories under this force are stage 4b (REQ-CHAT-20261130-014, `PARTICLE_DYNAMICS.md`).
