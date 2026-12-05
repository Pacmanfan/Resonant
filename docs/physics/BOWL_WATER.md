# Water in the singing bowl

**Status:** current (REQ-CHAT-20261130-012, Prompt 40 stage 3b, RES-VMF-025..029, ADR-000293).
Code: `src/core/coupling/BowlWater.h`, on the bowl's wall (`SINGING_BOWL.md`). Tests:
`tests/core/test_bowl_water.cpp`. Every number below is printed by those tests.

This is a **Level 2 reduced-order model**, linear and labelled so. It is not a fluid-dynamics
solution: Resonant has no fluid domain
(`../architecture/MATTER_FABRICATOR_ARCHITECTURE.md` sections 2 and 4.3). The computed wall drives
the water, and the model gives:
- the waves on its surface;
- the water's added mass and the drop in the singing frequency;
- the water's share of the energy;
- the drive above which the model itself predicts nonlinear behaviour.

**Droplet ejection, wave breaking and surface fracture are Level 3: not calculated.** No droplet,
jet or splash is computed or drawn.

## The literature, checked before use

| Source | What is used | How it is checked here |
|---|---|---|
| Terwagne and Bush, "Tibetan singing bowls", Nonlinearity 24 (2011) R51 (arXiv 1106.6348, read in full) | the forcing parameter Gamma = X omega^2 / g at the liquid level; edge-induced Faraday waves at half the forcing frequency; their Mathieu model (eqs. 8 to 13, from Benjamin and Ursell, with Kumar and Tuckerman's phenomenological damping); the measured onset in water-filled bowls Gamma_F = 3.5e-4 f^(5/3); French's added-mass relation (eq. 4, alpha ~ 1.25) | the model's onset compared with the measured fit; French's relation reported beside the computed drop |
| Lamb, *Hydrodynamics*, sections 228, 267, 349, 351 | the dispersion relation; the viscous damping of a clean surface (2 nu k^2) and of an inextensible one (k sqrt(nu omega) / (2 sqrt 2)) | the exact linearized Navier-Stokes relation solved in the model, its limits checked at a small viscosity |
| Benjamin and Ursell, Proc. R. Soc. A 225 (1954) | the Mathieu equation of a parametrically forced surface mode | the damped threshold checked by Floquet integration |
| Havelock (1929), the piston wavemaker | the progressive wave's amplitude per unit piston displacement, 2 (cosh 2kh - 1) / (sinh 2kh + 2kh) | the projection on the progressive mode computed numerically |

Two facts were found in that reading, and the model is built on them:
- **The damping in the model is the exact root.** At the bowl's wavelengths the next term of Lamb's
  expansion is about 5 %: for a clean surface the exact root is 2 nu k^2 (1 - sqrt(nu k^2 / (2
  omega))).
- **The measured onset corresponds to an inextensible surface.** With a clean surface's damping,
  Benjamin and Ursell's threshold is about 2.9 times lower than Terwagne and Bush's measurements.
  With an inextensible surface's damping it agrees within 7 %. This is the classical effect of a
  contaminated surface (Miles 1967), so the default surface is inextensible, and a clean surface's
  onset is reported as the lower bound.

Terwagne and Bush do not state the units of their fit. Taking f in Hz gives 2.2 at 188 Hz, inside
the onset range of 1.8 to 2.8 in their figure 7, so f in Hz is assumed.

## 1. Waves and their damping

omega^2 = (g k + sigma k^3 / rho) tanh(k h). For water (rho 1000 kg/m^3, sigma 0.072 N/m), the
minimum phase speed is 0.2306 m/s at a wavelength of 17.02 mm, which matches the closed form
(4 g sigma / rho)^(1/4) at k = sqrt(rho g / sigma). The deep, shallow and capillary limits and the
group velocities (1/2 and 3/2 of the phase speed) hold.

The damping beta is the root of the exact linear viscous relation of a deep free surface:
- for a clean surface, (s + 2 nu k^2)^2 + omega0^2 = 4 nu^2 k^3 m;
- for an inextensible surface, s^2 + omega0^2 (1 - k / m) = 0;
- in both, m = sqrt(k^2 + s / nu).

Water, nu = 1e-6 m^2/s:

| k (1/m), frequency | clean beta (1/s) | 2 nu k^2 | inextensible beta (1/s) | Lamb's limit |
|---|---|---|---|---|
| 1700, 96.9 Hz | 5.498 | 5.780 | 15.548 | 14.828 |
| 2600, 180.8 Hz | 12.780 | 13.520 | 32.670 | 30.985 |
| 3700, 305.4 Hz | 25.739 | 27.380 | 60.718 | 57.308 |

At a hundredth of water's viscosity both roots are within 1 % of their limits. At water's viscosity
the clean root is within 0.5 % of the limit with its next term.

## 2. The added mass and the frequency drop

The potential flow of the water fills the bowl's own section below the waterline:
- **domain:** the inner surface from the bottom's centre to the waterline, closed by the free
  surface;
- **forcing:** the computed normal motion of the wall in each singing mode, its n-th harmonic
  around the axis;
- **free surface:** held at zero potential, because the singing frequency is far above the
  sloshing frequencies;
- **mesh:** bilinear elements in a fan from the centre of the free surface.

The kinetic energy gives the added modal mass mu over the dry mode's, and the wet frequency is
f_dry / sqrt(1 + mu). This is one mode at a time: the water does not change the mode's shape.

**Reference.** The analytic flow in a cylindrical container of radius 80 mm and depth 50 mm, with a
rigid bottom and the free surface at zero potential (a series in I_n(kappa r) cos(kappa z)):

| Wall velocity | n = 2 | n = 3 |
|---|---|---|
| z / h | -0.150 % | -0.177 % |
| (z / h)^2 | -0.278 % | -0.319 % |

Each further metre of depth adds 10.05306 kg/m, against the two-dimensional interior limit
rho pi R^2 / n = 10.05310 kg/m.

**The reference bowl** (`SingingBowl::reference()` on a 12 x 32 mesh, whose frequencies are 1.3 to
2.3 % above the default mesh's: its long elements on the curved wall are too stiff, and its results
carry the warning, an estimated 1.6 %; RES-MECH-025), water as Terwagne and Bush state it:

| Fill | Water | Waterline radius | (2, 0) | mu | French | (3, 0) | (4, 0) |
|---|---|---|---|---|---|---|---|
| 20 mm | 0.198 kg | 69.2 mm | 350.3 -> 349.7 Hz | 0.0033 | 0.0029 | 931.6 -> 931.4 Hz | 1708.1 -> 1708.1 Hz |
| 40 mm | 0.568 kg | 82.4 mm | 350.3 -> 344.6 Hz | 0.0335 | 0.0470 | 931.6 -> 925.9 Hz | 1708.1 -> 1703.7 Hz |
| 60 mm | 1.033 kg | 88.6 mm | 350.3 -> 327.0 Hz | 0.1474 | 0.2381 | 931.6 -> 892.1 Hz | 1708.1 -> 1657.3 Hz |

More water gives a lower note. French's relation, (f0 / fH)^2 - 1 = (alpha / 5) (rho_l R / (rho_s
a)) (H / H0)^4 with alpha ~ 1.25, is a cylinder's estimate with an empirical constant. It gives the
same order as the computed drop. It overstates the drop at the deeper fills of this bowl, whose
lower wall moves little in the singing mode.

