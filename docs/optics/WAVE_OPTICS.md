# Wave optics in the optical engine

**Status:** current (REQ-CHAT-20261206-022, diffractive structures REQ-CHAT-20261206-023, vortices and
inverse design REQ-CHAT-20261206-024, holograms REQ-CHAT-20261206-025, several conditions, broadband
and partially coherent light, structural colour and hybrid optics REQ-CHAT-20261206-026).
**Requirements:** `RES-WOPT-001..014`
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
| `src/core/optics/WaveSources.{h,cpp}` | Plane waves, Gaussian and Laguerre-Gaussian beams, apertures and spectra as wavelengths |
| `src/core/optics/WaveFieldAnalysis.{h,cpp}` | Measurements on a computed field: phase winding, radial profile, azimuthal (spiral) spectrum, centroid |
| `src/core/optics/WaveDesign.{h,cpp}` | Inverse design of a phase-only element: the problem, the built-in target shapes, the algorithms, the projection onto levels and the independent validation |
| `src/core/optics/Hologram.{h,cpp}` | Computer-generated holograms: a picture as a target, the phase, complex and amplitude encodings, the algorithms' list, the independent reconstruction under other conditions and the sensitivities |
| `src/core/optics/WaveConditions.{h,cpp}` | One phase element designed for several conditions (angles, wavelengths, planes), each propagated independently and compared with a lone design |
| `src/core/optics/BroadbandWave.{h,cpp}` | Broadband and extended sources as mutually incoherent plane waves; their coherence length and width; the incoherent sum |
| `src/core/optics/StructuralColour.{h,cpp}` | The colour of a grating or a thin film from its spectral response under a broadband light, and of the matched pigment |
| `src/core/optics/HybridOptics.{h,cpp}` | The hybrid coordinator: a grating's orders as the engine's sources for its tracer, and a coherent beam through an element and thin lenses as a field and as rays |
| `src/core/optics/GratingOptics.{h,cpp}` | Linear and crossed gratings: directions and scalar efficiencies |
| `src/core/optics/ZonePlate.{h,cpp}` | Fresnel zone plates: zones, foci and transmitted field |
| `src/core/optics/DiffractiveStructure.{h,cpp}` | Diffractive structures: fourteen parameterized primitives and their composition, sampled as a thin element's transmission, quantized, converted to relief heights |
| `src/core/fabrication/MicroRelief.{h,cpp}` | A relief as a height grid with its levels, and its inspection (narrowest feature and gap, slope, steps) |
| `src/core/fabrication/ReliefExport.{h,cpp}` | The relief written as a 16-bit height-map PNG with its scale, a CSV, level masks or a solid |
| `src/core/fabrication/ProcessFeasibility.{h,cpp}` | Process profiles (generic family templates), the feasibility checks and classification, and the relief as a process would make it |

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
| Laguerre-Gaussian beam LG_p^l | √P √(2 p!/(π (p+\|l\|)!))/w (√2 r/w)^\|l\| L_p^\|l\|(2r²/w²) exp(−r²/w²) exp(i(lθ + k r²/2R − (2p+\|l\|+1)ψ)) (Siegman ch. 16; Allen et al. 1992): a vortex of charge l with p + 1 rings, its brightest ring for p = 0 at w√(\|l\|/2); p ≤ 20, \|l\| ≤ 50 |
| Aperture | disc, rectangle or slit: a sample the edge crosses takes the fraction of its area inside as its amplitude |
| Spectrum | `spectralSamples(spectrum, n)`: a line spectrum's lines with their shares, a continuous one by n stratified quantiles of its power |

