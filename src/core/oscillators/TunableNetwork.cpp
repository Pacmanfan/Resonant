#include "oscillators/TunableNetwork.h"

#include "oscillators/EnergyTransfer.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <set>

namespace resonant::oscillators {

Status TunableNetwork::validate() const
{
    if (Status s = network.validate(); !s)
        return s;
    const int n = network.linear.size();
    std::set<std::string> names;
    for (const NonlinearElement& e : network.elements)
        names.insert(e.name);
    for (const TunableElement& t : tunables) {
        if (t.name.empty() || !names.insert(t.name).second)
            return Status::failure("every tunable element needs a name of its own ('" + t.name + "')");
        if (t.kind != "spring" && t.kind != "damper")
            return Status::failure("the tunable element '" + t.name + "' is a spring or a damper");
        if (t.i < 0 || t.i >= n || t.j >= n || t.j == t.i || t.j < -1)
            return Status::failure("the tunable element '" + t.name + "' names a coordinate that does not exist");
        if (!(t.minimum >= 0.0) || !(t.maximum >= t.minimum) || !std::isfinite(t.maximum) || t.base < t.minimum || t.base > t.maximum)
            return Status::failure("the tunable element '" + t.name + "' needs a range 0 <= minimum <= base <= maximum (a negative stiffness or damping is not a passive element)");
    }
    return Status::success();
}

namespace {
double relative(const dynamics::Vector& s, int offset, const TunableElement& t)
{
    return s[static_cast<size_t>(offset + t.i)] - (t.j >= 0 ? s[static_cast<size_t>(offset + t.j)] : 0.0);
}
}  // namespace

Result<TunableModel> stateModel(const TunableNetwork& net)
{
    using R = Result<TunableModel>;
    if (Status s = net.validate(); !s)
        return R::failure(s.message());
    auto baseModel = stateModel(net.network);
    if (!baseModel)
        return R::failure(baseModel.message());
    const auto base = std::make_shared<const dynamics::StateModel>(baseModel.take());
    const int n = net.network.linear.size(), T = static_cast<int>(net.tunables.size());
    TunableModel out;
    TunableLayout& l = out.layout;
    l.coordinates = n;
    l.tunables = T;
    l.externalWork = 2 * n;
    l.dissipated = 2 * n + 1;
    l.firstStructuralWork = 2 * n + 2;
    l.firstControl = n;
    l.storedEnergy = 3 * n;
    l.firstCoefficient = 3 * n + 1;
    using dynamics::Role;
    dynamics::StateModel& m = out.model;
    m.id = "oscillators.tunable-network";
    m.title = "Lumped network with tunable elements";
    m.states = base->states;
    m.states.push_back({"external-work", "J", "the work of the external forces since the start", Role::State, 0.0});
    m.states.push_back({"dissipated-energy", "J", "the energy dissipated since the start", Role::State, 0.0});
    m.inputs = base->inputs;
    m.parameters = base->parameters;
    // The base model's outputs up to its stored energy (positions, speeds, accelerations); its last output is the dissipated power.
    m.outputs.assign(base->outputs.begin(), base->outputs.begin() + 3 * n);
    m.outputs.push_back({"stored-energy", "J", "kinetic and potential energy of the whole network, tunable springs included", Role::Derived, 0.0});
    const std::string xu = net.network.coordinateUnit, fu = net.network.forceUnit;
    for (const TunableElement& t : net.tunables) {
        const bool spring = t.kind == "spring";
        const std::string unit = spring ? fu + "/" + xu : fu + " s/" + xu;
        m.states.push_back({t.name + ".structural-work", "J", spring ? "the integral of the element's force times the relative velocity" : "the energy the element dissipated", Role::State, 0.0});
        m.inputs.push_back({t.name + ".control", unit, "the change of the element's coefficient from its base value", Role::Control, 0.0});
        m.parameters.push_back({t.name + ".base", unit, "the coefficient without control", Role::Parameter, t.base});
        m.parameters.push_back({t.name + ".minimum", unit, "the smallest coefficient the element can take", Role::Parameter, t.minimum});
        m.parameters.push_back({t.name + ".maximum", unit, "the largest coefficient the element can take", Role::Parameter, t.maximum});
        m.outputs.push_back({t.name + ".coefficient", unit, "the element's coefficient now", Role::Derived, 0.0});
    }
    m.assumptions = base->assumptions;
    m.assumptions.push_back("a tunable element's coefficient follows its control input without inertia of its own: the actuator's dynamics are the actuator model's");
    m.validity = base->validity;
    const std::vector<TunableElement> tunables = net.tunables;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    // The forces on the base network: the external ones less the tunables' forces. Returns
    // false when a control takes an element outside its range.
    const auto effective = [tunables, n](const dynamics::Vector& s, const dynamics::Vector& u, dynamics::Vector& forces, std::vector<double>& coefficient,
                                         std::vector<double>& elementForce) {
        forces.assign(static_cast<size_t>(n), 0.0);
        for (int i = 0; i < n && i < static_cast<int>(u.size()); ++i)
            forces[static_cast<size_t>(i)] = u[static_cast<size_t>(i)];
        bool inside = true;
        for (size_t k = 0; k < tunables.size(); ++k) {
            const TunableElement& t = tunables[k];
            const double control = static_cast<size_t>(n) + k < u.size() ? u[static_cast<size_t>(n) + k] : 0.0;
            coefficient[k] = t.base + control;
            // A tolerance of rounding: a command exactly at a limit is inside.
            inside = inside && coefficient[k] >= t.minimum - 1e-12 * (1.0 + t.maximum) && coefficient[k] <= t.maximum + 1e-12 * (1.0 + t.maximum);
            const double f = coefficient[k] * (t.kind == "spring" ? relative(s, 0, t) : relative(s, n, t));
            elementForce[k] = f;
            forces[static_cast<size_t>(t.i)] -= f;
            if (t.j >= 0)
                forces[static_cast<size_t>(t.j)] += f;
        }
        return inside;
    };
    m.derivative = [base, tunables, effective, n, T, l, nan](double t, const dynamics::Vector& s, const dynamics::Vector& u, dynamics::Vector& ds) {
        ds.assign(static_cast<size_t>(l.order()), 0.0);
        dynamics::Vector forces, core(s.begin(), s.begin() + 2 * n), dcore, y;
        std::vector<double> coefficient(static_cast<size_t>(T)), elementForce(static_cast<size_t>(T));
        if (!effective(s, u, forces, coefficient, elementForce)) {
            std::fill(ds.begin(), ds.end(), nan);
            return;
        }
        base->derivative(t, core, forces, dcore);
        base->output(t, core, forces, y);
        std::copy(dcore.begin(), dcore.end(), ds.begin());
        double external = 0.0, dissipated = y.back();
        for (int i = 0; i < n && i < static_cast<int>(u.size()); ++i)
            external += u[static_cast<size_t>(i)] * s[static_cast<size_t>(n + i)];
        for (int k = 0; k < T; ++k) {
            const double power = elementForce[static_cast<size_t>(k)] * relative(s, n, tunables[static_cast<size_t>(k)]);
            ds[static_cast<size_t>(l.firstStructuralWork + k)] = power;
            if (tunables[static_cast<size_t>(k)].kind == "damper")
                dissipated += power;
        }
        ds[static_cast<size_t>(l.externalWork)] = external;
        ds[static_cast<size_t>(l.dissipated)] = dissipated;
    };
    m.output = [base, tunables, effective, n, T, l, nan](double t, const dynamics::Vector& s, const dynamics::Vector& u, dynamics::Vector& out_) {
        out_.assign(static_cast<size_t>(l.firstCoefficient + T), 0.0);
        dynamics::Vector forces, core(s.begin(), s.begin() + 2 * n), y;
        std::vector<double> coefficient(static_cast<size_t>(T)), elementForce(static_cast<size_t>(T));
        const bool inside = effective(s, u, forces, coefficient, elementForce);
        base->output(t, core, forces, y);
        std::copy(y.begin(), y.begin() + 3 * n, out_.begin());
        double stored = y[static_cast<size_t>(3 * n)];
        for (int k = 0; k < T; ++k) {
            const TunableElement& e = tunables[static_cast<size_t>(k)];
            if (e.kind == "spring") {
                const double x = relative(s, 0, e);
                stored += 0.5 * coefficient[static_cast<size_t>(k)] * x * x;
            }
            out_[static_cast<size_t>(l.firstCoefficient + k)] = inside ? coefficient[static_cast<size_t>(k)] : nan;
        }
        out_[static_cast<size_t>(l.storedEnergy)] = stored;
    };
    if (Status s = m.validate(); !s)
        return R::failure(s.message());
    return out;
}

TunableLedger ledger(const TunableNetwork& net, const TunableLayout& l, const dynamics::Vector& a, const dynamics::Vector& ua, const dynamics::Vector& b,
                     const dynamics::Vector& ub)
{
    TunableLedger out;
    auto built = stateModel(net);
    if (!built)
        return out;
    dynamics::Vector ya, yb;
    built.value().model.output(0.0, a, ua, ya);
    built.value().model.output(0.0, b, ub, yb);
    out.storedInitial = ya[static_cast<size_t>(l.storedEnergy)];
    out.storedFinal = yb[static_cast<size_t>(l.storedEnergy)];
    out.externalWork = b[static_cast<size_t>(l.externalWork)] - a[static_cast<size_t>(l.externalWork)];
    out.dissipated = b[static_cast<size_t>(l.dissipated)] - a[static_cast<size_t>(l.dissipated)];
    const int n = l.coordinates;
    for (int k = 0; k < l.tunables; ++k) {
        const TunableElement& t = net.tunables[static_cast<size_t>(k)];
        double work = 0.0;
        if (t.kind == "spring") {
            const double xa = relative(a, 0, t), xb = relative(b, 0, t);
            const double ka = ya[static_cast<size_t>(l.firstCoefficient + k)], kb = yb[static_cast<size_t>(l.firstCoefficient + k)];
            const double structural = b[static_cast<size_t>(l.firstStructuralWork + k)] - a[static_cast<size_t>(l.firstStructuralWork + k)];
            work = 0.5 * kb * xb * xb - 0.5 * ka * xa * xa - structural;
        }
        out.parametricWork.push_back(work);
        out.parametricTotal += work;
    }
    (void)n;
    const double scale = std::max({std::abs(out.externalWork), std::abs(out.parametricTotal), std::abs(out.storedFinal), std::abs(out.storedInitial), out.dissipated, 1e-300});
    out.residual = std::abs(out.externalWork + out.parametricTotal - (out.storedFinal - out.storedInitial) - out.dissipated) / scale;
    return out;
}

Result<std::vector<double>> naturalFrequencies(const TunableNetwork& net, const dynamics::Vector& controls)
{
    using R = Result<std::vector<double>>;
    if (Status s = net.validate(); !s)
        return R::failure(s.message());
    if (controls.size() != net.tunables.size())
        return R::failure("one control input per tunable element");
    auto linear = linearized(net.network);
    if (!linear)
        return R::failure(linear.message());
    Network lin = linear.take();
    for (size_t k = 0; k < net.tunables.size(); ++k) {
        const TunableElement& t = net.tunables[k];
        if (t.kind != "spring")
            continue;
        const double v = t.base + controls[k];
        if (v < t.minimum || v > t.maximum)
            return R::failure("the control takes the element '" + t.name + "' outside its range");
        lin.stiffnessMatrix(t.i, t.i) += v;
        if (t.j >= 0) {
            lin.stiffnessMatrix(t.j, t.j) += v;
            lin.stiffnessMatrix(t.i, t.j) -= v;
            lin.stiffnessMatrix(t.j, t.i) -= v;
        }
    }
    // Undamped frequencies (the tuning target); the damped ones differ by the factor sqrt(1 - zeta^2).
    lin.dampingByMechanism.clear();
    lin.dampers.clear();
    auto modes = naturalModes(lin);
    if (!modes)
        return R::failure(modes.message());
    std::vector<double> f;
    for (const auto& mode : modes.value())
        f.push_back(mode.undampedHz);
    return f;
}

}  // namespace resonant::oscillators