## 3. The direct waves and the water's share of the energy

**The waves.** The wall at the waterline makes waves at the singing frequency:
- the wall is idealized as a vertical piston, uniform over the waves' depth;
- the amplitude is Havelock's T X, with T = 2 in deep water and k h in shallow water; this is
  checked against the numerical projection on the progressive mode;
- the waves cross an idealized cylindrical container of the waterline's radius:
  eta(r) = T X (k / k~) J_n(k~ r) / J_n'(k~ R_w);
- k~ = k + i beta / c_g carries the viscous decay (Gaster's relation);
- J_n of complex argument comes from Miller's recurrence for |z| <= 25 and Hankel's expansion
  beyond it, checked against the library, the power series and the recurrence;
- the contact line is free.

**The water's losses.** The power the waves dissipate equals the flux the wall sends into them,
within 10 % (the reflections). The wall's Stokes boundary layer dissipates (rho / 2) |u_slip|^2
sqrt(nu omega / 2) per unit area. The slip is the wall sliding past the potential flow, both from
the computed mode.

**The boundary layer's accuracy.** On a cylinder whose wall is still at the waterline, the fan mesh
reproduces the analytic slip within 0.15 %. Where the wall moves at the waterline, the slip is
singular at the contact line, and the mesh catches it within 5.4 %. That is the uncertainty of the
boundary layer's share.

At 40 mm of water, the direct waves at 344.6 Hz have:
- a wavelength of 1.566 mm (capillary);
- a damping of 70.01 /s and a decay length of 11.5 mm;
- k h = 160 (deep water).

The singing mode's ledger at a rim amplitude of 5 µm:

| | Power |
|---|---|
| the wall's damping (loss factor 0.001) | 5.223e-5 W |
| the direct waves | 1.927e-6 W |
| the wall's boundary layer | 8.875e-7 W |
| the input that sustains them | their sum |

The water's loss factor on the singing mode is 0.00005, a twentieth of the wall's. The water is
one-way: its losses are reported, not fed back into the wall's response, and the waves' pressure on
the wall and the coupling of modes through the water are not modelled.

## 4. The onset of nonlinear behaviour

The model applies two criteria of its own, each expressed as a rim amplitude:

- **Steepness:** the direct waves' largest k |eta| against a stated limit (default k A = 0.3).
- **Faraday:** the parametric instability of waves at half the singing frequency, forced at the
  waterline.
  - Benjamin and Ursell's equation, with the waves' damping beta_F:
    a'' + 2 beta_F a' + omega_F^2 (1 - 2 gamma cos 2 omega_F t) a = 0.
  - gamma = Gamma / (2 (1 + 1/Bo)), with 1/Bo = sigma k^2 / (rho g).
  - The threshold is Gamma_F = 4 beta_F (1 + 1/Bo) / omega_F.
  - The first-order threshold 2 beta / omega agrees with Floquet integration within 0.001 %,
    0.010 % and 0.097 % at beta / omega = 0.005, 0.022 and 0.067.

**Against Terwagne and Bush's measured onset in water-filled bowls:**

| Forcing | Clean | Inextensible | Measured fit | Inextensible against the fit |
|---|---|---|---|---|
| 144 Hz | 0.487 | 1.451 | 1.385 | +4.8 % |
| 188 Hz | 0.763 | 2.169 | 2.159 | +0.5 % |
| 300 Hz | 1.668 | 4.391 | 4.705 | -6.7 % |

**For the reference bowl at 40 mm**, the Faraday waves are at 172.3 Hz with a wavelength of
2.497 mm. That wavelength is within 2 % of Terwagne and Bush's capillary estimate (their eq. 11).
- Gamma_F is 5.412 for an inextensible surface (2.101 for a clean one); the measured fit at this
  frequency is 5.928.
- The Faraday onset comes first, at a rim amplitude of 28.5 µm.
- The steepness limit would be reached at 94.0 µm.

At the 5 µm drive, Gamma at the waterline is 0.950, and the result reads "linear: the direct waves
at the singing frequency carry the energy the water takes". Above either onset it reads "the model
predicts nonlinear behaviour above this drive". It names which criterion was crossed, and states
that the waves' amplitude, breaking and droplets beyond it are not calculated.

## Limits

- The model is linear. The water is an inviscid potential flow with viscous corrections from
  boundary layers and from the surface's exact linear damping. There is no nonlinear free surface,
  breaking, droplets or streaming.
- The container is idealized in two places:
  - the direct waves cross a cylinder of the waterline's radius;
  - the wall at the waterline is a vertical piston, although this bowl's wall leans there.
- The added mass is computed one mode at a time, with the mode shape fixed and the free surface at
  zero potential.
- The surface condition (inextensible or clean) is the user's statement. Real surfaces lie between
  the two, and so do the reported onsets.
- The contact line is free; its pinning and hysteresis are not modelled.
- The comparison with Terwagne and Bush is with their fit over several bowls, not with a
  measurement of this illustrative bowl.
