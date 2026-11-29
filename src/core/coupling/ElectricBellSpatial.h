#pragma once

// The Electric Bell, spatially resolved (REQ-CHAT-20261128-065, RES-BELL-018, -019): the
// resonator as a three-dimensional piezoelectric body (mechanics/PiezoelectricSolid,
// 20-node coupled elements) under the source's pressure, and the source's field
// sampled in space.
//
// What is resolved in space:
// - the structure: displacement at every node, in the layers and through their
//   thickness, with the electric potential of the piezoelectric layer, the
//   electrodes as equipotential faces, and the load on the terminals - solved
//   together (two-way) by the existing finite-element formulation;
// - at every element's centre: strain and stress, and in the piezoelectric layer
//   the electric field, the electric displacement and the polarization, from the
//   harmonic solution (amplitudes) and from a static open-circuit solution under
//   the same pressure amplitude;
// - the acoustic pressure of the prescribed source in front of the mounting, with
//   the baffle's image, on a grid, harmonic and at an instant from switch-on, and its
//   time-averaged intensity.
//
// Coordinates: the structural fields are in the resonator's own frame (x along the
// axis from the root, y across, z along the exposed face's normal), and the frame
// places them in the scene, where the source and its field are.
//
// What is not: the air is not solved around the structure, and the structure does
// not load the air (the face's radiation is left out here and said so). The
// pressure on the face is uniform: the blocked pressure at its middle. That is a
// declared approximation; the field's non-uniformity over the face is reported and
// a field that varies by more than the stated limit is refused. The label is
// therefore "spatially resolved", never "fully coupled spatial multiphysics".

#include "acoustics/FieldGrid.h"
#include "acoustics/SourceExcitation.h"
#include "coupling/ElectricBellResponse.h"
#include "mechanics/PiezoelectricSolid.h"

#include <cstdint>
#include <memory>

