#pragma once

// Acoustic finite-difference time-domain solver on a uniform staggered grid.
//
// Equations (linear acoustics, fluid at rest, no flow):
//
//     rho dv/dt = -grad p
//     dp/dt     = -K div v - gamma p + K q          K = rho c^2
//
// q is a volume-velocity source density (1/s), gamma a frequency-independent
// loss (1/s). Pressure lives at cell centres and integer time steps, the
// velocity components at the cell faces and half time steps (the staggered
// "leapfrog" scheme, second-order accurate in space and time). Density and
// bulk modulus may differ from cell to cell; a face uses the mean density of
// its two cells, which makes pressure and normal velocity continuous across
// a material interface.
//
// The scheme, its stability limit, its numerical dispersion and the
// boundary treatments are documented in docs/advanced_acoustics/FDTD_SOLVER.md.
//
// This file knows nothing about scenes: a GridSpec is a complete numerical
// problem. FdtdSetup.h builds one from a project.
#include "compute/Compute.h"
#include "compute/ThreadPool.h"
#include "dsp/Waveform.h"
#include "fdtd/FdtdDevice.h"
#include "foundation/Result.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace resonant::fdtd {

// Signals and spectra are shared by every physics domain (src/core/dsp).
using dsp::Waveform;
using dsp::WaveformKind;
using dsp::waveformFromJson;
using dsp::waveformKindFromString;

enum class BoundaryKind {
    Rigid,            // normal velocity zero at the face
    PressureRelease,  // pressure zero at the face
    Impedance,        // locally reacting: p = Z v_n at the face
    Absorbing         // perfectly matched layer, backed by a rigid wall
};

std::string_view toString(BoundaryKind kind);
Result<BoundaryKind> boundaryKindFromString(std::string_view text);

enum Face { XMin = 0, XMax, YMin, YMax, ZMin, ZMax };

struct CellMaterial {
    std::string name;
    double density = 1.2;          // kg/m^3
    double soundSpeed = 343.0;     // m/s
    double attenuation = 0.0;      // Np/m, frequency-independent amplitude attenuation
    bool rigid = false;            // no motion: normal velocity zero on all its faces
    bool pressureRelease = false;  // pressure held at zero

    double bulkModulus() const { return density * soundSpeed * soundSpeed; }
    bool isFluid() const { return !rigid && !pressureRelease; }
};

struct GridSpec {
    // Cells of the region of interest. nz == 1 selects the two-dimensional
    // scheme (fields do not vary along the third direction).
    int nx = 1, ny = 1, nz = 1;
    double dx = 1e-3;  // m, cell size in every direction
    double dt = 0.0;   // s
    std::array<BoundaryKind, 6> boundary{BoundaryKind::Absorbing, BoundaryKind::Absorbing, BoundaryKind::Absorbing,
                                         BoundaryKind::Absorbing, BoundaryKind::Absorbing, BoundaryKind::Absorbing};
    std::array<double, 6> impedance{};  // Pa s/m, for Impedance faces
    int pmlCells = 12;                  // thickness of each absorbing layer, added outside the region
    double pmlTheoreticalReflection = 1e-6;  // design value of the profile at normal incidence
    std::vector<CellMaterial> materials{CellMaterial{}};  // [0] is the background medium
    std::vector<std::uint8_t> cellMaterial;                // nx*ny*nz indices into `materials`; empty = all background
    // Where it runs: CPU threads (bit-identical for any count) or CUDA.
    compute::ComputeOptions compute;

    bool is2D() const { return nz == 1; }
    int dimensions() const { return is2D() ? 2 : 3; }
    size_t interiorCells() const { return static_cast<size_t>(nx) * static_cast<size_t>(ny) * static_cast<size_t>(nz); }
    size_t interiorIndex(int i, int j, int k) const
    {
        return static_cast<size_t>(i) + static_cast<size_t>(nx) * (static_cast<size_t>(j) + static_cast<size_t>(ny) * static_cast<size_t>(k));
    }
    // Cells including the absorbing layers.
    std::array<int, 3> totalCells() const;
    // Fastest and slowest sound speed among the fluid materials in use.
    double maxSoundSpeed() const;
    double minSoundSpeed() const;
    // Bytes of solver state for this grid.
    size_t stateBytes() const;

    Status validate() const;
};

// Largest stable time step of the scheme: dx / (c_max sqrt(D)).
double stabilityLimit(double dx, double maxSoundSpeed, int dimensions);

// Phase velocity of the scheme relative to the true one, for a plane wave
// along a grid axis (the worst direction) driven at a frequency whose true
// wavelength is `pointsPerWavelength` cells, from the numerical dispersion
// relation sin(w dt / 2) / (c dt) = sin(k dx / 2) / dx.
double axialPhaseVelocityRatio(double pointsPerWavelength, double courant);

