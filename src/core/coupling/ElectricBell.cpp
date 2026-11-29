#include "coupling/ElectricBell.h"

#include "acoustics/Conventions.h"
#include "acoustics/FieldEvaluator.h"
#include "mechanics/PiezoelectricMaterials.h"

#include <cmath>
#include <numbers>
#include <set>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

bool finite(const Vec3& v)
{
    return std::isfinite(v.x()) && std::isfinite(v.y()) && std::isfinite(v.z());
}

json vecJson(const Vec3& v)
{
    return json::array({v.x(), v.y(), v.z()});
}

Vec3 vecFrom(const json& j, const char* key, const Vec3& fallback)
{
    if (!j.contains(key))
        return fallback;
    const json& a = j.at(key);
    if (!a.is_array() || a.size() != 3)
        throw std::runtime_error(std::string("'") + key + "' is a vector of three numbers");
    return Vec3(a[0].get<double>(), a[1].get<double>(), a[2].get<double>());
}

bool oneOf(const std::string& value, std::initializer_list<const char*> options)
{
    for (const char* o : options)
        if (value == o)
            return true;
    return false;
}

}  // namespace

std::string_view toString(BellFidelity fidelity)
{
    switch (fidelity) {
    case BellFidelity::ReducedOrder: return "reduced-order";
    case BellFidelity::Modal: return "modal";
    case BellFidelity::SpatiallyResolved: return "spatially resolved";
    case BellFidelity::FullyCoupledSpatial: return "fully coupled spatial multiphysics";
    }
    return "reduced-order";
}

std::string_view fidelityStatement(BellFidelity fidelity)
{
    switch (fidelity) {
    case BellFidelity::ReducedOrder:
        return "reduced-order: one lumped mode of the resonator, the field of a prescribed source evaluated on its face, a lumped transducer and "
               "circuit; no field is solved in space";
    case BellFidelity::Modal:
        return "modal: several bending modes of the resonator with their generalized forces and couplings; the acoustic field is that of the "
               "prescribed source, not solved around the structure";
    case BellFidelity::SpatiallyResolved:
        return "spatially resolved: displacement, strain, stress and potential computed in the structure by finite elements under the source's "
               "pressure distribution; the air is not solved around the structure, which does not load the air back";
    case BellFidelity::FullyCoupledSpatial:
        return "fully coupled spatial multiphysics: the acoustic field, the structure, the piezoelectric field and the circuit solved together in space";
    }
    return "";
}

Status BellSource::validate() const
{
    if (!oneOf(model, {"monopole", "dipole", "plane-wave"}))
        return Status::failure("the source model is monopole, dipole or plane-wave, not '" + model + "'");
    if (!oneOf(waveform, {"harmonic", "tone-burst", "sweep"}))
        return Status::failure("the source waveform is harmonic, tone-burst or sweep, not '" + waveform + "'");
    if (!(frequency > 0.0) || !std::isfinite(frequency))
        return Status::failure("the source needs a positive frequency");
    if (!(amplitude >= 0.0) || !std::isfinite(amplitude))
        return Status::failure("the source amplitude is a pressure amplitude, zero or more");
    if (!std::isfinite(phase))
        return Status::failure("the source phase is not finite");
    if (waveform == "harmonic") {
        if (duration != 0.0)
            return Status::failure("a harmonic source is steady: it has no duration (use a tone burst)");
    } else if (!(duration > 0.0) || !std::isfinite(duration)) {
        return Status::failure("a " + waveform + " needs a positive duration");
    }
    if (waveform == "sweep") {
        if (!(endFrequency > 0.0) || !std::isfinite(endFrequency) || endFrequency == frequency)
            return Status::failure("a sweep needs an end frequency that is positive and differs from its start");
    } else if (endFrequency != 0.0) {
        return Status::failure("an end frequency belongs to a sweep only");
    }
    if (!finite(position) || !finite(direction))
        return Status::failure("the source position or direction is not finite");
    if (model != "monopole" && !(direction.norm() > 0.0))
        return Status::failure("a " + model + " needs a direction");
    return Status::success();
}

Status BellMedium::validate() const
{
    if (!(density > 0.0) || !std::isfinite(density))
        return Status::failure("the medium needs a positive density");
    if (!(soundSpeed > 0.0) || !std::isfinite(soundSpeed))
        return Status::failure("the medium needs a positive speed of sound");
    if (!(attenuation >= 0.0) || !std::isfinite(attenuation))
        return Status::failure("the medium's attenuation is zero or more (Np/m)");
    if (!(ambientPressure > 0.0) || !std::isfinite(ambientPressure))
        return Status::failure("the medium needs a positive ambient pressure");
    return Status::success();
}

BellMedium BellMedium::air20C()
{
    BellMedium m;
    m.name = "air at 20 C, 101.325 kPa";
    m.density = 1.204;
    m.soundSpeed = 343.2;
    m.attenuation = 0.0;
    m.ambientPressure = 101325.0;
    return m;
}

double BellResonator::thickness() const
{
    double h = 0.0;
    for (const auto& l : layers)
        h += l.thickness;
    return h;
}

Vec3 BellResonator::faceCentre() const
{
    return position + axis.normalized() * (0.5 * length);
}

