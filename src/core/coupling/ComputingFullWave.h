#pragma once

// The full-wave model of a Helmholtz-resonator network (REQ-CHAT-20261128-152, RES-PHC-048..050,
// ADR-000259): the network's own geometry - its cavities, the necks that join them and the mouths
// of the resonators that open to the outside - laid out in three dimensions, written into the
// acoustic FDTD grid (fdtd::run) as air inside rigid walls under a rigid baffle, driven by a
// point source above a mouth and read by probes in the cavities. It is the lumped network's
// independent check and the field Demo R shows: the wave field of RAPN-1 itself.
//
//   layout     The network's couplings (necks and pistons) must form a tree. The first resonator that opens to the
//              outside is placed at the origin with its axis along z; each neighbour is placed
//              along +x, -y, +y or -x (the first free direction) at the distance radius + neck
//              length + radius, so that a coupling neck is a tube between the cavities' side
//              walls as long as the design says. Mouth necks run from the cavity's top up to the
//              baffle face z = 0; every coupling neck lies at one depth z_c inside all the
//              cavities it joins. A loop, a cavity without a radius, or a depth that does not fit
//              is refused with the reason. A cavity given only by its volume (an acoustic cavity) is a
//              closed cylinder as deep as the open cavities' shared depth, of the radius that holds
//              its volume. A piston (REQ-CHAT-20261130-008) sits in a bore of its own radius between
//              the two cavities' side walls, as long as its 'length' or 6 mm when it has none.
//   pistons    The piston is a disk of rigid cells one cell thick across the bore's middle, on the
//              solver's mass-spring-damper boundary (fdtd::GridPiston): the design's mass, the
//              configuration's stiffness (its material state, resolved before the run) and damping,
//              driven by the pressure difference across it. Its staircased area is reported and the
//              lumped comparison of the grid's geometry uses it; the bore's air on each side of the
//              disk is counted with the cavity it opens into.
//   grid       Cubic cells of a stated size; a cell is air when its centre lies above the baffle,
//              inside a cavity, a mouth neck or an open coupling neck, and rigid otherwise. A
//              coupling disabled in the configuration is plugged (rigid); a coupling longer in the
//              configuration than in the layout is a sleeve: the extra length protrudes into the
//              cavity it leads to, inside a rigid wall of at least one and a half cells. The
//              report gives each neck's rasterized cross-section and each cavity's volume
//              against the design (the staircase), and the neck diameters in cells.
//   drive      A volume-velocity point source in air above the driven mouth (its waveform a
//              Ricker pulse or a tone burst). The lumped network is driven by the blocked pressure
//              the same source makes on every mouth of the rigid baffle (the source and its image:
//              2 rho s(t - r/c) / (4 pi r), averaged over the mouth's disk).
//   comparison The cavity pressures of the two models over the run: the relative RMS difference
//              and the correlation per cavity; with the lumped model inviscid by default (the FDTD
//              solver has no viscosity: like is compared with like, and the viscous losses are the
//              lumped model's alone). Two runs of different cell sizes give the grid uncertainty.
//   frames     Snapshots of the pressure on two planes - through the mouths (x-z at y = 0) and
//              through the coupling necks (x-y at z = z_c) - evenly spaced in time, for display.
//
// A full-wave result is labelled simulated; one read from a file says it is a recorded run and
// where it was computed. The solver is inviscid and its walls are staircased; both are stated.

#include "computing/PhysicalComputing.h"
#include "foundation/Result.h"
#include "foundation/Types.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant {
class JobContext;
}

