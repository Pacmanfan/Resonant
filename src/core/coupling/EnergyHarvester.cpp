#include "coupling/EnergyHarvester.h"

#include "acoustics/SourceExcitation.h"
#include "coupling/HarvesterMaterials.h"
#include "coupling/HarvesterStructures.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <set>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr const char* kFormat = "resonant.energy-harvester";

bool oneOf(const std::string& value, std::initializer_list<const char*> options)
{
    for (const char* o : options)
        if (value == o)
            return true;
    return false;
}

bool sameValue(double a, double b)
{
    return std::abs(a - b) <= 1e-9 * std::max(std::abs(a), std::abs(b));
}

json quantity(double value, const char* unit)
{
    return {{"value", value}, {"unit", unit}};
}

// The face's displaced volume per unit tip deflection with the lumped model's static shape (3 s^2 - s^3) / 2:
// its mean over the length is 3/8 (the cavity chain's constant).
double displacedArea(const BellResonator& r)
{
    return 0.375 * r.length * r.width;
}

}  // namespace

// --- the stages ------------------------------------------------------------------------------

std::string_view toString(HarvesterStage stage)
{
    switch (stage) {
    case HarvesterStage::Source: return "source";
    case HarvesterStage::Collection: return "collection";
    case HarvesterStage::Structure: return "structure";
    case HarvesterStage::Resonator: return "resonator";
    case HarvesterStage::Material: return "material";
    case HarvesterStage::Transducer: return "transducer";
    case HarvesterStage::Load: return "load";
    case HarvesterStage::Conditioning: return "conditioning";
    case HarvesterStage::Boundary: return "boundary";
    }
    return "unknown";
}

const std::vector<HarvesterStage>& harvesterStages()
{
    static const std::vector<HarvesterStage> all = {HarvesterStage::Source,     HarvesterStage::Collection, HarvesterStage::Structure,
                                                    HarvesterStage::Resonator,  HarvesterStage::Material,   HarvesterStage::Transducer,
                                                    HarvesterStage::Load,       HarvesterStage::Conditioning, HarvesterStage::Boundary};
    return all;
}

std::optional<HarvesterStage> harvesterStageFrom(std::string_view name)
{
    for (HarvesterStage s : harvesterStages())
        if (toString(s) == name)
            return s;
    return std::nullopt;
}

std::string_view toString(ParameterBasis basis)
{
    switch (basis) {
    case ParameterBasis::Assumed: return "assumed";
    case ParameterBasis::Literature: return "literature";
    case ParameterBasis::Measured: return "measured";
    case ParameterBasis::Derived: return "derived";
    }
    return "unknown";
}

std::optional<ParameterBasis> parameterBasisFrom(std::string_view name)
{
    for (ParameterBasis b : {ParameterBasis::Assumed, ParameterBasis::Literature, ParameterBasis::Measured, ParameterBasis::Derived})
        if (toString(b) == name)
            return b;
    return std::nullopt;
}

std::string_view toString(HarvesterFidelity fidelity)
{
    switch (fidelity) {
    case HarvesterFidelity::Analytical: return "analytical";
    case HarvesterFidelity::ReducedOrder: return "reduced-order";
    case HarvesterFidelity::Homogenized: return "homogenized";
    case HarvesterFidelity::SpatiallyResolved: return "spatially resolved";
    case HarvesterFidelity::FullyCoupled: return "fully coupled";
    case HarvesterFidelity::PartiallyCoupled: return "partially coupled";
    case HarvesterFidelity::Experimental: return "experimental";
    case HarvesterFidelity::Calibrated: return "calibrated";
    case HarvesterFidelity::IndependentlyValidated: return "independently validated";
    }
    return "unknown";
}

std::string_view fidelityStatement(HarvesterFidelity fidelity)
{
    switch (fidelity) {
    case HarvesterFidelity::Analytical:
        return "a closed form of the stated idealization";
    case HarvesterFidelity::ReducedOrder:
        return "lumped or few-mode models: no field is solved in space";
    case HarvesterFidelity::Homogenized:
        return "effective properties stand for a microstructure that is not resolved, valid while the structure is small against the "
               "wavelength and the deformation's scale";
    case HarvesterFidelity::SpatiallyResolved:
        return "the stage's fields are solved in space";
    case HarvesterFidelity::FullyCoupled:
        return "every domain resolved in space and every junction two-way";
    case HarvesterFidelity::PartiallyCoupled:
        return "at least one junction is one-way or prescribed, or a domain is not resolved in space";
    case HarvesterFidelity::Experimental:
        return "measured, with the measurement's uncertainty";
    case HarvesterFidelity::Calibrated:
        return "model parameters fitted to measurements: agreement with those measurements is not a validation";
    case HarvesterFidelity::IndependentlyValidated:
        return "agreement with measurements that were not used to calibrate the model";
    }
    return "";
}

// --- the definition --------------------------------------------------------------------------

Status HarvesterCollector::validate() const
{
    if (!oneOf(kind, {"baffle", "housing", "helmholtz"}))
        return Status::failure("the collector is 'baffle', 'housing' or 'helmholtz'");
    if (kind == "helmholtz") {
        if (Status v = helmholtz.validate(); !v)
            return Status::failure("the Helmholtz collector: " + v.message());
        if (!helmholtz.flanged)
            return Status::failure("the Helmholtz collector's neck opens flush in a rigid wall (flanged): an unflanged neck is not part of the device");
    }
    return Status::success();
}

Status HarvesterStructure::validate() const
{
    if (!oneOf(kind, {"none", "duct", "horn", "resonator-duct", "layered"}))
        return Status::failure("the acoustic structure '" + kind + "' is not implemented: none, duct, horn, resonator-duct, layered");
    if (!parameters.is_object())
        return Status::failure("an acoustic structure's parameters are a JSON object");
    return Status::success();
}

Status HarvesterBoundary::validate() const
{
    if (!oneOf(inflow, {"aperture", "face"}))
        return Status::failure("the boundary's inflow surface is 'aperture' or 'face'");
    if (!oneOf(incidentReference, {"available", "aperture"}))
        return Status::failure("the incident reference is 'available' or 'aperture'");
    if (!(interval >= 0.0) || !std::isfinite(interval))
        return Status::failure("the boundary's interval is zero (one period) or a positive time");
    return Status::success();
}

const HarvesterParameterSource* HarvesterDevice::sourceOf(const std::string& path) const
{
    for (const auto& s : sources)
        if (s.path == path)
            return &s;
    return nullptr;
}

