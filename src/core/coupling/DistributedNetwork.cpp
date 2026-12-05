#include "coupling/DistributedNetwork.h"

#include "acoustics/DuctNetwork.h"
#include "acoustics/Propagation.h"
#include "coupling/AcousticLoading.h"
#include "manipulators/Helmholtz.h"
#include "oscillators/LumpedNetwork.h"

#include <Eigen/Dense>

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <sstream>

namespace resonant::coupling {

using distributed::Domain;
using distributed::Node;
using distributed::PhysicalCoupling;
using distributed::System;
using nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;
const Complex kJ(0.0, 1.0);

constexpr const char* kFreeField = "acoustic.freefield.point";
constexpr const char* kDuct = "acoustic.duct.plane-wave";
constexpr const char* kFdtd = "acoustic.fdtd";
constexpr const char* kSpring = "mechanical.spring";
constexpr const char* kDamper = "mechanical.damper";
constexpr const char* kRigid = "acoustic.rigid";

double siOf(const distributed::Quantity& q)
{
    auto v = q.si();
    return v ? v.value() : q.value;
}

std::string portKey(const std::string& node, const std::string& interface) { return node + "." + interface; }

std::string fmt(double v, int precision = 3)
{
    std::ostringstream o;
    o.precision(precision);
    o << v;
    return o.str();
}

json complexJson(Complex c) { return json::array({c.real(), c.imag()}); }
json vecJson(const Vec3& v) { return json::array({v.x(), v.y(), v.z()}); }

double parameter(const distributed::PortModel& port, const char* name)
{
    const auto it = port.parameters.find(name);
    return it == port.parameters.end() ? 0.0 : siOf(it->second);
}

double couplingParameter(const PhysicalCoupling& c, const char* name)
{
    const auto it = c.parameters.find(name);
    return it == c.parameters.end() ? 0.0 : siOf(it->second);
}

// --- the assembled network ---------------------------------------------------------------

// The layer of a material-controlled port: its material's response to the actual shunt (the
// constitutive link of the chain control -> state -> constitutive response -> network).
struct Layer {
    bool present = false;
    std::string material;
    FpcmShunt shunt;
    Complex modulus{0.0, 0.0};   // Pa
    Complex stiffness{0.0, 0.0}; // N/m, of the strip along its length
    double length = 0.0, width = 0.0, thickness = 0.0;
    double e31 = 0.0;            // C/m^2, d31 Y^E
    double clampedCapacitance = 0.0;  // F, eps33^T (1 - k31^2) w L / t
};

Result<Layer> layerOf(const distributed::PortModel& port, const std::string& portId, const NetworkOptions& o, double frequency)
{
    using R = Result<Layer>;
    Layer l;
    l.present = true;
    l.material = port.material;
    const auto m = o.materials.find(port.material);
    if (m == o.materials.end())
        return R::failure("the port " + portId + " needs the field-programmable material '" + port.material
                          + "', which is not given (coupling::networkMaterials resolves it from the project)");
    if (m->second.mechanism != "piezoelectric.shunt-stiffness")
        return R::failure("the port " + portId + ": the material '" + port.material + "' is a " + m->second.mechanism
                          + " material; the port needs piezoelectric.shunt-stiffness");
    const auto sh = o.shunts.find(portId);
    l.shunt = sh == o.shunts.end() ? FpcmShunt{} : sh->second;
    l.length = parameter(port, "layer-length");
    l.width = parameter(port, "layer-width");
    l.thickness = parameter(port, "layer-thickness");
    FpcmCellInput in;
    in.thickness = l.thickness;
    in.area = l.width * l.length;
    in.frequency = frequency;
    in.shunt = l.shunt;
    auto r = evaluateMechanism(m->second, in);
    if (!r)
        return R::failure("the port " + portId + ": " + r.message());
    const FpcmPropertyValue* y = r.value().property("mechanical.stiffness");
    if (!y)
        return R::failure("the port " + portId + ": the mechanism gave no stiffness");
    l.modulus = y->complexValue;
    l.stiffness = l.modulus * l.width * l.thickness / l.length;
    auto k = fpcmPiezoConstants(m->second);
    if (!k)
        return R::failure("the port " + portId + ": " + k.message());
    l.e31 = k.value().d31 * k.value().youngsModulus;
    l.clampedCapacitance = k.value().eps33T * (1.0 - k.value().k31Squared) * in.area / l.thickness;
    return l;
}

// The amplitude of the voltage across a layer's electrodes for a displacement amplitude u along its
// length: the 31-mode charge e31 (u / L) w L into the clamped capacitance and the shunt in parallel.
double layerVoltage(const Layer& l, Complex u, double omega)
{
    if (!l.present || omega <= 0.0)
        return 0.0;
    Complex ys(0.0, 0.0);
    if (l.shunt.kind == "short")
        return 0.0;
    if (l.shunt.kind == "capacitance")
        ys = Complex(0.0, omega * l.shunt.capacitance);
    else if (l.shunt.kind == "resistance")
        ys = 1.0 / l.shunt.resistance;
    else if (l.shunt.kind == "resistance-capacitance")
        ys = Complex(1.0 / l.shunt.resistance, omega * l.shunt.capacitance);
    const Complex current = Complex(0.0, omega) * l.e31 * (u / l.length) * l.width * l.length;
    return std::abs(current / (ys + Complex(0.0, omega * l.clampedCapacitance)));
}

struct AcousticPort {
    std::string id, node, interface;
    Layer layer;
    double pistonArea = 0.0;
    Vec3 position = Vec3::Zero();
    std::string model = kRigid;
    Complex deviceAdmittance{0.0, 0.0};  // m^3/(s Pa): flow into the device per pascal
    double selfReactance = 0.0;           // Pa s/m^3
    double radius = 0.0;                  // m, of the stated area
    bool hasFreeField = false, hasDuct = false, radiating = false;
    int radiatingIndex = -1;
};

struct MechanicalPort {
    std::string id, node, interface;
    Vec3 position = Vec3::Zero();
    double mass = 0.0, stiffness = 0.0, damping = 0.0;  // the layer's equivalent at the frequency included
    Layer layer;
};

struct Assembly {
    acoustics::Medium medium;
    double viscosity = 1.81e-5;
    double frequency = 0.0, omega = 0.0, k = 0.0;
    std::vector<AcousticPort> acoustic;
    std::vector<MechanicalPort> mechanical;
    std::map<std::string, int> acousticIndex, mechanicalIndex;
    std::vector<int> radiating;  // acoustic port index of each radiating aperture
    // (receiver, source) acoustic port index pairs a free-field coupling joins.
    std::set<std::pair<int, int>> freePairs;
    std::vector<std::string> warnings, notComputed;
    bool reciprocal = true;
};

const distributed::Interface* interfaceOf(const System& s, const distributed::Endpoint& e, const Node** node = nullptr)
{
    const Node* n = s.node(e.node);
    if (node)
        *node = n;
    return n ? n->interface(e.interface) : nullptr;
}

Status devicesOf(Assembly& a, const System& system, std::set<std::string> const& inert, const NetworkOptions& options)
{
    for (auto& port : a.acoustic) {
        const Node* node = system.node(port.node);
        const distributed::Interface* i = node ? node->interface(port.interface) : nullptr;
        if (!i)
            return Status::failure("the port " + port.id + " is not an interface of the system");
        if (i->area) {
            const double area = siOf(*i->area);
            port.radius = std::sqrt(area / kPi);
        }
        port.model = i->port ? i->port->model : std::string(kRigid);
        if (inert.count(port.id))
            port.model = kRigid;
        if (port.model == kRigid) {
            port.deviceAdmittance = 0.0;
        } else if (port.model == "acoustic.impedance") {
            const Complex z(parameter(*i->port, "resistance"), parameter(*i->port, "reactance"));
            if (std::abs(z) == 0.0)
                return Status::failure("the port " + port.id + " has a zero impedance (a pressure release), which a lumped port cannot be");
            port.deviceAdmittance = 1.0 / z;
        } else if (port.model == "acoustic.helmholtz") {
            manipulators::HelmholtzSpec spec;
            spec.cavityRadius = parameter(*i->port, "cavity-radius");
            spec.cavityLength = parameter(*i->port, "cavity-length");
            spec.neckRadius = parameter(*i->port, "neck-radius");
            spec.neckLength = parameter(*i->port, "neck-length");
            spec.flanged = false;        // the neck opens into the free medium
            spec.radiationLoss = false;  // the network supplies the radiation
            spec.viscousLoss = true;
            spec.density = a.medium.density;
            spec.soundSpeed = a.medium.soundSpeed;
            spec.viscosity = a.viscosity;
            if (Status v = spec.validate(); !v.ok())
                return Status::failure("the Helmholtz port " + port.id + ": " + v.message());
            port.deviceAdmittance = 1.0 / manipulators::helmholtzImpedance(spec, a.frequency);
            // The device's inertance holds its outer end correction: no second end reactance.
            port.radius = spec.neckRadius;
        } else if (port.model == "acoustic.piezo-membrane") {
            auto layer = layerOf(*i->port, port.id, options, a.frequency);
            if (!layer)
                return Status::failure(layer.message());
            port.layer = layer.value();
            port.pistonArea = parameter(*i->port, "area");
            const double m = parameter(*i->port, "mass"), k = parameter(*i->port, "stiffness"), c = parameter(*i->port, "damping");
            const Complex z = (c + kJ * a.omega * m + (k + port.layer.stiffness) / (kJ * a.omega)) / (port.pistonArea * port.pistonArea);
            port.deviceAdmittance = 1.0 / z;
            port.radius = std::sqrt(port.pistonArea / kPi);
        } else {
            return Status::failure("the port " + port.id + " has the port model '" + port.model + "', which is not acoustic");
        }
        if (port.model != "acoustic.helmholtz" && port.model != "acoustic.piezo-membrane" && port.radius > 0.0) {
            // The unflanged opening's end reactance (rho c / S) 0.6133 k a, the reactive part of the open
            // termination of acoustics::DuctNetwork; its resistance (rho c / S)(ka)^2 / 4 = rho c k^2 / 4 pi.
            const double area = kPi * port.radius * port.radius;
            port.selfReactance = a.medium.impedance() / area * 0.6133 * a.k * port.radius;
        }
        if (port.radius > 0.0 && a.k * port.radius > 0.5)
            a.warnings.push_back("the aperture " + port.id + " is not compact (ka = " + fmt(a.k * port.radius)
                                 + "): the point-aperture model is outside its validity");
    }
    return Status::success();
}

// Collects the ports of the system and its couplings' roles.
Result<Assembly> assemble(const System& system, double frequencyHz, const std::set<std::string>& inert, const NetworkOptions& options)
{
    using R = Result<Assembly>;
    if (Status v = system.validate(); !v.ok())
        return R::failure(v.message());
    if (!(frequencyHz > 0.0) || !std::isfinite(frequencyHz))
        return R::failure("the frequency must be positive");
    Assembly a;
    a.frequency = frequencyHz;
    a.omega = 2.0 * kPi * frequencyHz;

    const auto addAcoustic = [&](const std::string& node, const std::string& interface) {
        const std::string id = portKey(node, interface);
        if (a.acousticIndex.count(id))
            return a.acousticIndex[id];
        const Node* n = system.node(node);
        AcousticPort p;
        p.id = id;
        p.node = node;
        p.interface = interface;
        p.position = n->interfacePosition(*n->interface(interface));
        a.acoustic.push_back(p);
        return a.acousticIndex[id] = static_cast<int>(a.acoustic.size()) - 1;
    };
    const auto addMechanical = [&](const std::string& node, const std::string& interface) -> Result<int> {
        const std::string id = portKey(node, interface);
        if (a.mechanicalIndex.count(id))
            return a.mechanicalIndex[id];
        const Node* n = system.node(node);
        const distributed::Interface* i = n->interface(interface);
        if (!i->port || (i->port->model != "mechanical.lumped" && i->port->model != "mechanical.piezo-shunted"))
            return Result<int>::failure("the mechanical interface " + id + " needs a mechanical.lumped or mechanical.piezo-shunted port model "
                                        "(its mass and suspension)");
        MechanicalPort p;
        p.id = id;
        p.node = node;
        p.interface = interface;
        p.position = n->interfacePosition(*i);
        p.mass = parameter(*i->port, "mass");
        p.stiffness = parameter(*i->port, "stiffness");
        p.damping = parameter(*i->port, "damping");
        if (i->port->model == "mechanical.piezo-shunted") {
            auto layer = layerOf(*i->port, id, options, frequencyHz);
            if (!layer)
                return Result<int>::failure(layer.message());
            p.layer = layer.value();
            // The complex stiffness k' + j k'' at this frequency: a spring k' and a damper k'' / w.
            p.stiffness += p.layer.stiffness.real();
            p.damping += p.layer.stiffness.imag() / a.omega;
        }
        a.mechanical.push_back(p);
        return a.mechanicalIndex[id] = static_cast<int>(a.mechanical.size()) - 1;
    };

    bool acousticNeeded = false;
    for (const auto& c : system.couplings)
        if (c.model == kFreeField || c.model == kDuct || c.model == kFdtd)
            acousticNeeded = true;
    for (const auto& n : system.nodes)
        for (const auto& i : n.interfaces)
            if (i.domain == Domain::Acoustic)
                for (const auto& act : n.control.actuators)
                    if (act.interface == i.id && act.quantity == "volume-velocity")
                        acousticNeeded = true;
    if (acousticNeeded) {
        auto medium = networkMedium(system);
        if (!medium)
            return R::failure(medium.message());
        a.medium = medium.value();
        const auto viscosity = system.environment.properties.find("viscosity");
        if (viscosity != system.environment.properties.end())
            a.viscosity = siOf(viscosity->second);
        a.k = a.medium.wavenumber(frequencyHz);
    }

    // Couplings first, so their endpoints are ports.
    for (const auto& c : system.couplings) {
        if (c.model == kFreeField || c.model == kDuct) {
            const int from = addAcoustic(c.from.node, c.from.interface), to = addAcoustic(c.to.node, c.to.interface);
            if (c.model == kFreeField) {
                a.acoustic[from].hasFreeField = a.acoustic[to].hasFreeField = true;
                const bool added = a.freePairs.insert({to, from}).second;
                if (c.bidirectional)
                    a.freePairs.insert({from, to});
                else
                    a.reciprocal = false;
                if (!added)
                    a.warnings.push_back("the apertures " + a.acoustic[from].id + " and " + a.acoustic[to].id
                                         + " are joined by more than one free-field coupling: the field acts once");
            } else {
                a.acoustic[from].hasDuct = a.acoustic[to].hasDuct = true;
            }
        } else if (c.model == kSpring || c.model == kDamper) {
            auto from = addMechanical(c.from.node, c.from.interface);
            if (!from)
                return R::failure(from.message());
            auto to = addMechanical(c.to.node, c.to.interface);
            if (!to)
                return R::failure(to.message());
        } else if (c.model == kFdtd) {
            addAcoustic(c.from.node, c.from.interface);
            addAcoustic(c.to.node, c.to.interface);
        }
    }
    // Actuated and sensed interfaces are ports too.
    for (const auto& n : system.nodes) {
        for (const auto& act : n.control.actuators) {
            const distributed::Interface* i = n.interface(act.interface);
            if (!i)
                continue;
            if (i->domain == Domain::Acoustic && act.quantity == "volume-velocity")
                addAcoustic(n.identity.id, i->id);
            else if (i->domain == Domain::Mechanical && act.quantity == "force") {
                auto m = addMechanical(n.identity.id, i->id);
                if (!m)
                    return R::failure(m.message());
            }
        }
        for (const auto& sensor : n.control.sensors) {
            const distributed::Interface* i = n.interface(sensor.interface);
            if (!i)
                continue;
            if (i->domain == Domain::Acoustic && sensor.quantity == "pressure")
                addAcoustic(n.identity.id, i->id);
            else if (i->domain == Domain::Mechanical
                     && (sensor.quantity == "displacement" || sensor.quantity == "velocity" || sensor.quantity == "acceleration")) {
                auto m = addMechanical(n.identity.id, i->id);
                if (!m)
                    return R::failure(m.message());
            }
        }
    }
    if (Status d = devicesOf(a, system, inert, options); !d.ok())
        return R::failure(d.message());
    // An aperture opens into the medium unless every coupling it has is a duct.
    for (size_t p = 0; p < a.acoustic.size(); ++p) {
        AcousticPort& port = a.acoustic[p];
        port.radiating = port.hasFreeField || !port.hasDuct;
        if (port.radiating) {
            port.radiatingIndex = static_cast<int>(a.radiating.size());
            a.radiating.push_back(static_cast<int>(p));
        }
        if (!port.hasFreeField && !port.hasDuct)
            a.warnings.push_back("nothing computed reaches the aperture " + port.id
                                 + ": no free-field or duct coupling joins it (it radiates, but no other node acts on it)");
    }
    return a;
}

// --- solving -------------------------------------------------------------------------------

// The pressure at `point` per unit volume flow of a monopole at `source`: j w rho G / (4 pi).
Complex monopole(const acoustics::Medium& medium, double frequency, const Vec3& source, const Vec3& point, bool attenuation)
{
    acoustics::PointSource s;
    s.position = source;
    s.frequencyHz = frequency;
    s.radius = 0.0;
    acoustics::PropagationOptions o;
    o.includeAttenuation = attenuation;
    o.includeDirectivity = false;
    o.minimumDistance = 1e-6;
    const acoustics::FreeFieldModel model(o);
    const double w = 2.0 * kPi * frequency;
    return kJ * w * medium.density / (4.0 * kPi) * model.transfer(s, point, medium).value;
}

struct DuctStamp {
    const PhysicalCoupling* coupling = nullptr;
    int a = 0, b = 0;
    Complex y11, y12, y21, y22;
    Complex k;
    double length = 0.0;
};

struct Linear {
    Eigen::MatrixXcd A, A1;  // the system and its mutual free-field part
    std::vector<DuctStamp> ducts;
    std::map<std::pair<int, int>, Complex> mutual;  // (receiver, source) -> Z
    std::vector<Complex> self;                      // per radiating aperture
};

Result<Linear> linearSystem(Assembly& a, const System& system, bool attenuation)
{
    using R = Result<Linear>;
    const int N = static_cast<int>(a.acoustic.size()), Rn = static_cast<int>(a.radiating.size());
    Linear L;
    L.A = Eigen::MatrixXcd::Zero(N + Rn, N + Rn);
    L.A1 = Eigen::MatrixXcd::Zero(N + Rn, N + Rn);
    const double rho = a.medium.density, c = a.medium.soundSpeed;
    for (int i = 0; i < N; ++i)
        L.A(i, i) += a.acoustic[i].deviceAdmittance;
    // Ducts.
    for (const auto& cp : system.couplings) {
        if (cp.model != kDuct)
            continue;
        DuctStamp d;
        d.coupling = &cp;
        d.a = a.acousticIndex.at(portKey(cp.from.node, cp.from.interface));
        d.b = a.acousticIndex.at(portKey(cp.to.node, cp.to.interface));
        acoustics::Duct duct;
        duct.id = cp.identity.id;
        duct.length = couplingParameter(cp, "length");
        duct.area = couplingParameter(cp, "area");
        duct.wallLosses = true;
        acoustics::DuctMedium dm;
        dm.density = rho;
        dm.soundSpeed = c;
        dm.viscosity = a.viscosity;
        d.length = duct.length;
        d.k = acoustics::ductWavenumber(duct, dm, a.frequency);
        const Complex Z = rho * a.omega / (d.k * duct.area);
        const Complex s = std::sin(d.k * duct.length), co = std::cos(d.k * duct.length);
        const Complex f = 1.0 / (kJ * Z * s);
        d.y11 = d.y22 = f * co;
        d.y12 = d.y21 = -f;
        L.A(d.a, d.a) += d.y11;
        L.A(d.a, d.b) += d.y12;
        L.A(d.b, d.a) += d.y21;
        L.A(d.b, d.b) += d.y22;
        if (acoustics::cutoffFrequency(duct, dm) < a.frequency)
            a.warnings.push_back("the duct " + cp.identity.id + " is above its first cross mode (" + fmt(acoustics::cutoffFrequency(duct, dm))
                                 + " Hz): plane waves no longer describe it");
        L.ducts.push_back(d);
    }
    // Radiation.
    L.self.assign(static_cast<size_t>(Rn), 0.0);
    for (int r = 0; r < Rn; ++r) {
        const AcousticPort& port = a.acoustic[a.radiating[r]];
        L.A(a.radiating[r], N + r) += 1.0;  // the flow into the medium leaves the aperture
        L.A(N + r, a.radiating[r]) = 1.0;
        const Complex self(rho * c * a.k * a.k / (4.0 * kPi), port.selfReactance);
        L.self[r] = self;
        L.A(N + r, N + r) = -self;
    }
    for (const auto& [receiver, source] : a.freePairs) {
        const AcousticPort& pr = a.acoustic[receiver];
        const AcousticPort& ps = a.acoustic[source];
        if (!pr.radiating || !ps.radiating)
            continue;
        const double d = (pr.position - ps.position).norm();
        const double size = std::max({pr.radius, ps.radius, 1e-6});
        if (d < 2.0 * size)
            a.warnings.push_back("the apertures " + pr.id + " and " + ps.id + " are closer (" + fmt(d)
                                 + " m) than twice their size: the point-aperture coupling is outside its validity");
        if (d == 0.0)
            return R::failure("the apertures " + pr.id + " and " + ps.id + " are at the same place");
        const Complex Z = monopole(a.medium, a.frequency, ps.position, pr.position, attenuation);
        L.mutual[{receiver, source}] = Z;
        L.A(N + pr.radiatingIndex, N + ps.radiatingIndex) += -Z;
        L.A1(N + pr.radiatingIndex, N + ps.radiatingIndex) += -Z;
    }
    return L;
}

// One acoustic input's KCL row; mechanical inputs have none.
struct InputMap {
    std::vector<NetworkInput> inputs;
    std::vector<int> acousticPort;    // -1 for mechanical
    std::vector<int> mechanicalPort;  // -1 for acoustic
};

InputMap mapInputs(const System& system, const Assembly& a)
{
    InputMap m;
    m.inputs = networkInputs(system);
    for (const auto& in : m.inputs) {
        const std::string key = portKey(in.node, in.interface);
        const auto ai = a.acousticIndex.find(key);
        const auto mi = a.mechanicalIndex.find(key);
        m.acousticPort.push_back(in.domain == Domain::Acoustic && ai != a.acousticIndex.end() ? ai->second : -1);
        m.mechanicalPort.push_back(in.domain == Domain::Mechanical && mi != a.mechanicalIndex.end() ? mi->second : -1);
    }
    return m;
}

struct MechanicalSolve {
    oscillators::Network network;
    Eigen::MatrixXcd transfer;  // coordinates x inputs: displacement per unit force
    Eigen::VectorXcd displacement;
    double supplied = 0.0;
    std::map<std::string, double> dissipated;
};

Result<MechanicalSolve> solveMechanical(const Assembly& a, const System& system, const InputMap& inputs, const Eigen::VectorXcd& x)
{
    using R = Result<MechanicalSolve>;
    MechanicalSolve m;
    const int n = static_cast<int>(a.mechanical.size());
    m.transfer = Eigen::MatrixXcd::Zero(n, static_cast<int>(inputs.inputs.size()));
    m.displacement = Eigen::VectorXcd::Zero(n);
    if (n == 0)
        return m;
    for (int i = 0; i < n; ++i) {
        const MechanicalPort& p = a.mechanical[i];
        m.network.names.push_back(p.id);
        m.network.masses.push_back(p.mass);
        if (p.stiffness > 0.0)
            m.network.springs.push_back({p.id, i, -1, p.stiffness});
        if (p.damping > 0.0)
            m.network.dampers.push_back({"port " + p.id, i, -1, p.damping});
    }
    for (const auto& c : system.couplings) {
        if (c.model != kSpring && c.model != kDamper)
            continue;
        const int i = a.mechanicalIndex.at(portKey(c.from.node, c.from.interface));
        const int j = a.mechanicalIndex.at(portKey(c.to.node, c.to.interface));
        if (c.model == kSpring)
            m.network.springs.push_back({"coupling " + c.identity.id, i, j, couplingParameter(c, "stiffness")});
        else
            m.network.dampers.push_back({"coupling " + c.identity.id, i, j, couplingParameter(c, "damping")});
    }
    for (size_t k = 0; k < inputs.inputs.size(); ++k) {
        if (inputs.mechanicalPort[k] < 0)
            continue;
        std::vector<Complex> force(static_cast<size_t>(n), 0.0);
        force[static_cast<size_t>(inputs.mechanicalPort[k])] = 1.0;
        auto r = oscillators::drivenResponse(m.network, force, {a.frequency});
        if (!r)
            return R::failure(r.message());
        for (int i = 0; i < n; ++i)
            m.transfer(i, static_cast<int>(k)) = r.value()[0].displacement[static_cast<size_t>(i)];
    }
    std::vector<Complex> force(static_cast<size_t>(n), 0.0);
    for (size_t k = 0; k < inputs.inputs.size(); ++k)
        if (inputs.mechanicalPort[k] >= 0)
            force[static_cast<size_t>(inputs.mechanicalPort[k])] += x(static_cast<int>(k));
    auto r = oscillators::drivenResponse(m.network, force, {a.frequency});
    if (!r)
        return R::failure(r.message());
    for (int i = 0; i < n; ++i)
        m.displacement(i) = r.value()[0].displacement[static_cast<size_t>(i)];
    m.supplied = r.value()[0].suppliedPower;
    m.dissipated = r.value()[0].dissipated;
    return m;
}

void fillLayer(PortState& st, const Layer& l, Complex u, double omega)
{
    st.material = l.material;
    st.shunt = l.shunt.kind;
    if (l.shunt.kind == "resistance" || l.shunt.kind == "resistance-capacitance")
        st.shunt += " " + fmt(l.shunt.resistance) + " ohm";
    if (l.shunt.kind == "capacitance" || l.shunt.kind == "resistance-capacitance")
        st.shunt += " " + fmt(l.shunt.capacitance) + " F";
    st.modulus = l.modulus;
    st.layerStiffness = l.stiffness.real();
    st.lossFactor = l.modulus.real() != 0.0 ? l.modulus.imag() / l.modulus.real() : 0.0;
    st.shuntPower = 0.5 * omega * l.stiffness.imag() * std::norm(u);
    st.layerVoltage = layerVoltage(l, u, omega);
}

double norm(const std::vector<Complex>& v)
{
    double s = 0.0;
    for (const auto& c : v)
        s += std::norm(c);
    return std::sqrt(s);
}

Result<NetworkSolution> solve(const System& system, double frequencyHz, const std::map<std::string, Complex>& drive,
                              const NetworkOptions& options, const std::set<std::string>& inert)
{
    using R = Result<NetworkSolution>;
    auto assembled = assemble(system, frequencyHz, inert, options);
    if (!assembled)
        return R::failure(assembled.message());
    Assembly& a = assembled.value();
    for (const auto& [id, value] : drive) {
        (void)value;
        const auto all = networkInputs(system);
        if (std::none_of(all.begin(), all.end(), [&](const NetworkInput& in) { return in.id == id; }))
            return R::failure("'" + id + "' is not an input of the network (node/actuator, volume velocity or force)");
    }
    auto linear = linearSystem(a, system, options.includeAttenuation);
    if (!linear)
        return R::failure(linear.message());
    const Linear& L = linear.value();

    NetworkSolution s;
    s.system = system.identity.id;
    s.frequency = frequencyHz;
    s.medium = a.medium;
    s.wavenumber = a.k;
    s.attenuation = options.includeAttenuation;
    const InputMap inputs = mapInputs(system, a);
    s.inputs = inputs.inputs;
    s.outputs = networkOutputs(system, options.fieldPoints);
    const int K = static_cast<int>(s.inputs.size()), N = static_cast<int>(a.acoustic.size());
    const int Rn = static_cast<int>(a.radiating.size()), O = static_cast<int>(s.outputs.size());
    s.x = Eigen::VectorXcd::Zero(K);
    for (int k = 0; k < K; ++k) {
        const auto it = drive.find(s.inputs[static_cast<size_t>(k)].id);
        if (it != drive.end())
            s.x(k) = it->second;
    }

    // The acoustic solve: every input at once (one right-hand side per input).
    Eigen::MatrixXcd B = Eigen::MatrixXcd::Zero(N + Rn, K);
    for (int k = 0; k < K; ++k)
        if (inputs.acousticPort[static_cast<size_t>(k)] >= 0)
            B(inputs.acousticPort[static_cast<size_t>(k)], k) = 1.0;
    Eigen::MatrixXcd T = Eigen::MatrixXcd::Zero(N + Rn, K), T0 = T, T1 = T;
    if (N + Rn > 0) {
        Eigen::FullPivLU<Eigen::MatrixXcd> lu(L.A);
        if (!lu.isInvertible())
            return R::failure("the acoustic network is singular at " + fmt(frequencyHz) + " Hz (a lossless closed cavity at resonance?)");
        T = lu.solve(B);
        s.reciprocalCondition = lu.rcond();
        const double bNorm = B.norm();
        s.solveResidual = bNorm > 0.0 ? (L.A * T - B).norm() / bNorm : 0.0;
        const Eigen::MatrixXcd A0 = L.A - L.A1;
        Eigen::FullPivLU<Eigen::MatrixXcd> lu0(A0);
        if (lu0.isInvertible()) {
            T0 = lu0.solve(B);
            T1 = -lu0.solve(L.A1 * T0);
        } else {
            a.warnings.push_back("the uncoupled network is singular: the orders of interaction are not reported");
            T0 = T;
            T1.setZero();
        }
        if (!T.allFinite())
            return R::failure("the acoustic network has no finite solution at " + fmt(frequencyHz) + " Hz");
    }
    const Eigen::VectorXcd z = T * s.x, z0 = T0 * s.x, z1 = T1 * s.x;

    auto mech = solveMechanical(a, system, inputs, s.x);
    if (!mech)
        return R::failure(mech.message());
    const MechanicalSolve& M = mech.value();

    // Sources of the field anywhere.
    s.sourceTransfer = Eigen::MatrixXcd::Zero(Rn, K);
    for (int r = 0; r < Rn; ++r) {
        s.sourcePositions.push_back(a.acoustic[a.radiating[r]].position);
        s.sourceFlows.push_back(z(N + r));
        s.sourceTransfer.row(r) = T.row(N + r);
    }

    // Outputs.
    s.H = Eigen::MatrixXcd::Zero(O, K);
    std::vector<Complex> yAcoustic, y0Acoustic, y01Acoustic;
    for (int o = 0; o < O; ++o) {
        const NetworkOutput& out = s.outputs[static_cast<size_t>(o)];
        OutputState d;
        d.output = out;
        const std::string key = portKey(out.node, out.interface);
        if (out.domain == Domain::Acoustic) {
            Eigen::RowVectorXcd g = Eigen::RowVectorXcd::Zero(N + Rn);
            if (out.node.empty()) {
                for (int r = 0; r < Rn; ++r)
                    g(N + r) = monopole(a.medium, a.frequency, s.sourcePositions[static_cast<size_t>(r)], out.position, options.includeAttenuation);
            } else {
                const auto it = a.acousticIndex.find(key);
                if (it != a.acousticIndex.end())
                    g(it->second) = 1.0;
            }
            s.H.row(o) = g * T;
            d.direct = (g * z0)(0);
            d.singleScattering = (g * z1)(0);
            d.value = (g * z)(0);
            d.multipleScattering = d.value - d.direct - d.singleScattering;
            if (out.node.empty())
                for (int r = 0; r < Rn; ++r)
                    d.byPort.push_back(g(N + r) * z(N + r));
            yAcoustic.push_back(d.value);
            y0Acoustic.push_back(d.direct);
            y01Acoustic.push_back(d.direct + d.singleScattering);
        } else {
            const auto it = a.mechanicalIndex.find(key);
            if (it != a.mechanicalIndex.end()) {
                Complex factor = 1.0;
                if (out.quantity == "velocity")
                    factor = kJ * a.omega;
                else if (out.quantity == "acceleration")
                    factor = -a.omega * a.omega;
                s.H.row(o) = factor * M.transfer.row(it->second);
                d.value = factor * M.displacement(it->second);
            }
        }
        for (int k = 0; k < K; ++k)
            d.byInput.push_back(s.H(o, k) * s.x(k));
        s.detail.push_back(std::move(d));
    }
    s.y = s.H * s.x;
    if (norm(yAcoustic) > 0.0) {
        std::vector<Complex> e0, e1;
        for (size_t i = 0; i < yAcoustic.size(); ++i) {
            e0.push_back(yAcoustic[i] - y0Acoustic[i]);
            e1.push_back(yAcoustic[i] - y01Acoustic[i]);
        }
        s.independentResponseError = norm(e0) / norm(yAcoustic);
        s.singleScatteringError = norm(e1) / norm(yAcoustic);
    }

    // Ports and their energy.
    for (int i = 0; i < N; ++i) {
        const AcousticPort& p = a.acoustic[i];
        PortState st;
        st.id = p.id;
        st.node = p.node;
        st.interface = p.interface;
        st.domain = Domain::Acoustic;
        st.model = p.model;
        st.position = p.position;
        st.radiating = p.radiating;
        st.ka = a.k * p.radius;
        st.pressure = z(i);
        st.deviceFlow = p.deviceAdmittance * st.pressure;
        if (p.radiating)
            st.radiatedFlow = z(N + p.radiatingIndex);
        for (int k = 0; k < K; ++k)
            if (inputs.acousticPort[static_cast<size_t>(k)] == i)
                st.inputFlow += s.x(k);
        st.injected = 0.5 * (st.pressure * std::conj(st.inputFlow)).real();
        st.radiated = 0.5 * (st.pressure * std::conj(st.radiatedFlow)).real();
        st.absorbed = 0.5 * (st.pressure * std::conj(st.deviceFlow)).real();
        if (p.layer.present) {
            const Complex u = st.deviceFlow / (kJ * a.omega * p.pistonArea);  // the piston's displacement
            fillLayer(st, p.layer, u, a.omega);
        }
        s.energy.injected += st.injected;
        s.energy.radiated += st.radiated;
        s.energy.absorbed += st.absorbed;
        s.ports.push_back(st);
    }
    for (int i = 0; i < static_cast<int>(a.mechanical.size()); ++i) {
        const MechanicalPort& p = a.mechanical[i];
        PortState st;
        st.id = p.id;
        st.node = p.node;
        st.interface = p.interface;
        st.domain = Domain::Mechanical;
        st.model = "mechanical.lumped";
        st.position = p.position;
        st.displacement = M.displacement(i);
        for (int k = 0; k < K; ++k)
            if (inputs.mechanicalPort[static_cast<size_t>(k)] == i)
                st.force += s.x(k);
        const Complex v = kJ * a.omega * st.displacement;
        st.injected = 0.5 * (st.force * std::conj(v)).real();
        st.absorbed = 0.5 * p.damping * std::norm(v);
        if (p.layer.present)
            fillLayer(st, p.layer, st.displacement, a.omega);
        s.ports.push_back(st);
    }
    s.energy.mechanicalSupplied = M.supplied;
    for (const auto& [name, w] : M.dissipated)
        s.energy.mechanicalDissipated += w;
    s.energy.mechanicalResidual = s.energy.mechanicalSupplied - s.energy.mechanicalDissipated;

    // Per-input power, combined and alone.
    for (int k = 0; k < K; ++k) {
        const int ap = inputs.acousticPort[static_cast<size_t>(k)], mp = inputs.mechanicalPort[static_cast<size_t>(k)];
        const Complex xk = s.x(k);
        if (ap >= 0) {
            s.inputPower.push_back(0.5 * (z(ap) * std::conj(xk)).real());
            s.inputPowerAlone.push_back(0.5 * (T(ap, k) * xk * std::conj(xk)).real());
        } else if (mp >= 0) {
            s.inputPower.push_back(0.5 * (std::conj(xk) * kJ * a.omega * M.displacement(mp)).real());
            s.inputPowerAlone.push_back(0.5 * (std::conj(xk) * kJ * a.omega * M.transfer(mp, k) * xk).real());
        } else {
            s.inputPower.push_back(0.0);
            s.inputPowerAlone.push_back(0.0);
        }
    }

    // Couplings.
    const double c0 = a.medium.soundSpeed, alpha = options.includeAttenuation ? a.medium.attenuation : 0.0;
    for (const auto& cp : system.couplings) {
        CouplingState cs;
        cs.id = cp.identity.id;
        cs.model = cp.model;
        cs.mechanism = std::string(distributed::nameOf(cp.mechanism));
        cs.from = portKey(cp.from.node, cp.from.interface);
        cs.to = portKey(cp.to.node, cp.to.interface);
        cs.oneWay = !cp.bidirectional;
        const distributed::CouplingModel* model = distributed::couplingModel(cp.model);
        cs.fidelity = model ? std::string(distributed::nameOf(model->fidelity)) : std::string();
        const Node* fn = nullptr;
        const Node* tn = nullptr;
        const auto* fi = interfaceOf(system, cp.from, &fn);
        const auto* ti = interfaceOf(system, cp.to, &tn);
        const Vec3 fp = fn->interfacePosition(*fi), tp = tn->interfacePosition(*ti);
        cs.length = (tp - fp).norm();
        if (cp.bandMin && frequencyHz < siOf(*cp.bandMin))
            cs.inBand = false;
        if (cp.bandMax && frequencyHz > siOf(*cp.bandMax))
            cs.inBand = false;
        if (!cs.inBand)
            a.warnings.push_back("the coupling " + cs.id + " is used outside its stated band at " + fmt(frequencyHz) + " Hz");
        if (cs.oneWay)
            a.warnings.push_back("the coupling " + cs.id + " acts one way only: the network is not reciprocal and its energy balance is not guaranteed");
        if (cp.model == kFreeField) {
            cs.computed = true;
            cs.computedBy = "network operator";
            const int from = a.acousticIndex.at(cs.from), to = a.acousticIndex.at(cs.to);
            cs.delay = cs.length / c0;
            cs.phase = -a.k * cs.length;
            cs.attenuation = std::exp(-alpha * cs.length);
            const auto zt = L.mutual.find({to, from});
            const auto zf = L.mutual.find({from, to});
            cs.transfer = zt == L.mutual.end() ? Complex(0.0) : zt->second;
            const AcousticPort& pf = a.acoustic[from];
            const AcousticPort& pt = a.acoustic[to];
            if (pf.radiating && pt.radiating) {
                const Complex uf = z(N + pf.radiatingIndex), ut = z(N + pt.radiatingIndex);
                if (zt != L.mutual.end())
                    cs.power = -0.5 * (zt->second * uf * std::conj(ut)).real();
                if (zf != L.mutual.end() && cp.bidirectional)
                    cs.powerReverse = -0.5 * (zf->second * ut * std::conj(uf)).real();
            }
            if (!cp.path.empty())
                cs.notes.push_back("the free-field model follows the straight line between the apertures; the path's waypoints are not followed");
            if (!cp.through.empty())
                cs.notes.push_back("the path passes through nodes the free-field model does not see (no transmission loss)");
        } else if (cp.model == kDuct) {
            cs.computed = true;
            cs.computedBy = "network operator";
            for (const auto& d : L.ducts) {
                if (d.coupling != &cp)
                    continue;
                cs.length = d.length;
                cs.delay = d.length * d.k.real() / a.omega;
                cs.phase = -d.k.real() * d.length;
                cs.attenuation = std::exp(d.k.imag() * d.length);
                const Complex pa = z(d.a), pb = z(d.b);
                const Complex ua = d.y11 * pa + d.y12 * pb, ub = d.y21 * pa + d.y22 * pb;  // into the duct
                cs.transfer = std::abs(pa) > 0.0 ? pb / pa : Complex(0.0);
                cs.power = -0.5 * (pb * std::conj(ub)).real();
                cs.powerReverse = -0.5 * (pa * std::conj(ua)).real();
                cs.dissipated = 0.5 * (pa * std::conj(ua) + pb * std::conj(ub)).real();
                s.energy.ductLoss += cs.dissipated;
            }
        } else if (cp.model == kSpring || cp.model == kDamper) {
            cs.computed = true;
            cs.computedBy = "network operator (oscillators::Network)";
            const int i = a.mechanicalIndex.at(cs.from), j = a.mechanicalIndex.at(cs.to);
            const Complex coefficient = cp.model == kSpring ? Complex(couplingParameter(cp, "stiffness"))
                                                            : kJ * a.omega * couplingParameter(cp, "damping");
            cs.transfer = coefficient;
            const Complex ui = M.displacement(i), uj = M.displacement(j);
            const Complex onTo = coefficient * (ui - uj);
            cs.power = 0.5 * (onTo * std::conj(kJ * a.omega * uj)).real();
            cs.powerReverse = 0.5 * (-onTo * std::conj(kJ * a.omega * ui)).real();
            cs.dissipated = -(cs.power + cs.powerReverse);
            cs.notes.push_back("a massless lumped element: no propagation delay");
        } else if (cp.model == kFdtd) {
            cs.computedBy = "full-wave run only (coupling::fullWaveCheck)";
            a.notComputed.push_back("coupling " + cs.id + " (" + cp.model + "): computed only by the full-wave run, not by the network operator");
        } else {
            cs.computedBy = "no solver (interface model)";
            a.notComputed.push_back("coupling " + cs.id + " (" + cp.model + "): the model has no solver yet");
        }
        s.couplings.push_back(std::move(cs));
    }
    s.energy.residual = s.energy.injected - s.energy.radiated - s.energy.absorbed - s.energy.ductLoss;

    // Completeness: every pair of radiating apertures acts on each other in both directions.
    for (int r1 = 0; r1 < Rn && s.complete; ++r1)
        for (int r2 = 0; r2 < Rn; ++r2)
            if (r1 != r2 && !a.freePairs.count({a.radiating[r1], a.radiating[r2]})) {
                s.complete = false;
                break;
            }
    s.reciprocal = a.reciprocal;
    s.energy.farFieldComparable = s.complete && s.reciprocal && (alpha == 0.0 || a.medium.attenuation == 0.0);

    // Inputs and outputs no model reaches.
    for (const auto& n : system.nodes) {
        for (const auto& act : n.control.actuators) {
            const auto* i = n.interface(act.interface);
            const bool used = i && ((i->domain == Domain::Acoustic && act.quantity == "volume-velocity")
                                    || (i->domain == Domain::Mechanical && act.quantity == "force"));
            if (!used)
                a.notComputed.push_back("actuator " + n.identity.id + "/" + act.id + " (" + act.quantity + "): no stage-2 model drives it");
        }
        for (const auto& sensor : n.control.sensors) {
            const auto* i = n.interface(sensor.interface);
            const bool used = i && ((i->domain == Domain::Acoustic && sensor.quantity == "pressure")
                                    || (i->domain == Domain::Mechanical
                                        && (sensor.quantity == "displacement" || sensor.quantity == "velocity" || sensor.quantity == "acceleration")));
            if (!used)
                a.notComputed.push_back("sensor " + n.identity.id + "/" + sensor.id + " (" + sensor.quantity + "): no stage-2 model computes it");
        }
    }

    s.fidelity = "reduced-order network model: compact apertures as monopoles in a homogeneous free medium, plane-wave ducts, lumped "
                 "devices and lumped mechanical coordinates; the feedback between nodes is solved (multiple scattering); not a spatial "
                 "simulation";
    s.assumptions = {
        "apertures are compact monopoles: their normals, directivity and size beyond the end reactance are not used",
        "the medium is homogeneous and at rest; nothing reflects from or transmits through structures between the nodes",
        "only the apertures a free-field coupling joins act on each other (a missing coupling acts as a screen); the field at a "
        "point is the free-field sum of every radiating aperture's flow",
        "no transduction joins a node's acoustic and mechanical interfaces: H has no cross terms between the domains",
        "time convention exp(+j w t); peak amplitudes"};
    if (!s.complete)
        s.assumptions.push_back("this network is not complete: some radiating apertures are not coupled, so the far-field check does not apply");
    if (a.mechanical.empty() == false && N > 0)
        s.assumptions.push_back("the acoustic and the mechanical sub-networks are solved separately");
    s.warnings = a.warnings;
    s.notComputed = a.notComputed;
    return s;
}

}  // namespace

