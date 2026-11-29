#pragma once

// The Electric Bell: an acoustic source, the air between, a mechanical resonator
// carrying a piezoelectric transducer, and an electrical circuit
// (REQ-CHAT-20261128-057, RES-BELL-001..003, ADR-000242).
//
//   acoustic source -> acoustic field -> mechanical resonator -> piezoelectric
//   transducer -> electrical circuit -> useful electrical output
//
// This file is the system's definition: every stage as parameters in SI units,
// one JSON form, a validation that refuses what the models cannot represent, a
// reference configuration, and the parameters by path so that a study or a user
// changes a dimension, a material constant or the load without rewriting the
// model. The stages are general (a source, a medium, a layered resonator, a
// transducer, a load network): the bell is one configuration of them, not a
// model of its own.
//
// The reference resonator is a layered cantilever with a piezoelectric layer
// (mechanics/PiezoelectricBeam). Its exposed face receives the sound; its back
// face is shielded - by the rigid baffle it is set in, or by a sealed housing
// small against the wavelength - because a strip open to the same field on both
// faces receives no net first-order load. The mounting is therefore part of the
// definition, never implied.
//
// The source is prescribed: its strength is given, and its own dynamics (a
// struck bell's shell modes) are not modelled.

#include "acoustics/SourceExcitation.h"
#include "conversion/LoadCircuit.h"
#include "coupling/AcousticLoading.h"
#include "foundation/Result.h"
#include "foundation/Types.h"
#include "mechanics/ModalHarvester.h"
#include "mechanics/PiezoelectricBeam.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::coupling {

// What a result computed from the system represents (Part IV.3). The last label
// is used only when every domain and every coupling is spatially resolved.
enum class BellFidelity { ReducedOrder, Modal, SpatiallyResolved, FullyCoupledSpatial };
std::string_view toString(BellFidelity fidelity);
// What the label claims, in a sentence shown with every result.
std::string_view fidelityStatement(BellFidelity fidelity);

struct BellSource {
    std::string model = "monopole";     // monopole, dipole, plane-wave
    std::string waveform = "harmonic";  // harmonic, tone-burst, sweep
    double frequency = 0.0;     // Hz (sweep: the start frequency)
    double endFrequency = 0.0;  // Hz, sweep only
    // Pa, pressure amplitude: of a monopole at 1 m; of a dipole at 1 m on its axis
    // (far-field term); of the plane wave.
    double amplitude = 0.0;
    double phase = 0.0;     // rad, positive leads (e^{+j omega t})
    double duration = 0.0;  // s: the length of a tone burst or sweep (harmonic: unused, 0)
    Vec3 position = Vec3::Zero();      // m, world (plane wave: where the phase is referred to)
    Vec3 direction = Vec3(0, 0, -1);   // the dipole's axis; the plane wave's direction of travel
    Status validate() const;
};

struct BellMedium {
    std::string name;
    double density = 0.0;          // kg/m^3
    double soundSpeed = 0.0;       // m/s
    double attenuation = 0.0;      // Np/m, amplitude attenuation of a travelling wave
    double ambientPressure = 0.0;  // Pa, the static pressure the sound is a small disturbance of
    double impedance() const { return density * soundSpeed; }  // Pa s/m, characteristic
    Status validate() const;
    static BellMedium air20C();  // 1.204 kg/m^3, 343.2 m/s, 101325 Pa, no attenuation
    static BellMedium water20C();  // 998 kg/m^3, 1482 m/s (nominal fresh water), 101325 Pa
    // A medium of the acoustic module, with the ambient pressure it does not carry.
    static BellMedium fromAcoustic(const acoustics::Medium& medium, double ambientPressure);
};

struct BellLayer {
    std::string name, material;  // the material's name is a label: the constants below are what is solved
    double thickness = 0.0;      // m
    double youngsModulus = 0.0;  // Pa (along the beam; s11E^-1 for a piezoelectric layer)
    double poissonRatio = 0.0;
    double density = 0.0;        // kg/m^3
    double lossFactor = 0.0;     // structural loss factor
};