namespace {

// The collector's parameters by path (the medium's density and speed of sound are the device's).
struct CollectorRule {
    const char* path;
    const char* label;
    double manipulators::HelmholtzSpec::*member;
};
const CollectorRule kCollectorRules[] = {
    {"collector.helmholtz.cavityRadius", "Cavity radius", &manipulators::HelmholtzSpec::cavityRadius},
    {"collector.helmholtz.cavityLength", "Cavity length", &manipulators::HelmholtzSpec::cavityLength},
    {"collector.helmholtz.neckRadius", "Neck radius", &manipulators::HelmholtzSpec::neckRadius},
    {"collector.helmholtz.neckLength", "Neck length", &manipulators::HelmholtzSpec::neckLength},
    {"collector.helmholtz.viscosity", "Dynamic viscosity of the medium", &manipulators::HelmholtzSpec::viscosity},
};

std::string stageOfGroup(const BellParameter& p)
{
    if (p.group == "acoustic")
        return "source";
    if (p.group == "mechanical")
        return "resonator";
    if (p.group == "piezoelectric")
        return "transducer";
    if (p.path == "circuit.storageCapacitance" || p.path == "circuit.diodeDrop")
        return "conditioning";
    return "load";
}

}  // namespace

Status HarvesterDevice::validate() const
{
    if (Status v = system.validate(); !v)
        return v;
    if (Status v = collector.validate(); !v)
        return v;
    if (Status v = structure.validate(); !v)
        return v;
    if (Status v = boundary.validate(); !v)
        return v;
    const BellResonator& r = system.resonator;
    if (collector.kind == "baffle" && r.mounting != "baffle")
        return Status::failure("the baffle collector needs the resonator mounted in the baffle");
    if (collector.kind == "housing" && r.mounting != "housing")
        return Status::failure("the housing collector needs the resonator mounted over its housing");
    if (collector.kind == "helmholtz") {
        if (r.mounting != "baffle")
            return Status::failure("behind a Helmholtz resonator the cantilever is part of the cavity's rigid back wall: its mounting is 'baffle'");
        const auto& h = collector.helmholtz;
        if (!sameValue(h.density, system.medium.density) || !sameValue(h.soundSpeed, system.medium.soundSpeed))
            return Status::failure("the Helmholtz collector is filled with the device's medium: its density and speed of sound must be the medium's");
        if (r.rootStiffness > 0.0)
            return Status::failure("the cantilever behind the Helmholtz resonator is solved rigidly clamped: a support of finite stiffness is not "
                                   "solved with the cavity");
        if (!system.circuit.linear())
            return Status::failure("the cantilever behind the Helmholtz resonator is solved with a linear load: the rectifier into storage is solved "
                                   "behind the baffle or the housing collector only");
        const double halfDiagonal = 0.5 * std::hypot(r.length, r.width);
        if (halfDiagonal > h.cavityRadius)
            return Status::failure("the cantilever (" + std::to_string(r.length * 1e3).substr(0, 5) + " mm x " +
                                   std::to_string(r.width * 1e3).substr(0, 5) + " mm) does not fit in the cavity's back wall of radius " +
                                   std::to_string(h.cavityRadius * 1e3).substr(0, 5) + " mm");
    }
    if (!cavityResonators.empty()) {
        if (collector.kind != "helmholtz")
            return Status::failure("further cantilevers sit in a Helmholtz cavity's back wall: the collector must be 'helmholtz'");
        double area = r.length * r.width;
        std::set<std::string> ids = {system.id};
        for (const auto& c : cavityResonators) {
            if (Status v = c.validate(); !v)
                return Status::failure("a further cantilever: " + v.message());
            if (c.id.empty() || !ids.insert(c.id).second)
                return Status::failure("every cantilever in the cavity needs its own id");
            if (!sameValue(c.medium.density, system.medium.density) || !sameValue(c.medium.soundSpeed, system.medium.soundSpeed))
                return Status::failure("a further cantilever is in the device's medium");
            if (c.resonator.rootStiffness > 0.0)
                return Status::failure("a further cantilever is solved rigidly clamped: a support of finite stiffness is not solved with the cavity");
            if (!c.circuit.linear())
                return Status::failure("a further cantilever is solved with a linear load: the rectifier is not solved with the cavity");
            if (0.5 * std::hypot(c.resonator.length, c.resonator.width) > collector.helmholtz.cavityRadius)
                return Status::failure("the cantilever '" + c.id + "' does not fit in the cavity's back wall");
            area += c.resonator.length * c.resonator.width;
        }
        const double wall = kPi * collector.helmholtz.cavityRadius * collector.helmholtz.cavityRadius;
        if (area > wall)
            return Status::failure("the cantilevers' faces together are larger than the cavity's back wall");
    }
    if (structure.kind != "none") {
        auto net = structureNetwork(structure, system.medium);
        if (!net)
            return Status::failure(net.message());
        const double exit = net.value().exitRadius;
        if (collector.kind == "helmholtz" && collector.helmholtz.neckRadius > exit)
            return Status::failure("the Helmholtz neck is wider than the structure's end it opens into");
        if (collector.kind != "helmholtz" && 0.5 * std::hypot(r.length, r.width) > exit)
            return Status::failure("the cantilever's face does not fit in the structure's end it closes");
    }
    std::set<int> layers;
    for (const auto& a : architecture) {
        if (a.layer < 0 || a.layer >= int(r.layers.size()))
            return Status::failure("an architecture names a layer the resonator does not have");
        if (!layers.insert(a.layer).second)
            return Status::failure("two architectures name the same layer");
        if (a.kind != "homogeneous")
            for (const auto& tr : system.transducers)
                if (tr.layer == a.layer)
                    return Status::failure("a transducer layer is homogeneous: its piezoelectric constants are those of one material");
        if (auto arch = architectedLayer(r.layers[size_t(a.layer)], a); !arch)
            return Status::failure("the layer " + std::to_string(a.layer) + ": " + arch.message());
    }
    std::set<std::string> paths, known;
    for (const auto& p : bellParameters(system))
        known.insert(p.path);
    for (const auto& c : kCollectorRules)
        known.insert(c.path);
    known.insert("boundary.interval");
    for (const auto& s : sources) {
        if (!known.count(s.path))
            return Status::failure("the basis of '" + s.path + "' is stated, but the device has no such parameter");
        if (!paths.insert(s.path).second)
            return Status::failure("the basis of '" + s.path + "' is stated twice");
    }
    return Status::success();
}