// --- public ---------------------------------------------------------------------------------

std::vector<NetworkInput> networkInputs(const System& system)
{
    std::vector<NetworkInput> out;
    for (const auto& n : system.nodes)
        for (const auto& act : n.control.actuators) {
            const auto* i = n.interface(act.interface);
            if (!i)
                continue;
            const bool acoustic = i->domain == Domain::Acoustic && act.quantity == "volume-velocity";
            const bool mechanical = i->domain == Domain::Mechanical && act.quantity == "force";
            if (!acoustic && !mechanical)
                continue;
            NetworkInput in;
            in.id = n.identity.id + "/" + act.id;
            in.node = n.identity.id;
            in.actuator = act.id;
            in.interface = act.interface;
            in.domain = i->domain;
            in.quantity = act.quantity;
            in.unit = acoustic ? "m^3/s" : "N";
            out.push_back(in);
        }
    return out;
}

std::vector<NetworkOutput> networkOutputs(const System& system, const std::vector<Vec3>& fieldPoints)
{
    std::vector<NetworkOutput> out;
    for (const auto& n : system.nodes)
        for (const auto& sensor : n.control.sensors) {
            const auto* i = n.interface(sensor.interface);
            if (!i)
                continue;
            const bool acoustic = i->domain == Domain::Acoustic && sensor.quantity == "pressure";
            const bool mechanical = i->domain == Domain::Mechanical
                                    && (sensor.quantity == "displacement" || sensor.quantity == "velocity" || sensor.quantity == "acceleration");
            if (!acoustic && !mechanical)
                continue;
            NetworkOutput o;
            o.id = n.identity.id + "/" + sensor.id;
            o.node = n.identity.id;
            o.sensor = sensor.id;
            o.interface = sensor.interface;
            o.domain = i->domain;
            o.quantity = sensor.quantity;
            o.unit = acoustic ? "Pa" : sensor.quantity == "displacement" ? "m" : sensor.quantity == "velocity" ? "m/s" : "m/s^2";
            o.position = n.interfacePosition(*i);
            out.push_back(o);
        }
    for (size_t p = 0; p < fieldPoints.size(); ++p) {
        NetworkOutput o;
        o.id = "point:" + std::to_string(p);
        o.domain = Domain::Acoustic;
        o.quantity = "pressure";
        o.unit = "Pa";
        o.position = fieldPoints[p];
        out.push_back(o);
    }
    return out;
}