Status BellResonator::validate() const
{
    if (kind != "cantilever")
        return Status::failure("the resonator is a cantilever (no other structure has a reduced model here), not '" + kind + "'");
    if (!(length > 0.0) || !(width > 0.0) || !std::isfinite(length) || !std::isfinite(width))
        return Status::failure("the resonator needs a positive length and width");
    if (layers.empty())
        return Status::failure("the resonator needs at least one layer");
    for (const auto& l : layers) {
        const std::string who = "the layer '" + l.name + "'";
        if (!(l.thickness > 0.0) || !std::isfinite(l.thickness))
            return Status::failure(who + " needs a positive thickness");
        if (!(l.youngsModulus > 0.0) || !std::isfinite(l.youngsModulus))
            return Status::failure(who + " needs a positive Young's modulus");
        if (!(l.poissonRatio > -1.0 && l.poissonRatio < 0.5))
            return Status::failure(who + " needs a Poisson ratio between -1 and 0.5");
        if (!(l.density > 0.0) || !std::isfinite(l.density))
            return Status::failure(who + " needs a positive density");
        if (!(l.lossFactor >= 0.0) || !std::isfinite(l.lossFactor))
            return Status::failure(who + " has a negative loss factor");
    }
    if (!(tipMass >= 0.0) || !std::isfinite(tipMass))
        return Status::failure("a negative tip mass");
    if (!(rootStiffness >= 0.0) || !std::isfinite(rootStiffness))
        return Status::failure("the root's rotational stiffness is zero (rigidly clamped) or positive");
    if (!std::isfinite(dampingRatio) || dampingRatio >= 1.0)
        return Status::failure("the damping ratio is below 1 (a resonator), or negative to take it from the layers' loss factors");
    if (!oneOf(mounting, {"baffle", "housing"}))
        return Status::failure("the mounting is baffle or housing, not '" + mounting + "': a strip open to the sound on both faces receives no net "
                               "first-order load, and no model of it exists here");
    if (!finite(position) || !finite(axis) || !finite(normal))
        return Status::failure("the resonator's position, axis or normal is not finite");
    if (!(axis.norm() > 0.0) || !(normal.norm() > 0.0))
        return Status::failure("the resonator needs an axis and a face normal");
    if (std::abs(axis.normalized().dot(normal.normalized())) > 1e-9)
        return Status::failure("the resonator's face normal must be perpendicular to its axis");
    if (thickness() > 0.1 * length)
        return Status::failure("the resonator is thicker than a tenth of its length: the bending-beam model does not hold");
    return Status::success();
}

Status BellCircuit::validate() const
{
    if (!oneOf(kind, {"open", "short", "resistive", "capacitive", "resistive-capacitive", "rectifier-storage"}))
        return Status::failure("the circuit is open, short, resistive, capacitive, resistive-capacitive or rectifier-storage, not '" + kind + "'");
    const bool needsR = kind == "resistive" || kind == "resistive-capacitive" || kind == "rectifier-storage";
    const bool needsC = kind == "capacitive" || kind == "resistive-capacitive";
    if (needsR && (!(resistance > 0.0) || !std::isfinite(resistance)))
        return Status::failure("a " + kind + " circuit needs a positive resistance");
    if (needsC && (!(capacitance > 0.0) || !std::isfinite(capacitance)))
        return Status::failure("a " + kind + " circuit needs a positive capacitance");
    if (kind == "rectifier-storage") {
        if (!(storageCapacitance > 0.0) || !std::isfinite(storageCapacitance))
            return Status::failure("a rectifier-storage circuit needs a positive storage capacitance");
        if (!(diodeDrop >= 0.0) || !std::isfinite(diodeDrop))
            return Status::failure("the diode drop is zero or more");
    }
    if (!(resistance >= 0.0) || !(capacitance >= 0.0) || !(storageCapacitance >= 0.0))
        return Status::failure("a circuit element cannot be negative");
    return Status::success();
}

Status ElectricBellSystem::validate() const
{
    if (Status s = source.validate(); !s)
        return s;
    if (Status s = medium.validate(); !s)
        return s;
    if (Status s = resonator.validate(); !s)
        return s;
    if (Status s = circuit.validate(); !s)
        return s;
    if (transducers.empty())
        return Status::failure("the system has no piezoelectric transducer");
    if (transducers.size() > 2)
        return Status::failure("at most two transducer layers (a bimorph) are supported");
    if (!oneOf(connection, {"single", "series", "parallel"}))
        return Status::failure("the connection is single, series or parallel");
    if ((transducers.size() == 1) != (connection == "single"))
        return Status::failure("one transducer layer is connected 'single'; two are connected in series or in parallel");
    std::set<int> used;
    for (const auto& t : transducers) {
        if (t.layer < 0 || t.layer >= int(resonator.layers.size()))
            return Status::failure("a transducer names a layer the resonator does not have");
        if (!used.insert(t.layer).second)
            return Status::failure("two transducers name the same layer");
        if (t.d31 == 0.0 || !std::isfinite(t.d31))
            return Status::failure("a transducer needs its d31 (a layer without piezoelectric coupling is not a transducer)");
        if (!(t.eps33T > 0.0) || !std::isfinite(t.eps33T))
            return Status::failure("a transducer needs a positive relative permittivity");
        if (t.poling != 1 && t.poling != -1)
            return Status::failure("the poling is +1 (along the face normal) or -1");
        if (!(t.electrodeStart >= 0.0 && t.electrodeEnd <= 1.0 && t.electrodeStart < t.electrodeEnd))
            return Status::failure("the electrode span must satisfy 0 <= start < end <= 1");
    }
    // The source in front of the exposed face (a plane wave: travelling towards it).
    const Vec3 n = resonator.normal.normalized();
    if (source.model == "plane-wave") {
        if (!(source.direction.normalized().dot(n) < 0.0))
            return Status::failure("the plane wave must travel towards the resonator's exposed face");
    } else {
        const Vec3 d = source.position - resonator.faceCentre();
        if (!(d.dot(n) > 0.0))
            return Status::failure("the source must lie in front of the resonator's exposed face (its back is shielded)");
        if (d.norm() < resonator.length)
            return Status::failure("the source is closer to the resonator than the resonator is long: the point-source field does not describe a "
                                   "source that near");
    }
    return Status::success();
}