struct BellResonator {
    std::string kind = "cantilever";  // the one reference structure
    double length = 0.0, width = 0.0;  // m
    std::vector<BellLayer> layers;     // from the shielded back face to the exposed face
    double tipMass = 0.0;              // kg
    double dampingRatio = -1.0;        // modal; < 0: from the layers' loss factors (zeta = eta / 2)
    // N m/rad: the rotational stiffness of the support at the root. 0: rigidly clamped.
    // A compliant support is solved by the modal model; the lumped model is clamped.
    double rootStiffness = 0.0;
    // The acoustic mounting: "baffle" (flush in a large rigid baffle: the blocked
    // pressure is twice the incident one) or "housing" (over a sealed housing small
    // against the wavelength: the incident pressure itself).
    std::string mounting = "baffle";
    Vec3 position = Vec3::Zero();   // m, world: the centre of the clamped root
    Vec3 axis = Vec3(1, 0, 0);      // from the root to the tip
    Vec3 normal = Vec3(0, 0, 1);    // out of the exposed face, towards the sound
    Status validate() const;
    double thickness() const;
    Vec3 faceCentre() const;        // the middle of the exposed face (at the root's height)
};

// One electroded piezoelectric layer of the resonator.
struct BellTransducer {
    int layer = 0;               // index into the resonator's layers
    std::string material;        // label of the piezoelectric constants used
    double d31 = 0.0;            // C/N
    double eps33T = 0.0;         // relative permittivity at constant stress
    int poling = +1;             // +1 along the face normal, -1 against it
    double electrodeStart = 0.0, electrodeEnd = 1.0;  // the electrode pair's span along the length, from the root (0..1)
};

// The load network across the transducer's terminals.
struct BellCircuit {
    // open, short, resistive, capacitive, resistive-capacitive (R and C in
    // parallel), rectifier-storage (a diode bridge into a storage capacitor with
    // the resistance as its leakage or load).
    std::string kind = "resistive";
    double resistance = 0.0;          // ohm
    double capacitance = 0.0;         // F
    double storageCapacitance = 0.0;  // F
    double diodeDrop = 0.0;           // V per conducting diode
    Status validate() const;
    bool linear() const { return kind != "rectifier-storage"; }
};

struct ElectricBellSystem {
    std::string id, name, description;
    BellSource source;
    BellMedium medium;
    BellResonator resonator;
    std::vector<BellTransducer> transducers;
    std::string connection = "single";  // single, series, parallel (two transducer layers)
    BellCircuit circuit;
    std::string provenance;  // where the numbers come from

    Status validate() const;
    nlohmann::json toJson() const;
    static Result<ElectricBellSystem> fromJson(const nlohmann::json& j);
    // The reference configuration (docs/physics/ELECTRIC_BELL.md): a monopole in
    // air half a metre in front of a baffled brass / PZT-5A unimorph, driven at
    // the unimorph's short-circuit resonance into a matched resistor.
    static ElectricBellSystem reference();
};

// A parameter of the system by path ("source.frequency", "resonator.layers.1.thickness",
// "circuit.resistance", ...): what a sweep, an optimization or a form edits.
struct BellParameter {
    std::string path, label, group, unit;  // group: acoustic, mechanical, piezoelectric, electrical
    double value = 0.0;
    double minimum = 0.0;         // the value may not go below this
    bool minimumExclusive = false;
};
std::vector<BellParameter> bellParameters(const ElectricBellSystem& system);
Result<double> bellParameter(const ElectricBellSystem& system, const std::string& path);
// A copy with one parameter changed; refused when the path is unknown or the
// changed system is invalid (the original is never altered).
Result<ElectricBellSystem> withBellParameter(const ElectricBellSystem& system, const std::string& path, double value);