Result<acoustics::Medium> networkMedium(const System& system)
{
    using R = Result<acoustics::Medium>;
    const auto& p = system.environment.properties;
    const auto density = p.find("density"), speed = p.find("sound-speed"), temperature = p.find("temperature");
    acoustics::Medium m;
    if (density != p.end() && speed != p.end()) {
        m.name = system.name.empty() ? "the system's medium" : system.name + " medium";
        m.density = siOf(density->second);
        m.soundSpeed = siOf(speed->second);
        if (temperature != p.end())
            m.temperatureK = siOf(temperature->second);
        m.basis = "the system's environment (density and sound speed as stated)";
    } else if (temperature != p.end()) {
        m = acoustics::airAtTemperature(siOf(temperature->second));
    } else {
        return R::failure("the system's environment states neither a density and a sound speed nor a temperature: no medium");
    }
    const auto attenuation = p.find("attenuation");
    if (attenuation != p.end())
        m.attenuation = siOf(attenuation->second);
    if (Status v = m.validate(); !v.ok())
        return R::failure("the system's medium: " + v.message());
    return m;
}

Result<NetworkSolution> solveNetwork(const System& system, double frequencyHz, const std::map<std::string, Complex>& drive,
                                     const NetworkOptions& options)
{
    return solve(system, frequencyHz, drive, options, {});
}

