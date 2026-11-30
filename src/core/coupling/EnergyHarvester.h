#pragma once

// The Resonant Energy Harvester (Prompt 33, REQ-CHAT-20261128-114; RES-REH-001..008; ADR-000276):
// a device that captures energy from an incident sound wave and delivers it to an electrical load,
// described as nine replaceable functional stages:
//
//   1 source -> 2 collection -> 3 structure -> 4 resonator -> 5 material -> 6 transducer
//   -> 7 load -> 8 conditioning, inside 9 the measurement and accounting boundary.
//
// The device adds no model of its own for what the application already computes. Stages 1, 4, 6,
// 7 and 8 are the Electric Bell's general stages (coupling/ElectricBell: a prescribed source in a
// medium, a layered cantilever, its piezoelectric layers, the load network and the rectifier into
// storage), held as one ElectricBellSystem and solved by its models. Stage 2 is how the sound
// reaches the resonator: its exposed face flush in a baffle or over a small housing (the bell's
// mountings), or a Helmholtz resonator whose cantilever forms part of its cavity's back wall (the
// lumped resonator of manipulators/Helmholtz and the two-way cavity chain of coupling/HandBell).
// Stage 3 (an acoustic metamaterial or focusing structure) and stage 5 (an architected layer) are
// defined here with the one kind this request supports each ("none", "homogeneous"); later steps of
// the prompt add kinds without changing the definition's form. Stage 9 says where the control
// volume's inflow surface is and what incident power the efficiencies are referred to.
//
// This file is the definition: its JSON form, its validation (what the models cannot represent is
// refused, with the reason), the reference device REH-1, the parameters by path with the basis of
// every value (assumed, literature, measured, derived), the replacement of one stage, and what
// follows from the definition alone: the incident intensity (I = p_rms^2 / (rho c) only for a plane
// progressive wave), the aperture and the most power a compact aperture can take from the wave, the
// collector's tuning, each stage's fidelity and the control volume. The coupled solution is the
// next step's (REQ-CHAT-20261128-115).

#include "coupling/ElectricBell.h"
#include "manipulators/Helmholtz.h"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::coupling {

// --- the stages ------------------------------------------------------------------------------

enum class HarvesterStage { Source, Collection, Structure, Resonator, Material, Transducer, Load, Conditioning, Boundary };
std::string_view toString(HarvesterStage stage);  // source, collection, structure, resonator, material, transducer, load, conditioning, boundary
std::optional<HarvesterStage> harvesterStageFrom(std::string_view name);
// The nine stages in the order energy passes them (the boundary last).
const std::vector<HarvesterStage>& harvesterStages();

// Stage 2: how the incident sound reaches the resonator's exposed face.
struct HarvesterCollector {
    // baffle: the face flush in a large rigid baffle (it meets the blocked pressure, twice the incident);
    // housing: the face over a sealed housing small against the wavelength (it meets the incident pressure);
    // helmholtz: a Helmholtz resonator whose neck opens flush in a large rigid baffle; the cantilever is
    //            part of its cavity's back wall and meets the cavity's pressure.
    std::string kind = "helmholtz";
    manipulators::HelmholtzSpec helmholtz;  // kind helmholtz; its medium is the device's
    Status validate() const;
};

// Stage 3: an acoustic structure between the incident field and the collector.
struct HarvesterStructure {
    std::string kind = "none";  // none, duct, horn, resonator-duct, layered (coupling/HarvesterStructures)
    nlohmann::json parameters = nlohmann::json::object();
    Status validate() const;
};

// Stage 5: what one resonator layer is made of.
struct HarvesterLayerArchitecture {
    int layer = 0;                     // index into the resonator's layers
    std::string kind = "homogeneous";  // homogeneous, graded, lattice (coupling/HarvesterMaterials)
    std::string basis;                 // where they come from
    nlohmann::json parameters = nlohmann::json::object();  // graded: constituents, exponent, sublayers, method; lattice: family, relativeDensity, solid
};

