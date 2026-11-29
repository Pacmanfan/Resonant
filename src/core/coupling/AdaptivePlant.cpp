#include "coupling/AdaptivePlant.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <limits>
#include <memory>

namespace resonant::coupling {

namespace {
constexpr double kPi = 3.14159265358979323846;

// The mechanical part as a tunable network: masses, dampers, springs, cubic elements,
// coupling springs, tuning springs.
oscillators::TunableNetwork mechanicalPart(const AdaptivePlant& plant, std::vector<int>* tunableOfUnit)
{
    oscillators::TunableNetwork net;
    auto& lin = net.network.linear;
    for (size_t i = 0; i < plant.units.size(); ++i) {
        const ResonatorUnit& u = plant.units[i];
        const int index = static_cast<int>(i);
        lin.names.push_back(u.name);
        lin.masses.push_back(u.mass);
        lin.springs.push_back({u.name + " stiffness", index, -1, u.stiffness});
        if (u.damping > 0.0)
            lin.dampers.push_back({"mechanical", index, -1, u.damping});
        if (u.cubic != 0.0)
            net.network.elements.push_back({"polynomial-stiffness", u.name + " cubic stiffness", index, -1, {{"cubic", u.cubic}}});
        if (tunableOfUnit)
            tunableOfUnit->push_back(u.tunable ? static_cast<int>(net.tunables.size()) : -1);
        if (u.tunable)
            net.tunables.push_back({u.name + " tuning spring", "spring", index, -1, u.tuningBase, u.tuningMinimum, u.tuningMaximum});
    }
    for (size_t c = 0; c < plant.couplings.size(); ++c)
        lin.springs.push_back({"coupling " + std::to_string(c + 1), plant.couplings[c].a, plant.couplings[c].b, plant.couplings[c].stiffness});
    return net;
}
}  // namespace

Status AdaptivePlant::validate() const
{
    if (units.empty())
        return Status::failure("an adaptive plant needs at least one resonator");
    for (size_t i = 0; i < units.size(); ++i) {
        const ResonatorUnit& u = units[i];
        const std::string who = "the resonator '" + u.name + "'";
        if (u.name.empty())
            return Status::failure("every resonator needs a name");
        for (size_t j = 0; j < i; ++j)
            if (units[j].name == u.name)
                return Status::failure("the resonator name '" + u.name + "' is used twice");
        if (!(u.mass > 0.0) || !(u.stiffness > 0.0) || u.damping < 0.0 || u.forcingMass < 0.0 || !std::isfinite(u.mass + u.stiffness + u.damping + u.cubic + u.forcingMass))
            return Status::failure(who + " needs a positive mass and stiffness and non-negative damping and forcing mass");
        if (u.coupling != 0.0 && (!(u.capacitance > 0.0) || !(u.load > 0.0)))
            return Status::failure(who + " has a transducer (theta) and therefore needs a positive capacitance and load resistance");
        if (u.coupling == 0.0 && (u.capacitance != 0.0 || u.load != 0.0))
            return Status::failure(who + " has a capacitance or a load but no transducer coupling (theta)");
        if (u.tunable && (!(u.tuningMinimum >= 0.0) || !(u.tuningMaximum > u.tuningMinimum) || u.tuningBase < u.tuningMinimum || u.tuningBase > u.tuningMaximum))
            return Status::failure(who + " is tunable and needs a tuning range 0 <= minimum <= base <= maximum with minimum < maximum");
    }
    const int n = static_cast<int>(units.size());
    for (const CouplingSpring& c : couplings)
        if (c.a < 0 || c.b < 0 || c.a >= n || c.b >= n || c.a == c.b || !(c.stiffness > 0.0))
            return Status::failure("a coupling spring joins two different resonators with a positive stiffness");
    return Status::success();
}

Result<PlantModel> stateModel(const AdaptivePlant& plant)
{
    using R = Result<PlantModel>;
    if (Status s = plant.validate(); !s)
        return R::failure(s.message());
    PlantModel out;
    PlantLayout& l = out.layout;
    const oscillators::TunableNetwork mech = mechanicalPart(plant, &l.tunableOfUnit);
    auto built = oscillators::stateModel(mech);
    if (!built)
        return R::failure(built.message());
    const auto base = std::make_shared<const oscillators::TunableModel>(built.take());
    const oscillators::TunableLayout ml = base->layout;
    const int n = static_cast<int>(plant.units.size()), T = ml.tunables;
    l.units = n;
    l.tunables = T;
    l.inputWork = 3 * n;
    l.mechanicalLoss = 3 * n + 1;
    l.firstLoadEnergy = 3 * n + 2;
    l.firstStructuralWork = 4 * n + 2;
    l.order = 4 * n + 2 + T;
    l.firstForce = 1;
    l.firstControl = 1 + n;
    l.inputs = 1 + n + T;
    l.storedEnergy = 5 * n;
    l.firstStiffness = 5 * n + 1;
    l.outputs = 6 * n + 1;
    using dynamics::Role;
    dynamics::StateModel& m = out.model;
    m.id = "coupling.adaptive-plant";
    m.title = "Resonators on a moving base with tuning springs and piezoelectric loads";
    for (const auto& u : plant.units)
        m.states.push_back({u.name + ".displacement", "m", "the displacement of " + u.name + " relative to the base", Role::State, 0.0});
    for (const auto& u : plant.units)
        m.states.push_back({u.name + ".velocity", "m/s", "the velocity of " + u.name + " relative to the base", Role::State, 0.0});
    for (const auto& u : plant.units)
        m.states.push_back({u.name + ".voltage", "V", "the voltage across the load of " + u.name, Role::State, 0.0});
    m.states.push_back({"input-work", "J", "the work the base motion and the forces did on the resonators", Role::State, 0.0});
    m.states.push_back({"mechanical-loss", "J", "the energy the mechanical dampers dissipated", Role::State, 0.0});
    for (const auto& u : plant.units)
        m.states.push_back({u.name + ".load-energy", "J", "the electrical energy delivered to the load of " + u.name, Role::State, 0.0});
    for (const auto& t : mech.tunables)
        m.states.push_back({t.name + ".structural-work", "J", "the integral of the tuning spring's force times the velocity", Role::State, 0.0});
    m.inputs.push_back({"base-acceleration", "m/s^2", "the acceleration of the common base", Role::Excitation, 0.0});
    for (const auto& u : plant.units)
        m.inputs.push_back({u.name + ".force", "N", "a force applied to " + u.name, Role::Excitation, 0.0});
    for (const auto& t : mech.tunables)
        m.inputs.push_back({t.name + ".control", "N/m", "the change of the tuning spring's stiffness from its base value", Role::Control, 0.0});
    for (const auto& u : plant.units)
        m.outputs.push_back({u.name + ".position", "m", "the displacement of " + u.name + " relative to the base", Role::Measured, 0.0});
    for (const auto& u : plant.units)
        m.outputs.push_back({u.name + ".speed", "m/s", "the velocity of " + u.name + " relative to the base", Role::Measured, 0.0});
    for (const auto& u : plant.units)
        m.outputs.push_back({u.name + ".acceleration", "m/s^2", "the acceleration of " + u.name + " relative to the base", Role::Measured, 0.0});
    for (const auto& u : plant.units)
        m.outputs.push_back({u.name + ".load-voltage", "V", "the voltage across the load of " + u.name, Role::Measured, 0.0});
    for (const auto& u : plant.units)
        m.outputs.push_back({u.name + ".load-power", "W", "the power in the load of " + u.name, Role::Derived, 0.0});
    m.outputs.push_back({"stored-energy", "J", "kinetic, elastic and electrical energy of the plant", Role::Derived, 0.0});
    for (const auto& u : plant.units)
        m.outputs.push_back({u.name + ".stiffness", "N/m", "the stiffness of " + u.name + " with its tuning spring", Role::Derived, 0.0});
    for (const auto& u : plant.units) {
        m.parameters.push_back({u.name + ".mass", "kg", "modal mass", Role::Parameter, u.mass});
        m.parameters.push_back({u.name + ".forcing-mass", "kg", "the mass the base acceleration acts through", Role::Parameter, u.forcingMass > 0.0 ? u.forcingMass : u.mass});
        m.parameters.push_back({u.name + ".damping", "N s/m", "mechanical damping", Role::Parameter, u.damping});
        m.parameters.push_back({u.name + ".base-stiffness", "N/m", "stiffness without tuning (short circuit)", Role::Parameter, u.stiffness});
        m.parameters.push_back({u.name + ".cubic", "N/m^3", "cubic stiffness", Role::Parameter, u.cubic});
        m.parameters.push_back({u.name + ".theta", "N/V", "electromechanical coupling", Role::Parameter, u.coupling});
        m.parameters.push_back({u.name + ".capacitance", "F", "clamped capacitance", Role::Parameter, u.capacitance});
        m.parameters.push_back({u.name + ".load", "ohm", "load resistance", Role::Parameter, u.load});
    }
    m.assumptions = {"one mode per resonator", "a resistive load", "linear piezoelectric coupling", "the base motion is prescribed"};
    m.validity = "small strains in the transducer; frequencies near the modelled mode";
    const std::vector<ResonatorUnit> units = plant.units;
    // The inputs of the mechanical model: forces -mf a + F - theta V on each mass, then the tuning controls.
    const auto mechanicalInputs = [units, n, T, l](const dynamics::Vector& s, const dynamics::Vector& u, dynamics::Vector& mu) {
        mu.assign(static_cast<size_t>(n + T), 0.0);
        const double a = u.empty() ? 0.0 : u[0];
        for (int i = 0; i < n; ++i) {
            const ResonatorUnit& unit = units[static_cast<size_t>(i)];
            const double mf = unit.forcingMass > 0.0 ? unit.forcingMass : unit.mass;
            const double external = -mf * a + (static_cast<size_t>(l.firstForce + i) < u.size() ? u[static_cast<size_t>(l.firstForce + i)] : 0.0);
            mu[static_cast<size_t>(i)] = external - unit.coupling * s[static_cast<size_t>(2 * n + i)];
        }
        for (int k = 0; k < T; ++k)
            mu[static_cast<size_t>(n + k)] = static_cast<size_t>(l.firstControl + k) < u.size() ? u[static_cast<size_t>(l.firstControl + k)] : 0.0;
    };
    const auto mechanicalState = [n, T, ml, l](const dynamics::Vector& s, dynamics::Vector& ms) {
        ms.assign(static_cast<size_t>(ml.order()), 0.0);
        std::copy(s.begin(), s.begin() + 2 * n, ms.begin());
        for (int k = 0; k < T; ++k)
            ms[static_cast<size_t>(ml.firstStructuralWork + k)] = s[static_cast<size_t>(l.firstStructuralWork + k)];
    };
    m.derivative = [base, units, mechanicalInputs, mechanicalState, n, T, l, ml](double t, const dynamics::Vector& s, const dynamics::Vector& u, dynamics::Vector& ds) {
        ds.assign(static_cast<size_t>(l.order), 0.0);
        dynamics::Vector mu, ms, dms;
        mechanicalInputs(s, u, mu);
        mechanicalState(s, ms);
        base->model.derivative(t, ms, mu, dms);
        std::copy(dms.begin(), dms.begin() + 2 * n, ds.begin());
        const double a = u.empty() ? 0.0 : u[0];
        double input = 0.0;
        for (int i = 0; i < n; ++i) {
            const ResonatorUnit& unit = units[static_cast<size_t>(i)];
            const double v = s[static_cast<size_t>(n + i)], V = s[static_cast<size_t>(2 * n + i)];
            const double mf = unit.forcingMass > 0.0 ? unit.forcingMass : unit.mass;
            input += (-mf * a + (static_cast<size_t>(l.firstForce + i) < u.size() ? u[static_cast<size_t>(l.firstForce + i)] : 0.0)) * v;
            if (unit.coupling != 0.0) {
                ds[static_cast<size_t>(2 * n + i)] = (unit.coupling * v - V / unit.load) / unit.capacitance;
                ds[static_cast<size_t>(l.firstLoadEnergy + i)] = V * V / unit.load;
            }
        }
        ds[static_cast<size_t>(l.inputWork)] = input;
        ds[static_cast<size_t>(l.mechanicalLoss)] = dms[static_cast<size_t>(ml.dissipated)];  // the mechanical network's dampers
        for (int k = 0; k < T; ++k)
            ds[static_cast<size_t>(l.firstStructuralWork + k)] = dms[static_cast<size_t>(ml.firstStructuralWork + k)];
    };
    m.output = [base, units, mechanicalInputs, mechanicalState, n, l, ml](double t, const dynamics::Vector& s, const dynamics::Vector& u, dynamics::Vector& y) {
        y.assign(static_cast<size_t>(l.outputs), 0.0);
        dynamics::Vector mu, ms, my;
        mechanicalInputs(s, u, mu);
        mechanicalState(s, ms);
        base->model.output(t, ms, mu, my);
        std::copy(my.begin(), my.begin() + 3 * n, y.begin());
        double stored = my[static_cast<size_t>(ml.storedEnergy)];
        for (int i = 0; i < n; ++i) {
            const ResonatorUnit& unit = units[static_cast<size_t>(i)];
            const double V = s[static_cast<size_t>(2 * n + i)];
            y[static_cast<size_t>(3 * n + i)] = V;
            y[static_cast<size_t>(4 * n + i)] = unit.coupling != 0.0 ? V * V / unit.load : 0.0;
            stored += 0.5 * unit.capacitance * V * V;
            const int k = l.tunableOfUnit[static_cast<size_t>(i)];
            y[static_cast<size_t>(l.firstStiffness + i)] = unit.stiffness + (k >= 0 ? my[static_cast<size_t>(ml.firstCoefficient + k)] : 0.0);
        }
        y[static_cast<size_t>(l.storedEnergy)] = stored;
    };
    if (Status s = m.validate(); !s)
        return R::failure(s.message());
    return out;
}

PlantLedger ledger(const AdaptivePlant& plant, const PlantModel& model, const dynamics::Vector& a, const dynamics::Vector& ua, const dynamics::Vector& b,
                   const dynamics::Vector& ub)
{
    PlantLedger out;
    const PlantLayout& l = model.layout;
    dynamics::Vector ya, yb;
    model.model.output(0.0, a, ua, ya);
    model.model.output(0.0, b, ub, yb);
    out.storedInitial = ya[static_cast<size_t>(l.storedEnergy)];
    out.storedFinal = yb[static_cast<size_t>(l.storedEnergy)];
    out.inputWork = b[static_cast<size_t>(l.inputWork)] - a[static_cast<size_t>(l.inputWork)];
    out.mechanicalLoss = b[static_cast<size_t>(l.mechanicalLoss)] - a[static_cast<size_t>(l.mechanicalLoss)];
    for (int i = 0; i < l.units; ++i) {
        out.loadEnergy.push_back(b[static_cast<size_t>(l.firstLoadEnergy + i)] - a[static_cast<size_t>(l.firstLoadEnergy + i)]);
        out.loadTotal += out.loadEnergy.back();
        const int k = l.tunableOfUnit[static_cast<size_t>(i)];
        if (k < 0)
            continue;
        // The tuning spring's stored energy from the stiffness outputs (total less the base stiffness).
        const double ka = ya[static_cast<size_t>(l.firstStiffness + i)] - plant.units[static_cast<size_t>(i)].stiffness;
        const double kb = yb[static_cast<size_t>(l.firstStiffness + i)] - plant.units[static_cast<size_t>(i)].stiffness;
        const double xa = a[static_cast<size_t>(i)], xb = b[static_cast<size_t>(i)];
        const double structural = b[static_cast<size_t>(l.firstStructuralWork + k)] - a[static_cast<size_t>(l.firstStructuralWork + k)];
        out.parametricWork += 0.5 * kb * xb * xb - 0.5 * ka * xa * xa - structural;
    }
    const double scale = std::max({std::abs(out.inputWork), std::abs(out.parametricWork), std::abs(out.storedFinal), std::abs(out.storedInitial), out.mechanicalLoss,
                                   out.loadTotal, 1e-300});
    out.residual = std::abs(out.inputWork + out.parametricWork - (out.storedFinal - out.storedInitial) - out.mechanicalLoss - out.loadTotal) / scale;
    return out;
}

double shortCircuitHz(const ResonatorUnit& u, double tuning)
{
    return std::sqrt((u.stiffness + tuning) / u.mass) / (2.0 * kPi);
}

double openCircuitHz(const ResonatorUnit& u, double tuning)
{
    const double electrical = u.coupling != 0.0 && u.capacitance > 0.0 ? u.coupling * u.coupling / u.capacitance : 0.0;
    return std::sqrt((u.stiffness + tuning + electrical) / u.mass) / (2.0 * kPi);
}

HarmonicPoint harmonicResponse(const ResonatorUnit& u, double tuning, double frequencyHz, double acceleration)
{
    // (k - m w^2 + j w c) X + theta V = -mf a;   (j w C + 1/R) V = j w theta X
    const double w = 2.0 * kPi * frequencyHz, mf = u.forcingMass > 0.0 ? u.forcingMass : u.mass;
    const std::complex<double> j(0.0, 1.0);
    std::complex<double> electrical = 0.0;  // V = electrical X
    if (u.coupling != 0.0)
        electrical = j * w * u.coupling / (j * w * u.capacitance + 1.0 / u.load);
    const std::complex<double> dynamic = u.stiffness + tuning - u.mass * w * w + j * w * u.damping + u.coupling * electrical;
    const std::complex<double> x = -mf * acceleration / dynamic, v = electrical * x;
    HarmonicPoint p;
    p.displacement = std::abs(x);
    p.voltage = std::abs(v);
    p.loadPower = u.coupling != 0.0 ? 0.5 * std::norm(v) / u.load : 0.0;
    p.mechanicalLoss = 0.5 * u.damping * w * w * std::norm(x);
    p.inputPower = 0.5 * std::real(std::conj(-mf * acceleration) * (j * w * x));
    return p;
}

}  // namespace resonant::coupling