Result<std::vector<NetworkSolution>> sweepNetwork(const System& system, const std::vector<double>& frequenciesHz,
                                                  const std::map<std::string, Complex>& drive, const NetworkOptions& options)
{
    using R = Result<std::vector<NetworkSolution>>;
    std::vector<NetworkSolution> out;
    for (double f : frequenciesHz) {
        auto s = solve(system, f, drive, options, {});
        if (!s)
            return R::failure(s.message());
        out.push_back(std::move(s.value()));
    }
    return out;
}

Complex fieldAt(const NetworkSolution& s, const Vec3& point)
{
    Complex p = 0.0;
    for (size_t r = 0; r < s.sourcePositions.size(); ++r)
        p += monopole(s.medium, s.frequency, s.sourcePositions[r], point, s.attenuation) * s.sourceFlows[r];
    return p;
}

std::vector<Complex> fieldByInput(const NetworkSolution& s, const Vec3& point)
{
    std::vector<Complex> out(s.inputs.size(), 0.0);
    for (size_t r = 0; r < s.sourcePositions.size(); ++r) {
        const Complex g = monopole(s.medium, s.frequency, s.sourcePositions[r], point, s.attenuation);
        for (size_t k = 0; k < s.inputs.size(); ++k)
            out[k] += g * s.sourceTransfer(static_cast<int>(r), static_cast<int>(k)) * s.x(static_cast<int>(k));
    }
    return out;
}