// Stage 9: the measurement and accounting boundary.
struct HarvesterBoundary {
    // aperture: the control volume's inflow surface is the collector's aperture (the neck's mouth, or the
    //           exposed face when the collector is the mounting itself);
    // face:     the resonator's exposed face (the Electric Bell's boundary): the collector lies outside.
    std::string inflow = "aperture";
    // The incident acoustic power the capture and overall efficiencies are referred to:
    // available: the most a passive receiver of this aperture can take from the wave
    //            (I lambda^2 / 2 pi in a baffle, I lambda^2 / 4 pi over a housing; a compact aperture only);
    // aperture:  the incident intensity times the aperture's area. A resonant collector can take more than
    //            that, so a ratio referred to it is not bounded by one and is not called an efficiency.
    std::string incidentReference = "available";
    double interval = 0.0;  // s: a transient's integration interval (0: one period of the steady state)
    Status validate() const;
};

// Where a parameter's value comes from (Prompt 33, section 3).
enum class ParameterBasis { Assumed, Literature, Measured, Derived };
std::string_view toString(ParameterBasis basis);
std::optional<ParameterBasis> parameterBasisFrom(std::string_view name);

struct HarvesterParameterSource {
    std::string path;  // a parameter path of the device (harvesterParameters)
    ParameterBasis basis = ParameterBasis::Assumed;
    std::string source;  // the handbook, the measurement, or the reasoning that gives the value
};

struct HarvesterDevice {
    std::string id, name, description;
    std::string revision = "1";
    std::string provenance;
    // Stages 1, 4, 6, 7, 8: the source and its medium, the resonator, the transducer layers and their
    // connection, the load network with the rectifier into storage when there is one.
    ElectricBellSystem system;
    HarvesterCollector collector;                          // stage 2
    HarvesterStructure structure;                          // stage 3
    std::vector<HarvesterLayerArchitecture> architecture;  // stage 5: one per resonator layer (empty: all homogeneous)
    HarvesterBoundary boundary;                            // stage 9
    std::vector<HarvesterParameterSource> sources;         // the basis of the values (paths not listed: not stated)
    // Further cantilevers in the Helmholtz cavity's back wall (REQ-CHAT-20261128-115): each with its own layers,
    // transducer and load; their source and medium are the device's. They are coupled to the first and to each
    // other through the cavity's air; there is no structural coupling between them.
    std::vector<ElectricBellSystem> cavityResonators;

    Status validate() const;
    nlohmann::json toJson() const;
    static Result<HarvesterDevice> fromJson(const nlohmann::json& j);
    // REH-1, the reference device (docs/physics/ENERGY_HARVESTER.md): a plane wave of 100 dB in air on
    // a Helmholtz resonator in a rigid wall, tuned to the brass / PZT-5A unimorph cantilever in its
    // cavity's back wall, which drives a matched resistor.
    static HarvesterDevice reference();
    const HarvesterParameterSource* sourceOf(const std::string& path) const;
};

// --- parameters by path ----------------------------------------------------------------------

// The device's parameters: the system's (bellParameters, same paths), the collector's
// ("collector.helmholtz.neckRadius", ...) and the boundary's ("boundary.interval"), each with the basis
// of its value.
struct HarvesterParameter {
    BellParameter parameter;  // path, label, group, unit, value, minimum
    std::string stage;        // the stage it belongs to
    std::optional<ParameterBasis> basis;  // empty: the device does not state it
    std::string source;
};
std::vector<HarvesterParameter> harvesterParameters(const HarvesterDevice& device);
Result<double> harvesterParameter(const HarvesterDevice& device, const std::string& path);
// A copy with one parameter changed; refused when the path is unknown or the changed device is invalid.
Result<HarvesterDevice> withHarvesterParameter(const HarvesterDevice& device, const std::string& path, double value);

// --- one stage at a time -----------------------------------------------------------------------

// A stage's JSON form, and a copy of the device with one stage replaced by such a form. The other stages
// are kept as they are; a replacement the device cannot take is refused and the original is unchanged.
// source: the system's source and medium {"source": {...}, "medium": {...}}; collection: the collector;
// structure; resonator: the system's resonator; material: the architecture's array; transducer:
// {"transducers": [...], "connection": ...}; load: {"kind", "resistance", "capacitance"};
// conditioning: {"kind": "none" | "rectifier-storage", "storageCapacitance", "diodeDrop"}; boundary.
nlohmann::json harvesterStageJson(const HarvesterDevice& device, HarvesterStage stage);
Result<HarvesterDevice> withHarvesterStage(const HarvesterDevice& device, HarvesterStage stage, const nlohmann::json& form);