json HarvesterDevice::toJson() const
{
    json arch = json::array();
    for (const auto& a : architecture)
        arch.push_back({{"layer", a.layer}, {"kind", a.kind}, {"basis", a.basis}, {"parameters", a.parameters}});
    json src = json::array();
    for (const auto& s : sources)
        src.push_back({{"path", s.path}, {"basis", std::string(toString(s.basis))}, {"source", s.source}});
    json cavity = json::array();
    for (const auto& c : cavityResonators)
        cavity.push_back(c.toJson());
    const auto& h = collector.helmholtz;
    return {{"format", kFormat},
            {"version", 1},
            {"id", id},
            {"name", name},
            {"description", description},
            {"revision", revision},
            {"provenance", provenance},
            {"system", system.toJson()},
            {"collector",
             {{"kind", collector.kind},
              {"helmholtz",
               {{"cavityRadius", h.cavityRadius}, {"cavityLength", h.cavityLength}, {"neckRadius", h.neckRadius}, {"neckLength", h.neckLength},
                {"innerCorrection", h.innerCorrection}, {"radiationLoss", h.radiationLoss}, {"viscousLoss", h.viscousLoss},
                {"viscosity", h.viscosity}}}}},
            {"structure", {{"kind", structure.kind}, {"parameters", structure.parameters}}},
            {"architecture", arch},
            {"boundary", {{"inflow", boundary.inflow}, {"incidentReference", boundary.incidentReference}, {"interval", boundary.interval}}},
            {"parameterSources", src},
            {"cavityResonators", cavity}};
}

Result<HarvesterDevice> HarvesterDevice::fromJson(const json& j)
{
    using R = Result<HarvesterDevice>;
    if (!j.is_object())
        return R::failure("an energy harvester is a JSON object");
    if (j.value("format", std::string(kFormat)) != kFormat)
        return R::failure("not an energy harvester (format)");
    if (j.value("version", 1) != 1)
        return R::failure("an energy harvester of an unknown version");
    HarvesterDevice d;
    try {
        d.id = j.value("id", std::string());
        d.name = j.value("name", std::string());
        d.description = j.value("description", std::string());
        d.revision = j.value("revision", std::string("1"));
        d.provenance = j.value("provenance", std::string());
        if (!j.contains("system"))
            return R::failure("an energy harvester needs its system (source, medium, resonator, transducers, circuit)");
        auto system = ElectricBellSystem::fromJson(j.at("system"));
        if (!system.ok())
            return R::failure("the harvester's system: " + system.message());
        d.system = system.take();
        const json c = j.value("collector", json::object());
        d.collector.kind = c.value("kind", d.collector.kind);
        const json h = c.value("helmholtz", json::object());
        auto& spec = d.collector.helmholtz;
        spec.cavityRadius = h.value("cavityRadius", 0.0);
        spec.cavityLength = h.value("cavityLength", 0.0);
        spec.neckRadius = h.value("neckRadius", 0.0);
        spec.neckLength = h.value("neckLength", 0.0);
        spec.innerCorrection = h.value("innerCorrection", true);
        spec.radiationLoss = h.value("radiationLoss", true);
        spec.viscousLoss = h.value("viscousLoss", true);
        spec.viscosity = h.value("viscosity", spec.viscosity);
        spec.flanged = true;
        spec.density = d.system.medium.density;
        spec.soundSpeed = d.system.medium.soundSpeed;
        const json s = j.value("structure", json::object());
        d.structure.kind = s.value("kind", d.structure.kind);
        d.structure.parameters = s.value("parameters", json::object());
        for (const json& a : j.value("architecture", json::array())) {
            HarvesterLayerArchitecture la;
            la.layer = a.value("layer", 0);
            la.kind = a.value("kind", la.kind);
            la.basis = a.value("basis", std::string());
            la.parameters = a.value("parameters", json::object());
            d.architecture.push_back(std::move(la));
        }
        const json b = j.value("boundary", json::object());
        d.boundary.inflow = b.value("inflow", d.boundary.inflow);
        d.boundary.incidentReference = b.value("incidentReference", d.boundary.incidentReference);
        d.boundary.interval = b.value("interval", 0.0);
        for (json further : j.value("cavityResonators", json::array())) {
            // Their source and medium are the device's.
            if (further.is_object()) {
                further["source"] = j.at("system").value("source", json::object());
                further["medium"] = j.at("system").value("medium", json::object());
            }
            auto cs = ElectricBellSystem::fromJson(further);
            if (!cs.ok())
                return R::failure("a further cantilever: " + cs.message());
            d.cavityResonators.push_back(cs.take());
        }
        for (const json& p : j.value("parameterSources", json::array())) {
            HarvesterParameterSource ps;
            ps.path = p.value("path", std::string());
            const auto basis = parameterBasisFrom(p.value("basis", std::string()));
            if (!basis)
                return R::failure("the basis of '" + ps.path + "' is assumed, literature, measured or derived");
            ps.basis = *basis;
            ps.source = p.value("source", std::string());
            d.sources.push_back(std::move(ps));
        }
    } catch (const std::exception& e) {
        return R::failure(std::string("the energy harvester cannot be read: ") + e.what());
    }
    if (Status v = d.validate(); !v)
        return R::failure(v.message());
    return d;
}

namespace {

// The cavity's length that puts the lumped Helmholtz resonance at `frequency` (bisection: f0 falls as the
// cavity grows).
Result<double> cavityLengthFor(manipulators::HelmholtzSpec spec, double frequency)
{
    double lo = 1e-4, hi = 2.0;
    auto f0 = [&](double length) {
        spec.cavityLength = length;
        auto a = manipulators::analyzeHelmholtz(spec);
        return a.ok() ? a.value().frequencyHz : std::numeric_limits<double>::quiet_NaN();
    };
    const double flo = f0(lo), fhi = f0(hi);
    if (!std::isfinite(flo) || !std::isfinite(fhi) || !(flo > frequency && fhi < frequency))
        return Result<double>::failure("no cavity length between 0.1 mm and 2 m tunes this neck to the frequency");
    for (int i = 0; i < 100; ++i) {
        const double mid = std::sqrt(lo * hi);
        (f0(mid) > frequency ? lo : hi) = mid;
    }
    return std::sqrt(lo * hi);
}

}  // namespace