json ElectricBellSystem::toJson() const
{
    json layers = json::array();
    for (const auto& l : resonator.layers)
        layers.push_back({{"name", l.name}, {"material", l.material}, {"thickness", l.thickness}, {"youngsModulus", l.youngsModulus},
                          {"poissonRatio", l.poissonRatio}, {"density", l.density}, {"lossFactor", l.lossFactor}});
    json piezo = json::array();
    for (const auto& t : transducers)
        piezo.push_back({{"layer", t.layer}, {"material", t.material}, {"d31", t.d31}, {"eps33T", t.eps33T}, {"poling", t.poling},
                         {"electrodeStart", t.electrodeStart}, {"electrodeEnd", t.electrodeEnd}});
    return {{"format", "resonant.electric-bell"},
            {"version", 1},
            {"id", id},
            {"name", name},
            {"description", description},
            {"provenance", provenance},
            {"source",
             {{"model", source.model}, {"waveform", source.waveform}, {"frequency", source.frequency}, {"endFrequency", source.endFrequency},
              {"amplitude", source.amplitude}, {"phase", source.phase}, {"duration", source.duration}, {"position", vecJson(source.position)},
              {"direction", vecJson(source.direction)}, {"prescribed", true}}},
            {"medium",
             {{"name", medium.name}, {"density", medium.density}, {"soundSpeed", medium.soundSpeed}, {"attenuation", medium.attenuation},
              {"ambientPressure", medium.ambientPressure}}},
            {"resonator",
             {{"kind", resonator.kind}, {"length", resonator.length}, {"width", resonator.width}, {"layers", layers}, {"tipMass", resonator.tipMass},
              {"dampingRatio", resonator.dampingRatio}, {"rootStiffness", resonator.rootStiffness}, {"mounting", resonator.mounting}, {"position", vecJson(resonator.position)},
              {"axis", vecJson(resonator.axis)}, {"normal", vecJson(resonator.normal)}}},
            {"transducers", piezo},
            {"connection", connection},
            {"circuit",
             {{"kind", circuit.kind}, {"resistance", circuit.resistance}, {"capacitance", circuit.capacitance},
              {"storageCapacitance", circuit.storageCapacitance}, {"diodeDrop", circuit.diodeDrop}}}};
}