// What follows from the definition alone, before anything is solved: the
// resonator's lumped single-mode properties and the acoustic geometry.
struct BellDescription {
    mechanics::HarvesterSpec spec;    // the resonator as the lumped cantilever model sees it
    mechanics::HarvesterModel model;  // m, k, c, theta, C, short- and open-circuit frequencies
    double mass = 0.0;                // kg, the beam's (without the tip mass)
    double faceArea = 0.0;            // m^2, the exposed face
    double electrodeArea = 0.0;       // m^2, one electrode of each transducer layer, summed
    double distance = 0.0;            // m, source to the middle of the face (plane wave: 0)
    double wavelength = 0.0;          // m, at the source frequency
    double compactness = 0.0;         // k L: the resonator's length against the wavelength
    double blockedPressureFactor = 0.0;  // 2 (baffle) or 1 (housing)
    double matchedResistance = 0.0;   // ohm, 1 / (omega_sc C): the resistive load of highest power near resonance for weak coupling
    BellFidelity fidelity = BellFidelity::ReducedOrder;
    std::vector<std::string> assumptions;       // of the definition and the lumped model
    std::vector<std::string> outsideBoundary;   // pathways the definition does not represent
    nlohmann::json toJson() const;
};
Result<BellDescription> describeBell(const ElectricBellSystem& system);

// --- the acoustic stage (REQ-CHAT-20261128-058, RES-BELL-004..006) --------------------

// The system's source, medium and exposed face as the acoustic and coupling modules take them.
acoustics::Excitation bellExcitation(const ElectricBellSystem& system);
acoustics::Medium bellMedium(const ElectricBellSystem& system);
ExposedFace bellFace(const ElectricBellSystem& system);
// The static tip-load shape of the lumped cantilever, (3 s^2 - s^3) / 2: the deflection per
// unit tip deflection at s = x / L.
double bellStaticShape(double s);

// What the prescribed source puts on the resonator's face at one frequency, and what the
// face radiates back: the acoustic end of the chain, before any structure is solved.
struct BellAcousticLoad {
    double frequency = 0.0;        // Hz
    FaceLoad load;                 // on the lumped model's shape
    bool radiationKnown = false;   // false when the face is not short against the wavelength
    FaceRadiation radiation;
    double sourcePower = 0.0;      // W radiated by the source into a free field (plane wave: 0)
    double soundPressureLevel = 0.0;  // dB re 20 uPa (rms), incident, at the middle of the face
    double linearity = 0.0;        // the blocked pressure amplitude over the ambient pressure
    double impedance = 0.0;        // Pa s/m, the medium's characteristic impedance
    std::vector<std::string> warnings;
    nlohmann::json toJson() const;
};
// frequencyHz = 0: the source's own frequency.
Result<BellAcousticLoad> bellAcousticLoad(const ElectricBellSystem& system, double frequencyHz = 0.0, int pointsAlong = 16, int pointsAcross = 4);

// --- the resonator's modes (REQ-CHAT-20261128-059, RES-BELL-007, -008) ----------------------

// The resonator with several bending modes: frequencies, shapes, modal masses and
// stiffnesses, and each mode's piezoelectric coupling, with the support's compliance.
Result<mechanics::ModalHarvesterModel> bellModalModel(const ElectricBellSystem& system, int modes);

// --- the transducer's material (REQ-CHAT-20261128-060, RES-BELL-009) ---------------------

// A copy in which a transducer and its layer take their constants from a tabulated
// piezoelectric material (mechanics/PiezoelectricMaterials): d31 and eps33^T for the
// transducer; 1 / s11^E, -s12^E / s11^E and the density for the layer. The layer's loss
// factor and thickness are kept. Refused for an unknown material or transducer.
Result<ElectricBellSystem> withTransducerMaterial(const ElectricBellSystem& system, int transducer, const std::string& material);

// --- the load circuit (REQ-CHAT-20261128-061, RES-BELL-010) -----------------------------------

// The system's circuit as the conversion module's load network.
conversion::LoadCircuit bellCircuit(const ElectricBellSystem& system);

}  // namespace resonant::coupling