HarvesterDevice HarvesterDevice::reference()
{
    HarvesterDevice d;
    d.id = "reh-1";
    d.name = "REH-1: RESONANT Acoustic Energy Harvester";
    d.description = "A plane wave of 100 dB in air meets a Helmholtz resonator whose neck opens in a rigid wall; a brass / PZT-5A unimorph "
                    "cantilever forms part of the cavity's back wall, and the resonator is tuned to it; the cantilever drives a matched resistor.";
    d.revision = "1";
    d.provenance = "illustrative reference design (not a measured device): air at 20 C; handbook brass; PZT-5A from the commonly tabulated constants "
                   "(batches differ by 10-20 %); an assumed sound level, damping ratio and neck and cavity sizes; the drive, the cavity's length and the "
                   "load derived from them";
    // Stages 4, 6, 7: the Electric Bell's reference cantilever, transducer and load.
    ElectricBellSystem bell = ElectricBellSystem::reference();
    d.system = bell;
    d.system.id = "reh-1-system";
    d.system.name = "REH-1 source, cantilever, transducer and load";
    d.system.description = "The plane wave, the cantilever in the cavity's back wall, its PZT-5A layer and the resistive load of REH-1.";
    d.system.provenance = bell.provenance;
    // Stage 1: a plane progressive wave travelling onto the wall, 100 dB re 20 uPa (rms): 2 Pa rms.
    d.system.source.model = "plane-wave";
    d.system.source.waveform = "harmonic";
    d.system.source.amplitude = 2.0 * std::sqrt(2.0);
    d.system.source.position = d.system.resonator.faceCentre();
    d.system.source.direction = -d.system.resonator.normal;
    // Stage 2: the neck 4 mm in radius and 6 mm long, the cavity 30 mm in radius; its length tunes the lumped
    // resonance to the cantilever's short-circuit resonance (the drive), rounded to 0.1 mm.
    d.collector.kind = "helmholtz";
    auto& h = d.collector.helmholtz;
    h.neckRadius = 4e-3;
    h.neckLength = 6e-3;
    h.cavityRadius = 30e-3;
    h.cavityLength = 0.05;
    h.flanged = true;
    h.density = d.system.medium.density;
    h.soundSpeed = d.system.medium.soundSpeed;
    if (auto length = cavityLengthFor(h, d.system.source.frequency); length.ok())
        h.cavityLength = std::round(length.value() * 1e4) / 1e4;
    d.boundary = HarvesterBoundary{};
    for (int i = 0; i < int(d.system.resonator.layers.size()); ++i)
        d.architecture.push_back({i, "homogeneous", i == 0 ? "handbook brass" : "PZT-5A, commonly tabulated constants"});
    using B = ParameterBasis;
    d.sources = {
        {"source.amplitude", B::Assumed, "100 dB re 20 uPa (2 Pa rms): an illustrative loud environment, such as near machinery"},
        {"source.frequency", B::Derived, "the cantilever's short-circuit resonance (single-mode Rayleigh), rounded to 1 Hz"},
        {"source.endFrequency", B::Assumed, "a single tone: no sweep"},
        {"source.phase", B::Assumed, "the reference phase"},
        {"source.duration", B::Assumed, "a steady tone: no burst"},
        {"source.position.0", B::Assumed, "the plane wave's phase is referred to the aperture's centre"},
        {"source.position.1", B::Assumed, "the plane wave's phase is referred to the aperture's centre"},
        {"source.position.2", B::Assumed, "the plane wave's phase is referred to the aperture's centre"},
        {"source.direction.0", B::Assumed, "normal incidence on the wall"},
        {"source.direction.1", B::Assumed, "normal incidence on the wall"},
        {"source.direction.2", B::Assumed, "normal incidence on the wall"},
        {"medium.density", B::Literature, "air at 20 C and 101.325 kPa"},
        {"medium.soundSpeed", B::Literature, "air at 20 C"},
        {"medium.ambientPressure", B::Literature, "standard atmosphere"},
        {"medium.attenuation", B::Assumed, "no absorption along the way: the device is near the reference plane"},
        {"collector.helmholtz.neckRadius", B::Assumed, "design choice"},
        {"collector.helmholtz.neckLength", B::Assumed, "design choice"},
        {"collector.helmholtz.cavityRadius", B::Assumed, "design choice: the cantilever fits in the cavity's back wall"},
        {"collector.helmholtz.cavityLength", B::Derived, "the lumped Helmholtz resonance at the drive, rounded to 0.1 mm"},
        {"collector.helmholtz.viscosity", B::Literature, "air at 20 C"},
        {"resonator.length", B::Assumed, "design choice (the Electric Bell's reference cantilever)"},
        {"resonator.width", B::Assumed, "design choice (the Electric Bell's reference cantilever)"},
        {"resonator.tipMass", B::Assumed, "none"},
        {"resonator.dampingRatio", B::Assumed, "a stated modal damping ratio, typical of a small clamped cantilever"},
        {"resonator.rootStiffness", B::Assumed, "rigidly clamped"},
        {"resonator.layers.0.thickness", B::Assumed, "design choice"},
        {"resonator.layers.0.youngsModulus", B::Literature, "handbook brass"},
        {"resonator.layers.0.poissonRatio", B::Literature, "handbook brass"},
        {"resonator.layers.0.density", B::Literature, "handbook brass"},
        {"resonator.layers.0.lossFactor", B::Assumed, "typical of brass"},
        {"resonator.layers.1.thickness", B::Assumed, "design choice"},
        {"resonator.layers.1.youngsModulus", B::Literature, "PZT-5A, 1 / s11E, commonly tabulated"},
        {"resonator.layers.1.poissonRatio", B::Literature, "PZT-5A, commonly tabulated"},
        {"resonator.layers.1.density", B::Literature, "PZT-5A, commonly tabulated"},
        {"resonator.layers.1.lossFactor", B::Assumed, "typical of a soft PZT"},
        {"transducers.0.d31", B::Literature, "PZT-5A, commonly tabulated (batches differ by 10-20 %)"},
        {"transducers.0.eps33T", B::Literature, "PZT-5A, commonly tabulated"},
        {"transducers.0.poling", B::Assumed, "along the exposed face's normal"},
        {"transducers.0.electrodeStart", B::Assumed, "full-length electrodes"},
        {"transducers.0.electrodeEnd", B::Assumed, "full-length electrodes"},
        {"circuit.resistance", B::Derived, "matched to the transducer's capacitance at the drive, 1 / (omega C), two significant figures"},
        {"circuit.capacitance", B::Assumed, "no load capacitance"},
        {"circuit.storageCapacitance", B::Assumed, "no storage"},
        {"circuit.diodeDrop", B::Assumed, "no rectifier"},
        {"boundary.interval", B::Assumed, "one period of the steady state"},
    };
    return d;
}

// --- parameters by path ----------------------------------------------------------------------

std::vector<HarvesterParameter> harvesterParameters(const HarvesterDevice& device)
{
    std::vector<HarvesterParameter> out;
    auto add = [&](BellParameter p, std::string stage) {
        HarvesterParameter hp;
        hp.parameter = std::move(p);
        hp.stage = std::move(stage);
        if (const auto* s = device.sourceOf(hp.parameter.path)) {
            hp.basis = s->basis;
            hp.source = s->source;
        }
        out.push_back(std::move(hp));
    };
    for (const auto& p : bellParameters(device.system)) {
        const std::string stage = stageOfGroup(p);
        add(p, stage);
    }
    if (device.collector.kind == "helmholtz")
        for (const auto& c : kCollectorRules) {
            BellParameter p;
            p.path = c.path;
            p.label = c.label;
            p.group = "acoustic";
            p.unit = std::string_view(c.path).ends_with("viscosity") ? "Pa s" : "m";
            p.value = device.collector.helmholtz.*(c.member);
            p.minimum = 0.0;
            p.minimumExclusive = true;
            add(p, "collection");
        }
    BellParameter interval;
    interval.path = "boundary.interval";
    interval.label = "Integration interval (0: one period)";
    interval.group = "accounting";
    interval.unit = "s";
    interval.value = device.boundary.interval;
    add(interval, "boundary");
    return out;
}