Broadband light is computed one wavelength at a time and summed in irradiance; partially
coherent and extended sources are sums of mutually incoherent plane waves ("Broadband and
partially coherent light" below).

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

## Diffractive structures

`DiffractiveStructure` is a tree of parameterized primitives (RES-WOPT-006). Each evaluates, at a
point, the design phase (or amplitude), the transmission and the local period and orientation
(`evaluateStructure`):

| Primitive | Parameters |
|---|---|
| `linear-grating`, `radial-grating`, `concentric-grating` | period (or spokes), orientation, centre, profile (`binary`, `sinusoidal`, `blazed`, `multilevel`), duty cycle, phase depth, levels |
| `crossed-grating`, `periodic-2d` | two grating vectors; the product of two profiles, or one cell profile on the lattice |
| `variable-period-grating`, `variable-orientation-grating` | a chirp (the spatial frequency 1/d + chirp · s) or a bend of the fringes |
| `blazed-grating` | period, orientation, phase depth (2π: all the light in the first order at the design wavelength) |
| `binary-relief`, `multilevel-relief`, `continuous-relief` | one child structure's phase quantized to 2 or L levels, or kept continuous |
| `zone-plate` | the engine's `ZonePlateDesign` (binary amplitude, binary phase, multilevel, kinoform) |
| `phase-map` | a sampled phase with its pitch (from a design) |
| `composite` | children combined as a product (phases add) or by regions |

Every primitive has a region (all, a disc or a rectangle), and a design wavelength at which its
phase is given. `sampleStructure` samples the transmission on a `WaveGrid` (each sample the mean
over k × k points when asked), refuses a grid that leaves more than 1 % of the structure with
fewer than two samples a local period, and applies the phase scale of another wavelength or
material (`reliefPhaseScale`: the optical path of the same relief). `structurePeriods` reports
the finest and coarsest local period over an area, `structureValidity` the thin-element validity
at that period. `quantizePhase` rounds a phase to L levels; `quantizationEfficiency(L)` is
sinc²(1/L). `structureHeights` turns the design phase into heights by the phase-to-depth
conversion of the gratings above, in transmission or reflection. Every primitive round-trips
through JSON (`toJson`, `structureFromJson`). A computer-generated hologram is a `phase-map`; a
complex or an amplitude hologram adds the cells' transmission amplitude (`amplitudeMap`, in
[0, 1]; JSON `phaseMap.amplitude`). Such a structure is a modulator or a mask: `structureHeights`
refuses it as a relief.

A **spiral phase plate** of charge l is the `radial-grating` primitive with l spokes, a `blazed`
profile and a 2π phase depth: φ = lθ mod 2π. A negative count of spokes turns the other way. On
L levels it is a staircase of L steps a turn.

