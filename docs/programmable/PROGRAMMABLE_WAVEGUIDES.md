# Programmable Waveguides and Reconfigurable Metamaterials

**Requirements:** `docs/requirements/programmable_structures.md` RES-PGM-027..030
**Decision:** ADR-000258
**Code:** `src/core/acoustics/DuctNetwork.h`, `src/core/coupling/ProgrammableWaves.h`, `src/core/programmable/ProgrammableStructure.h` (joint-driven parameters)
**Tests:** `tests/core/test_duct_network.cpp`, `tests/core/test_programmable_waves.cpp`
**Status:** current (stage 5 of Prompt 35)

## The plane-wave network (acoustic domain)

Time convention exp(+j omega t), peak amplitudes (`acoustics/Conventions.h`).

| Element | Model |
|---|---|
| duct (L, S) | nodal admittance of its transfer matrix: 1/(j Z sin kL) [cos kL, -1; -1, cos kL], Z = rho omega / (k S) |
| wall losses | k = omega / c + (1 - j) alpha, alpha = sqrt(omega nu / 2)(1 + (gamma - 1)/sqrt(Pr)) / (a c) (Kirchhoff, wide tube) |
| junction | common pressure, volume velocities summing to zero; the junction's own acoustic mass neglected |
| side resonator | the lumped Helmholtz impedance (`manipulators/Helmholtz`), flanged mouth, inner correction, viscous loss, no free-field radiation |
| aperture (A, t) in a duct of area S_d | series orifice: R + j omega rho (t + 2 x 0.8488 a_o psi) / A, a_o = sqrt(A / pi), psi = 1 - 1.47 xi + 0.47 xi^3 with xi = sqrt(A / S_d) (Ingard's interaction factor, the form used for perforates: the end corrections vanish as the orifice opens to the duct's whole area), R the viscous resistance of the effective length; closed at A = 0; never wider than the duct |
| termination | rigid; anechoic S / (rho c); open (unflanged) (rho c / S)((ka)^2 / 4 + 0.6133 j ka); a stated impedance |
| source | Norton equivalent of a semi-infinite input duct with incident wave p_i: 2 p_i S / (rho c), admittance S / (rho c) |

Validity: below the first cross mode of every duct, 1.8412 c / (2 pi a)
(circular) or c / (2 w) (rectangular, largest side w); results at higher
frequencies carry a warning.

Power: incident and reflected |p|^2 S / (2 rho c) at the source; transmitted
into anechoic, open and stated terminations; absorbed Re(Z) |U|^2 / 2 by
resonators and apertures; wall losses as the net power through each duct's
ends. The residual (delivered - outgoing) is rounding.

References in the tests: area step, closed quarter-wave side branch, an
equal two-way split (1/9 reflected, 4/9 each way), a single shunt resonator,
five cells against the independent `resonatorDuctTransmission`, a series
orifice, exp(-2 alpha L).

## A configuration's waveguide

| Component | In the network |
|---|---|
| `channel` | a duct: length and cross-section from `length`, `area` or the shape (cylinder pi r^2; box 4 hy hz with loss radius 2 S / P and width 2 max(hy, hz)) |
| coincident channel ends | one junction |
| `aperture` at a junction | a series orifice between the channels on its -x and +x sides: `openArea` (m^2), `thickness` (m); stowed: removed, the sides joined |
| `resonator` at a junction | a side resonator: `neckRadius`, `neckLength`, `cavityRadius`, `cavityLength`; stowed: sealed by its cover |
| ports (analysis settings) | `source` (incident amplitude), `anechoic`, `open`, `rigid`; other free ends are rigid and listed |

Joint-driven parameters: a parameter states `joint` and `gain`; its value in a
state is `value + gain * q(joint)`, a linear law stated with it. A gate plate
sliding across a rectangular channel of width w closes it as S - w q; a
telescoping neck grows as L + q. The joint's mechanism is the parameter
change's mechanism in comparisons (category `parameter`).

## Comparison

`compareWaveResponses` evaluates several configurations on the same ports and
frequencies: each response (transmission per port, reflection, absorption,
residual), the band-averaged transmission and reflection, and the dominant
port (the one receiving more than half of the incident power in the band; none
otherwise).

## Unit cells

`cellDispersion` takes a resonator, the channel whose cross-section the cell
has and the spacing, in a configuration: the Bloch wavenumber of the
transfer-matrix cell (`manipulators/ResonatorDuct`) and its gaps, labelled an
infinite periodic approximation. With viscous loss the attenuated band
surrounds the resonance (it starts a little below f0). A sealed resonator
leaves a plain duct (q = k, no gap). The finite structure's network checks
the prediction.

## Limitations

* Plane waves only: below the first cross mode, no higher-order modes, no
  evanescent near fields at junctions, no junction mass.
* Linear acoustics: no orifice jet losses at high amplitude.
* An aperture is a circular orifice centred in a circular duct of the same
  areas: a gate plate's partly covered square channel is mapped to it by area
  (its shape and its off-centre position are not modelled).
* Aperture laws are the stated linear laws; a circular channel's segment
  area is not linear in a gate's travel.
* Frequency domain per configuration: no time-dependent wave field during a
  transition.
* The full-wave FDTD solver is not run on these waveguides here; the finite
  structure is the plane-wave network.