namespace resonant::coupling {

inline constexpr const char* kFullWaveVersion = "2";  // 2: pistons and acoustic cavities (REQ-CHAT-20261130-008)
inline constexpr double kPistonBore = 0.006;          // m, a piston's bore when its coupling gives no length

struct FullWaveLayout {
    struct Cavity {
        std::string node;
        bool open = false;          // its own neck opens to the outside (a mouth in the baffle)
        bool fromVolume = false;    // an acoustic cavity: the cylinder holds its declared volume
        double x = 0.0, y = 0.0;    // axis position (m)
        double radius = 0.0, zTop = 0.0, zBottom = 0.0;
        double neckRadius = 0.0, neckLength = 0.0;  // the mouth neck (open resonators)
    };
    struct Tube {
        std::string coupling, from, to;
        Vec3 start = Vec3::Zero(), end = Vec3::Zero();  // the axis between the two cavities' axes, at z_c
        double radius = 0.0;
        double gap = 0.0;           // the wall-to-wall length the layout gives it (the design's length; a piston's bore)
        bool piston = false;        // a piston in a bore, not a neck
        Vec3 pistonAt = Vec3::Zero();  // a piston's centre: the middle of the bore between the side walls
    };
    std::string device;
    std::vector<Cavity> cavities;
    std::vector<Tube> tubes;
    double zCouplings = 0.0;
    Vec3 lower = Vec3::Zero(), upper = Vec3::Zero();  // the network's extent (the body)
    const Cavity* cavity(const std::string& node) const;
    nlohmann::json toJson() const;
};

Result<FullWaveLayout> layoutHelmholtzNetwork(const computing::PhysicalComputingDesign& design, std::string_view device);

struct FullWaveOptions {
    std::string configuration;
    std::string drive;               // the input channel whose mouth is driven; empty = the first
    double cellSize = 2e-3;          // m
    double duration = 0.05;          // s
    double sourceHeight = 0.01;      // m above the baffle, on the mouth's axis
    std::string waveform = "ricker"; // ricker | burst
    double frequencyHz = 350.0;      // the Ricker's peak frequency, or the burst's carrier
    double cycles = 6.0;             // burst
    double strength = 1.0;           // m^3/s^2, the source's volume acceleration scale
    std::string backend = "fastest"; // cpu | cuda | fastest (CUDA when it can hold the problem)
    int frames = 120;                // snapshots on the two planes
    int frameStride = 2;             // every n-th cell of the planes
    bool viscousLumped = false;      // the lumped comparison with its viscous resistances
    double margin = 0.012, airAbove = 0.04;  // m around the network, and of air above the baffle
};

// The run: {"format", "version", "label": "simulated", "computedIn": "this run", "layout", "grid":
// {cells, cellSize, dt, steps, report}, "drive", "probes": [{"node", "times", "fdtd", "lumped"}],
// "comparison": [{"node", "relativeRms", "correlation", "peak"...}], "modes": {...}, "frames":
// {"times", "planes": [{"id", "origin", "axisU", "axisV", "nu", "nv", "scale": [...], "data": base64 int8}]},
// "record", "backend", "elapsedSeconds", "statement", "limitations"}.
Result<nlohmann::json> runHelmholtzFullWave(const computing::PhysicalComputingDesign& design, const FullWaveOptions& options,
                                            JobContext* context = nullptr);

// The grid uncertainty from two runs of one configuration at two cell sizes: per cavity the
// difference of their relative RMS against the lumped model, and of their traces.
Result<nlohmann::json> fullWaveGridStudy(const nlohmann::json& coarse, const nlohmann::json& fine);

// A plane of frames decoded: per frame, nu * nv pressures (Pa).
struct FullWavePlane {
    std::string id;
    Vec3 origin = Vec3::Zero(), axisU = Vec3::UnitX(), axisV = Vec3::UnitY();
    int nu = 0, nv = 0;
    std::vector<std::vector<float>> frames;
};
Result<std::vector<FullWavePlane>> fullWavePlanes(const nlohmann::json& run);

// base64 of bytes, as the frames are stored.
std::string toBase64(const std::vector<std::uint8_t>& bytes);
Result<std::vector<std::uint8_t>> fromBase64(const std::string& text);

}  // namespace resonant::coupling