`DirectionSpectrum::powerNear(α, β, r)` sums the far field's power within a radius of a
direction (an order's power without locating its cell).

## Vortices

`WaveFieldAnalysis` measures a computed field. A demonstration or a test reads these values off
the light the engine propagated, never off a formula (RES-WOPT-009):

| Function | Measures |
|---|---|
| `sampleField(field, x, y)` | the complex amplitude by bilinear interpolation |
| `phaseWinding(field, x₀, y₀, r)` | the wrapped phase steps around a circle, summed and divided by 2π: the topological charge enclosed (an integer wherever the field does not vanish on the circle), with the unwrapped phase along it and its weakest point |
| `radialProfile(field, x₀, y₀, R, bins)` | the irradiance averaged over rings: the dark core, the brightest ring and its radius. A ring narrower than the grid, holding no sample, takes the field interpolated at 32 points on its circle |
| `azimuthalSpectrum(field, x₀, y₀, R)` | the field on rings decomposed into harmonics e^{imθ} (the spiral spectrum, Molina-Terriza et al. 2002): P_m = Σ 2πrΔr \|c_m(r)\|², and the share of the power each charge carries. Free propagation and an ideal lens do not change it |
| `irradianceCentroid(field)` | the irradiance-weighted centre |

**A vortex through a lens.** A Gaussian beam of radius w through a spiral plate of charge l, in
the back focal plane of a lens f, has the radial profile |∫₀^R e^{−r²/w²} J_|l|(kρr/f) r dr|²
(the Hankel transform of order |l|). A staircase of L levels with sharp steps carries the charges
l(1 + qL) with shares sinc²(q + 1/L). Averaged around the axis, its profile is
Σ_q sinc²(q + 1/L) |H_{l(1+qL)}(ρ)|². LumaForge's vortex compares the computed profile with this
sum, not with the ideal plate's.

A sampled plate is the mean of the phasor over each sample's area. Its share in m = l is slightly
above sinc²(1/L): 0.972 for L = 8, against 0.950. A binary plate (L = 2) puts equal light into
l and −l and makes no single vortex, so LumaForge refuses it.

## Inverse design

`WaveDesign` finds the phase of a phase-only element that turns the light meeting it into a
target intensity in an output plane (RES-WOPT-011 for one condition; the prompt's §14). The
algorithm is replaceable. The result is judged by an independent forward propagation.

**The geometry** (Goodman §4.2, §5.2):
- `fourier-lens`: the element just before a thin lens of focal length f. The output is the
  lens's back focal plane, on a grid of pitch λf/(N dx).
- `fresnel`: the element alone, with the output at distance z, on a grid of pitch λz/(N dx).
  It needs z ≥ N dx²/λ (the single transform's sampling). The cells must also carry the
  light's local spatial frequencies. At the element's point ξ, the light bound for the output
  point x has the frequency (x − ξ)/(λz): the Fresnel chirp and the target together. Cells of
  pitch dx hold only ±1/(2 dx). So, per axis, z ≥ 2 dx ξ / (λ (1 − 2x/W)), where ξ and x are
  the half-widths about the axis that hold all but 10⁻³ of the incident and of the target power,
  and W = λz/dx is the output window. Nearer, the fast model would wrap light the element
  cannot send (the design aliases), and the problem is refused.

**The problem** (`WaveDesignProblem`):
- the incident field on N × N cells (N even, 16..1024);
- the target intensity on the output grid (`waveOutputGrid`), at any scale;
- the signal region, where the target is defined. When it is not given, it is where the target
  exceeds 10⁻³ of its maximum, grown by one cell;
- the phase levels (0 is continuous, or 2..256).

**The built-in targets** (`beamShapeTarget`), each with a soft erfc edge two output cells wide
and averaged over each cell's area:
- a ring (radius, thickness);
- a rectangle (width, height);
- a line (length, thickness, angle);
- a square grid of spots (count, spacing, diameter);
- a top hat (a uniformly lit disc).

A shape beyond the window is refused.

**The algorithms** (`WaveDesignAlgorithm`; `waveDesignAlgorithms()` lists them):
- `gerchberg-saxton`: the iterative Fourier transform (Gerchberg & Saxton 1972; Fienup 1982),
  with optional mixed-region amplitude freedom (Pasienski & DeMarco 2008).
- `adjoint-gradient`: limited-memory BFGS (Nocedal & Wright alg. 7.4) on
  L = Σ w (I − sT)²/P₀², where s is the best scale. The gradient comes from one forward and one
  adjoint transform: ∂L/∂φ = −2 Im(g* u)/P₀².
- `auto`: the first, then the second from its result.

The initial phase is random, quadratic (a lens-like curvature, for a filled shape), conical (for
a ring) or flat. `auto` chooses from the target's extent. On L levels, the continuous phase is
projected onto the levels and refined there; the continuous and the constrained results are both
reported. Each step is judged by the algorithm's own fast model: the discrete Fourier transform
of the element sampled one sample per cell.

**The independent validation** (`validatePhase`, `validateTransmitted`). Every reported metric
comes from this validation, never from the optimizer's estimate:
- Each cell becomes a flat pixel of U × U samples, U odd. With U = 0, the validation takes 3, 5,
  7 or 9: the coarsest whose field passes the engine's sampling check. Light near the cells' own
  Nyquist frequency leaves a sidelobe of about sinc²(U/2) at the grid's; 9 is tried last.
- The incident field is interpolated onto the samples.
- The window is padded P times (P odd), so that P × P computed cells make one target cell.
- The light is propagated by the engine's own lens transform or Fresnel single transform, with
  its checks.
- The power is gathered into the target's cells.

The validation reports these metrics:
- the efficiency (the power in the signal region over the incident power);
- the RMS error against the best-scaled target;
- Pearson's correlation;
- the uniformity and the speckle contrast where the target is above 0.9 of its maximum;
- the share outside the signal region.

**The energy ledger** accounts for all the incident power:
- what the window holds;
- what was computed beyond it (the pixels' higher orders);
- what is unaccounted for: below 10⁻⁹ of the incident power in the tests, and about 10⁻¹³ in the
  demonstrations.

`validateTransmitted` takes a field the element already transmitted, such as a relief as a
process would make it. With `acceptUnreliable` it marks a failed sampling check
(`reliable = false`, with the check stated) instead of refusing the propagation. Such a relief
can carry steps the grid cannot follow. `lensFourierTransform` takes the same flag.

A design is deterministic: the same problem and settings give the same phase, whatever the
thread pool.

## Holograms

`Hologram` (RES-WOPT-010, REQ-CHAT-20261206-025) designs a thin element whose transmission, lit
by a known field, forms a picture in a reconstruction plane. It is the inverse-design problem
above with a picture as its target, in the same two geometries: a lens's focal plane (a Fourier
hologram, the far field at angles x/f) or a plane at distance z without a lens (a Fresnel
hologram).

**The picture.** `HologramPicture` holds grey levels (row 0 at the bottom). `hologramTarget`
places it on a rectangle of the output grid. Each target cell is the mean of the picture over
the cell (4 × 4 points, bilinear between the picture's pixel centres). A rectangle that leaves
the window, or a dark picture, is refused. The caller draws or reads the picture: LumaForge's
`HologramPictures` draws its built-in pictures and reads text, image files, SVG and shapes through
the shared target pipeline (`optics/TargetDistribution`).

**The encodings.**

| Encoding | Element | How it is computed | Light in the picture |
|---|---|---|---|
| `phase` | a relief: \|t\| = 1, all the light passes | an algorithm of `WaveDesign` (Gerchberg-Saxton, the adjoint gradient, or both in turn) | most of it (0.8–0.9 for the pictures tested) |
| `complex` | a modulator of amplitude and phase | `direct`: the field √T e^{iψ} (ψ seeded random) transformed back to the element once, divided by the incident light and scaled so that 99 % of the incident power meets \|t\| ≤ 1 (the rest clipped) | about a fifth; the rest is absorbed |
| `amplitude` | a grey mask, 0 ≤ t ≤ 1 | `direct`: t = ½ (1 + Re H′/max\|H′\|) of the complex hologram H′ | at most a sixteenth; the picture's twin is mirrored through the axis, and the undiffracted light is focused on the axis |

An amplitude hologram's picture must clear its twin and the halo about the axis, which is as
wide as twice the picture. Its bounding box must lie in one quadrant, at least its own width
and height from the axes; otherwise it is refused, with that placement named. A phase
hologram starts by default from a smooth quadratic phase that spreads the light over the
picture. The iterations then keep the phase smooth: there is less speckle, there are no phase
vortices, and the pixels pass the engine's sampling check. A random start (the classic
diffuse hologram) is a choice.

`hologramAlgorithms()` lists the algorithms with the encodings each makes:

| Algorithm | State |
|---|---|
| `gerchberg-saxton`, `adjoint-gradient`, `auto` | available (phase) |
| `direct` | available (complex, amplitude) |
| `hybrid-input-output` | listed; arrives with a later increment of the holography subsystem |
| `multi-plane` | listed; two planes (or two conditions) are designed jointly by `WaveConditions` (the two-pictures goal); a hologram itself forms one plane |

The interface (`designHologram`) stays the same for each.

**The reconstruction.** Every hologram is propagated independently
(`reconstructHologram`). Each cell is a flat pixel of U × U samples, with U = 3, 5, 7 or 9: the
coarsest the engine's checks accept. The window is padded, and the light is propagated by the
engine's lens or Fresnel transform and gathered into the target's cells by position. The
reconstruction is computed from the element, never copied from the picture.

For an absorbing element:
- the incident power is that of the light on the same pixels;
- the ledger adds what the element absorbed: incident = absorbed + window + beyond + unaccounted.

The efficiency is the signal over the incident power.

`HologramCondition` reconstructs the same element under another condition:
- **another wavelength**: the element's phase is scaled by its relief's optical path
  (`phaseScale`; λ_d/λ without dispersion). The picture scales by λ/λ_d in a lens's focal plane;
- **another observation distance**;
- **a relief deeper or shallower than designed** (`depthScale`, a fabrication error);
- **the light tilted by θ**: the picture moves by f sin θ.

`hologramSensitivity` sweeps one of these parameters and returns the efficiency, the correlation
and the RMS error at each value.

**Limits.**
- One wavelength and one plane per design.
- A Fresnel hologram is designed no nearer than the geometry's bound above: N dx²/λ for a
  picture on the axis, and N dx²/λ / (1 − 2s) for a picture reaching s of the window from the
  axis with the element filled. On a fine grid it may fail the paraxial check at any distance:
  256 cells over 6 mm fail it. LumaForge then names the lens plane.
- The reconstruction is scalar and thin-element, like the rest of the wave optics.

## Several conditions

`WaveConditions` (RES-WOPT-011 for several conditions, REQ-CHAT-20261206-026) designs one phase
element for two to four conditions at once, each asking for its own picture. The physics of a
thin phase element (Goodman §4.2, §5.2) is stated before designing:
- **angle**: light tilted by θ leaves with the same pattern turned by θ. In a lens's focal plane
  the output moves by f sin θ. Two angles see two windows of one far field. The pictures can be
  told apart only when the shift Δ = N dx (sin θ_b − sin θ_a)/λ cells separates them, and a
  tilt that needs light beyond the cells' band is refused;
- **wavelength**: the relief's optical path gives the phase s_k φ at λ_k, with
  s_k = (n(λ_k) − n₀) λ_ref / ((n(λ_ref) − n₀) λ_k). A relief one wave deep gives nearly
  proportional phases and nearly alike outputs. A relief several waves deep lets them differ
  (the multi-order diffractive principle), at the cost of depth and of sensitivity to it;
- **distance**: the field reaches several planes. Each picture is focused in its own plane and
  spread out at the others, stated with the element's depth of focus λ(2z/D)².

Polarization is not a degree of freedom of a scalar thin element; it is not offered.

**The design.** The design phase φ (N × N cells, in [0, depth)) is shared. Under condition k the
element imposes s_k φ, with the light arriving tilted by θ_k. The joint error is the weighted mean
of each condition's fast-model error, minimized by limited-memory BFGS. The gradient
Σ_k w_k s_k ∂L_k/∂φ_k takes one forward and one adjoint transform per condition. When every
condition sees the same phase, a joint iterative Fourier transform starts it (the multi-plane
Gerchberg-Saxton). A relief deeper than one wave is kept within its depth by
φ = depth (1 − cos v)/2.

**Every reported figure comes from an independent propagation** of the one element under each
condition (`reconstructHologram`: flat pixels, the condition's wavelength and tilt, the engine's
lens or Fresnel transform). The compromises are measured: each condition is also designed alone,
and the shared element's correlation and efficiency are reported beside the lone design's. Each
output is correlated with every condition's target, its own and the others'. Conflicting
conditions (the same light asking for two pictures) are refused.

## Broadband and partially coherent light

`BroadbandWave` (RES-WOPT-009 for extended sources) treats a spatially incoherent source of
angular radius ρ and spectrum S as a set of mutually incoherent plane waves (Born & Wolf §10.4;
Goodman, *Statistical Optics*, §5.5):
- one wave per wavelength (the spectrum's quantiles; a line spectrum's lines) and per direction
  within the source's disc (its centre and rings of 6k points at radii kρ/rings, each weighing
  its share of the disc's area);
- each wave is propagated coherently, and the irradiances are summed with their shares of the
  power.

The sum is exact for a source whose points are mutually incoherent (an LED's die, a lamp, the
sun), up to the sampling of its spectrum and its disc. It carries no phase and does not claim
one.

The coherence a source keeps is stated with the result:
- its coherence length λ̄²/Δλ (Δλ the FWHM of a Gaussian of the spectrum's RMS width);
- its transverse coherence width 0.16 λ̄/ρ, over which the degree of coherence stays above 0.88
  (the van Cittert–Zernike theorem for a uniform disc).

For the sun this is about 19 µm and about a micrometre. A structure wider than the coherence
width has its pattern blurred by the source's angular extent; that blur is what the sum
computes. A sum of samples is refused on the first failure, naming the sample; at most 4096
samples.

## Colour from structure

`StructuralColour` (RES-WOPT-013) computes the colour a viewer sees of a patch of grating, or of
a free-standing thin film, lit by broadband light, from its wavelength response. Nothing is
painted.

The grating sends order m to a + m(λ/Λ)K̂, the vector grating equation in the surface's
direction cosines. A source of angular radius ρ_s is a disc of directions, carried rigidly to
each order. The viewer's cone of half-angle ρ_v is a disc too; both are projected as discs of
equal area. The response at λ is

    R(λ) = Σ_m F(λ) η_m(λ) · area(order disc ∩ viewer disc) / area(viewer disc)

Here η_m is the profile's scalar thin-element efficiency at its phase depth:
- reflection: 4π n₀ h cos θ_L / λ;
- transmission: 2π (n(λ) − n₀) h / λ, the material's dispersion included.

F is the coating's unpolarized Fresnel reflectance from its n + ik (1 in transmission). A thin
film's reflectance comes from the layered-media solution.

The colour is XYZ = Σ S R (x̄, ȳ, z̄) / Σ S ȳ, with the CIE 1931 functions, so that the source
seen directly has Y = 1. It is shown as linear sRGB, white-balanced to the illuminant and brought
into gamut. A matched pigment (a Lambertian reflector with the structure's response at the
design angles) is computed beside it. Its colour is the same from every angle, which
`structuralColourAngleShift` measures.

Limits, stated with every result:
- scalar efficiencies (periods ≳ 2λ), unpolarized light, the evanescent orders' scalar share
  lost, no multiple reflections;
- a film is free-standing between half-spaces of air: a film on a substrate is not taken.

## Hybrid optics

`HybridOptics` (RES-WOPT-012) is the only place where the engine's ray tracer and its wave optics
meet. Each coupling states what it transfers, the approximation it makes and when it is invalid;
neither invents phase or coherence.

1. **A grating met by rays** (incoherent; power and direction). Collimated light (a directional
   or a sun source) meets a diffractive face. At each of its wavelengths, each propagating order
   of the face's grating leaves as a new collimated beam:
   - its direction from the vector grating equation;
   - its power from the order's scalar efficiency (times the coating's Fresnel reflectance for a
     reflective face).

   These beams are the engine's own sources (`OpticalSource`), traced through the rest of the
   scene by the engine's tracer (`traceBeyondFace`). The energy ledger closes: diffracted +
   evanescent + absorbed = incident. Each order's anamorphic factor cos θ_m / cos θ_i is reported,
   not applied. Light that is not collimated (a point source, an LED close by) is refused: the
   tracer cannot yet start from given rays at the face.
2. **A coherent beam on a diffractive element** (a complex field). A Gaussian laser beam is
   carried by the ABCD law of its q parameter (Siegman ch. 20) through the free space and thin
   lenses before the element. It is multiplied by the element's sampled transmission and
   propagated by the wave engine, with its recommended method and checks. On the way it may pass
   ideal thin lenses: their paraxial phase and clear aperture. A lens whose phase the grid cannot
   sample (k · reach · dx / |f| > π) is refused.

   The result is a field, and on request rays drawn from its local spatial frequencies
   (direction ∝ ∇ arg U, power |U|² dA). Such rays hold where the field varies slowly; samples
   across speckle or a phase singularity are left out and counted.

LumaForge's Hybrid Optical Assembly (`docs/lumaforge/HYBRID.md`) composes the two couplings with
the engine's lens elements.

## Microstructure geometry and feasibility

The fabrication side (RES-OFAB-004 foundation, RES-OFAB-006) works on reliefs and depends on no
optics: `MicroRelief` holds heights on a grid with their levels; `inspectRelief` finds the depth,
the levels, the narrowest raised feature and gap (run lengths along both axes), the steepest
slope and whether the relief is stepped. `ReliefExport` writes it as a 16-bit greyscale PNG
(its own stored-deflate encoder, CRC from `archive`) with a `.png.json` sidecar (the height of
grey 0, the height per grey step, the pitch, the levels and the largest quantization error), a
CSV of heights in metres, one PNG mask per level, or a closed solid on a base for the engine's
mesh writers.

`ProcessFeasibility` judges a relief against a process profile: each limit (smallest feature and
gap, deepest relief, depth resolution, steepest wall, working area, levels) has a nominal and a
demonstrated value, each with its basis (`nominal`, `demonstrated`, `unknown`). The eight generic
family templates (fiber, UV, CO2 and ultrashort-pulse lasers, photolithography, greyscale
lithography, two-photon polymerization, diamond turning) carry nominal orders of magnitude only.
The classification is `feasible`, `feasible-reduced` (every limit met, more than 5 % of the
light lost by the as-made relief), `experimental` (within the nominal, beyond the demonstrated),
`not-supported` (a limit failed; alternatives from the library named) or `insufficient-data`
(a limit unknown). `asMadeRelief` makes the relief as the process would: runs narrower than
it resolves closed, a continuous relief averaged over its smallest feature and rounded to its
depth step, walls limited to its steepest slope, the depth clipped. The optical effect of the
as-made relief is computed by whoever owns the optical model (LumaForge's diffractive designer
simulates both reliefs with the same model on the same grid).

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
| Sampled gratings of every profile (`test_diffractive_structures.cpp`) | the exact discrete Fourier coefficients of the sampled profile; scalar theory within the sampling's O((π/N)²) | 10⁻⁹; stated per case |
| Quantization to L levels | (L/N)² sin²(π/L)/sin²(π/N) on N samples; sinc²(1/L) | 10⁻⁹ |
| Crossed grating | the product of its two gratings' orders | 10⁻⁹ |
| Relief ↔ phase, phase scale with wavelength and material | the conversions both ways; the optical path ratio | 10⁻¹² |
| Every primitive's JSON round trip; undersampling refused | identical evaluation; the 1 % rule | exact |
| Relief inspection, PNG, CSV, masks, solid (`test_micro_relief.cpp`) | known runs; the decoded PNG against the heights; a closed solid with the relief's volume | one pitch; one grey step; 10⁻⁹ |
| Feasibility (`test_process_feasibility.cpp`) | each classification from constructed reliefs; the as-made relief's closed runs, flanks, averaging, rounding and clipping | exact |
| Laguerre polynomials; LG_p^l beams of l = 1, 2, −3 and p = 0, 1 (`test_wave_vortex.cpp`) | the recurrence; power, winding l, dark axis, ring at w√(\|l\|/2), the spiral spectrum all in m = l | 10⁻¹³; 10⁻⁶; exact; 2 %; 0.999 |
| LG_0^2 propagated one Rayleigh range | the closed form with the Gouy phase (\|l\|+1) atan(z/z_R) | 10⁻³ of the peak |
| Gaussian beam through spiral plates of l = 1, 3, −2, lens focal plane | charge read off the field; the Hankel transform by Simpson quadrature (radius of the ring, profile where it is bright) | exact; 3 %, 0.05 |
| Spiral plate on 8 levels; a fine staircase | charge kept, dark axis; shares sinc²(q + 1/L) of the charges l(1 + qL); the spectrum unchanged by the lens | exact, 10⁻³ of the peak; 0.01 |
| Inverse design (`test_wave_design.cpp`): output grid and targets | λf/(N dx); each shape's peak, edges, refusals | 10⁻¹⁵; exact |
| The adjoint gradient | central finite differences | 10⁻⁵ of the largest component |
| Each algorithm and `auto`, independently propagated | RMS error below half the initial phase's, correlation > 0.99, efficiency > 0.75 | — |
| Every built-in shape | correlation > 0.95, efficiency > 0.6; incident = window + beyond, unaccounted < 10⁻⁹ | 10⁻⁹ |
| Four phase levels; the Fresnel geometry; the same problem twice | levels exact, cost stated; correlation > 0.95 by the Fresnel transform; identical phases | 10⁻⁹; —; exact |
| Holograms (`test_wave_holograms.cpp`): the picture on the grid | the cell means of a known picture; refusals | 10⁻¹² |
| Gerchberg-Saxton from a random phase, a word | correlation > 0.9, efficiency > 0.8 by the independent propagation | — |
| The reconstruction is the element's | recomputed identically; a flat element and another problem's element make no picture (correlation < 0.3) | 10⁻¹² |
| Each encoding's ledger | absorbed + window + beyond = incident; the amplitude hologram's twin as bright as the picture; efficiency below 1/16 | 10⁻⁹; 10 %; — |
| Sensitivities | the picture scaled by λ/λ_d; the axis light \|⟨e^{isφ}⟩\|² at a phase scale s; the shift f sin θ; the efficiency highest at the design depth | 2 %; 15 %; 2 %; — |
| A Fresnel hologram at 1 m; too near; off the axis | correlation > 0.8, 0.1 higher than at the distances around it; refused; refused nearer than N dx²/λ/(1 − 2s), reconstructed beyond | — |
| The same hologram twice | identical | exact |
| Several conditions (`test_wave_conditions.cpp`): two angles, one element | each picture's correlation > 0.9 under its own angle and 0.4 above the other's; the same element propagated again gives the same figures; each lone design is more efficient | 10⁻⁹ |
| The joint gradient over two wavelengths and a tilt | central finite differences | 10⁻⁵ |
| Two wavelengths | a relief several waves deep tells them apart (worst correlation > 0.9), 0.1 better than one wave deep; the relief within its depth | — |
| Conflicts, tilts beyond the band, two planes, levels | refused; the depth of focus stated; levels exact and reproducible by the seed | exact |
| Broadband samples (`test_broadband_wave.cpp`) | shares sum to 1; the disc's mean square radius ρ²/2 | 10⁻¹²; 8 % |
| Coherence | 0.16 λ̄/ρ (the sun: 15 to 23 µm); a coherence length of 0.5 to 3 µm | 10⁻¹² |
| An extended source on a 40 µm grating | the first order at λ/Λ, widened by ρ/2 RMS in quadrature | 2 × 10⁻⁴; 15 % |
| Two wavelengths through one grating | two first orders at λ/Λ, each 4/π² of its line's half | 0.03 |
| Structural colour (`test_structural_colour.cpp`) | the dominant wavelength at Λ(sin θ_V + sin θ_L) for the first order | 20 nm |
| A flat aluminium mirror; a laser line | the lamp's own colour at its Fresnel reflectance; a response only at the line | 0.03, 8 % |
| Structure and pigment | the structure's hue turns with the angle, the pigment's does not | 10⁻⁹ |
| A transmissive grating | the dominant wavelength at Λ sin θ_V | 25 nm |
| Hybrid coupling 1 (`test_hybrid_optics.cpp`) | each order at mλ/Λ, 4/π² in each first order of a π grating, the ledger closed; reflective orders backwards with the coating's absorption | 10⁻⁹; 2 × 10⁻³; 10⁻⁹ |
| The engine's tracer carries the orders to a screen | the power that reaches it; the first order at 0.5 tan θ₁ | 1 %; 1.5 cells |
| Hybrid coupling 2 | the q parameter through a lens (z_R' = f²/z_R); w(z) at the element; the power kept; the rays in the blazed order (> 85 %) | 10⁻⁹; 1 % |
| A lens after the element | each order's focus at f tan θ_m; no light on the axis for a π grating; a lens too strong for the grid refused | 2 samples + 1 % |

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
- **Inverse design** and **holograms** cover one condition (one wavelength, one incidence) and
  one output plane. `WaveConditions` designs one element for two to four conditions (LumaForge
  offers two). Hybrid input-output phase retrieval is listed and not implemented.
- **Hybrid optics**: one diffractive face per scene on coupling 1, met by collimated light; a
  point source, a lens before the face or a second face needs the tracer to start from given
  rays, which the engine does not offer. Coupling 2's lenses are ideal thin lenses.
- **Partially coherent light** is a sum of mutually incoherent plane waves: a source with
  partial spatial coherence of another form (a laser with a speckled diffuser, a multimode
  fibre) is not modelled. The fast model has one
  sample a cell and no padding. The independent
  validation, with its pixels and padding, is the one reported.