Result<ElectricBellSystem> ElectricBellSystem::fromJson(const json& j)
{
    using R = Result<ElectricBellSystem>;
    if (!j.is_object())
        return R::failure("an electric-bell system is a JSON object");
    if (j.value("format", std::string("resonant.electric-bell")) != "resonant.electric-bell")
        return R::failure("not an electric-bell system (format)");
    if (j.value("version", 1) != 1)
        return R::failure("an electric-bell system of an unknown version");
    ElectricBellSystem s;
    try {
        s.id = j.value("id", std::string());
        s.name = j.value("name", std::string());
        s.description = j.value("description", std::string());
        s.provenance = j.value("provenance", std::string());
        const json src = j.value("source", json::object());
        if (src.contains("prescribed") && !src.at("prescribed").get<bool>())
            return R::failure("the source is prescribed: a source with modelled dynamics is not available");
        s.source.model = src.value("model", s.source.model);
        s.source.waveform = src.value("waveform", s.source.waveform);
        s.source.frequency = src.value("frequency", 0.0);
        s.source.endFrequency = src.value("endFrequency", 0.0);
        s.source.amplitude = src.value("amplitude", 0.0);
        s.source.phase = src.value("phase", 0.0);
        s.source.duration = src.value("duration", 0.0);
        s.source.position = vecFrom(src, "position", s.source.position);
        s.source.direction = vecFrom(src, "direction", s.source.direction);
        const json med = j.value("medium", json::object());
        s.medium.name = med.value("name", std::string());
        s.medium.density = med.value("density", 0.0);
        s.medium.soundSpeed = med.value("soundSpeed", 0.0);
        s.medium.attenuation = med.value("attenuation", 0.0);
        s.medium.ambientPressure = med.value("ambientPressure", 0.0);
        const json res = j.value("resonator", json::object());
        s.resonator.kind = res.value("kind", s.resonator.kind);
        s.resonator.length = res.value("length", 0.0);
        s.resonator.width = res.value("width", 0.0);
        s.resonator.tipMass = res.value("tipMass", 0.0);
        s.resonator.dampingRatio = res.value("dampingRatio", -1.0);
        s.resonator.rootStiffness = res.value("rootStiffness", 0.0);
        s.resonator.mounting = res.value("mounting", s.resonator.mounting);
        s.resonator.position = vecFrom(res, "position", s.resonator.position);
        s.resonator.axis = vecFrom(res, "axis", s.resonator.axis);
        s.resonator.normal = vecFrom(res, "normal", s.resonator.normal);
        const json layers = res.value("layers", json::array());
        for (const auto& l : layers) {
            BellLayer b;
            b.name = l.value("name", std::string());
            b.material = l.value("material", std::string());
            b.thickness = l.value("thickness", 0.0);
            b.youngsModulus = l.value("youngsModulus", 0.0);
            b.poissonRatio = l.value("poissonRatio", 0.0);
            b.density = l.value("density", 0.0);
            b.lossFactor = l.value("lossFactor", 0.0);
            s.resonator.layers.push_back(std::move(b));
        }
        const json piezo = j.value("transducers", json::array());
        for (const auto& p : piezo) {
            BellTransducer t;
            t.layer = p.value("layer", 0);
            t.material = p.value("material", std::string());
            t.d31 = p.value("d31", 0.0);
            t.eps33T = p.value("eps33T", 0.0);
            t.poling = p.value("poling", 1);
            t.electrodeStart = p.value("electrodeStart", 0.0);
            t.electrodeEnd = p.value("electrodeEnd", 1.0);
            s.transducers.push_back(std::move(t));
        }
        s.connection = j.value("connection", s.connection);
        const json cir = j.value("circuit", json::object());
        s.circuit.kind = cir.value("kind", s.circuit.kind);
        s.circuit.resistance = cir.value("resistance", 0.0);
        s.circuit.capacitance = cir.value("capacitance", 0.0);
        s.circuit.storageCapacitance = cir.value("storageCapacitance", 0.0);
        s.circuit.diodeDrop = cir.value("diodeDrop", 0.0);
    } catch (const std::exception& e) {
        return R::failure(std::string("the electric-bell system cannot be read: ") + e.what());
    }
    if (Status v = s.validate(); !v)
        return R::failure(v.message());
    return s;
}

ElectricBellSystem ElectricBellSystem::reference()
{
    ElectricBellSystem s;
    s.id = "electric-bell-reference";
    s.name = "The Electric Bell (reference)";
    s.description = "A prescribed monopole in air, half a metre in front of a baffled brass / PZT-5A unimorph cantilever that drives a resistor.";
    s.provenance = "illustrative reference configuration: handbook brass; PZT-5A from the commonly tabulated constants (Berlincourt; batches "
                   "differ by 10-20 %); a stated modal damping ratio";
    s.medium = BellMedium::air20C();
    s.resonator.length = 0.030;
    s.resonator.width = 0.010;
    s.resonator.layers = {
        {"substrate", "brass", 0.2e-3, 100e9, 0.33, 8500.0, 0.002},
        {"piezoelectric layer", "PZT-5A", 0.2e-3, 61e9, 0.35, 7750.0, 0.01},
    };
    s.resonator.dampingRatio = 0.01;
    s.resonator.mounting = "baffle";
    s.resonator.position = Vec3(0, 0, 0);
    s.resonator.axis = Vec3(1, 0, 0);
    s.resonator.normal = Vec3(0, 0, 1);
    BellTransducer t;
    t.layer = 1;
    t.material = "PZT-5A";
    t.d31 = -171e-12;
    t.eps33T = 1700.0;
    t.poling = +1;
    s.transducers = {t};
    s.connection = "single";
    s.source.model = "monopole";
    s.source.waveform = "harmonic";
    s.source.amplitude = 1.0;  // 1 Pa at 1 m: about 91 dB re 20 uPa there
    s.source.position = Vec3(0.015, 0, 0.5);
    s.source.direction = Vec3(0, 0, -1);
    s.circuit.kind = "resistive";
    // The drive at the unimorph's short-circuit resonance, the load matched to its
    // capacitance there: both follow from the definition above, rounded.
    s.source.frequency = 250.0;
    s.circuit.resistance = 100e3;
    if (auto d = describeBell(s); d.ok()) {
        s.source.frequency = std::round(d.value().model.shortCircuitHz);
        const double r = d.value().matchedResistance;
        const double decade = std::pow(10.0, std::floor(std::log10(r)) - 1.0);
        s.circuit.resistance = std::round(r / decade) * decade;  // two significant figures
    }
    return s;
}

// --- parameters by path ---------------------------------------------------------

