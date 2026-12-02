// The backends of physical computing (REQ-CHAT-20261128-145, RES-PHC-013..016, ADR-000259).
#include "coupling/ComputingBackends.h"

#include "acoustics/Propagation.h"
#include "computing/ComputingCatalog.h"
#include "computing/ComputingDesign.h"
#include "fdtd/FdtdGrid.h"
#include "fdtd/FdtdRun.h"
#include "manipulators/Helmholtz.h"
#include "metastructure/Fidelity.h"
#include "simulation/Job.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <set>

namespace resonant::coupling {

using nlohmann::json;
using computing::ComputationClass;
using computing::DataLabel;

namespace {

constexpr double kPi = std::numbers::pi;
const std::complex<double> kJ(0.0, 1.0);

double num(const json& params, const char* name, double fallback)
{
    if (!params.contains(name))
        return fallback;
    const json& p = params[name];
    if (p.is_number())
        return p.get<double>();
    if (p.is_object() && p.contains("value") && p["value"].is_number())
        return p["value"].get<double>();
    return fallback;
}
std::vector<double> vec(const json& params, const char* name)
{
    std::vector<double> out;
    if (!params.contains(name))
        return out;
    const json& p = params[name];
    const json& v = p.is_object() && p.contains("value") ? p["value"] : p;
    if (v.is_array())
        for (const json& x : v)
            out.push_back(x.get<double>());
    return out;
}
bool flag(const json& params, const char* name, bool fallback)
{
    return params.contains(name) && params[name].is_boolean() ? params[name].get<bool>() : fallback;
}
std::string text(const json& params, const char* name, const std::string& fallback)
{
    return params.contains(name) && params[name].is_string() ? params[name].get<std::string>() : fallback;
}

std::string unitOf(std::string_view quantity)
{
    if (const auto* q = computing::findKind(computing::CatalogSection::ChannelQuantity, quantity))
        return q->extra.value("unit", std::string("1"));
    return "1";
}

bool active(const std::vector<std::string>& list, const std::string& id) { return list.empty() || std::find(list.begin(), list.end(), id) != list.end(); }

void channels(const computing::PhysicalComputingDevice& d, const computing::Configuration& c, ComputingModel& m)
{
    for (const auto& in : d.network.inputs)
        if (active(c.activeInputs, in.id)) {
            m.inputs.push_back(in.id);
            m.inputQuantities.push_back(in.quantity);
            m.inputUnits.push_back(unitOf(in.quantity));
        }
    for (const auto& out : d.network.outputs)
        if (active(c.activeOutputs, out.id)) {
            m.outputs.push_back(out.id);
            m.outputQuantities.push_back(out.quantity);
            m.outputUnits.push_back(unitOf(out.quantity));
        }
}

// --- mechanical.lumped-network --------------------------------------------------------------

}  // namespace

Result<oscillators::Network> mechanicalNetwork(const computing::PhysicalComputingDevice& d, const computing::Configuration& c,
                                               std::map<std::string, int>* indexOut, std::vector<const computing::PhysicalCoupling*>* others)
{
    using R = Result<oscillators::Network>;
    oscillators::Network net;
    std::map<std::string, int> index;
    for (const auto& n : d.network.nodes) {
        const json p = computing::effectiveNodeParameters(d, c, n.id);
        const int i = static_cast<int>(net.names.size());
        index[n.id] = i;
        net.names.push_back(n.id);
        net.masses.push_back(num(p, "mass", 0.0));
        if (n.kind == "mass-resonator") {
            net.springs.push_back({n.id + " spring", i, -1, num(p, "stiffness", 0.0)});
            if (num(p, "damping", 0.0) > 0.0)
                net.dampers.push_back({n.id + " damping", i, -1, num(p, "damping", 0.0)});
        } else if (n.kind != "mass") {
            return R::failure("a mechanical lumped network does not model a " + n.kind);
        }
    }
    for (const auto& k : d.network.couplings) {
        if (k.kind == "abstract" || !computing::couplingActive(c, k.id))
            continue;
        const json p = computing::effectiveCouplingParameters(d, c, k.id);
        const int i = index.at(k.from), j = k.to.empty() ? -1 : index.at(k.to);
        if (k.kind == "spring")
            net.springs.push_back({k.id, i, j, num(p, "stiffness", 0.0)});
        else if (k.kind == "damper")
            net.dampers.push_back({text(p, "mechanism", k.id), i, j, num(p, "damping", 0.0)});
        else if (others)
            others->push_back(&k);
        else
            return R::failure("a mechanical lumped network does not model a " + k.kind + " coupling");
    }
    net.unitsNote = "displacement (m), mass (kg), stiffness (N/m), damping (N s/m)";
    if (indexOut)
        *indexOut = index;
    return net;
}

namespace {

Status mechanical(const computing::PhysicalComputingDevice& d, const computing::Configuration& c, ComputingModel& m)
{
    std::map<std::string, int> index;
    auto net = mechanicalNetwork(d, c, &index, nullptr);
    if (!net)
        return Status::failure(net.message());
    m.network = net.take();
    for (const auto& name : m.network.names)
        m.coordinates.push_back(name + " (displacement, m)");
    m.network.unitsNote = "displacement (m), mass (kg), stiffness (N/m), damping (N s/m)";
    const int n = m.network.size();
    m.spec.B = Eigen::MatrixXd::Zero(n, static_cast<long>(m.inputs.size()));
    m.spec.Cy = Eigen::MatrixXd::Zero(static_cast<long>(m.outputs.size()), n);
    for (size_t a = 0; a < m.inputs.size(); ++a) {
        const auto& in = *std::find_if(d.network.inputs.begin(), d.network.inputs.end(), [&](const auto& x) { return x.id == m.inputs[a]; });
        m.spec.B(index.at(in.node), static_cast<long>(a)) = 1.0;  // a force in N on the node's coordinate
    }
    for (size_t r = 0; r < m.outputs.size(); ++r) {
        const auto& out = *std::find_if(d.network.outputs.begin(), d.network.outputs.end(), [&](const auto& x) { return x.id == m.outputs[r]; });
        m.spec.Cy(static_cast<long>(r), index.at(out.node)) = 1.0;
        m.spec.derivative.push_back(out.quantity == "velocity" ? 1 : 0);
    }
    m.record.computation = ComputationClass::ReducedOrder;
    m.record.producedBy = "mechanical.lumped-network (oscillators::Network, drivenResponse / integrate)";
    m.record.producedByVersion = std::string(kComputingBackendsVersion) + "/network " + oscillators::kNetworkModelVersion;
    m.record.assumptions = {"lumped masses on linear springs and viscous dampers", "small displacements, linear response"};
    m.record.omittedEffects = {"distributed (internal) modes of the masses and springs", "nonlinearity of the springs and dampers",
                               "losses other than the stated viscous dampers", "the mounting's own compliance"};
    return m.network.validate();
}

// --- acoustic.helmholtz-network --------------------------------------------------------------

struct HelmholtzElements {
    // Per coordinate: inertance, and the resistances as functions of the frequency.
    std::vector<double> inertance;
    std::vector<std::function<double(double)>> radiation, viscous;
    std::vector<std::string> names;
    std::vector<double> own, suspension;  // a piston's own acoustic stiffness and suspension resistance (0 for a neck)
};

Status helmholtz(const computing::PhysicalComputingDevice& d, const computing::Configuration& c, const acoustics::Medium& medium,
                 double referenceHz, bool viscous, ComputingModel& m)
{
    const double rho = medium.density, cs = medium.soundSpeed, mu = viscous ? 1.81e-5 : 0.0;  // viscosity of air near 20 degC (0: inviscid)
    struct Cavity {
        std::string id;
        double volume = 0.0, radius = 0.0;
    };
    std::vector<Cavity> cavities;
    std::map<std::string, size_t> cavityOf;
    HelmholtzElements e;
    // Inflow incidence: per coordinate, (cavity, +1 into / -1 out of).
    std::vector<std::vector<std::pair<size_t, double>>> incidence;
    std::map<std::string, manipulators::HelmholtzSpec> specs;
    std::map<std::string, size_t> ownNeck;
    for (const auto& n : d.network.nodes) {
        const json p = computing::effectiveNodeParameters(d, c, n.id);
        if (n.kind == "helmholtz-resonator") {
            manipulators::HelmholtzSpec s;
            s.cavityRadius = num(p, "cavityRadius", 0.0);
            s.cavityLength = num(p, "cavityLength", 0.0);
            s.neckRadius = num(p, "neckRadius", 0.0);
            s.neckLength = num(p, "neckLength", 0.0);
            s.flanged = flag(p, "flanged", true);
            s.density = rho;
            s.soundSpeed = cs;
            s.viscosity = mu;
            if (Status v = s.validate(); !v)
                return Status::failure(n.id + ": " + v.message());
            cavityOf[n.id] = cavities.size();
            cavities.push_back({n.id, s.volume(), s.cavityRadius});
            specs[n.id] = s;
            if (text(p, "opening", "outside") == "outside") {
                ownNeck[n.id] = e.inertance.size();
                const double S = s.neckArea();
                e.inertance.push_back(rho * manipulators::helmholtzEffectiveLength(s) / S);
                e.radiation.push_back([s](double f) { return manipulators::helmholtzRadiationResistance(s, f); });
                e.viscous.push_back([s](double f) { return manipulators::helmholtzViscousResistance(s, f); });
                e.names.push_back(n.id + " neck");
                e.own.push_back(0.0);
                e.suspension.push_back(0.0);
                incidence.push_back({{cavityOf[n.id], 1.0}});  // the volume moved into the cavity through its own neck
                m.coordinates.push_back(n.id + " neck (volume moved in, m^3)");
            }
        } else if (n.kind == "acoustic-cavity") {
            cavityOf[n.id] = cavities.size();
            cavities.push_back({n.id, num(p, "volume", 0.0), 0.0});
        } else {
            return Status::failure("the Helmholtz network does not model a " + n.kind);
        }
    }
    for (const auto& k : d.network.couplings) {
        if (k.kind == "abstract" || !computing::couplingActive(c, k.id))
            continue;
        if (k.kind != "acoustic-neck" && k.kind != "acoustic-piston")
            return Status::failure("the Helmholtz network does not model a " + k.kind + " coupling");
        const json p = computing::effectiveCouplingParameters(d, c, k.id);
        if (k.kind == "acoustic-piston") {
            // A rigid piston in the wall (REQ-CHAT-20261128-165): its mass and the fluid's on its faces
            // (an orifice's end corrections), its suspension's stiffness and loss, per volume moved.
            const double a = num(p, "radius", 0.0), mass = num(p, "mass", 0.0), stiff = num(p, "stiffness", 0.0), damp = num(p, "damping", 0.0);
            const size_t from = cavityOf.at(k.from);
            const bool toOutside = k.to.empty();
            const double Rf = cavities[from].radius, Rt = toOutside ? 0.0 : cavities[cavityOf.at(k.to)].radius;
            if (!(a > 0.0) || (Rf > 0.0 && !(a < Rf)) || (Rt > 0.0 && !(a < Rt)))
                return Status::failure(k.id + ": a piston is narrower than the cavities it sits between");
            const double S = kPi * a * a;
            const double faces = rho * manipulators::connectorEffectiveLength(a, 0.0, Rf, Rt) / S;
            e.inertance.push_back(mass / (S * S) + faces);
            e.viscous.push_back([](double) { return 0.0; });
            if (toOutside) {
                e.radiation.push_back([rho, cs](double f) {
                    const double kk = 2.0 * kPi * f / cs;
                    return rho * cs * kk * kk / (2.0 * kPi);
                });
                incidence.push_back({{from, 1.0}});
            } else {
                e.radiation.push_back([](double) { return 0.0; });
                incidence.push_back({{from, -1.0}, {cavityOf.at(k.to), 1.0}});
            }
            e.own.push_back(stiff / (S * S));
            e.suspension.push_back(damp / (S * S));
            e.names.push_back(k.id);
            m.coordinates.push_back(k.id + " (piston: volume moved " + (toOutside ? std::string("in from outside") : "from " + k.from + " to " + k.to) +
                                    ", m^3)");
            continue;
        }
        const double a = num(p, "radius", 0.0), L = num(p, "length", 0.0);
        const size_t from = cavityOf.at(k.from);
        const bool toOutside = k.to.empty();
        const double Rf = cavities[from].radius, Rt = toOutside ? 0.0 : cavities[cavityOf.at(k.to)].radius;
        if (Rf > 0.0 && !(a < Rf))
            return Status::failure(k.id + ": a neck is narrower than the cavity it opens from");
        const double Leff = manipulators::connectorEffectiveLength(a, L, Rf, Rt);
        e.inertance.push_back(rho * Leff / (kPi * a * a));
        e.viscous.push_back([a, Leff, rho, mu](double f) { return manipulators::connectorViscousResistance(a, Leff, f, rho, mu); });
        if (toOutside) {
            // An opening to the outside radiates like a flanged mouth.
            e.radiation.push_back([rho, cs](double f) {
                const double kk = 2.0 * kPi * f / cs;
                return rho * cs * kk * kk / (2.0 * kPi);
            });
            incidence.push_back({{from, 1.0}});
        } else {
            e.radiation.push_back([](double) { return 0.0; });
            incidence.push_back({{from, -1.0}, {cavityOf.at(k.to), 1.0}});  // from `from` into `to`
        }
        e.names.push_back(k.id);
        e.own.push_back(0.0);
        e.suspension.push_back(0.0);
        m.coordinates.push_back(k.id + " (volume moved " + (toOutside ? std::string("in from outside") : "from " + k.from + " to " + k.to) + ", m^3)");
    }
    const long n = static_cast<long>(e.inertance.size());
    if (n == 0)
        return Status::failure("the Helmholtz network has no neck: nothing can move");
    m.network.names = e.names;
    m.network.massMatrix = Eigen::MatrixXd::Zero(n, n);
    for (long i = 0; i < n; ++i)
        m.network.massMatrix(i, i) = e.inertance[static_cast<size_t>(i)];
    m.network.stiffnessMatrix = Eigen::MatrixXd::Zero(n, n);
    std::vector<Eigen::VectorXd> inflow(cavities.size(), Eigen::VectorXd::Zero(n));
    for (long i = 0; i < n; ++i)
        for (const auto& [cav, sign] : incidence[static_cast<size_t>(i)])
            inflow[cav](i) += sign;
    for (size_t k = 0; k < cavities.size(); ++k) {
        if (!(cavities[k].volume > 0.0))
            return Status::failure(cavities[k].id + ": a cavity has a positive volume");
        m.network.stiffnessMatrix += (rho * cs * cs / cavities[k].volume) * inflow[k] * inflow[k].transpose();
    }
    for (long i = 0; i < n; ++i)
        m.network.stiffnessMatrix(i, i) += e.own[static_cast<size_t>(i)];
    const bool pistons = std::any_of(e.suspension.begin(), e.suspension.end(), [](double r) { return r > 0.0; });
    auto resistances = [e, n, pistons](double w) {
        const double f = w / (2.0 * kPi);
        std::map<std::string, Eigen::MatrixXd> parts;
        Eigen::MatrixXd rad = Eigen::MatrixXd::Zero(n, n), visc = Eigen::MatrixXd::Zero(n, n);
        for (long i = 0; i < n; ++i) {
            rad(i, i) = e.radiation[static_cast<size_t>(i)](f);
            visc(i, i) = e.viscous[static_cast<size_t>(i)](f);
        }
        parts["radiation"] = rad;
        parts["viscous"] = visc;
        if (pistons) {
            Eigen::MatrixXd suspension = Eigen::MatrixXd::Zero(n, n);
            for (long i = 0; i < n; ++i)
                suspension(i, i) = e.suspension[static_cast<size_t>(i)];
            parts["suspension"] = suspension;
        }
        return parts;
    };
    m.spec.damping = resistances;
    // Transients: the resistances frozen at the reference frequency (the lowest natural frequency by default).
    m.network.dampingByMechanism = resistances(2.0 * kPi * std::max(referenceHz, 1.0));
    if (!(referenceHz > 0.0)) {
        auto modes = oscillators::naturalModes(m.network);
        referenceHz = modes && !modes.value().empty() ? modes.value().front().undampedHz : 100.0;
        m.network.dampingByMechanism = resistances(2.0 * kPi * referenceHz);
    }
    m.referenceFrequencyHz = referenceHz;
    m.network.unitsNote = "volume moved (m^3), inertance (kg/m^4), stiffness rho c^2 / V (Pa/m^3), resistance (Pa s/m^3)";
    // Inputs: a driving pressure at a resonator's mouth (its own neck). Outputs: cavity pressures.
    m.spec.B = Eigen::MatrixXd::Zero(n, static_cast<long>(m.inputs.size()));
    for (size_t a = 0; a < m.inputs.size(); ++a) {
        const auto& in = *std::find_if(d.network.inputs.begin(), d.network.inputs.end(), [&](const auto& x) { return x.id == m.inputs[a]; });
        if (in.quantity != "pressure" || !ownNeck.count(in.node))
            return Status::failure("the Helmholtz network is driven by a pressure at the mouth of a resonator that opens to the outside ('" + in.id + "')");
        m.spec.B(static_cast<long>(ownNeck[in.node]), static_cast<long>(a)) = 1.0;
    }
    m.spec.Cy = Eigen::MatrixXd::Zero(static_cast<long>(m.outputs.size()), n);
    for (size_t r = 0; r < m.outputs.size(); ++r) {
        const auto& out = *std::find_if(d.network.outputs.begin(), d.network.outputs.end(), [&](const auto& x) { return x.id == m.outputs[r]; });
        if (out.quantity != "pressure")
            return Status::failure("the Helmholtz network computes cavity pressures ('" + out.id + "' asks for " + out.quantity + ")");
        const size_t k = cavityOf.at(out.node);
        m.spec.Cy.row(static_cast<long>(r)) = (rho * cs * cs / cavities[k].volume) * inflow[k].transpose();
        m.spec.derivative.push_back(0);
    }
    // Validity of the lumped model at the reference frequency.
    const double k0 = 2.0 * kPi * referenceHz / cs;
    for (const auto& [id, s] : specs) {
        const double size = std::max(2.0 * s.cavityRadius, s.cavityLength);
        if (k0 * size > 0.5)
            m.warnings.push_back(id + ": the cavity is " + std::to_string(k0 * size) +
                                 " radians of a wavelength across at the reference frequency; the lumped model needs it small (below about 0.5)");
    }
    m.record.computation = ComputationClass::ReducedOrder;
    m.record.producedBy = "acoustic.helmholtz-network (manipulators Helmholtz elements on oscillators::Network)";
    m.record.producedByVersion = std::string(kComputingBackendsVersion) + "/helmholtz " + manipulators::kHelmholtzModelVersion;
    m.record.assumptions = {"cavities and necks small compared with the wavelength (ka, kL << 1)", "plane flow in the necks",
                            "end corrections 8a/3pi (flanged mouth) and Ingard's inner correction", "radiation into a half space at each open mouth"};
    m.record.omittedEffects = {"higher acoustic modes of the cavities", "mutual radiation between the mouths", "thermal boundary-layer losses in the cavities",
                               "nonlinear (jet) losses at large amplitude", "the frequency dependence of the resistances in transients (frozen at the reference frequency)"};
    if (!viscous)
        m.record.omittedEffects.push_back("the viscous losses in the necks (switched off: an inviscid model, compared with an inviscid solver)");
    return m.network.validate();
}

// --- acoustic.free-field and acoustic.fdtd --------------------------------------------------------

Status field(const computing::PhysicalComputingDevice& d, const computing::Configuration& c, ComputingModel& m)
{
    std::map<std::string, Vec3> position;
    for (const auto& n : d.network.nodes) {
        const json p = computing::effectiveNodeParameters(d, c, n.id);
        const auto v = vec(p, "position");
        if (v.size() != 3)
            return Status::failure(n.id + ": a position has three coordinates");
        position[n.id] = Vec3(v[0], v[1], v[2]);
    }
    // Which source reaches which point: only along a declared free-field path.
    std::set<std::pair<std::string, std::string>> paths;
    for (const auto& k : d.network.couplings)
        if (k.kind == "acoustic-path" && computing::couplingActive(c, k.id))
            paths.insert({k.from, k.to});
    for (const auto& id : m.inputs) {
        const auto& in = *std::find_if(d.network.inputs.begin(), d.network.inputs.end(), [&](const auto& x) { return x.id == id; });
        if (in.quantity != "volume-velocity")
            return Status::failure("a field model is driven by the volume velocity of its sources ('" + id + "')");
        acoustics::PointSource s;
        s.label = in.node;
        s.position = position.at(in.node);
        s.radius = 1e-3;
        m.sources.push_back(s);
    }
    for (const auto& id : m.outputs) {
        const auto& out = *std::find_if(d.network.outputs.begin(), d.network.outputs.end(), [&](const auto& x) { return x.id == id; });
        if (out.quantity != "pressure")
            return Status::failure("a field model computes the pressure at its points ('" + id + "')");
        acoustics::TargetPoint t;
        t.label = out.node;
        t.position = position.at(out.node);
        m.points.push_back(t);
        // A free field carries every source to every point: the physics, not the graph, decides.
        for (size_t s = 0; s < m.sources.size(); ++s)
            if (!paths.count({m.sources[s].label, out.node}))
                m.warnings.push_back("the graph declares no path from " + m.sources[s].label + " to " + out.node +
                                     ", but the free field carries one: the computed field includes it");
    }
    return Status::success();
}

}  // namespace

Result<ComputingModel> buildComputingModel(const computing::PhysicalComputingDesign& source, std::string_view configuration, const ModelOptions& o)
{
    using R = Result<ComputingModel>;
    auto normalized = computing::normalizeDesign(source);
    if (!normalized)
        return R::failure(normalized.message());
    const computing::PhysicalComputingDesign& design = normalized.value();
    const computing::Configuration* c = design.configuration(configuration);
    if (!c)
        return R::failure("the design has no configuration '" + std::string(configuration) + "'");
    const computing::PhysicalComputingDevice* d = design.device(c->device);
    if (!d->programmableElements.empty())
        return R::failure("the device " + d->identity.id + " has programmable elements: their parameters are computed from each configuration's "
                          "material state through the programmed network (coupling/ComputingProgrammable, REQ-CHAT-20261128-165)");
    ComputingModel m;
    m.backend = o.backend.empty() ? d->backend : o.backend;
    m.device = d->identity.id;
    m.configuration = c->identity.id;
    m.designKey = computing::contentKey(design);
    m.configurationKey = computing::configurationKey(design, *c);
    m.medium = o.medium;
    m.fdtdPointsPerWavelength = o.fdtdPointsPerWavelength;
    m.fdtdCellSize = o.fdtdCellSize;
    if (!o.backend.empty() && o.backend != d->backend) {
        const bool fieldPair = (o.backend == "acoustic.fdtd" && d->backend == "acoustic.free-field") ||
                               (o.backend == "acoustic.free-field" && d->backend == "acoustic.fdtd");
        if (!fieldPair)
            return R::failure("the device " + d->identity.id + " is modelled by " + d->backend + "; " + o.backend + " does not model the same elements");
    }
    channels(*d, *c, m);
    Status s = Status::success();
    if (m.backend == "mechanical.lumped-network")
        s = mechanical(*d, *c, m);
    else if (m.backend == "acoustic.helmholtz-network")
        s = helmholtz(*d, *c, m.medium, o.referenceFrequencyHz, o.viscous, m);
    else if (m.backend == "acoustic.free-field" || m.backend == "acoustic.fdtd")
        s = field(*d, *c, m);
    else
        return R::failure("the backend " + m.backend + " is not executed by this application yet");
    if (!s)
        return R::failure(m.backend + ": " + s.message());
    if (m.backend == "acoustic.free-field") {
        m.record.computation = ComputationClass::ReducedOrder;
        m.record.producedBy = "acoustic.free-field (acoustics::propagationMatrix, free-field model)";
        m.record.producedByVersion = kComputingBackendsVersion;
        m.record.assumptions = {"point monopoles in a homogeneous, unbounded medium", "linear acoustics, one frequency"};
        m.record.omittedEffects = {"scattering by any object", "the sources' own size and directivity", "boundaries and reflections", "nonlinear propagation"};
        m.record.modelFidelity = std::string(metastructure::toString(metastructure::Fidelity::FrequencyDomainSpatial));
    } else if (m.backend == "acoustic.fdtd") {
        m.record.computation = ComputationClass::Simulated;
        m.record.producedBy = "acoustic.fdtd (fdtd::run, staggered-grid linear acoustics, absorbing boundaries)";
        m.record.producedByVersion = kComputingBackendsVersion;
        m.record.assumptions = {"linear acoustics on a uniform grid", "sources and points at their nearest cell centres", "absorbing layers on every face"};
        m.record.modelFidelity = std::string(metastructure::toString(metastructure::Fidelity::TransientSpatial));
    } else {
        m.record.modelFidelity = std::string(metastructure::toString(metastructure::Fidelity::ReducedOrder));
    }
    m.record.label = DataLabel::Simulated;
    m.record.designKey = m.designKey;
    m.record.configurationKey = m.configurationKey;
    for (const auto& w : m.warnings)
        m.record.assumptions.push_back("warning: " + w);
    return m;
}

namespace {

// The free-field transfer: pressure at each point per unit volume velocity of each source.
Eigen::MatrixXcd freeField(const ComputingModel& m, double f, const computing::PhysicalComputingDevice* device = nullptr)
{
    std::vector<acoustics::PointSource> s = m.sources;
    for (auto& x : s)
        x.frequencyHz = f;
    acoustics::PropagationOptions po;
    po.includeAttenuation = false;
    acoustics::FreeFieldModel model(po);
    Eigen::MatrixXcd H = acoustics::propagationMatrix(s, m.points, m.medium, model);  // Pa per unit strength (Pa at 1 m)
    const double w = 2.0 * kPi * f;
    (void)device;
    return H * (kJ * w * m.medium.density / (4.0 * kPi));  // strength of a monopole of volume velocity Q: j w rho Q / 4 pi
}

struct FdtdLayout {
    fdtd::GridSpec grid;
    std::vector<std::array<int, 3>> sourceCells, pointCells;
    double snap = 0.0;  // largest distance from a node to its cell centre, m
    Vec3 origin;
};

Result<FdtdLayout> fdtdLayout(const ComputingModel& m, double f)
{
    using R = Result<FdtdLayout>;
    if (m.sources.empty() || m.points.empty())
        return R::failure("an FDTD run needs at least one source and one point");
    FdtdLayout l;
    const double c = m.medium.soundSpeed;
    const double dx = m.fdtdCellSize > 0.0 ? m.fdtdCellSize : c / f / m.fdtdPointsPerWavelength;
    if (c / f / dx < 10.0)
        return R::failure("the FDTD cell of " + std::to_string(dx) + " m gives " + std::to_string(c / f / dx) +
                          " cells per wavelength at " + std::to_string(f) + " Hz; at least 10 are needed");
    Vec3 lo = m.sources[0].position, hi = lo;
    auto grow = [&](const Vec3& p) {
        lo = lo.cwiseMin(p);
        hi = hi.cwiseMax(p);
    };
    for (const auto& s : m.sources)
        grow(s.position);
    for (const auto& p : m.points)
        grow(p.position);
    const double margin = 6.0 * dx;
    lo -= Vec3::Constant(margin);
    hi += Vec3::Constant(margin);
    l.origin = lo;
    l.grid.nx = std::max(3, static_cast<int>(std::ceil((hi.x() - lo.x()) / dx)) + 1);
    l.grid.ny = std::max(3, static_cast<int>(std::ceil((hi.y() - lo.y()) / dx)) + 1);
    l.grid.nz = std::max(3, static_cast<int>(std::ceil((hi.z() - lo.z()) / dx)) + 1);
    l.grid.dx = dx;
    l.grid.materials = {fdtd::CellMaterial{"medium", m.medium.density, c, 0.0, false, false}};
    l.grid.boundary.fill(fdtd::BoundaryKind::Absorbing);
    l.grid.dt = 0.95 * fdtd::stabilityLimit(dx, c, 3);
    if (l.grid.interiorCells() > 4'000'000)
        return R::failure("the FDTD grid would have " + std::to_string(l.grid.interiorCells()) + " cells: the points are too far apart for this frequency");
    auto cell = [&](const Vec3& p) {
        std::array<int, 3> ijk{static_cast<int>(std::lround((p.x() - lo.x()) / dx)), static_cast<int>(std::lround((p.y() - lo.y()) / dx)),
                               static_cast<int>(std::lround((p.z() - lo.z()) / dx))};
        const Vec3 centre = lo + dx * Vec3(ijk[0], ijk[1], ijk[2]);
        l.snap = std::max(l.snap, (centre - p).norm());
        return ijk;
    };
    for (const auto& s : m.sources)
        l.sourceCells.push_back(cell(s.position));
    for (const auto& p : m.points)
        l.pointCells.push_back(cell(p.position));
    return l;
}

// One FDTD run at a frequency with the given source phasors (volume velocity, m^3/s); the
// harmonic pressure at each point.
Result<Eigen::VectorXcd> fdtdHarmonic(const ComputingModel& m, double f, const Eigen::VectorXcd& q, JobContext* context, std::vector<std::string>* notes)
{
    using R = Result<Eigen::VectorXcd>;
    auto layout = fdtdLayout(m, f);
    if (!layout)
        return R::failure(layout.message());
    fdtd::Problem problem;
    problem.grid = layout.value().grid;
    const double w = 2.0 * kPi * f;
    for (size_t s = 0; s < m.sources.size(); ++s) {
        if (std::abs(q(static_cast<long>(s))) == 0.0)
            continue;
        fdtd::GridSource g;
        g.i = layout.value().sourceCells[s][0];
        g.j = layout.value().sourceCells[s][1];
        g.k = layout.value().sourceCells[s][2];
        g.strength = w * std::abs(q(static_cast<long>(s)));                 // volume acceleration j w Q
        g.waveform.kind = dsp::WaveformKind::Continuous;
        g.waveform.frequencyHz = f;
        g.waveform.phase = std::arg(q(static_cast<long>(s))) + kPi / 2.0;
        problem.sources.push_back(g);
    }
    for (size_t p = 0; p < m.points.size(); ++p)
        problem.probes.push_back({Id(m.points[p].label), m.points[p].label, m.points[p].position, layout.value().pointCells[p][0],
                                  layout.value().pointCells[p][1], layout.value().pointCells[p][2]});
    // Long enough for the ramp, the farthest path and the analysis window.
    double farthest = 0.0;
    for (const auto& s : m.sources)
        for (const auto& p : m.points)
            farthest = std::max(farthest, (s.position - p.position).norm());
    const double duration = (4.0 + 8.0 + 4.0) / f + 1.5 * farthest / m.medium.soundSpeed;
    problem.steps = static_cast<long>(std::ceil(duration / problem.grid.dt));
    problem.recording.harmonicFrequencyHz = f;
    problem.recording.harmonicPeriods = 8.0;
    problem.recording.energySamples = 0;
    fdtd::RunOutput out;
    const fdtd::RunEnd end = fdtd::run(problem, out, context);
    if (end.kind != fdtd::RunEnd::Kind::Completed)
        return R::failure("the FDTD run did not complete: " + end.message);
    Eigen::VectorXcd p(static_cast<long>(m.points.size()));
    for (size_t k = 0; k < m.points.size(); ++k) {
        const auto& cellIdx = layout.value().pointCells[k];
        p(static_cast<long>(k)) = out.harmonic[problem.grid.interiorIndex(cellIdx[0], cellIdx[1], cellIdx[2])];
    }
    if (notes) {
        notes->push_back("FDTD grid " + std::to_string(problem.grid.nx) + " x " + std::to_string(problem.grid.ny) + " x " + std::to_string(problem.grid.nz) +
                         " cells of " + std::to_string(problem.grid.dx) + " m (" + std::to_string(m.medium.soundSpeed / f / problem.grid.dx) + " per wavelength), " +
                         std::to_string(problem.steps) + " steps");
        if (layout.value().snap > 0.0)
            notes->push_back("sources and points moved to their cell centres by up to " + std::to_string(layout.value().snap) + " m");
    }
    return p;
}

}  // namespace

Result<TransferResult> computingTransfer(const ComputingModel& m, const std::vector<double>& frequencies, JobContext* context)
{
    using R = Result<TransferResult>;
    TransferResult t;
    t.frequenciesHz = frequencies;
    t.record = m.record;
    t.warnings = m.warnings;
    if (m.backend == "acoustic.free-field" || m.backend == "acoustic.fdtd") {
        for (double f : frequencies) {
            if (!(f > 0.0))
                return R::failure("frequencies must be positive");
            if (m.backend == "acoustic.free-field") {
                t.H.push_back(freeField(m, f));
                continue;
            }
            Eigen::MatrixXcd H(static_cast<long>(m.points.size()), static_cast<long>(m.sources.size()));
            for (size_t s = 0; s < m.sources.size(); ++s) {
                Eigen::VectorXcd q = Eigen::VectorXcd::Zero(static_cast<long>(m.sources.size()));
                q(static_cast<long>(s)) = 1e-6;  // 1 cm^3/s; the response is linear
                auto p = fdtdHarmonic(m, f, q, context, s == 0 ? &t.warnings : nullptr);
                if (!p)
                    return R::failure(p.message());
                H.col(static_cast<long>(s)) = p.value() / 1e-6;
            }
            t.H.push_back(H);
        }
        return t;
    }
    auto points = oscillators::transferMatrix(m.network, m.spec, frequencies);
    if (!points)
        return R::failure(points.message());
    for (auto& p : points.value())
        t.H.push_back(std::move(p.H));
    return t;
}

Result<HarmonicOutput> computingHarmonic(const ComputingModel& m, const computing::HarmonicSet& input, JobContext* context)
{
    using R = Result<HarmonicOutput>;
    HarmonicOutput h;
    h.frequencyHz = input.frequencyHz;
    h.record = m.record;
    h.warnings = m.warnings;
    Eigen::VectorXcd u = Eigen::VectorXcd::Zero(static_cast<long>(m.inputs.size()));
    for (const auto& c : input.channels) {
        const auto it = std::find(m.inputs.begin(), m.inputs.end(), c.channel);
        if (it == m.inputs.end())
            return R::failure("'" + c.channel + "' is not an input in use of the configuration " + m.configuration);
        u(static_cast<long>(it - m.inputs.begin())) = c.amplitude;
    }
    for (long i = 0; i < u.size(); ++i)
        h.inputs.push_back(u(i));
    if (m.backend == "acoustic.free-field" || m.backend == "acoustic.fdtd") {
        Eigen::VectorXcd p;
        if (m.backend == "acoustic.free-field") {
            p = freeField(m, input.frequencyHz) * u;
        } else {
            auto r = fdtdHarmonic(m, input.frequencyHz, u, context, &h.warnings);
            if (!r)
                return R::failure(r.message());
            p = r.value();
        }
        for (long i = 0; i < p.size(); ++i)
            h.outputs.push_back(p(i));
        // The radiated power of the source set from the combined field at the sources (free field):
        // W = 1/2 sum_i Re(conj(Q_i) p_i) with p_i the pressure the others and itself make there.
        const double w = 2.0 * kPi * input.frequencyHz, k = w / m.medium.soundSpeed, rho = m.medium.density;
        double power = 0.0;
        for (size_t a = 0; a < m.sources.size(); ++a)
            for (size_t b = 0; b < m.sources.size(); ++b) {
                const double r = (m.sources[a].position - m.sources[b].position).norm();
                const double g = a == b ? 1.0 : std::sin(k * r) / (k * r);  // Re of the free-field mutual radiation
                power += 0.5 * (std::conj(u(static_cast<long>(a))) * u(static_cast<long>(b))).real() * rho * w * w / (4.0 * kPi * m.medium.soundSpeed) * g;
            }
        h.suppliedPower = power;
        h.dissipated["radiated to infinity"] = power;
        h.warnings.push_back("the radiated power is the free-field monopole formula from the sources' strengths and spacing");
        return h;
    }
    auto b = oscillators::harmonicBalance(m.network, m.spec, u, input.frequencyHz);
    if (!b)
        return R::failure(b.message());
    for (long i = 0; i < b.value().output.size(); ++i)
        h.outputs.push_back(b.value().output(i));
    h.suppliedPower = b.value().suppliedPower;
    h.dissipated = b.value().dissipated;
    h.kineticEnergy = b.value().kineticEnergy;
    h.potentialEnergy = b.value().potentialEnergy;
    h.balanceResidual = b.value().residual;
    return h;
}

Result<TransientOutput> computingTransient(const ComputingModel& m, const computing::SampledSignals& in, double duration, JobContext* context)
{
    using R = Result<TransientOutput>;
    if (m.backend != "mechanical.lumped-network" && m.backend != "acoustic.helmholtz-network")
        return R::failure("transients of " + m.backend + " are computed by their own runs (the FDTD records its probes); not through this interface yet");
    if (!(in.sampleRateHz > 0.0) || !(duration > 0.0))
        return R::failure("a transient needs input signals with a sample rate and a positive duration");
    const double fs = in.sampleRateHz;
    std::vector<const std::vector<double>*> u(m.inputs.size(), nullptr);
    for (size_t a = 0; a < m.inputs.size(); ++a)
        if (const auto* c = in.find(m.inputs[a]))
            u[a] = &c->samples;
    const Eigen::MatrixXd B = m.spec.B;
    oscillators::TransientOptions o;
    o.duration = duration;
    o.samples = static_cast<int>(std::llround(duration * fs)) + 1;
    // The step: at most 1/40 of the input's sample interval's period content, at least 1/200 of the shortest period.
    auto modes = oscillators::naturalModes(m.network);
    double fmax = fs / 2.0;
    if (modes)
        for (const auto& md : modes.value())
            fmax = std::max(fmax, md.undampedHz);
    o.dt = std::min(1.0 / (40.0 * fmax), 1.0 / (8.0 * fs));
    o.force = [&](double t) {
        std::vector<double> f(static_cast<size_t>(m.network.size()), 0.0);
        const double x = t * fs;
        const size_t i = static_cast<size_t>(std::floor(x));
        const double frac = x - static_cast<double>(i);
        for (size_t a = 0; a < u.size(); ++a) {
            if (!u[a] || u[a]->empty())
                continue;
            const auto& s = *u[a];
            const double v = i + 1 < s.size() ? (1.0 - frac) * s[i] + frac * s[i + 1] : (i < s.size() ? s[i] : 0.0);
            for (long k = 0; k < B.rows(); ++k)
                f[static_cast<size_t>(k)] += B(k, static_cast<long>(a)) * v;
        }
        return f;
    };
    const bool elementWise = m.network.massMatrix.size() == 0;
    o.elementFlows = elementWise && std::find(m.spec.derivative.begin(), m.spec.derivative.end(), 1) != m.spec.derivative.end();
    auto rec = oscillators::integrate(m.network, o, context);
    if (!rec)
        return R::failure(rec.message());
    const auto& r = rec.value();
    TransientOutput t;
    t.record = m.record;
    t.warnings = m.warnings;
    if (m.backend == "acoustic.helmholtz-network")
        t.warnings.push_back("the resistances are frozen at " + std::to_string(m.referenceFrequencyHz) + " Hz in the time domain");
    t.outputs.sampleRateHz = fs;
    const size_t n = static_cast<size_t>(std::llround(duration * fs));
    for (size_t row = 0; row < m.outputs.size(); ++row) {
        computing::ChannelSignal ch{m.outputs[row], m.outputQuantities[row], m.outputUnits[row], std::vector<double>(n, 0.0)};
        const bool velocity = m.spec.derivative[row] == 1;
        for (size_t k = 0; k < n; ++k) {
            const double tk = static_cast<double>(k) / fs;
            // The stored samples, linearly interpolated.
            const auto it = std::lower_bound(r.time.begin(), r.time.end(), tk);
            const size_t hi = std::min(static_cast<size_t>(it - r.time.begin()), r.time.size() - 1), lo = hi > 0 ? hi - 1 : 0;
            const double span = r.time[hi] - r.time[lo];
            const double fr = span > 0.0 ? (tk - r.time[lo]) / span : 0.0;
            double y = 0.0;
            for (long c = 0; c < m.spec.Cy.cols(); ++c) {
                const double w = m.spec.Cy(static_cast<long>(row), c);
                if (w == 0.0)
                    continue;
                const auto& series = velocity && r.elementFlows ? r.velocity[static_cast<size_t>(c)] : r.displacement[static_cast<size_t>(c)];
                y += w * ((1.0 - fr) * series[lo] + fr * series[hi]);
            }
            ch.samples[k] = y;
        }
        if (velocity && !r.elementFlows) {
            // A velocity from the displacement by central differences (full-matrix networks).
            std::vector<double> v(n, 0.0);
            for (size_t k = 1; k + 1 < n; ++k)
                v[k] = (ch.samples[k + 1] - ch.samples[k - 1]) * fs / 2.0;
            ch.samples = v;
            t.warnings.push_back(m.outputs[row] + ": the velocity is differentiated from the displacement samples");
        }
        t.outputs.channels.push_back(std::move(ch));
    }
    t.supplied = r.supplied.empty() ? 0.0 : r.supplied.back();
    t.dissipated = r.dissipated.empty() ? 0.0 : r.dissipated.back();
    t.stored = t.supplied - t.dissipated;
    t.dissipatedByMechanism = r.dissipatedByMechanism;
    t.residual = r.residual;
    return t;
}

Result<std::vector<oscillators::NetworkMode>> computingModes(const ComputingModel& m)
{
    if (m.backend != "mechanical.lumped-network" && m.backend != "acoustic.helmholtz-network")
        return Result<std::vector<oscillators::NetworkMode>>::failure("natural modes are computed for the lumped backends");
    return oscillators::naturalModes(m.network);
}

}  // namespace resonant::coupling