// A volume-velocity point source in one cell. The volume acceleration is
//     dQ/dt = strength * w(t - delay)
// In 3D (Q in m^3/s) the radiated pressure in a homogeneous medium is
// rho * strength * w(t - delay - r/c) / (4 pi r). In 2D the source is a line
// source along the invariant direction and Q is per metre of its length.
struct GridSource {
    int i = 0, j = 0, k = 0;  // interior cell
    double strength = 0.0;    // m^3/s^2 (3D) or m^2/s^2 (2D)
    double delay = 0.0;       // s
    Waveform waveform;
};

// A lumped acoustic resonator attached to one fluid cell (RES-META-022): an
// acoustic mass M in series with a resistance R and a compliance C, driven by
// the cell's pressure. With U the volume velocity into the resonator and
// q its time integral (the volume displaced into it),
//
//     M dU/dt + R U + q / C = p_cell ,      dq/dt = U ,
//
// and the cell loses the volume the resonator takes:  dp/dt = ... - K U / V_cell.
// A Helmholtz resonator is M = rho l_eff / S_neck, C = V / (rho c^2); a piston
// of area S on a spring is M = m / S^2, C = S^2 / k, R = d / S^2.
// U is stepped with the velocities (half steps), q with the pressure: the
// same leapfrog as the field, so the pair exchanges energy without drift.
// In 2D all three are per metre along the invariant direction.
struct GridResonator {
    int i = 0, j = 0, k = 0;     // interior cell
    double acousticMass = 0.0;   // kg/m^4 (3D), kg/m^3 (2D)
    double resistance = 0.0;     // Pa s/m^3 (3D), Pa s/m^2 (2D)
    double compliance = 0.0;     // m^3/Pa (3D), m^2/Pa (2D)
    std::string label;

    double naturalFrequencyHz() const;
};

// A box of interior cells whose energy is audited step by step (RES-META-025):
// [i0, i1) x [j0, j1) x [k0, k1). The audit is the discrete form of
//
//     d/dt (energy in the box) = work of the sources inside
//                                - energy flux out through the box's faces
//                                - power absorbed by the fluids inside
//                                - power taken by lumped resonators inside ,
//
// derived from the scheme itself, so that it closes to rounding: with
// P = (p(t) + p(t + dt)) / 2 the pressure of the cell inside a face and v the
// face's normal velocity at t + dt/2, the energy that leaves through the face
// in a step is exactly dt * area * v * P, when the energy of the box is the
// potential energy of its cells plus the kinetic energy of the faces between
// two of its cells (the solver's own energy(), restricted to the box).
struct EnergyBox {
    std::string label;
    int i0 = 0, i1 = 0, j0 = 0, j1 = 0, k0 = 0, k1 = 1;
};

// Cumulative terms of a box since it was added: joules (3D) or joules per metre (2D).
struct EnergyAudit {
    double initial = 0.0;               // energy in the box when the audit started
    std::array<double, 6> outflow{};    // energy that left through each face (Face order); negative: it came in
    double absorbed = 0.0;              // dissipated by the attenuation of the fluids in the box
    double sourceWork = 0.0;            // done on the field by the sources in the box
    double intoResonators = 0.0;        // taken from the field by lumped resonators in the box
    double totalOutflow() const { return outflow[0] + outflow[1] + outflow[2] + outflow[3] + outflow[4] + outflow[5]; }
    // What the terms leave unexplained for an energy `stored` in the box now; zero for an exact audit.
    double residual(double stored) const { return sourceWork - (stored - initial) - totalOutflow() - absorbed - intoResonators; }
};

class FdtdSolver {
public:
    static Result<std::unique_ptr<FdtdSolver>> create(GridSpec spec);

    const GridSpec& spec() const { return spec_; }
    void addSource(const GridSource& source);

    // Attaches a lumped resonator. Fails for a cell that is not fluid, non-positive mass or compliance,
    // negative resistance, or a resonator the time step cannot follow (stated with the limit).
    Status addResonator(const GridResonator& resonator);
    size_t resonatorCount() const { return resonators_.size(); }
    double resonatorVolumeVelocity(size_t n) const { return resonators_[n].flow; }      // at time() - dt/2
    double resonatorDisplacedVolume(size_t n) const { return resonators_[n].volume; }   // at time()
    // Energy stored in a resonator, M U^2 / 2 + q^2 / (2 C), and the energy its resistance has dissipated
    // since the start: joules (3D) or joules per metre (2D).
    double resonatorEnergy(size_t n) const;
    double resonatorDissipated(size_t n) const { return resonators_[n].dissipated; }

