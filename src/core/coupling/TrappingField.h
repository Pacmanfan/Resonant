#pragma once

// Programmable acoustic trapping fields and the traps in them (REQ-CHAT-20261130-014, Prompt 40 stage 4b;
// RES-VMF-034, RES-VMF-035; ADR-000293; docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md section 4.6;
// docs/physics/PARTICLE_DYNAMICS.md). Level 2, reduced-order.
//
// Sources: planar phased arrays of omnidirectional point sources at one frequency, each element with its
// own amplitude and phase. The radiation-force model (coupling/AcousticRadiationForce) needs the field's
// exact second derivatives, which point sources give; a real transducer is a piston, which this stated
// idealization replaces by its centre. The field is the free-field superposition of the elements; a rigid
// wall adds each element's mirror image (exact for an infinite rigid plane, a stated idealization of a
// finite reflector).
//
// Programs: a trap is specified by a point and a phase signature: a focus (every element arrives in phase
// at the point) or a node (the elements on the positive side of a plane through the point are driven in
// antiphase, so their waves cancel those of the others there: between opposed arrays, a pressure node).
// Several traps are driven by the sum of their drives, of which each element keeps the phase at its full
// amplitude (phase-only superposition). A program is a sequence of steps over which the traps move
// linearly and the amplitude changes; the array updates at a stated rate and the field is constant
// between updates.
//
// Traps: the local minima of the particle's total potential U + U_g (U from Gor'kov's model, U_g = -W . x
// with W the buoyant weight), found on a grid over a region and refined by Newton's method with the
// Hessian; each with its stiffness (the Hessian's eigenvalues and axes), its depth (the level at which
// its basin joins another basin over a saddle inside the region, or reaches the region's edge: a
// watershed on the grid, to the grid's resolution), the largest upward radiation force with which it holds the weight, the uniform
// carrier flow that pushes the particle out along its weakest axis, and the depth against k_B T.

#include "acoustics/FieldEvaluator.h"
#include "coupling/AcousticRadiationForce.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace resonant {
class JobContext;
}

namespace resonant::coupling {

// A planar array of rows x columns elements on a square grid of `pitch`, centred on `centre`, radiating
// along `facing`.
struct PhasedArray {
    std::string name = "array";
    Vec3 centre = Vec3::Zero();
    Vec3 facing = Vec3::UnitZ();
    int rows = 6, columns = 6;
    double pitch = 0.0105;          // m
    double amplitudePa = 1.0;       // peak pressure of an element at 1 m, at its full drive
    double elementRadius = 0.005;   // m: the near-source limit of each element

    Status validate() const;
    std::vector<Vec3> elementPositions() const;
};

// An infinite rigid plane through `point`; `normal` points into the fluid.
struct RigidPlane {
    std::string name = "rigid wall";
    Vec3 point = Vec3::Zero();
    Vec3 normal = Vec3::UnitZ();

    Status validate() const;
    double distance(const Vec3& x) const;  // signed, positive in the fluid
    Vec3 mirror(const Vec3& x) const;
};

enum class TrapSignature { Focus, Node };
std::string toString(TrapSignature signature);

struct TrapSpec {
    Vec3 point = Vec3::Zero();
    TrapSignature signature = TrapSignature::Node;
    Vec3 nodeNormal = Vec3::UnitZ();  // Node: the elements on the + side of the plane through the point are in antiphase
    double weight = 1.0;              // relative share of the drive (several traps)
};

struct TrappingSetup {
    std::vector<PhasedArray> arrays;
    std::optional<RigidPlane> wall;
    double frequencyHz = 40000.0;
    acoustics::Medium medium;
    bool attenuation = true;  // the medium's absorption on each path