Result<double> harvesterParameter(const HarvesterDevice& device, const std::string& path)
{
    for (const auto& p : harvesterParameters(device))
        if (p.parameter.path == path)
            return p.parameter.value;
    return Result<double>::failure("the device has no parameter '" + path + "'");
}

Result<HarvesterDevice> withHarvesterParameter(const HarvesterDevice& device, const std::string& path, double value)
{
    using R = Result<HarvesterDevice>;
    if (!std::isfinite(value))
        return R::failure("'" + path + "' needs a finite value");
    HarvesterDevice changed = device;
    if (path == "boundary.interval") {
        changed.boundary.interval = value;
    } else if (path.rfind("collector.", 0) == 0) {
        const CollectorRule* rule = nullptr;
        for (const auto& c : kCollectorRules)
            if (path == c.path)
                rule = &c;
        if (!rule || device.collector.kind != "helmholtz")
            return R::failure("the device has no parameter '" + path + "'");
        changed.collector.helmholtz.*(rule->member) = value;
    } else {
        auto system = withBellParameter(device.system, path, value);
        if (!system.ok())
            return R::failure(system.message());
        changed.system = system.take();
        // The collector is filled with the device's medium.
        changed.collector.helmholtz.density = changed.system.medium.density;
        changed.collector.helmholtz.soundSpeed = changed.system.medium.soundSpeed;
    }
    if (Status v = changed.validate(); !v)
        return R::failure("'" + path + "' = " + std::to_string(value) + " is refused: " + v.message());
    return changed;
}

// --- one stage at a time -----------------------------------------------------------------------

json harvesterStageJson(const HarvesterDevice& device, HarvesterStage stage)
{
    const json all = device.toJson();
    const json system = all.at("system");
    switch (stage) {
    case HarvesterStage::Source:
        return {{"source", system.at("source")}, {"medium", system.at("medium")}};
    case HarvesterStage::Collection:
        return all.at("collector");
    case HarvesterStage::Structure:
        return all.at("structure");
    case HarvesterStage::Resonator:
        return system.at("resonator");
    case HarvesterStage::Material:
        return all.at("architecture");
    case HarvesterStage::Transducer:
        return {{"transducers", system.at("transducers")}, {"connection", system.at("connection")}};
    case HarvesterStage::Load: {
        const json c = system.at("circuit");
        const bool storage = c.value("kind", std::string()) == "rectifier-storage";
        return {{"kind", storage ? std::string("resistive") : c.value("kind", std::string())},
                {"resistance", c.value("resistance", 0.0)},
                {"capacitance", c.value("capacitance", 0.0)}};
    }
    case HarvesterStage::Conditioning: {
        const json c = system.at("circuit");
        const bool storage = c.value("kind", std::string()) == "rectifier-storage";
        return {{"kind", storage ? "rectifier-storage" : "none"},
                {"storageCapacitance", c.value("storageCapacitance", 0.0)},
                {"diodeDrop", c.value("diodeDrop", 0.0)}};
    }
    case HarvesterStage::Boundary:
        return all.at("boundary");
    }
    return json::object();
}

Result<HarvesterDevice> withHarvesterStage(const HarvesterDevice& device, HarvesterStage stage, const json& form)
{
    using R = Result<HarvesterDevice>;
    if (!form.is_object() && !(stage == HarvesterStage::Material && form.is_array()))
        return R::failure("the " + std::string(toString(stage)) + " stage's form is a JSON object" +
                          (stage == HarvesterStage::Material ? " or an array" : ""));
    // A form names what changes: the stage's other values are kept (a JSON merge patch on the stage's form).
    json patch = form;
    if (form.is_object()) {
        patch = harvesterStageJson(device, stage);
        patch.merge_patch(form);
    }
    json all = device.toJson();
    json& system = all["system"];
    switch (stage) {
    case HarvesterStage::Source:
        if (patch.contains("source"))
            system["source"] = patch.at("source");
        if (patch.contains("medium"))
            system["medium"] = patch.at("medium");
        break;
    case HarvesterStage::Collection:
        all["collector"] = patch;
        // A collector that is the mounting itself takes the resonator's mounting along.
        if (const std::string kind = patch.value("kind", std::string()); kind == "baffle" || kind == "housing")
            system["resonator"]["mounting"] = kind;
        else if (kind == "helmholtz")
            system["resonator"]["mounting"] = "baffle";
        break;
    case HarvesterStage::Structure:
        all["structure"] = patch;
        break;
    case HarvesterStage::Resonator:
        system["resonator"] = patch;
        break;
    case HarvesterStage::Material:
        all["architecture"] = patch.is_array() ? form : patch.value("architecture", json::array());
        break;
    case HarvesterStage::Transducer:
        if (patch.contains("transducers"))
            system["transducers"] = patch.at("transducers");
        if (patch.contains("connection"))
            system["connection"] = patch.at("connection");
        break;
    case HarvesterStage::Load: {
        json& c = system["circuit"];
        const bool storage = c.value("kind", std::string()) == "rectifier-storage";
        const std::string kind = patch.value("kind", std::string("resistive"));
        if (storage && kind != "resistive")
            return R::failure("behind the rectifier the load is the resistance across the storage capacitor: a '" + kind + "' load is not solved there");
        if (!storage)
            c["kind"] = kind;
        if (patch.contains("resistance"))
            c["resistance"] = patch.at("resistance");
        if (patch.contains("capacitance"))
            c["capacitance"] = patch.at("capacitance");
        break;
    }
    case HarvesterStage::Conditioning: {
        json& c = system["circuit"];
        const std::string kind = patch.value("kind", std::string("none"));
        if (kind == "rectifier-storage") {
            if (c.value("kind", std::string()) != "resistive" && c.value("kind", std::string()) != "rectifier-storage")
                return R::failure("the rectifier feeds a storage capacitor with a resistive load across it: set a resistive load first");
            c["kind"] = "rectifier-storage";
        } else if (kind == "none") {
            if (c.value("kind", std::string()) == "rectifier-storage")
                c["kind"] = "resistive";
        } else {
            return R::failure("the conditioning stage is 'none' or 'rectifier-storage' (a diode bridge into a storage capacitor): '" + kind +
                              "' is not implemented");
        }
        if (patch.contains("storageCapacitance"))
            c["storageCapacitance"] = patch.at("storageCapacitance");
        if (patch.contains("diodeDrop"))
            c["diodeDrop"] = patch.at("diodeDrop");
        break;
    }
    case HarvesterStage::Boundary:
        all["boundary"] = patch;
        break;
    }
    auto changed = HarvesterDevice::fromJson(all);
    if (!changed.ok())
        return R::failure("the " + std::string(toString(stage)) + " stage is refused: " + changed.message());
    return changed;
}

