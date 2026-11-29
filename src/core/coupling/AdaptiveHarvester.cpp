#include "coupling/AdaptiveHarvester.h"

#include "mechanics/PiezoelectricBeam.h"

#include <algorithm>
#include <cmath>

namespace resonant::coupling {

namespace {
constexpr double kPi = 3.14159265358979323846;
}

Result<ReferenceHarvester> referenceCantilever()
{
    using R = Result<ReferenceHarvester>;
    mechanics::HarvesterSpec s;
    s.plies = {mechanics::Ply::isotropic("steel", 0.5e-3, 200e9, 0.29, 7850), mechanics::Ply::isotropic("pzt-5a", 0.2e-3, 61e9, 0.35, 7750)};
    s.width = 0.01;
    s.length = 0.04;
    s.tipMass = 0.002;
    s.dampingRatio = 0.01;
    s.piezo = {{1, -171e-12, 1700.0, +1, 0.0, 1.0}};
    auto m = mechanics::harvesterModel(s);
    if (!m.ok())
        return R::failure(m.message());
    const mechanics::HarvesterModel& h = m.value();
    ReferenceHarvester out;
    out.unit.name = "REH-1A";
    out.unit.mass = h.mass;
    out.unit.forcingMass = h.forcingMass;
    out.unit.damping = h.damping;
    out.unit.stiffness = h.stiffness;
    out.unit.coupling = h.theta;
    out.unit.capacitance = h.capacitance;
    out.unit.load = mechanics::optimalLoad(h, h.shortCircuitHz);
    out.shortCircuitHz = h.shortCircuitHz;
    out.openCircuitHz = h.openCircuitHz;
    out.couplingSquared = h.couplingSquared;
    out.dampingRatio = h.dampingRatio;
    out.description = "a cantilever of steel 0.5 mm under PZT-5A 0.2 mm (d31 = -171 pC/N, relative permittivity 1700), 40 mm x 10 mm, with a 2 g tip mass and a "
                      "damping ratio of 0.01; single-mode model of mechanics/PiezoelectricBeam.h; resistive load matched at the short-circuit frequency";
    return out;
}

const std::vector<std::string>& harvesterModeNames()
{
    static const std::vector<std::string> names = {"fixed", "passive-nonlinear", "active", "multi-resonator", "adaptive-multi"};
    return names;
}

Result<ModeCase> harvesterMode(const HarvesterModes& m, const std::string& mode)
{
    using R = Result<ModeCase>;
    ModeCase c;
    c.mode = mode;
    AdaptivePlant single;
    single.units = {m.base};
    single.units[0].tunable = false;
    single.units[0].cubic = 0.0;
    if (Status s = single.validate(); !s)
        return R::failure(s.message());
    const auto makeTunable = [&](ResonatorUnit& u, double range) {
        u.tunable = true;
        u.tuningMinimum = 0.0;
        u.tuningMaximum = range;
        u.tuningBase = 0.0;
    };
    const bool array = mode == "multi-resonator" || mode == "adaptive-multi";
    const bool active = mode == "active" || mode == "adaptive-multi";
    if (mode == "fixed") {
        c.plant = single;
        c.description = "the single harvester with its matched load; no parameter changes";
        c.adaptation = "none";
    } else if (mode == "passive-nonlinear") {
        if (!(m.cubic != 0.0))
            return R::failure("the passive-nonlinear mode needs a cubic stiffness that is not zero");
        c.plant = single;
        c.plant.units[0].cubic = m.cubic;
        c.description = "the single harvester with a cubic stiffness of " + std::to_string(m.cubic) + " N/m^3: its resonance depends on the amplitude; no sensor, no actuator";
        c.adaptation = "passive";
    } else if (mode == "active") {
        if (!(m.tuningFraction > 0.0))
            return R::failure("the active mode needs a tuning range");
        c.plant = single;
        makeTunable(c.plant.units[0], m.tuningFraction * m.base.stiffness);
        c.description = "the single harvester with a tuning spring of up to " + std::to_string(100.0 * m.tuningFraction) + " % of its stiffness, retuned by the loop";
        c.adaptation = "active";
    } else if (array) {
        const int n = m.arrayCount;
        if (n < 2 || n > 12)
            return R::failure("the array has 2 to 12 resonators");
        if (!(m.arrayLowHz > 0.0) || !(m.arrayHighHz > m.arrayLowHz))
            return R::failure("the array needs a band arrayLowHz < arrayHighHz to spread its resonances over");
        if (active && !(m.tuningFraction > 0.0))
            return R::failure("the adaptive-multi mode needs a tuning range");
        // N beams of 1/N the width: every extensive parameter divides by N, the load multiplies.
        double smallest = 0.0;
        for (int i = 0; i < n; ++i) {
            ResonatorUnit u = m.base;
            u.name = m.base.name + " " + std::to_string(i + 1);
            u.cubic = 0.0;
            u.tunable = false;
            u.mass /= n;
            u.forcingMass /= n;
            u.damping /= n;
            u.coupling /= n;
            u.capacitance /= n;
            u.load *= n;
            // The resonance at the centre of its share of the band, by the stiffness (as a tip mass or a length would set it).
            const double f = m.arrayLowHz + (m.arrayHighHz - m.arrayLowHz) * (i + 0.5) / n;
            u.stiffness = u.mass * std::pow(2.0 * kPi * f, 2);
            smallest = i == 0 ? u.stiffness : std::min(smallest, u.stiffness);
            c.plant.units.push_back(u);
        }
        if (active)
            for (auto& u : c.plant.units)
                makeTunable(u, m.tuningFraction * smallest);  // one actuator design for all: the same spring
        if (m.arrayCoupling > 0.0)
            for (int i = 0; i + 1 < n; ++i)
                c.plant.couplings.push_back({i, i + 1, m.arrayCoupling});
        c.mechanicallyCoupled = m.arrayCoupling > 0.0;
        c.description = std::to_string(n) + " harvesters of 1/" + std::to_string(n) + " the width each (the same total material), resonances spread from " +
                        std::to_string(m.arrayLowHz) + " to " + std::to_string(m.arrayHighHz) + " Hz, " +
                        (c.mechanicallyCoupled ? "joined by springs of " + std::to_string(m.arrayCoupling) + " N/m between neighbours"
                                               : "on a common base and not coupled to each other (not a coupled array)") +
                        (active ? "; each tunable, a supervisor retunes the one that can reach the excitation" : "; no control");
        c.adaptation = active ? "active with a supervisor (computational choice of the resonator)" : "none";
    } else {
        std::string known;
        for (const auto& name : harvesterModeNames())
            known += (known.empty() ? "" : ", ") + name;
        return R::failure("unknown harvester mode '" + mode + "' (" + known + ")");
    }
    if (active) {
        c.loop = m.loop;
        c.loop.enabled = true;
        c.loop.unit = mode == "active" ? 0 : -1;
        // The actuator's stroke is the tuning spring's range, through the mechanism.
        const double range = c.plant.units[0].tuningMaximum;
        if (c.loop.mechanism.kind == "idealized") {
            c.loop.actuator.minimum = 0.0;
            c.loop.actuator.maximum = range;
            c.loop.actuator.initial = 0.0;
            c.loop.actuator.idealized = true;
        }
        else {
            // A physical mechanism: the tuning spring's range IS what the actuator's stroke gives through it.
            if (Status ms = c.loop.mechanism.validate(); !ms)
                return R::failure(ms.message());
            const double lo = c.loop.mechanism.stiffness(c.loop.actuator.minimum), hi = c.loop.mechanism.stiffness(c.loop.actuator.maximum);
            for (auto& u : c.plant.units)
                if (u.tunable) {
                    u.tuningMinimum = std::min(lo, hi);
                    u.tuningMaximum = std::max(lo, hi);
                    u.tuningBase = c.loop.mechanism.stiffness(c.loop.actuator.initial);
                }
        }
        if (Status s = c.loop.validate(c.plant); !s)
            return R::failure("the " + mode + " mode: " + s.message());
    }
    if (Status s = c.plant.validate(); !s)
        return R::failure(s.message());
    return c;
}

}  // namespace resonant::coupling