    Status validate() const;
    double wavenumber() const;
    size_t elementCount() const;
    std::vector<Vec3> elementPositions() const;  // every array's, in order
};

// Two equal arrays facing each other along z, centred on the origin, `separation` apart.
TrappingSetup opposedArrays(double frequencyHz, const acoustics::Medium& medium, double separation, int elementsPerSide, double pitch,
                            double amplitudePa);

// The air regime's reference levitator (illustrative): opposedArrays at 40 kHz in air at 20 degrees C, 6 x 6
// elements of 10.5 mm pitch each side, 60 mm apart, 1.5 Pa at 1 m per element (a low drive of a 10 mm
// transducer, stated, not measured).
TrappingSetup airLevitatorSetup();

// The complex drive of every element (Pa at 1 m, with its phase) for the traps: phase-only, every element
// at its full amplitude times `amplitudeScale`.
Result<std::vector<Complex>> programDrive(const TrappingSetup& setup, const std::vector<TrapSpec>& traps, double amplitudeScale = 1.0);
// The field of the setup at a drive: the elements as omnidirectional point sources, and their images in the wall.
Result<std::shared_ptr<const acoustics::FieldEvaluator>> trappingField(const TrappingSetup& setup, const std::vector<Complex>& drive);

struct ProgramStep {
    double duration = 0.0;                // s
    std::vector<TrapSpec> from, to;       // `to` empty: the traps stay; otherwise as many as `from`, moved linearly
    double amplitudeFrom = 1.0, amplitudeTo = 1.0;
};

struct TrappingProgram {
    std::vector<ProgramStep> steps;
    double updateRate = 1000.0;  // Hz: the array's updates; the field is constant between them

    Status validate() const;
    double duration() const;
};

// The fields a particle run sees: field k acts from times[k] to times[k + 1] (the last to the end).
struct FieldSchedule {
    std::vector<double> times;
    std::vector<std::shared_ptr<const acoustics::FieldEvaluator>> fields;
    std::string description;

    Status validate() const;
    size_t indexAt(double t) const;
};
FieldSchedule constantField(std::shared_ptr<const acoustics::FieldEvaluator> field, std::string description = "a constant field");
// One field per update of the program, the traps and the amplitude taken at the update's instant.
Result<FieldSchedule> programSchedule(const TrappingSetup& setup, const TrappingProgram& program);

// --- traps --------------------------------------------------------------------------------------

// A box; an axis whose bounds are equal is not searched (a two- or one-dimensional region).
struct TrapSearchRegion {
    Vec3 lower = Vec3::Zero(), upper = Vec3::Zero();
    double spacing = 0.0;    // m; 0: a sixteenth of the wavelength
    long maximumPoints = 400000;
};

struct Trap {
    Vec3 position = Vec3::Zero();
    double potential = 0.0;                     // J: U + U_g at the trap
    double radiationPotential = 0.0;            // J: U alone
    Eigen::Matrix3d stiffness = Eigen::Matrix3d::Zero();  // N/m: the Hessian of U
    Vec3 stiffnessValues = Vec3::Zero();        // N/m, ascending (over the searched axes)
    Eigen::Matrix3d axes = Eigen::Matrix3d::Identity();   // the eigenvectors, by column
    Vec3 naturalFrequencies = Vec3::Zero();     // Hz: sqrt(k / (m + added mass)) / (2 pi)
    Vec3 dampingRatios = Vec3::Zero();          // Stokes drag / (2 sqrt(k (m + added mass)))
    double depth = 0.0;                         // J: the lowest barrier, to the grid's resolution
    std::string escape;                         // "over a saddle inside the region" or "through the region's edge"
    double holdingForce = 0.0;                  // N: the largest upward radiation force within half a wavelength below
    double holdingRatio = 0.0;                  // holdingForce / weight (0 without gravity)
    double escapeForce = 0.0;                   // N: the largest restoring force along the weakest axis
    double escapeFlowSpeed = 0.0;               // m/s: the uniform flow whose drag equals it
    double thermalRatio = 0.0;                  // depth / (k_B T)
    double thermalSpread = 0.0;                 // m: sqrt(k_B T / k) along the weakest axis
    int gridIndex = -1;
};

struct TrapSearch {
    std::vector<Trap> traps;  // deepest first
    Vec3 weight = Vec3::Zero();   // N: the buoyant weight (m - m_fluid) g
    double spacing = 0.0;
    long points = 0;
    int searchedAxes = 0;
    double temperatureK = 293.15;
    std::vector<std::string> notes;
    nlohmann::json toJson() const;
};

Result<TrapSearch> findTraps(const RadiationForceModel& model, const acoustics::FieldEvaluator& field, const TrapSearchRegion& region,
                             const Vec3& gravity, double temperatureK = 293.15, JobContext* context = nullptr);

}  // namespace resonant::coupling