double farFieldPower(const NetworkSolution& s, double radius, int polar, int azimuthal)
{
    if (s.sourcePositions.empty() || radius <= 0.0)
        return 0.0;
    Vec3 centre = Vec3::Zero();
    for (const auto& p : s.sourcePositions)
        centre += p;
    centre /= static_cast<double>(s.sourcePositions.size());
    std::vector<double> nodes, weights;
    gaussLegendre01(std::max(polar, 2), nodes, weights);
    const int M = std::max(azimuthal, 4);
    double total = 0.0;
    for (size_t q = 0; q < nodes.size(); ++q) {
        const double mu = 2.0 * nodes[q] - 1.0, wmu = 2.0 * weights[q];
        const double sinTheta = std::sqrt(std::max(0.0, 1.0 - mu * mu));
        for (int m = 0; m < M; ++m) {
            const double phi = 2.0 * kPi * (m + 0.5) / M;
            const Vec3 point = centre + radius * Vec3(sinTheta * std::cos(phi), sinTheta * std::sin(phi), mu);
            total += wmu * (2.0 * kPi / M) * std::norm(fieldAt(s, point));
        }
    }
    return total * radius * radius / (2.0 * s.medium.impedance());
}

Result<std::vector<PortInfluence>> portInfluence(const System& system, double frequencyHz, const std::map<std::string, Complex>& drive,
                                                 const NetworkOptions& options)
{
    using R = Result<std::vector<PortInfluence>>;
    auto base = solve(system, frequencyHz, drive, options, {});
    if (!base)
        return R::failure(base.message());
    std::vector<PortInfluence> out;
    for (const auto& port : base.value().ports) {
        if (port.domain != Domain::Acoustic || port.model == kRigid)
            continue;
        auto changed = solve(system, frequencyHz, drive, options, {port.id});
        if (!changed)
            return R::failure(changed.message());
        PortInfluence pi;
        pi.port = port.id;
        pi.change = "made rigid (its " + port.model + " device removed)";
        for (size_t o = 0; o < base.value().outputs.size(); ++o) {
            pi.outputs.push_back(base.value().outputs[o].id);
            const double w = std::abs(base.value().y(static_cast<int>(o))), wo = std::abs(changed.value().y(static_cast<int>(o)));
            pi.with.push_back(w);
            pi.without.push_back(wo);
            pi.changeDb.push_back(w > 0.0 && wo > 0.0 ? 20.0 * std::log10(w / wo) : 0.0);
        }
        pi.injectedWith = base.value().energy.injected;
        pi.injectedWithout = changed.value().energy.injected;
        out.push_back(std::move(pi));
    }
    return out;
}