// --- what follows from the definition alone -----------------------------------------------------

json HarvesterStageModel::toJson() const
{
    return {{"stage", std::string(toString(stage))},
            {"kind", kind},
            {"model", model},
            {"fidelity", std::string(toString(fidelity))},
            {"coupling", coupling},
            {"statement", statement},
            {"excluded", excluded}};
}

json HarvesterDescription::toJson() const
{
    json st = json::array();
    for (const auto& s : stages)
        st.push_back(s.toJson());
    json params = json::array();
    for (const auto& p : parameters)
        params.push_back({{"path", p.parameter.path},
                          {"label", p.parameter.label},
                          {"stage", p.stage},
                          {"unit", p.parameter.unit},
                          {"value", p.parameter.value},
                          {"basis", p.basis ? std::string(toString(*p.basis)) : std::string("not stated")},
                          {"source", p.source}});
    json j = {{"resonator", resonator.toJson()},
              {"incident",
               {{"frequency", quantity(frequency, "Hz")},
                {"pressureAmplitude", quantity(pressureAmplitude, "Pa")},
                {"pressureRms", quantity(pressureRms, "Pa")},
                {"soundPressureLevel", quantity(soundPressureLevel, "dB re 20 uPa")},
                {"intensity", quantity(intensity, "W/m^2")},
                {"planeWaveIntensity", quantity(planeWaveIntensity, "W/m^2")},
                {"planeWave", planeWave},
                {"wavelength", quantity(wavelength, "m")}}},
              {"aperture",
               {{"kind", apertureKind},
                {"area", quantity(apertureArea, "m^2")},
                {"size", quantity(apertureSize, "m")},
                {"compactness", apertureCompactness},
                {"incidentPower", quantity(incidentPowerOnAperture, "W")},
                {"availableKnown", availableKnown},
                {"availablePower", quantity(availablePower, "W")},
                {"maximumEffectiveArea", quantity(maximumEffectiveArea, "m^2")}}},
              {"stages", st},
              {"fidelity", std::string(toString(fidelity))},
              {"fidelityStatement", std::string(fidelityStatement(fidelity))},
              {"validation", validation},
              {"boundary", boundary},
              {"insideBoundary", insideBoundary},
              {"outsideBoundary", outsideBoundary},
              {"incidentReference", incidentReference},
              {"parameters", params},
              {"assumptions", assumptions},
              {"warnings", warnings}};
    if (helmholtz) {
        const auto& a = *helmholtz;
        j["collector"] = {{"frequency", quantity(a.frequencyHz, "Hz")},
                          {"quality", a.quality},
                          {"qualityRadiation", a.qRadiation},
                          {"qualityViscous", a.qViscous},
                          {"volume", quantity(a.volume, "m^3")},
                          {"neckArea", quantity(a.neckArea, "m^2")},
                          {"effectiveLength", quantity(a.effectiveLength, "m")},
                          {"pressureGainAtResonance", a.pressureGainAtResonance},
                          {"cavityKSize", a.cavityKSize},
                          {"detuning", detuning},
                          {"complianceRatio", complianceRatio},
                          {"fits", fits}};
    }
    return j;
}

