#pragma once

// The sound a vibrating surface radiates into the air around it, by the acoustic
// finite-difference time-domain solver (fdtd/FdtdGrid.h), at one frequency, in the
// steady state.
//
// Physics. Linear acoustics in air at rest, lossless:
//
//     rho dv/dt = -grad p ,      dp/dt = -rho c^2 div v .
//
// The body is rigid except for its prescribed normal velocity v_n(x) e^{+j w t} on the
// surface (one-way: the air's pressure does not act back on the structure). The
// condition v . n = v_n is applied on the body's staircase: each patch's volume
// velocity v_n A is shared among the staircase faces next to it by its projected areas
// (the share n_a^2 through the faces normal to axis a) and injected into the air cell
// across each face. In the scheme a volume source in the air cell next to a rigid face
// is exactly that face moving (the cell's pressure update is the same), so the moving
// surface is the staircase itself. Where no rigid face lies within two cells, the share
// goes to the first air cell along the normal (and a warning counts such patches). The
// two faces of a thin shell are two patches with opposite normals; the shell must be at
// least one cell of rigid material thick, or the faces' sources short-circuit through
// it (a warning says so).
//
// Method. A uniform grid of cell size lambda / cellsPerWavelength over the body's box
// plus `margin` of air (and the extra boxes and the probes); the body's cells rigid
// (insideBody at the cell centres); absorbing layers (perfectly matched, pmlCells
// thick) on the open faces. A rigid plane along a grid axis is the grid's face itself
// (an exact flat rigid wall, no layer behind it); any other plane is staircased like
// the body. The time step makes a whole number of steps per period (at most 0.95 of
// the stability limit), so the lock-in over whole periods rejects the switch-on
// ramp's constant part and every harmonic exactly. The source waveform is the
// solver's Continuous tone with a four-period ramp; its amplitude is corrected for
// the scheme's trapezoidal integration so that the volume velocity the grid receives
// at the half steps is exactly v_n A. Pressures are complex amplitudes (peak, e^{+j w t})
// from the last two whole periods, after a settling time from the domain's size; the
// two periods before them are analysed too, and a change between the two windows of
// more than 1 % is a warning. Probes are interpolated tricubically between cell
// centres (linearly within two cells of the body or of the absorbing layers).
//
// Power. radiatedPower is 1/2 Re(p v*) summed over a closed box of cell faces around
// the body, with the face's normal velocity taken from the scheme's own momentum
// equation (exact for the discrete scheme in the steady state). surfacePower is
// 1/2 Re sum p conj(v_n) A with p the pressure of the cell each share drives. In the
// steady state the two are equal by the scheme's energy balance (the air between them
// is lossless), so their difference measures how steady the run is and that the box is
// closed; it is not an independent accuracy check.
//
// Fidelity. The staircase is the limit: the body's effective size is off by a fraction
// of a cell, depending on where it falls on the grid, an error of the first order in
// dx / (the body's radius of curvature). A pulsating sphere (monopole, set by its volume
// velocity) is reproduced within 6.7 % in pressure and 2.2 % in power at 10 cells per
// wavelength and 2.4 cells of radius (ka = 1.5), 2.6 % and 2.9 % at 20; an oscillating
// sphere (dipole, where the front and back cancel) radiates 10 % too much pressure at
// 3.2 cells of radius and 4.7 % at 6.4, while its cos(theta) pattern is within 0.01
// and its null below 2 % of the axis. Resolve the body by several cells, not only the wavelength, and quote
// the change between two resolutions as the uncertainty. The reference results are in
// docs/verification/REFERENCE_RESULTS.md.
//
// Runs on the CPU (compute.threads); the CUDA backend is refused, never substituted.
#include "compute/Compute.h"
#include "foundation/Result.h"
#include "foundation/Types.h"

#include <array>
#include <complex>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace resonant {
class JobContext;
}

namespace resonant::coupling {

// Patches of a vibrating surface, world coordinates.
struct VibratingSurface {
    std::vector<Vec3> points;                          // m, on the surface
    std::vector<Vec3> normals;                         // unit, into the fluid
    std::vector<double> areas;                         // m^2
    std::vector<std::complex<double>> normalVelocity;  // m/s, peak, e^{+j w t}, along the normal
};

struct SurfaceRadiationOptions {
    double frequencyHz = 0.0;
    double density = 1.204, soundSpeed = 343.2;  // kg/m^3, m/s: the air
    double cellsPerWavelength = 10.0;            // 4 .. 200
    double margin = 0.0;                         // m of air around the body's box; 0: one wavelength
    std::vector<Vec3> probes;                    // world points where the pressure is returned (always inside the domain)
    // A rigid baffle wall: a point on it and its normal into the fluid. Cells behind it
    // are rigid; along a grid axis it is the grid's own face.
    std::optional<std::pair<Vec3, Vec3>> rigidPlane;
    // Boxes (min, max) the domain must also contain, e.g. the probes and a wall patch.
    std::vector<std::pair<Vec3, Vec3>> extraBox;
    int settlePeriods = 0;  // periods before the analysis windows, ramp included; 0: from the domain's size
    int pmlCells = 12;      // thickness of each absorbing layer
    compute::ComputeOptions compute;
};

struct SurfaceRadiationResult {
    std::vector<std::complex<double>> probePressure;  // Pa, complex amplitudes at options.probes
    double radiatedPower = 0.0;  // W, 1/2 Re(p v*) through a closed box of cell faces around the body
    double surfacePower = 0.0;   // W, 1/2 Re sum p_patch conj(v_n) A from the pressure of each patch's cell: equal in the steady state
    double dx = 0.0, dt = 0.0;   // m, s
    int steps = 0;               // time steps run
    int sourceCells = 0;         // cells receiving a volume velocity
    int rigidCells = 0;          // cells of the body (and of a staircased plane)
    std::array<int, 3> cells{0, 0, 0};  // grid without the absorbing layers
    Vec3 origin = Vec3::Zero();          // m, world corner of cell (0, 0, 0): cell (i, j, k) spans origin + dx [i, i+1] x ...
    double steadiness = 0.0;     // largest relative change of a probe pressure (or of the power) between the last two windows
    std::string fidelity;
    std::vector<std::string> assumptions, warnings;
};

// insideBody(x): true where the solid is; evaluated at every cell centre. May be empty
// (no body: the patches then lie on the rigid plane, or are free monopoles).
// Refused: no patch, arrays of different lengths, a zero normal, a negative area, a
// non-finite value, a frequency, density or speed of sound not positive,
// cellsPerWavelength outside 4 .. 200, a patch behind the rigid plane, the CUDA
// backend, a grid over 2e8 cells. A job's context, when given, is asked while the body is placed on the
// grid and at every time step whether to stop (a cancelled run fails with "cancelled", REQ-CHAT-20261204-009).
Result<SurfaceRadiationResult> radiateSurface(const VibratingSurface& surface, const std::function<bool(const Vec3&)>& insideBody,
                                              const SurfaceRadiationOptions& options, JobContext* context = nullptr);

}  // namespace resonant::coupling