namespace {

struct ParameterRule {
    const char* path;  // '*' stands for an index
    const char* label;
    const char* group;
    const char* unit;
    double minimum;
    bool exclusive;
};

const ParameterRule kRules[] = {
    {"source.frequency", "Source frequency", "acoustic", "Hz", 0.0, true},
    {"source.endFrequency", "Sweep end frequency", "acoustic", "Hz", 0.0, false},
    {"source.amplitude", "Source pressure amplitude (at 1 m)", "acoustic", "Pa", 0.0, false},
    {"source.phase", "Source phase", "acoustic", "rad", -1e300, false},
    {"source.duration", "Burst or sweep duration", "acoustic", "s", 0.0, false},
    {"source.position.*", "Source position", "acoustic", "m", -1e300, false},
    {"source.direction.*", "Source direction", "acoustic", "", -1e300, false},
    {"medium.density", "Fluid density", "acoustic", "kg/m^3", 0.0, true},
    {"medium.soundSpeed", "Speed of sound", "acoustic", "m/s", 0.0, true},
    {"medium.attenuation", "Attenuation", "acoustic", "Np/m", 0.0, false},
    {"medium.ambientPressure", "Ambient pressure", "acoustic", "Pa", 0.0, true},
    {"resonator.length", "Resonator length", "mechanical", "m", 0.0, true},
    {"resonator.width", "Resonator width", "mechanical", "m", 0.0, true},
    {"resonator.tipMass", "Tip mass", "mechanical", "kg", 0.0, false},
    {"resonator.dampingRatio", "Modal damping ratio", "mechanical", "", -1.0, false},
    {"resonator.rootStiffness", "Support rotational stiffness (0: clamped)", "mechanical", "N m/rad", 0.0, false},
    {"resonator.layers.*.thickness", "Layer thickness", "mechanical", "m", 0.0, true},
    {"resonator.layers.*.youngsModulus", "Layer Young's modulus", "mechanical", "Pa", 0.0, true},
    {"resonator.layers.*.poissonRatio", "Layer Poisson ratio", "mechanical", "", -1.0, true},
    {"resonator.layers.*.density", "Layer density", "mechanical", "kg/m^3", 0.0, true},
    {"resonator.layers.*.lossFactor", "Layer loss factor", "mechanical", "", 0.0, false},
    {"transducers.*.d31", "Piezoelectric constant d31", "piezoelectric", "C/N", -1e300, false},
    {"transducers.*.eps33T", "Relative permittivity (constant stress)", "piezoelectric", "", 0.0, true},
    {"transducers.*.poling", "Poling direction", "piezoelectric", "", -1.0, false},
    {"transducers.*.electrodeStart", "Electrode start (fraction of length)", "piezoelectric", "", 0.0, false},
    {"transducers.*.electrodeEnd", "Electrode end (fraction of length)", "piezoelectric", "", 0.0, true},
    {"circuit.resistance", "Load resistance", "electrical", "ohm", 0.0, false},
    {"circuit.capacitance", "Load capacitance", "electrical", "F", 0.0, false},
    {"circuit.storageCapacitance", "Storage capacitance", "electrical", "F", 0.0, false},
    {"circuit.diodeDrop", "Diode forward drop", "electrical", "V", 0.0, false},
};

std::vector<std::string> split(const std::string& path)
{
    std::vector<std::string> parts;
    size_t at = 0;
    while (at <= path.size()) {
        const size_t dot = path.find('.', at);
        parts.push_back(path.substr(at, dot == std::string::npos ? std::string::npos : dot - at));
        if (dot == std::string::npos)
            break;
        at = dot + 1;
    }
    return parts;
}

bool isIndex(const std::string& s)
{
    return !s.empty() && s.size() < 6 && s.find_first_not_of("0123456789") == std::string::npos;
}

// The rule a concrete path follows, or null.
const ParameterRule* ruleFor(const std::vector<std::string>& parts)
{
    for (const auto& rule : kRules) {
        const auto pattern = split(rule.path);
        if (pattern.size() != parts.size())
            continue;
        bool match = true;
        for (size_t i = 0; i < parts.size() && match; ++i)
            match = pattern[i] == "*" ? isIndex(parts[i]) : pattern[i] == parts[i];
        if (match)
            return &rule;
    }
    return nullptr;
}

// The value at a path of the JSON form, or null when it is not there.
json* locate(json& root, const std::vector<std::string>& parts)
{
    json* at = &root;
    for (const auto& p : parts) {
        if (at->is_array()) {
            if (!isIndex(p) || size_t(std::stoul(p)) >= at->size())
                return nullptr;
            at = &(*at)[size_t(std::stoul(p))];
        } else if (at->is_object() && at->contains(p)) {
            at = &(*at)[p];
        } else {
            return nullptr;
        }
    }
    return at->is_number() ? at : nullptr;
}

void expand(const json& root, const ParameterRule& rule, std::vector<BellParameter>& out)
{
    // Every concrete path of the rule: '*' runs over the array it indexes.
    std::vector<std::vector<std::string>> paths{{}};
    for (const auto& part : split(rule.path)) {
        std::vector<std::vector<std::string>> next;
        for (const auto& prefix : paths) {
            if (part != "*") {
                auto p = prefix;
                p.push_back(part);
                next.push_back(std::move(p));
                continue;
            }
            const json* at = &root;
            for (const auto& q : prefix)
                at = at->is_array() ? &(*at)[size_t(std::stoul(q))] : &(*at)[q];
            for (size_t i = 0; i < at->size(); ++i) {
                auto p = prefix;
                p.push_back(std::to_string(i));
                next.push_back(std::move(p));
            }
        }
        paths = std::move(next);
    }
    for (const auto& parts : paths) {
        json copy = root;
        const json* value = locate(copy, parts);
        if (!value)
            continue;
        BellParameter p;
        for (size_t i = 0; i < parts.size(); ++i)
            p.path += (i ? "." : "") + parts[i];
        p.label = rule.label;
        p.group = rule.group;
        p.unit = rule.unit;
        p.value = value->get<double>();
        p.minimum = rule.minimum;
        p.minimumExclusive = rule.exclusive;
        out.push_back(std::move(p));
    }
}

}  // namespace