Result<RegionAnalysis> analyzeRegion(const System& system, std::string_view regionId, double frequencyHz,
                                     const std::map<std::string, Complex>& drive, int samplesPerAxis, const NetworkOptions& options)
{
    using R = Result<RegionAnalysis>;
    const distributed::Region* region = system.region(regionId);
    if (!region)
        return R::failure("the system has no region '" + std::string(regionId) + "'");
    const int n = std::clamp(samplesPerAxis, 1, 9);
    std::vector<Vec3> points;
    const auto axis = [&](int d, int i) {
        const double lo = region->min(d), hi = region->max(d);
        return n == 1 || hi == lo ? 0.5 * (lo + hi) : lo + (hi - lo) * i / (n - 1);
    };
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            for (int k = 0; k < n; ++k)
                points.push_back(Vec3(axis(0, i), axis(1, j), axis(2, k)));
    const Vec3 centre = 0.5 * (region->min + region->max);
    NetworkOptions o = options;
    o.fieldPoints = points;
    o.fieldPoints.push_back(centre);
    auto solved = solve(system, frequencyHz, drive, o, {});
    if (!solved)
        return R::failure(solved.message());
    const NetworkSolution& s = solved.value();
    RegionAnalysis ra;
    ra.region = region->id;
    ra.samples = static_cast<int>(points.size());
    const size_t first = s.outputs.size() - points.size() - 1;
    const size_t K = s.inputs.size();
    ra.inputMeanSquare.assign(K, 0.0);
    double direct = 0.0, single = 0.0, multiple = 0.0;
    for (size_t p = 0; p < points.size(); ++p) {
        const OutputState& d = s.detail[first + p];
        ra.meanSquarePressure += std::norm(d.value);
        ra.peakPressure = std::max(ra.peakPressure, std::abs(d.value));
        for (size_t k = 0; k < K; ++k)
            ra.inputMeanSquare[k] += std::norm(d.byInput[k]);
        direct += std::norm(d.direct);
        single += std::norm(d.singleScattering);
        multiple += std::norm(d.multipleScattering);
    }
    const double count = static_cast<double>(points.size());
    ra.meanSquarePressure /= count;
    ra.meanIntensity = ra.meanSquarePressure / (2.0 * s.medium.impedance());
    for (auto& v : ra.inputMeanSquare) {
        v /= count;
        ra.incoherentMeanSquare += v;
    }
    const OutputState& c = s.detail.back();
    for (size_t k = 0; k < K; ++k) {
        ra.inputs.push_back(s.inputs[k].id);
        ra.inputPhase.push_back(std::abs(c.byInput[k]) > 0.0 && std::abs(c.value) > 0.0 ? std::arg(c.byInput[k] / c.value) : 0.0);
    }
    ra.interferenceGain = ra.incoherentMeanSquare > 0.0 ? ra.meanSquarePressure / ra.incoherentMeanSquare : 0.0;
    const double parts = direct + single + multiple;
    if (parts > 0.0) {
        ra.directShare = direct / parts;
        ra.singleShare = single / parts;
        ra.multipleShare = multiple / parts;
    }
    for (size_t k = 0; k < K; ++k) {
        ra.injected += s.inputPower[k];
        ra.injectedIncoherent += s.inputPowerAlone[k];
    }
    ra.powerGain = ra.injectedIncoherent > 0.0 ? ra.injected / ra.injectedIncoherent : 0.0;
    ra.concentration = ra.powerGain > 0.0 ? ra.interferenceGain / ra.powerGain : 0.0;
    return ra;
}