// --- what follows from the definition alone -----------------------------------------------------

// The fidelity of a result, in the prompt's vocabulary (section 20): each label says what is calculated.
enum class HarvesterFidelity {
    Analytical,              // a closed form
    ReducedOrder,            // lumped or few-mode models
    Homogenized,             // effective properties in place of a microstructure
    SpatiallyResolved,       // the fields solved in space
    FullyCoupled,            // every junction two-way and every domain resolved
    PartiallyCoupled,        // at least one junction one-way, or a domain not resolved
    Experimental,            // measured
    Calibrated,              // parameters fitted to measurements
    IndependentlyValidated,  // agreement with measurements not used to calibrate
};
std::string_view toString(HarvesterFidelity fidelity);
std::string_view fidelityStatement(HarvesterFidelity fidelity);

// How one stage is modelled.
struct HarvesterStageModel {
    HarvesterStage stage = HarvesterStage::Source;
    std::string kind;      // the stage's kind in this device
    std::string model;     // the implementation that computes it
    HarvesterFidelity fidelity = HarvesterFidelity::ReducedOrder;
    std::string coupling;  // with the next stage: two-way, one-way, prescribed, none
    std::string statement;            // what is computed
    std::vector<std::string> excluded;  // what is not
    nlohmann::json toJson() const;
};

struct HarvesterDescription {
    BellDescription resonator;  // the cantilever's lumped properties (describeBell of the system)
    // The incident field at the aperture's centre, at the source's frequency.
    double frequency = 0.0;          // Hz
    double pressureAmplitude = 0.0;  // Pa, peak, incident (the structure absent)
    double pressureRms = 0.0;        // Pa
    double soundPressureLevel = 0.0; // dB re 20 uPa
    double intensity = 0.0;          // W/m^2: the active intensity 1/2 Re(p v*) along the face's inward normal
    double planeWaveIntensity = 0.0; // W/m^2: p_rms^2 / (rho c); the intensity only of a plane progressive wave
    bool planeWave = false;          // the source is a plane progressive wave: the two agree
    double wavelength = 0.0;         // m
    // The aperture: the inflow surface of the control volume when the boundary is "aperture".
    std::string apertureKind;        // neck mouth, exposed face
    double apertureArea = 0.0;       // m^2, physical
    double apertureSize = 0.0;       // m: the neck's radius, or half the face's diagonal
    double apertureCompactness = 0.0;  // k times that size
    double incidentPowerOnAperture = 0.0;  // W: intensity times the physical area (a reference, not a bound)
    // The most power any passive receiver of a compact aperture takes from the wave: |p_b|^2 / (8 R_rad)
    // with R_rad that of a simple source (in a baffle or not), I lambda^2 / 2 pi or I lambda^2 / 4 pi.
    bool availableKnown = false;     // false when the aperture is not compact (k a above 1)
    double availablePower = 0.0;     // W
    double maximumEffectiveArea = 0.0;  // m^2: the available power over the intensity
    // The collector (helmholtz).
    std::optional<manipulators::HelmholtzResult> helmholtz;
    double detuning = 0.0;           // (f_Helmholtz - f_sc) / f_sc against the cantilever's short-circuit resonance
    double complianceRatio = 0.0;    // the cantilever's volume compliance a^2 / k against the cavity's (0: no cavity)
    bool fits = true;                // the cantilever fits in the cavity's back wall
    // The stages, the boundary and the claims.
    std::vector<HarvesterStageModel> stages;
    HarvesterFidelity fidelity = HarvesterFidelity::PartiallyCoupled;  // of the device as a whole
    std::string validation;          // against experiment
    std::string boundary;            // the control volume in a sentence
    std::vector<std::string> insideBoundary, outsideBoundary;  // the energy pathways in and outside it
    std::string incidentReference;   // what the capture and overall efficiencies are referred to
    std::vector<HarvesterParameter> parameters;
    std::vector<std::string> assumptions, warnings;
    nlohmann::json toJson() const;
};
Result<HarvesterDescription> describeHarvester(const HarvesterDevice& device);

}  // namespace resonant::coupling