std::vector<BellParameter> bellParameters(const ElectricBellSystem& system)
{
    const json root = system.toJson();
    std::vector<BellParameter> out;
    for (const auto& rule : kRules)
        expand(root, rule, out);
    return out;
}

Result<double> bellParameter(const ElectricBellSystem& system, const std::string& path)
{
    const auto parts = split(path);
    if (!ruleFor(parts))
        return Result<double>::failure("'" + path + "' is not a parameter of the electric-bell system");
    json root = system.toJson();
    const json* value = locate(root, parts);
    if (!value)
        return Result<double>::failure("the system has no '" + path + "'");
    return value->get<double>();
}

Result<ElectricBellSystem> withBellParameter(const ElectricBellSystem& system, const std::string& path, double value)
{
    using R = Result<ElectricBellSystem>;
    const auto parts = split(path);
    const ParameterRule* rule = ruleFor(parts);
    if (!rule)
        return R::failure("'" + path + "' is not a parameter of the electric-bell system");
    if (!std::isfinite(value))
        return R::failure("'" + path + "' needs a finite value");
    if (value < rule->minimum || (rule->exclusive && value == rule->minimum))
        return R::failure("'" + path + "' must be " + (rule->exclusive ? "above " : "at least ") + std::to_string(rule->minimum) +
                          (rule->unit[0] ? std::string(" ") + rule->unit : std::string()));
    json root = system.toJson();
    json* at = locate(root, parts);
    if (!at)
        return R::failure("the system has no '" + path + "'");
    if (at->is_number_integer())
        *at = static_cast<long long>(std::llround(value));
    else
        *at = value;
    auto changed = ElectricBellSystem::fromJson(root);
    if (!changed.ok())
        return R::failure("'" + path + "' = " + std::to_string(value) + " is refused: " + changed.message());
    return changed;
}

// --- what follows from the definition ---------------------------------------------

json BellDescription::toJson() const
{
    return {{"fidelity", std::string(toString(fidelity))},
            {"fidelityStatement", std::string(fidelityStatement(fidelity))},
            {"resonator",
             {{"mass", {{"value", mass}, {"unit", "kg"}}},
              {"faceArea", {{"value", faceArea}, {"unit", "m^2"}}},
              {"modalMass", {{"value", model.mass}, {"unit", "kg"}}},
              {"stiffness", {{"value", model.stiffness}, {"unit", "N/m"}}},
              {"damping", {{"value", model.damping}, {"unit", "N s/m"}}},
              {"dampingRatio", model.dampingRatio},
              {"dampingSource", model.dampingSource},
              {"shortCircuitFrequency", {{"value", model.shortCircuitHz}, {"unit", "Hz"}}},
              {"openCircuitFrequency", {{"value", model.openCircuitHz}, {"unit", "Hz"}}},
              {"eulerBernoulliFrequency", {{"value", model.eulerBernoulliHz}, {"unit", "Hz"}}}}},
            {"transducer",
             {{"theta", {{"value", model.theta}, {"unit", "N/V"}}},
              {"capacitance", {{"value", model.capacitance}, {"unit", "F"}}},
              {"couplingSquared", model.couplingSquared},
              {"electrodeArea", {{"value", electrodeArea}, {"unit", "m^2"}}},
              {"matchedResistance", {{"value", matchedResistance}, {"unit", "ohm"}}}}},
            {"acoustic",
             {{"distance", {{"value", distance}, {"unit", "m"}}},
              {"wavelength", {{"value", wavelength}, {"unit", "m"}}},
              {"compactness", compactness},
              {"blockedPressureFactor", blockedPressureFactor}}},
            {"assumptions", assumptions},
            {"outsideBoundary", outsideBoundary}};
}