// --- json -----------------------------------------------------------------------------------

json NetworkSolution::toJson() const
{
    json j;
    j["format"] = "resonant.distributed-network-solution";
    j["modelVersion"] = kDistributedNetworkModelVersion;
    j["system"] = system;
    j["frequency"] = frequency;
    j["medium"] = acoustics::toJson(medium);
    j["wavenumber"] = wavenumber;
    json ins = json::array();
    for (size_t k = 0; k < inputs.size(); ++k)
        ins.push_back({{"id", inputs[k].id}, {"quantity", inputs[k].quantity}, {"unit", inputs[k].unit}, {"value", complexJson(x(static_cast<int>(k)))},
                       {"power", k < inputPower.size() ? inputPower[k] : 0.0}, {"powerAlone", k < inputPowerAlone.size() ? inputPowerAlone[k] : 0.0}});
    j["inputs"] = ins;
    json outs = json::array();
    for (const auto& d : detail) {
        json byInput = json::array();
        for (const auto& c : d.byInput)
            byInput.push_back(complexJson(c));
        outs.push_back({{"id", d.output.id}, {"quantity", d.output.quantity}, {"unit", d.output.unit}, {"position", vecJson(d.output.position)},
                        {"value", complexJson(d.value)}, {"byInput", byInput}, {"direct", complexJson(d.direct)},
                        {"singleScattering", complexJson(d.singleScattering)}, {"multipleScattering", complexJson(d.multipleScattering)}});
    }
    j["outputs"] = outs;
    json h = json::array();
    for (int r = 0; r < H.rows(); ++r) {
        json row = json::array();
        for (int c = 0; c < H.cols(); ++c)
            row.push_back(complexJson(H(r, c)));
        h.push_back(row);
    }
    j["H"] = h;
    json ps = json::array();
    for (const auto& p : ports)
        ps.push_back({{"id", p.id}, {"domain", distributed::nameOf(p.domain)}, {"model", p.model}, {"position", vecJson(p.position)},
                      {"radiating", p.radiating}, {"ka", p.ka}, {"pressure", complexJson(p.pressure)}, {"radiatedFlow", complexJson(p.radiatedFlow)},
                      {"deviceFlow", complexJson(p.deviceFlow)}, {"inputFlow", complexJson(p.inputFlow)}, {"displacement", complexJson(p.displacement)},
                      {"force", complexJson(p.force)}, {"injected", p.injected}, {"radiated", p.radiated}, {"absorbed", p.absorbed},
                      {"material", p.material}, {"shunt", p.shunt}, {"modulus", complexJson(p.modulus)}, {"layerStiffness", p.layerStiffness},
                      {"lossFactor", p.lossFactor}, {"shuntPower", p.shuntPower}, {"layerVoltage", p.layerVoltage}});
    j["ports"] = ps;
    json cs = json::array();
    for (const auto& c : couplings)
        cs.push_back({{"id", c.id}, {"model", c.model}, {"mechanism", c.mechanism}, {"from", c.from}, {"to", c.to}, {"computedBy", c.computedBy},
                      {"computed", c.computed}, {"oneWay", c.oneWay}, {"fidelity", c.fidelity}, {"length", c.length}, {"delay", c.delay},
                      {"phase", c.phase}, {"attenuation", c.attenuation}, {"transfer", complexJson(c.transfer)}, {"inBand", c.inBand},
                      {"power", c.power}, {"powerReverse", c.powerReverse}, {"dissipated", c.dissipated}, {"notes", c.notes}});
    j["couplings"] = cs;
    j["energy"] = {{"injected", energy.injected}, {"radiated", energy.radiated}, {"absorbed", energy.absorbed}, {"ductLoss", energy.ductLoss},
                   {"residual", energy.residual}, {"mechanicalSupplied", energy.mechanicalSupplied},
                   {"mechanicalDissipated", energy.mechanicalDissipated}, {"mechanicalResidual", energy.mechanicalResidual},
                   {"farFieldComparable", energy.farFieldComparable}};
    j["independentResponseError"] = independentResponseError;
    j["singleScatteringError"] = singleScatteringError;
    j["reciprocal"] = reciprocal;
    j["complete"] = complete;
    j["linearSolve"] = {{"relativeResidual", solveResidual}, {"reciprocalCondition", reciprocalCondition}};
    j["fidelity"] = fidelity;
    j["assumptions"] = assumptions;
    j["warnings"] = warnings;
    j["notComputed"] = notComputed;
    return j;
}