    // Starts auditing a box; returns its index. Fails for a box outside the region or empty.
    Result<size_t> addEnergyBox(const EnergyBox& box);
    size_t energyBoxCount() const { return boxes_.size(); }
    const EnergyAudit& energyAudit(size_t n) const { return boxes_[n].audit; }
    // Acoustic energy in a box now: its cells' potential energy and the kinetic energy of the faces between
    // two of its cells.
    double boxEnergy(const EnergyBox& box) const;
    double boxEnergy(size_t n) const { return boxEnergy(boxes_[n].box); }

    // Advances pressure and velocity by one time step.
    void step();

    long stepIndex() const { return step_; }
    double time() const { return static_cast<double>(step_) * spec_.dt; }  // time of the pressure field

    // Pressure in an interior cell, Pa.
    double pressure(int i, int j, int k = 0) const { return p_[index(i + padLo_[0], j + padLo_[1], k + padLo_[2])]; }
    // Velocity at the centre of an interior cell (mean of its faces), m/s.
    std::array<double, 3> velocity(int i, int j, int k = 0) const;

    // Acoustic energy in the whole grid including absorbing layers: joules
    // in 3D, joules per metre in 2D. Constant to rounding in a closed
    // lossless domain once the sources have ended.
    double energy() const;
    // Largest |p| in the region of interest.
    double maxAbsPressure() const;
    bool finite() const;

    int threads() const { return pool_ ? pool_->threads() : 1; }
    compute::ThreadPool& pool() const { return *pool_; }
    // The state as plain arrays, for the CUDA backend (valid while this lives).
    FdtdDeviceLayout deviceLayout() const;
    // Advances the sources' running integrals for the step from the current
    // time and returns each source's pressure increment, as step() applies
    // it; then advanceClock() when the fields were stepped elsewhere.
    void advanceSources(std::vector<double>& increments);
    void advanceClock() { ++step_; }
    size_t paddedCell(int i, int j, int k) const { return index(i + padLo_[0], j + padLo_[1], k + padLo_[2]); }

private:
    explicit FdtdSolver(GridSpec spec);
    size_t index(int i, int j, int k) const
    {
        return static_cast<size_t>(i) + static_cast<size_t>(nx_) * (static_cast<size_t>(j) + static_cast<size_t>(ny_) * static_cast<size_t>(k));
    }
    void updateVelocity();
    void updatePressure();
    void applySources();

    GridSpec spec_;
    int nx_ = 1, ny_ = 1, nz_ = 1;       // including absorbing layers
    std::array<int, 3> padLo_{0, 0, 0};  // absorbing cells before the interior
    long step_ = 0;

    std::vector<std::uint8_t> material_;        // per cell
    std::vector<double> p_, px_, py_, pz_;      // pressure and its split parts
    std::vector<double> vx_, vy_, vz_;          // (nx+1)*ny*nz, nx*(ny+1)*nz, nx*ny*(nz+1)
    std::vector<double> kappa_;                 // per material: K dt / dx
    std::vector<double> loss_;                  // per material: exp(-gamma dt)
    std::vector<double> faceCoefficient_;       // [a * M + b]: dt / (dx * mean density), 0 next to a rigid cell
    std::vector<double> cellInverseDensity_;    // per material: dt / (dx rho)
    std::array<std::vector<double>, 3> decayCell_, decayFace_;  // PML factors exp(-sigma dt / 2)

    struct ActiveSource {
        size_t cell;
        double scale;     // strength * K dt / cell volume
        double delay;
        Waveform waveform;
        double integral;  // running integral of w(t - delay)
        double previous;  // w at the previous step, for the trapezoidal rule
    };
    std::vector<ActiveSource> sources_;
    struct ActiveResonator {
        size_t cell;
        double mass, resistance, compliance;
        double sink;        // K dt / cell volume: pressure drop of the cell per unit volume velocity
        double flow = 0.0, volume = 0.0, dissipated = 0.0;
    };
    std::vector<ActiveResonator> resonators_;
    struct AuditedBox {
        EnergyBox box;
        EnergyAudit audit;
        std::vector<size_t> lossyCells;  // padded indices of the cells with attenuation
    };
    std::vector<AuditedBox> boxes_;
    std::vector<double> previousPressure_;  // p(t), kept while boxes are audited
    struct Injection {
        size_t cell;
        double amount;   // pressure added to the cell this step
        bool resonator;
    };
    std::vector<Injection> injections_;     // this step's source and resonator terms, in the order applied
    bool inBox(const EnergyBox& box, size_t paddedCell) const;
    void auditStep();
    void advanceResonatorFlow();  // U from t - dt/2 to t + dt/2, using p(t)
    void applyResonators();       // the cells give up U dt; q advances
    std::unique_ptr<compute::ThreadPool> pool_;
};

}  // namespace resonant::fdtd