Result<BellDescription> describeBell(const ElectricBellSystem& system)
{
    using R = Result<BellDescription>;
    // The geometry and the lumped properties do not depend on the source's
    // frequency or the load: only the resonator and the transducers are needed,
    // so that the reference configuration can be derived from them.
    if (Status s = system.resonator.validate(); !s)
        return R::failure(s.message());
    if (Status s = system.medium.validate(); !s)
        return R::failure(s.message());
    BellDescription d;
    const BellResonator& r = system.resonator;
    for (const auto& l : r.layers)
        d.spec.plies.push_back(mechanics::Ply::isotropic(l.name, l.thickness, l.youngsModulus, l.poissonRatio, l.density, 0.0, l.lossFactor));
    d.spec.width = r.width;
    d.spec.length = r.length;
    d.spec.tipMass = r.tipMass;
    d.spec.dampingRatio = r.dampingRatio;
    d.spec.connection = system.connection;
    for (const auto& t : system.transducers) {
        if (t.layer < 0 || t.layer >= int(r.layers.size()))
            return R::failure("a transducer names a layer the resonator does not have");
        mechanics::PiezoLayer p;
        p.ply = size_t(t.layer);
        p.d31 = t.d31;
        p.eps33T = t.eps33T;
        p.poling = t.poling;
        p.start = t.electrodeStart;
        p.end = t.electrodeEnd;
        d.spec.piezo.push_back(p);
        d.electrodeArea += r.width * r.length * (t.electrodeEnd - t.electrodeStart);
    }
    auto model = mechanics::harvesterModel(d.spec);
    if (!model.ok())
        return R::failure(model.message());
    d.model = model.take();
    d.faceArea = r.length * r.width;
    for (const auto& l : r.layers)
        d.mass += l.density * l.thickness * d.faceArea;
    d.blockedPressureFactor = r.mounting == "baffle" ? 2.0 : 1.0;
    d.matchedResistance = 1.0 / (2.0 * kPi * d.model.shortCircuitHz * d.model.capacitance);
    if (system.source.frequency > 0.0) {
        d.wavelength = system.medium.soundSpeed / system.source.frequency;
        d.compactness = 2.0 * kPi * r.length / d.wavelength;
    }
    if (system.source.model != "plane-wave")
        d.distance = (system.source.position - r.faceCentre()).norm();
    d.fidelity = BellFidelity::ReducedOrder;
    d.assumptions = d.model.assumptions;
    if (r.rootStiffness > 0.0)
        d.assumptions.push_back("these lumped properties are those of a rigidly clamped root: the support's stated compliance is in the modal model only");
    d.assumptions.push_back("the source is prescribed: its strength is given and the resonator does not act back on it");
    d.assumptions.push_back(r.mounting == "baffle"
                                ? "the resonator is flush in a large rigid baffle: its exposed face meets twice the incident pressure, its back face none"
                                : "the resonator covers a sealed housing small against the wavelength: its exposed face meets the incident pressure, its "
                                  "back face none; the air sealed behind it is taken as too compliant to stiffen it");
    d.assumptions.push_back("linear acoustics in a homogeneous medium at rest; free field in front of the resonator (no room, no reflections)");
    d.outsideBoundary = {"the source's own dynamics and the power it draws (a struck bell's shell modes are not modelled)",
                         "sound reflected by a room or by bodies other than the mounting",
                         "dielectric and piezoelectric losses in the transducer",
                         "the resistance of the electrodes and the leads"};
    return d;
}

// --- the acoustic stage -----------------------------------------------------------------

BellMedium BellMedium::water20C()
{
    BellMedium m;
    m.name = "fresh water near 20 C (nominal)";
    m.density = 998.0;
    m.soundSpeed = 1482.0;
    m.attenuation = 0.0;
    m.ambientPressure = 101325.0;
    return m;
}

BellMedium BellMedium::fromAcoustic(const acoustics::Medium& medium, double ambientPressure)
{
    BellMedium m;
    m.name = medium.name;
    m.density = medium.density;
    m.soundSpeed = medium.soundSpeed;
    m.attenuation = medium.attenuation;
    m.ambientPressure = ambientPressure;
    return m;
}

acoustics::Excitation bellExcitation(const ElectricBellSystem& system)
{
    acoustics::Excitation e;
    const BellSource& s = system.source;
    e.model = s.model == "dipole" ? acoustics::Excitation::Model::Dipole
              : s.model == "plane-wave" ? acoustics::Excitation::Model::PlaneWave : acoustics::Excitation::Model::Monopole;
    e.waveform = s.waveform == "tone-burst" ? acoustics::Excitation::Waveform::ToneBurst
                 : s.waveform == "sweep" ? acoustics::Excitation::Waveform::Sweep : acoustics::Excitation::Waveform::Harmonic;
    e.frequency = s.frequency;
    e.endFrequency = s.endFrequency;
    e.amplitude = s.amplitude;
    e.phase = s.phase;
    e.duration = s.duration;
    e.position = s.position;
    e.direction = s.direction;
    return e;
}

acoustics::Medium bellMedium(const ElectricBellSystem& system)
{
    acoustics::Medium m;
    m.name = system.medium.name;
    m.density = system.medium.density;
    m.soundSpeed = system.medium.soundSpeed;
    m.attenuation = system.medium.attenuation;
    m.basis = "the electric-bell system's medium";
    return m;
}

ExposedFace bellFace(const ElectricBellSystem& system)
{
    ExposedFace f;
    f.origin = system.resonator.position;
    f.axis = system.resonator.axis;
    f.normal = system.resonator.normal;
    f.length = system.resonator.length;
    f.width = system.resonator.width;
    f.mounting = system.resonator.mounting;
    return f;
}

double bellStaticShape(double s)
{
    return 0.5 * (3.0 * s * s - s * s * s);
}