json RegionAnalysis::toJson() const
{
    return {{"region", region}, {"samples", samples}, {"meanSquarePressure", meanSquarePressure}, {"meanIntensity", meanIntensity},
            {"peakPressure", peakPressure}, {"inputs", inputs}, {"inputMeanSquare", inputMeanSquare}, {"inputPhase", inputPhase},
            {"incoherentMeanSquare", incoherentMeanSquare}, {"interferenceGain", interferenceGain}, {"directShare", directShare},
            {"singleShare", singleShare}, {"multipleShare", multipleShare}, {"injected", injected},
            {"injectedIncoherent", injectedIncoherent}, {"powerGain", powerGain}, {"concentration", concentration}};
}

std::vector<PortDecay> portDecayTimes(const distributed::System& system, double frequencyHz, const NetworkSolution* solved)
{
    std::vector<PortDecay> out;
    auto medium = networkMedium(system);
    if (!medium || !(frequencyHz > 0.0))
        return out;
    const acoustics::Medium m = medium.value();
    double viscosity = 1.81e-5;
    if (const auto v = system.environment.properties.find("viscosity"); v != system.environment.properties.end())
        viscosity = siOf(v->second);
    const double k = 2.0 * kPi * frequencyHz / m.soundSpeed;
    const double radiation = m.density * m.soundSpeed * k * k / (4.0 * kPi);  // Pa s/m^3: a free monopole
    const double never = std::numeric_limits<double>::infinity();
    const double w = 2.0 * kPi * frequencyHz;
    // The shunt's loss of a material port, from the solved layer: Im(k) / w.
    auto shuntDamping = [&](const std::string& id) {
        if (!solved)
            return 0.0;
        for (const auto& p : solved->ports)
            if (p.id == id && !p.material.empty())
                return std::max(p.lossFactor * p.layerStiffness / w, 0.0);
        return 0.0;
    };
    const std::string shuntBasis = solved ? ", the shunt's loss from the solved layer" : ", the shunt's loss left out";
    for (const auto& node : system.nodes) {
        for (const auto& i : node.interfaces) {
            if (!i.port)
                continue;
            const std::string id = portKey(node.identity.id, i.id);
            const std::string& model = i.port->model;
            if (model == "acoustic.helmholtz") {
                manipulators::HelmholtzSpec spec;
                spec.cavityRadius = parameter(*i.port, "cavity-radius");
                spec.cavityLength = parameter(*i.port, "cavity-length");
                spec.neckRadius = parameter(*i.port, "neck-radius");
                spec.neckLength = parameter(*i.port, "neck-length");
                spec.flanged = false;
                spec.radiationLoss = false;
                spec.viscousLoss = true;
                spec.density = m.density;
                spec.soundSpeed = m.soundSpeed;
                spec.viscosity = viscosity;
                if (!spec.validate().ok())
                    continue;
                const double mass = m.density * manipulators::helmholtzEffectiveLength(spec) / spec.neckArea();
                const double r = manipulators::helmholtzViscousResistance(spec, frequencyHz) + radiation;
                out.push_back({id, model, r > 0.0 ? 2.0 * mass / r : never, "2 M / (R_viscous + R_radiation), M = rho l_eff / S_neck"});
            } else if (model == "acoustic.piezo-membrane") {
                const double mass = parameter(*i.port, "mass"), c = parameter(*i.port, "damping"), area = parameter(*i.port, "area");
                const double r = c + shuntDamping(id) + radiation * area * area;
                out.push_back({id, model, r > 0.0 ? 2.0 * mass / r : never, "2 m / (c + c_shunt + R_radiation S^2)" + shuntBasis});
            } else if (model == "mechanical.lumped" || model == "mechanical.piezo-shunted") {
                const double mass = parameter(*i.port, "mass"), c = parameter(*i.port, "damping") + shuntDamping(id);
                out.push_back({id, model, c > 0.0 ? 2.0 * mass / c : never, "2 m / (c + c_shunt) with its own damper; coupling dampers left out" + (model == "mechanical.piezo-shunted" ? shuntBasis : std::string())});
            }
        }
    }
    return out;
}

}  // namespace resonant::coupling