namespace resonant::coupling {

struct BellSpatialOptions {
    int elementsAlong = 16, elementsAcross = 2;  // of the face
    int elementsThrough = 2;                     // of each layer
    double maxNonUniformity = 0.1;               // of the pressure over the face
    nlohmann::json toJson() const;
};

// The resonator as a layered piezoelectric body in its own frame: x along the beam from
// the clamped root, y across, z along the outward normal of the exposed face.
struct BellSpatialModel {
    mechanics::PiezoelectricBody body;
    mechanics::LayeredSupports supports;
    double lossFactor = 0.0;            // 2 zeta of the reduced model: the same damping at resonance
    std::string loadTerminal;           // empty for a short circuit
    std::vector<std::string> assumptions;
};
// Refused for what the finite-element model cannot represent: a transducer material
// that is not tabulated as a full tensor, two transducer layers in parallel, a
// capacitive load or a rectifier, a support of finite stiffness.
Result<BellSpatialModel> bellSpatialModel(const ElectricBellSystem& system, const BellSpatialOptions& options = {});

// The resonator's frame in the scene. Body x runs along the axis from the root (0 .. L),
// y across the width (0 .. W), z along the exposed face's normal (0 at the shielded back
// face, the total thickness at the exposed face).
struct BellSpatialFrame {
    Vec3 origin = Vec3::Zero();                              // world point of the body's (0, 0, 0)
    Eigen::Matrix3d rotation = Eigen::Matrix3d::Identity();  // columns: the body's axes in world coordinates
    Vec3 worldPoint(const Vec3& body) const { return origin + rotation * body; }
    Vec3 worldVector(const Vec3& body) const { return rotation * body; }
    nlohmann::json toJson() const;
};
BellSpatialFrame bellSpatialFrame(const ElectricBellSystem& system);

struct BellSpatialModes {
    std::vector<double> shortCircuitHz, openCircuitHz;
    double couplingSquared = 0.0;  // (f_oc / f_sc)^2 - 1 of the first mode
};
Result<BellSpatialModes> bellSpatialModes(const ElectricBellSystem& system, int count = 2, const BellSpatialOptions& options = {});

struct BellSpatialResult {
    double frequency = 0.0;  // Hz
    BellFidelity fidelity = BellFidelity::SpatiallyResolved;
    mechanics::LayeredMesh mesh;
    Eigen::VectorXcd displacement;     // every mechanical dof, m (body frame), with the pressure's phase
    Complex tipDisplacement;           // the mean normal deflection of the free end's nodes
    double maxDisplacement = 0.0;      // m, the largest nodal amplitude
    Complex voltage, current, charge;  // at the load terminal (a short: the electrode pair carries no voltage)
    double inputPower = 0.0;           // W, the pressure's work on the face
    double dampingPower = 0.0, loadPower = 0.0;
    double residual = 0.0;             // input - damping - load, W
    bool balanced = false;             // |residual| within 1e-6 of the input
    Complex blockedPressure;           // Pa, at the middle of the face (applied uniformly)
    double nonUniformity = 0.0;        // of the source's field over the face
    BellSpatialFrame frame;            // the body frame in the scene
    // The fields of the harmonic solution (amplitudes, body frame).
    std::vector<Complex> potential;                    // V per node (0 outside the piezoelectric layer)
    std::vector<mechanics::PiezoElementField> fields;  // per element: strain, stress; E, D and P in the piezoelectric layer
    double maxStrain = 0.0;            // the largest axial strain amplitude |S_xx| at an element centre
    double maxStress = 0.0;            // Pa, the largest axial stress amplitude |T_xx|
    double maxElectricField = 0.0;     // V/m, the largest |E| in the piezoelectric layer
    double maxPolarization = 0.0;      // C/m^2, the largest |P|
    // Static fields under the same pressure amplitude, electrodes open (real values).
    std::vector<double> staticPotential;                     // V per node
    double staticOpenVoltage = 0.0;                          // V across the electrodes
    std::vector<mechanics::PiezoElementField> staticFields;  // per element, as above
    double maxVonMises = 0.0;                                // Pa, static
    int nodes = 0, elements = 0;
    std::vector<std::string> assumptions, outsideBoundary, warnings;
    nlohmann::json toJson() const;  // without the nodal arrays
};
// frequencyHz = 0: the source's frequency.
Result<BellSpatialResult> solveBellSpatial(const ElectricBellSystem& system, double frequencyHz = 0.0, const BellSpatialOptions& options = {});

// --- the source's field in space (RES-BELL-019) ------------------------------------------

// The image of the system's source in the baffle's plane (the mounting plane through the
// face): mirrored position and direction. Over a housing there is no image.
acoustics::Excitation bellImageExcitation(const ElectricBellSystem& system);

// The source's sound pressure on a grid, with the image source of a baffle. Points
// behind the mounting plane are not calculated (marked, zero).
Result<std::shared_ptr<acoustics::FieldResult>> bellPressureField(const ElectricBellSystem& system, double frequencyHz, const acoustics::GridFrame& frame,
                                                                  const std::string& name);

// The source's sound pressure at one instant on a grid, from switch-on at t = 0 (the
// wavefront, then the steady field), with the baffle's image. Points behind the mounting
// plane and at the source are not calculated. A lossless medium only (an attenuation has
// no single delay for a waveform).
struct BellPressureSnapshot {
    acoustics::GridFrame frame;
    double time = 0.0;                  // s
    std::vector<float> pressure;        // Pa, instantaneous, per grid point (frame.index)
    std::vector<std::uint8_t> calculated;  // 0: behind the baffle or at the source
    double maxMagnitude = 0.0;          // Pa
    std::vector<std::string> assumptions;
};
Result<BellPressureSnapshot> bellPressureSnapshot(const ElectricBellSystem& system, double time, const acoustics::GridFrame& frame);

// The time-averaged acoustic intensity 1/2 Re(p v*) of the source with its image on a grid,
// W/m^2, at one frequency. Points behind the baffle and at the source are not calculated.
struct BellIntensityField {
    acoustics::GridFrame frame;
    double frequency = 0.0;                // Hz
    std::vector<Vec3> intensity;           // W/m^2 per grid point (frame.index)
    std::vector<std::uint8_t> calculated;  // 0: behind the baffle or at the source
    double maxMagnitude = 0.0;             // W/m^2
    std::vector<std::string> assumptions;
};
Result<BellIntensityField> bellIntensityField(const ElectricBellSystem& system, double frequencyHz, const acoustics::GridFrame& frame);

}  // namespace resonant::coupling