Result<BellAcousticLoad> bellAcousticLoad(const ElectricBellSystem& system, double frequencyHz, int pointsAlong, int pointsAcross)
{
    using R = Result<BellAcousticLoad>;
    if (Status v = system.validate(); !v)
        return R::failure(v.message());
    const double f = frequencyHz > 0.0 ? frequencyHz : system.source.frequency;
    const acoustics::Excitation excitation = bellExcitation(system);
    const acoustics::Medium medium = bellMedium(system);
    const ExposedFace face = bellFace(system);
    auto load = faceLoad(excitation, medium, f, face, bellStaticShape, pointsAlong, pointsAcross);
    if (!load.ok())
        return R::failure(load.message());
    BellAcousticLoad out;
    out.frequency = f;
    out.load = load.take();
    out.impedance = system.medium.impedance();
    out.sourcePower = acoustics::excitationPower(excitation, medium);
    out.soundPressureLevel = acoustics::soundPressureLevel(out.load.centrePressure, acoustics::kReferencePressureAir);
    out.linearity = std::abs(out.load.blockedPressure) / system.medium.ambientPressure;
    auto radiation = faceRadiation(medium, f, face, out.load.shapeArea);
    if (radiation.ok()) {
        out.radiation = radiation.take();
        out.radiationKnown = true;
    } else {
        out.warnings.push_back("the face's radiation is not known at this frequency: " + radiation.message());
    }
    if (out.linearity > 0.01)
        out.warnings.push_back("the sound pressure on the face is more than 1 % of the ambient pressure: linear acoustics is doubtful");
    if (out.load.nonUniformity > 0.1)
        out.warnings.push_back("the pressure varies by more than 10 % over the face: the uniform-pressure force would be wrong; the force is integrated");
    return out;
}

json BellAcousticLoad::toJson() const
{
    auto phasor = [](const Complex& v, const char* unit) {
        return json{{"amplitude", std::abs(v)}, {"phase", std::arg(v)}, {"unit", unit}};
    };
    return {{"frequency", {{"value", frequency}, {"unit", "Hz"}}},
            {"incidentPressure", phasor(load.centrePressure, "Pa")},
            {"blockedPressure", phasor(load.blockedPressure, "Pa")},
            {"soundPressureLevel", {{"value", soundPressureLevel}, {"unit", "dB"}, {"reference", "20 uPa rms"}}},
            {"generalizedForce", phasor(load.generalizedForce, "N")},
            {"uniformPressureForce", phasor(load.uniformGeneralizedForce, "N")},
            {"netForce", phasor(load.netForce, "N")},
            {"nonUniformity", load.nonUniformity},
            {"displacedArea", {{"value", load.shapeArea}, {"unit", "m^2"}}},
            {"incidentIntensity", {{"value", load.incidentIntensity}, {"unit", "W/m^2"}}},
            {"incidentPowerOnFace", {{"value", load.incidentPower}, {"unit", "W"}}},
            {"sourcePower", {{"value", sourcePower}, {"unit", "W"}}},
            {"impedance", {{"value", impedance}, {"unit", "Pa s/m"}}},
            {"radiationKnown", radiationKnown},
            {"radiationResistance", {{"value", radiation.resistance}, {"unit", "N s/m"}}},
            {"addedMassEstimate", {{"value", radiation.addedMassEstimate}, {"unit", "kg"}}},
            {"compactness", radiation.compactness},
            {"linearity", linearity},
            {"prescribedSource", true},
            {"assumptions", load.assumptions},
            {"warnings", warnings}};
}

// --- the resonator's modes -------------------------------------------------------------------

Result<mechanics::ModalHarvesterModel> bellModalModel(const ElectricBellSystem& system, int modes)
{
    auto description = describeBell(system);
    if (!description.ok())
        return Result<mechanics::ModalHarvesterModel>::failure(description.message());
    return mechanics::modalHarvester(description.value().spec, modes, system.resonator.rootStiffness);
}

// --- the transducer's material ---------------------------------------------------------------

Result<ElectricBellSystem> withTransducerMaterial(const ElectricBellSystem& system, int transducer, const std::string& material)
{
    using R = Result<ElectricBellSystem>;
    if (transducer < 0 || transducer >= int(system.transducers.size()))
        return R::failure("the system has no transducer " + std::to_string(transducer));
    auto constants = mechanics::piezoelectricMaterial(material);
    if (!constants.ok())
        return R::failure(constants.message());
    auto beam = mechanics::beamReduction(constants.value());
    if (!beam.ok())
        return R::failure(beam.message());
    ElectricBellSystem out = system;
    BellTransducer& t = out.transducers[size_t(transducer)];
    if (t.layer < 0 || t.layer >= int(out.resonator.layers.size()))
        return R::failure("the transducer names a layer the resonator does not have");
    t.material = material;
    t.d31 = beam.value().d31;
    t.eps33T = beam.value().eps33T;
    BellLayer& layer = out.resonator.layers[size_t(t.layer)];
    layer.material = material;
    layer.youngsModulus = beam.value().youngsModulus;
    layer.poissonRatio = beam.value().poissonRatio;
    layer.density = beam.value().density;
    if (Status v = out.validate(); !v)
        return R::failure(v.message());
    return out;
}

// --- the load circuit --------------------------------------------------------------------------

conversion::LoadCircuit bellCircuit(const ElectricBellSystem& system)
{
    conversion::LoadCircuit c;
    auto kind = conversion::loadKindFromString(system.circuit.kind);
    c.kind = kind.ok() ? kind.value() : conversion::LoadCircuit::Kind::Open;
    c.resistance = system.circuit.resistance;
    c.capacitance = system.circuit.capacitance;
    c.storageCapacitance = system.circuit.storageCapacitance;
    c.diodeDrop = system.circuit.diodeDrop;
    return c;
}

}  // namespace resonant::coupling
