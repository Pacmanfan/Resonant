# Wave optics in the optical engine

**Status:** current (REQ-CHAT-20261206-022). **Requirements:** `RES-WOPT-001..009`, `-014`
([wave_optics.md](../requirements/wave_optics.md)). **Decision:**
[ADR-000338](../decisions/ADR-000338-wave-optics-and-optical-engineering-for-lumaforge.md).

The optical engine (`src/core/optics`, [OPTICAL_ENGINE.md](OPTICAL_ENGINE.md)) traces rays. Its
wave optics computes the light as a complex field where diffraction and interference matter:
gratings, zone plates, beam splitters, holograms and microstructures. The two share the engine's
materials (`OpticalMaterialData`), spectra (`OpticalSpectrum`) and colour (`SpectralColour`); the
wave optics adds fields, a Fourier transform and the propagation between planes. It has no
competing tracer, material catalogue or source model.

| File | What it holds |
|---|---|
| `src/core/dsp/FourierTransform.{h,cpp}` | Fast Fourier transforms of any length, one and two dimensions |
| `src/core/optics/WaveField.{h,cpp}` | The sampled complex field, its grid and its model statement |
| `src/core/optics/WavePropagation.{h,cpp}` | Propagation between planes, the recommendation, the checks, the axial scan, the cross-section and the direction spectrum |
| `src/core/optics/WaveSources.{h,cpp}` | Plane waves, Gaussian beams, apertures and spectra as wavelengths |
| `src/core/optics/GratingOptics.{h,cpp}` | Linear and crossed gratings: directions and scalar efficiencies |
| `src/core/optics/ZonePlate.{h,cpp}` | Fresnel zone plates: zones, foci and transmitted field |

## Conventions

- **The field** `U(x, y)` is a scalar in √(W/m²): the irradiance is |U|² and the power
  Σ|U|² dx dy. A wave travelling along +z varies as e^{+ikz}; that factor is not stored.
- **The grid**: `nx × ny` samples at pitch `dx`, `dy`; sample `i` lies at
  `centreX + (i − nx/2) dx`. Row 0 is at the lowest y.
- **The medium**: the field carries its vacuum wavelength λ₀ and the refractive index n of the
  medium it travels in (λ = λ₀/n).