Result<HarvesterDescription> describeHarvester(const HarvesterDevice& device)
{
    using R = Result<HarvesterDescription>;
    if (Status v = device.validate(); !v)
        return R::failure(v.message());
    // The cantilever as the solvers see it: its architected layers resolved.
    auto effective = harvesterSystem(device);
    if (!effective)
        return R::failure(effective.message());
    auto bell = describeBell(effective.value());
    if (!bell)
        return R::failure(bell.message());
    HarvesterDescription d;
    d.resonator = bell.take();
    const ElectricBellSystem& s = device.system;
    const BellResonator& r = s.resonator;
    const bool helmholtz = device.collector.kind == "helmholtz";
    const double rhoC = s.medium.impedance();

    // The incident field at the aperture's centre, the structure absent.
    d.frequency = s.source.frequency;
    const double omega = 2.0 * kPi * d.frequency;
    const double k = omega / s.medium.soundSpeed;
    d.wavelength = s.medium.soundSpeed / d.frequency;
    const Vec3 centre = r.faceCentre();
    const acoustics::Excitation e = bellExcitation(s);
    const acoustics::Medium m = bellMedium(s);
    const Complex p = acoustics::excitationPressure(e, m, d.frequency, centre);
    d.pressureAmplitude = std::abs(p);
    d.pressureRms = d.pressureAmplitude / std::sqrt(2.0);
    d.soundPressureLevel = d.pressureRms > 0.0 ? 20.0 * std::log10(d.pressureRms / 20e-6) : -1e300;
    d.intensity = -acoustics::excitationIntensity(e, m, d.frequency, centre).dot(r.normal.normalized());
    d.planeWaveIntensity = d.pressureRms * d.pressureRms / rhoC;
    d.planeWave = s.source.model == "plane-wave";

    // The aperture and the most a compact aperture can take from the wave.
    double blocked = 2.0, radiationDivisor = 2.0 * kPi;  // a simple source in a baffle
    if (helmholtz) {
        d.apertureKind = "neck mouth (flush in a rigid wall)";
        d.apertureArea = device.collector.helmholtz.neckArea();
        d.apertureSize = device.collector.helmholtz.neckRadius;
    } else {
        d.apertureKind = r.mounting == "baffle" ? "exposed face (flush in a rigid baffle)" : "exposed face (over a sealed housing)";
        d.apertureArea = r.length * r.width;
        d.apertureSize = r.length;
        if (r.mounting == "housing") {
            blocked = 1.0;
            radiationDivisor = 4.0 * kPi;
        }
    }
    std::optional<StructureNetwork> network;
    if (device.structure.kind != "none") {
        auto net = structureNetwork(device.structure, s.medium);
        if (!net)
            return R::failure(net.message());
        network = net.take();
        d.apertureKind = "the " + device.structure.kind + "'s mouth (flush in a rigid wall)";
        d.apertureSize = network->mouthRadius;
        d.apertureArea = kPi * d.apertureSize * d.apertureSize;
    }
    d.apertureCompactness = k * d.apertureSize;
    d.incidentPowerOnAperture = d.intensity * d.apertureArea;
    d.availableKnown = d.apertureCompactness < 1.0;
    if (network) {
        // The channel's mouth radiates as a baffled piston of its radius: any size whose channel carries a plane wave.
        d.availableKnown = d.apertureCompactness < 1.84;
        if (d.availableKnown) {
            const Complex z = manipulators::bafflePistonImpedance(d.apertureSize, d.frequency, s.medium.density, s.medium.soundSpeed);
            const double pb = 2.0 * d.pressureAmplitude;
            d.availablePower = pb * pb / (8.0 * z.real());
            d.maximumEffectiveArea = d.intensity > 0.0 ? d.availablePower / d.intensity : 0.0;
        } else {
            d.warnings.push_back("the structure's mouth carries more than a plane wave at this frequency (k a above 1.84): its available power is not reported");
        }
    } else if (d.availableKnown) {
        // |p_b|^2 / (8 R_rad) with the simple source's acoustic radiation resistance rho c k^2 / (2 pi) (baffle) or / (4 pi).
        const double radiationResistance = rhoC * k * k / radiationDivisor;
        const double pb = blocked * d.pressureAmplitude;
        d.availablePower = pb * pb / (8.0 * radiationResistance);
        d.maximumEffectiveArea = d.intensity > 0.0 ? d.availablePower / d.intensity : 0.0;
    } else {
        d.warnings.push_back("the aperture is not small against the wavelength (k a = " + std::to_string(d.apertureCompactness).substr(0, 5) +
                             "): the most it can take from the wave is not the simple source's and is not reported");
    }
    if (!d.planeWave)
        d.warnings.push_back("the source is not a plane progressive wave: its intensity is the active intensity 1/2 Re(p v*) at the aperture's centre, "
                             "not p_rms^2 / (rho c)");

    // The collector.
    if (helmholtz) {
        auto a = manipulators::analyzeHelmholtz(device.collector.helmholtz);
        if (!a)
            return R::failure("the Helmholtz collector: " + a.message());
        d.helmholtz = a.value();
        const double fsc = d.resonator.model.shortCircuitHz;
        d.detuning = fsc > 0.0 ? (a.value().frequencyHz - fsc) / fsc : 0.0;
        const double area = displacedArea(r);
        d.complianceRatio = area * area / d.resonator.model.stiffness / a.value().compliance;
        d.fits = 0.5 * std::hypot(r.length, r.width) <= device.collector.helmholtz.cavityRadius;
        for (const auto& w : a.value().warnings)
            d.warnings.push_back("the Helmholtz collector: " + w);
        if (a.value().bandwidthHz > 0.0 && std::abs(a.value().frequencyHz - fsc) > a.value().bandwidthHz)
            d.warnings.push_back("the Helmholtz resonance lies more than its bandwidth from the cantilever's short-circuit resonance: the two are not tuned "
                                 "to each other");
    }

    // The stages.
    using F = HarvesterFidelity;
    auto stage = [&](HarvesterStage st, std::string kind, std::string model, F fidelity, std::string coupling, std::string statement,
                     std::vector<std::string> excluded) {
        HarvesterStageModel sm;
        sm.stage = st;
        sm.kind = std::move(kind);
        sm.model = std::move(model);
        sm.fidelity = fidelity;
        sm.coupling = std::move(coupling);
        sm.statement = std::move(statement);
        sm.excluded = std::move(excluded);
        d.stages.push_back(std::move(sm));
    };
    stage(HarvesterStage::Source, s.source.model + ", " + s.source.waveform, "acoustics/SourceExcitation", F::Analytical,
          "prescribed: the device does not act back on the source",
          "the incident pressure and particle velocity of a " + s.source.model + " in " + s.medium.name +
              ", free field, linear acoustics; its active intensity at the aperture",
          {"the source's own dynamics and the power it draws", "rooms and reflections by bodies other than the device"});
    if (helmholtz)
        stage(HarvesterStage::Collection, "helmholtz", "manipulators/Helmholtz (lumped) with the two-way cavity chain of coupling/HandBell", F::ReducedOrder,
              "two-way: the cantilever's swept volume loads the cavity",
              "the neck's inertance with its end corrections, the cavity's compliance, the mouth's radiation resistance (a simple source in a baffle) and "
              "the neck's viscous boundary-layer resistance, at the resonator's own resonance; the mouth meets the blocked pressure, twice the incident",
              {"the cavity's own acoustic modes (lumped while k times its size is small)", "thermal losses at the cavity's walls",
               "diffraction at a finite wall", "the resistances' change with frequency away from the resonance"});
    else
        stage(HarvesterStage::Collection, r.mounting, "coupling/AcousticLoading", F::ReducedOrder,
              "two-way: the moving face radiates (a damping on the resonator); the incident field is prescribed",
              r.mounting == "baffle" ? "the blocked pressure (twice the incident) integrated over the face with the mode's shape; the face's radiation "
                                       "resistance as a simple source in a baffle"
                                     : "the incident pressure integrated over the face with the mode's shape; the face's radiation resistance as a "
                                       "simple source in free space",
              {"the fluid's added mass (estimated, not applied)", "a face long against the wavelength (k L above 1)", "diffraction at a finite baffle"});
    if (!network)
        stage(HarvesterStage::Structure, device.structure.kind, "none", F::Analytical, "none", "no acoustic structure: the incident field reaches the collector unchanged",
              {});
    else {
        const std::string kind = device.structure.kind;
        const bool lumped = kind == "resonator-duct" || kind == "horn";
        stage(HarvesterStage::Structure, kind,
              kind == "horn" ? "manipulators/Horn (Webster equation) as a two-port"
              : kind == "resonator-duct" ? "manipulators/ResonatorDuct (Helmholtz side branches, lumped) as two-ports"
                                         : "acoustics/LayeredAcoustics (plane-wave layers) as two-ports",
              lumped ? F::ReducedOrder : F::Analytical, "two-way: the collector's input impedance closes the channel",
              "plane waves through the " + kind + " from its mouth in the wall (a baffled piston) to the collector at its end",
              {"higher-order (cross) modes of the channel", "boundary-layer losses at the channel's walls", "diffraction at a finite wall"});
    }
    stage(HarvesterStage::Resonator, r.kind, "mechanics/PiezoelectricBeam (lumped first mode, Rayleigh's static shape); mechanics/ModalHarvester (modes)",
          F::ReducedOrder, "two-way with the transducer",
          "a layered Euler-Bernoulli cantilever: its first mode (or several Rayleigh-Ritz modes), the tip mass, a modal damping ratio",
          {"plate effects across the width (a narrow beam)", "shear and rotary inertia", "geometric and material nonlinearity"});
    {
        std::string kinds;
        bool homogenized = false, graded = false;
        const BellResonator& raw = device.system.resonator;
        for (int i = 0; i < int(raw.layers.size()); ++i) {
            std::string kind = "homogeneous";
            for (const auto& a : device.architecture)
                if (a.layer == i)
                    kind = a.kind;
            homogenized = homogenized || kind == "lattice";
            graded = graded || kind == "graded";
            kinds += (i ? ", " : "") + raw.layers[size_t(i)].name + ": " + kind;
        }
        const std::string kind = homogenized ? "lattice" : graded ? "graded" : "homogeneous";
        std::vector<std::string> excluded;
        if (homogenized)
            excluded.push_back("the lattice's cells (homogenized: valid while they are small against the layer and the beam)");
        if (graded)
            excluded.push_back("the constituents' microstructure at each depth (mixed by a named method)");
        if (!homogenized && !graded)
            excluded.push_back("microstructure (no lattice, cellular or graded layer in this device)");
        excluded.push_back("variation along the beam (every layer is uniform along its length)");
        stage(HarvesterStage::Material, kind, "coupling/HarvesterMaterials and mechanics/Laminate (the section's bending stiffness and mass)",
              homogenized ? F::Homogenized : F::Analytical, "none",
              "the layers (" + kinds + "); the section's neutral axis, bending stiffness and mass per length from them", excluded);
    }
    stage(HarvesterStage::Transducer, s.connection, "mechanics/PiezoelectricMaterials (bending-layer reduction), lumped theta and clamped capacitance",
          F::ReducedOrder, "two-way with the load (the voltage acts back on the structure)",
          "T1 = Y S1 - e31* E3, D3 = e31* S1 + eps33* E3 of each electroded layer, integrated over its electrode with the mode's curvature",
          {"dielectric and piezoelectric losses", "depolarization and hysteresis", "electrode thickness and stiffness"});
    const bool storage = s.circuit.kind == "rectifier-storage";
    stage(HarvesterStage::Load, storage ? std::string("resistive") : s.circuit.kind, "conversion/LoadCircuit", F::Analytical, "two-way with the transducer",
          "a linear network across the terminals; its resistor is the useful output", {"the leads' and electrodes' resistance", "inductive loads"});
    stage(HarvesterStage::Conditioning, storage ? "rectifier-storage" : "none", storage ? "conversion/LoadCircuit (rectifier into storage)" : "none",
          storage ? F::ReducedOrder : F::Analytical, storage ? "two-way (the bridge conducts by the voltage)" : "none",
          storage ? "ideal diodes with a constant forward drop into a storage capacitor with a resistive load; in time only"
                  : "no conditioning: the load is across the transducer",
          storage ? std::vector<std::string>{"DC-DC conversion, batteries and supercapacitor models", "diode capacitance, leakage and recovery"}
                  : std::vector<std::string>{});
    stage(HarvesterStage::Boundary, device.boundary.inflow, "accounting/ (ledger) and conversion/ConversionStage (stages and their joins)", F::Analytical,
          "none", "the control volume and the reference of the efficiencies (below)", {});

    // The device as a whole: the source is prescribed and no domain is resolved in space.
    d.fidelity = F::PartiallyCoupled;
    d.validation = "unvalidated against experiment: no measurement of this device exists, and every result is a calculation";
    if (device.boundary.inflow == "aperture") {
        d.boundary = helmholtz
                         ? "The control volume encloses the Helmholtz resonator, the cantilever, its transducer and the circuit. Energy enters it as the work "
                           "of the blocked incident pressure on the air moving in the neck's mouth, and leaves it as sound re-radiated by the mouth, heat in "
                           "the neck's boundary layer, in the structure and in the circuit, and energy in the load."
                         : "The control volume encloses the cantilever, its transducer and the circuit; its inflow surface is the exposed face. Energy "
                           "enters it as the work of the incident sound on the moving face, and leaves it as sound re-radiated by the face, heat in the "
                           "structure and in the circuit, energy in the load and in the storage capacitor.";
        if (helmholtz)
            d.insideBoundary = {"work of the incident sound at the mouth (input)", "sound re-radiated by the mouth (outgoing)",
                                "viscous loss in the neck (dissipated)", "energy held by the resonator's air (stored)",
                                "work of the cavity's pressure on the cantilever (internal)", "structural damping (dissipated)",
                                "kinetic and elastic energy of the cantilever (stored)", "transfer through the piezoelectric coupling (internal)",
                                "field energy of the transducer and the load's capacitors (stored)", "energy in the load resistor (useful)"};
    } else {
        d.boundary = "The control volume encloses the cantilever, its transducer and the circuit; the collector is outside. Energy enters it as the work "
                     "of the pressure on the cantilever's face (the cavity's, or the blocked incident pressure).";
    }
    if (d.insideBoundary.empty())
        d.insideBoundary = {"work of the sound on the moving face (input)", "sound re-radiated by the face (outgoing)", "structural damping (dissipated)",
                            "kinetic and elastic energy of the cantilever (stored)", "transfer through the piezoelectric coupling (internal)",
                            "field energy of the transducer and the load's capacitors (stored)", "energy in the load resistor (useful)"};
    if (storage)
        d.insideBoundary.push_back("diode loss (dissipated) and the storage capacitor's charge (stored)");
    d.outsideBoundary = {"the source's power and the incident wave that passes by the device (references, not inputs)",
                         "absorption in the medium on the way to the device", "rooms and reflections by other bodies",
                         "dielectric and piezoelectric losses in the transducer (not modelled)", "the resistance of the electrodes and the leads (not modelled)"};
    d.incidentReference = device.boundary.incidentReference == "available"
                              ? "the most a passive receiver of this aperture takes from the wave (I lambda^2 / 2 pi in a rigid wall, I lambda^2 / 4 pi "
                                "over a housing): capture and overall efficiencies referred to it are bounded by one"
                              : "the incident intensity times the aperture's physical area: a resonant collector takes more than that, so the ratios "
                                "referred to it are not bounded by one and are not efficiencies";
    d.parameters = harvesterParameters(device);
    for (const auto& a : d.resonator.assumptions) {
        // Behind a Helmholtz resonator the face meets the cavity's pressure, not the blocked incident one.
        if (helmholtz && (a.find("flush in a large rigid baffle") != std::string::npos || a.find("free field in front of the resonator") != std::string::npos))
            continue;
        d.assumptions.push_back(a);
    }
    if (helmholtz) {
        d.assumptions.push_back("linear acoustics in a homogeneous medium at rest; free field in front of the wall (no room, no reflections)");
        d.assumptions.push_back("the neck's mouth is flush in a large rigid wall and meets twice the incident pressure; the cavity, the neck and the "
                                "cantilever are small against the wavelength");
        d.assumptions.push_back("the cantilever's face displaces 3/8 of its area times the tip deflection (the static shape's mean) and loads the "
                                "cavity with it; its back face is outside the cavity and meets no sound");
    }
    return d;
}

}  // namespace resonant::coupling