- **Units**: SI throughout (m, rad, W).
- **Model statement**: every result carries `WaveModelStatement` — the model ("scalar wave
  optics"), the method, its approximations and when it holds — and LumaForge shows it beside the
  result.

## The Fourier transform

`dsp::FftPlan(n)` transforms any length: mixed radix 4, 2, 3, 5 and 7, direct transforms of the
other primes up to 31, and Bluestein's chirp-z algorithm beyond (a power-of-two convolution).
`FftPlan2D(nx, ny)` transforms rows then columns over `compute::ThreadPool`; its result does not
depend on the number of threads. The forward transform is unnormalized; the inverse divides by
n. `fftShift`, `ifftShift` and `frequencyIndex` follow the usual convention (index 0 is the zero
frequency; the upper half holds the negative ones). No new dependency is used (ADR-000338
decision 2).

## Propagation

`propagate(field, request)` carries a field over a distance z with one of four methods, or the
one `recommendPropagation` chooses:

| Method | Kernel | Holds when | Output grid |
|---|---|---|---|
| Angular spectrum (band-limited) | H = exp(i 2π z √(1/λ² − fx² − fy²)), cut at f_lim = 1/(λ√((2Δf z)² + 1)) (Matsushima and Shimobaba 2009) | any angle the grid carries; exact in scalar theory | the input's |
| Fresnel transfer function | H = exp(ikz) exp(−iπλz(fx² + fy²)) | paraxial: the kernel's phase error π z λ³ f⁴ / 4 below π/2; dx ≥ λz/L | the input's |
| Fresnel single transform | one FFT of U·exp(ik r²/2z) | dx ≤ λz/L, paraxial placement within one output sample | pitch λz/(N dx) |
| Fraunhofer | the far field, one FFT | Fresnel number N_F = a²/(λz) ≤ 0.1 | pitch λz/(N dx) |

`lensFourierTransform(field, f)` gives the field in the back focal plane of an ideal thin lens
(pitch λf/(N dx)). `directionSpectrum(field)` gives the power travelling in each direction
(direction cosines α = λ fx, β = λ fy; exact for any angle; resolution λ/(N dx)).

`axialScan(field, zFrom, zTo, count)` gives the irradiance on the axis at many distances from one
transform, and `crossSection(...)` the irradiance in the plane y = 0 through a focal region. Both
sum the angular spectrum plane by plane, advance each component's phase from plane to plane by
one multiplication, and agree with `propagate` at every plane (the test
`WavePropagation.TheScansAgreeWithTheFullPropagationPlaneByPlane`: within 10⁻⁹ of the peak).

### The checks

Every propagation checks its own result and reports the numbers (`PropagationDiagnostics`):

| Check | Fails when |
|---|---|
| input sampling | more than 1 % of the input's power lies within 10 % of the Nyquist frequency |
| band limit | the angular spectrum's band limit removes more than 0.1 % of the power |
| wrap-around | more than 0.1 % of the power reaches the outer 5 % of the window (an axis whose field is periodic is exempt) |
| kernel sampling | the transfer function's chirp is undersampled |
| paraxial | the Fresnel kernel's phase error exceeds π/2, or the single transform misplaces light by more than a sample (informational for the lens transform) |
| far field | Fraunhofer is asked for with N_F > 0.1 |
| memory | the grid exceeds `maxSamples` (2²⁴ samples by default) |

A request that fails a check is **refused** with the reason and the change that fixes it (finer
sampling, more padding, another method). With `acceptUnreliable` it is computed and marked
unreliable; LumaForge shows the mark.

## Sources

| Source | Field |
|---|---|
| Plane wave | √I exp(ik(αx + βy)) |
| Gaussian beam | √(2P/π)/w(z) exp(−r²/w²) exp(i(k r²/2R − ψ)), waist w₀ at a stated distance, Gouy phase ψ; M² > 1 as the embedded Gaussian of the same divergence (stated) |
| Aperture | disc, rectangle or slit: a sample the edge crosses takes the fraction of its area inside as its amplitude |
| Spectrum | `spectralSamples(spectrum, n)`: a line spectrum's lines with their shares, a continuous one by n stratified quantiles of its power |

Broadband light is computed one wavelength at a time and summed in irradiance; partially
coherent and extended sources follow in REQ-CHAT-20261206-024 and -026.

## Gratings

A linear grating of period d deflects order m to

    n_out sin θ_m = n_in sin θ_i + m λ₀ / d        (reflection: n_out = n_in)

The scalar efficiencies come from the profile's Fourier coefficients: binary phase of duty
cycle D (η₀ = 1 − 4D(1 − D) sin²(φ/2), η_m = 4 sin²(φ/2) sin²(πmD)/(π²m²)), binary amplitude,
sinusoidal phase (J_m(φ/2)²), sinusoidal amplitude, blazed (sinc²(m − φ/2π)) and an N-level
staircase (sinc²(m/N) on the orders 1 + kN). A relief of depth h gives the phase
2π(n_s − n_e)h/λ₀ in transmission and 4π n_e h cos θ_i/λ₀ in reflection (`reliefPhase`,
`depthForPhase`). `orderEfficiencies` computes them for any periodic transmission by FFT;
`crossedGratingOrders` handles two grating vectors.

`scalarValidity(d, λ)` states how far the thin-element model holds: d/λ ≥ 5 comfortable, below 2
unreliable (the efficiencies may be wrong by tens of percent; the directions stay exact).

## Zone plates

Zone n ends at r_n² = nλf + (nλ/2)² (each zone adds half a wavelength to the path to the focus).
The binary amplitude, binary phase, multilevel and kinoform plates focus order m at f/m with
efficiencies 1/(m²π²) (amplitude, odd m, of the incident light), 4/(m²π²) (phase, odd m),
sinc²(m/N) (N levels, m = 1 + kN) and 1 (kinoform, m = 1). `zonePlateField` samples the plate's
transmission (each sample the mean over 4 × 4 points) and refuses a grid that cannot resolve its
outermost zone.

## Validation

Each method is tested against an independent analytical result (`tests/core`):

| Test | Reference | Tolerance |
|---|---|---|
| Gaussian beam (angular spectrum) | w(z) = w₀√(1 + (z/z_R)²), Gouy phase atan(z/z_R), power kept | 0.5 %, 0.01 rad, 10⁻⁹ |
| Gaussian beam far away (single transform chosen) | w(z) in the far field | 1 % |
| Fresnel transfer function against the angular spectrum at 10 mm | the same plane | 10⁻⁴ of the peak amplitude |
| A beam placed with its waist 200 mm away reaches it | w₀ and a flat wavefront at the waist | 1 %, 0.02 rad |
| Circular aperture in a lens's focal plane | the Airy pattern (2J₁(v)/v)² over 40 samples | 0.01 of the peak |
| Slit, Fresnel region | Fresnel integrals | 0.01 of the peak |
| Rectangle, far field | sinc zeros at λz/a; Fraunhofer chosen | one sample |
| Undersampled input; Fresnel transfer function too far | refused, or marked unreliable | — |
| The axial scan and the cross-section against full propagation | the same planes | 10⁻⁹ of the peak |
| A focused Gaussian beam's waist | f / (1 + (f/z_R)²) | 1 % |
| Gratings: directions, efficiencies of every profile, relief depth both ways | the grating equation; Bessel, sinc and duty-cycle formulas; the FFT of the profile | 10⁻¹²; 10⁻⁵ against the FFT |
| Lit binary grating through a lens | orders at λf/d, 40.5 % each, zero order < 0.5 % | one sample, 1 % |
| Zone plates of four kinds | the axial maximum at f | 1 % |
| FFT of every length 1..130 and up to 1024 (primes and Bluestein lengths) | direct DFT, round trip | 10⁻¹² |
| Plane wave, apertures, spectra | direction, irradiance, area less the sampled rim, shares | one cell, 10⁻⁹, 0.1 % |

The Demo Studio's demonstrations add end-to-end checks (`docs/lumaforge/DEMO_STUDIO.md`).

## Limitations

- **Scalar** fields: one polarization component, or unpolarized light whose components
  propagate alike. Vector effects (polarization-dependent efficiencies, near fields of
  sub-wavelength structures) are not modelled; the electromagnetic solvers of
  `src/core/electromagnetics` hold rigorous methods for small domains.
- **Thin elements**: a structure acts as a transmission in one plane. Deep or steep relief,
  shadowing and multiple scattering inside it are not modelled; `scalarValidity` says when this
  matters.
- **Sampling**: hard-edged structures are not band-limited; the checks state how much power the
  grid cannot carry, and the result is refused or marked when it is too much.
- **Memory**: a grid holds at most 2²⁴ samples by default (256 MB a buffer).
