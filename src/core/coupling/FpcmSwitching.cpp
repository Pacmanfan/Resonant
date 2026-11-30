#include "coupling/FpcmSwitching.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace resonant::coupling {

using nlohmann::json;

namespace {

double tauOf(const fpcm::FieldResponsiveMaterial& m)
{
    auto it = m.transition.parameters.find("tau");
    return it == m.transition.parameters.end() ? 0.0 : it->second.value;
}

}  // namespace

json FpcmTransition::toJson(bool withSamples) const
{
    json j{{"law", law},
           {"fidelity", fidelity},
           {"tau", {{"value", tau}, {"unit", "s"}}},
           {"settlingTime", {{"value", settlingTime}, {"unit", "s"}}},
           {"energy", {{"supplied", supplied}, {"dissipated", dissipated}, {"storedChange", storedChange}, {"unit", "J"}}},
           {"chain", report.toJson()},
           {"verified", verified},
           {"assumptions", assumptions},
           {"warnings", warnings}};
    if (withSamples) {
        json t = json::array(), c = json::array(), a = json::array();
        for (const auto& s : samples) {
            t.push_back(s.time);
            c.push_back(s.commanded);
            a.push_back(s.actual);
        }
        j["series"] = {{"time", t}, {"commanded", c}, {"actual", a}, {"unit", "V"}};
    }
    return j;
}

Result<FpcmTransition> simulateTransition(const fpcm::FieldResponsiveMaterial& m, const FpcmDrive& drive, double from, double to, double duration, int samples)
{
    using R = Result<FpcmTransition>;
    if (Status v = m.validate(); !v)
        return R::failure(v.message());
    if (!(drive.capacitance > 0.0))
        return R::failure("the channel's capacitance must be positive (F): take it from the solved field (Q / V)");
    if (!(duration > 0.0) || samples < 10 || samples > 1000000)
        return R::failure("a positive duration and 10 to 1e6 samples");
    FpcmTransition out;
    out.law = m.transition.kind;
    if (m.transition.kind == "threshold" || m.transition.kind == "hysteresis")
        return R::failure("a " + m.transition.kind + " transition needs a switching mechanism with a model (ferroelectric switching is an interface): it is not simulated");
    const double C = drive.capacitance;
    double Rd = drive.resistance;
    if (m.transition.kind == "first-order") {
        const double tau = tauOf(m);
        if (Rd > 0.0 && std::abs(Rd * C - tau) > 1e-6 * tau)
            out.warnings.push_back("the drive's R C = " + std::to_string(Rd * C) + " s differs from the material's tau = " + std::to_string(tau) +
                                   " s: the drive circuit's is used");
        if (!(Rd > 0.0)) {
            Rd = tau / C;
            out.assumptions.push_back("the drive resistance implied by the material's tau: R = tau / C = " + std::to_string(Rd) + " ohm");
        }
    }
    if (m.transition.kind == "instantaneous" && !(Rd > 0.0)) {
        // Quasi-static: the state follows at once, labelled so; the energy of an ideal step into a
        // capacitance still dissipates 1/2 C dV^2 in whatever resistance there is.
        out.fidelity = "quasi-static: the actual state follows the command at once (no switching dynamics)";
        out.tau = 0.0;
        out.settlingTime = 0.0;
        for (int k = 0; k < samples; ++k) {
            const double t = duration * k / (samples - 1);
            out.samples.push_back({t, to, to, C * to * (to - from), 0.5 * C * (to - from) * (to - from), 0.5 * C * (to * to - from * from)});
        }
        out.supplied = C * to * (to - from);
        out.dissipated = 0.5 * C * (to - from) * (to - from);
        out.storedChange = 0.5 * C * (to * to - from * from);
        out.assumptions.push_back("an instantaneous step into the capacitance: the supply gives C V2 (V2 - V1), half the step's square is dissipated in the circuit "
                                  "whatever its resistance");
    } else {
        if (!(Rd > 0.0))
            return R::failure("the drive needs its output resistance (ohm) or the material a first-order tau");
        const double tau = Rd * C;
        out.tau = tau;
        out.settlingTime = tau * std::log(100.0);
        out.fidelity = "first-order: the channel's capacitance charged through the drive's output resistance (tau = R C)";
        double supplied = 0.0, dissipated = 0.0, delivered = 0.0;
        double tPrev = 0.0, iPrev = (to - from) / Rd, vPrev = from;
        for (int k = 0; k < samples; ++k) {
            const double t = duration * k / (samples - 1);
            const double v = to + (from - to) * std::exp(-t / tau);
            const double i = (to - v) / Rd;  // the current into the layer
            if (k > 0) {
                const double dt = t - tPrev;
                supplied += 0.5 * dt * (to * iPrev + to * i);
                dissipated += 0.5 * dt * Rd * (iPrev * iPrev + i * i);
                delivered += 0.5 * dt * (vPrev * iPrev + v * i);
            }
            out.samples.push_back({t, to, v, supplied, dissipated, 0.5 * C * (v * v - from * from)});
            tPrev = t;
            iPrev = i;
            vPrev = v;
        }
        out.supplied = supplied;
        out.dissipated = dissipated;
        out.storedChange = out.samples.back().stored;
        if (duration < 5.0 * tau)
            out.warnings.push_back("the run ends before the transition settles (" + std::to_string(duration / tau) + " time constants)");
        if (duration / (samples - 1) > 0.05 * tau)
            out.warnings.push_back("the samples are coarse against tau: the energies' trapezoid sums are approximate");
        // The drive and the material as a chain: the drive passes on what its own balance leaves,
        // the material receives the work integrated at its terminals; the join checks them.
        conversion::ConversionStage d;
        d.id = "drive";
        d.name = "Drive circuit (source and output resistance)";
        d.mechanism = "electrical-drive";
        d.model = "coupling/FpcmSwitching";
        d.inputForm = conversion::EnergyForm::Electrical;
        d.outputForm = conversion::EnergyForm::Electrical;
        d.input = supplied;
        d.dissipated = dissipated;
        d.output = supplied - dissipated;
        conversion::ConversionStage layer;
        layer.id = "material";
        layer.name = "Field-programmable layer (electrical and elastic store)";
        layer.mechanism = m.mechanism;
        layer.model = "coupling/FpcmSwitching";
        layer.inputForm = conversion::EnergyForm::Electrical;
        layer.outputForm = conversion::EnergyForm::Electrical;
        layer.input = delivered;
        layer.storedChange = out.storedChange;
        layer.output = 0.0;
        layer.assumptions = {"the layer's control energy is stored, not converted: no useful output"};
        out.chain.id = m.id + "-switching";
        out.chain.title = "Switching " + m.id + " from " + std::to_string(from) + " V to " + std::to_string(to) + " V";
        out.chain.rate = false;
        out.chain.stages = {d, layer};
        accounting::Tolerances tol;
        tol.relative = std::max(tol.relative, 1e-3);  // the trapezoid sums
        tol.absolute = std::max(tol.absolute, 1e-12 * std::abs(supplied));
        out.report = conversion::evaluateChain(out.chain, tol);
        out.verified = out.report.status == accounting::CheckStatus::Verified;
    }
    out.assumptions.push_back("the channel as a linear capacitance C = " + std::to_string(C) + " F (the solved field's Q / V, the layer's elastic store in it)");
    out.assumptions.push_back("the control energy is the energy used to control the material, not the energy the material manipulates");
    return out;
}

json FpcmCycleCost::toJson() const
{
    return {{"amplitude", {{"value", amplitude}, {"unit", "V"}}},
            {"frequency", {{"value", frequency}, {"unit", "Hz"}}},
            {"perCycle", {{"value", perCycle}, {"unit", "J"}}},
            {"recoverable", {{"value", recoverable}, {"unit", "J"}}},
            {"averagePower", {{"value", averagePower}, {"unit", "W"}}},
            {"temperatureRise", {{"value", temperatureRise}, {"unit", "K"}}},
            {"envelope", envelope},
            {"assumptions", assumptions},
            {"warnings", warnings}};
}

Result<FpcmCycleCost> cycleCost(const fpcm::FieldResponsiveMaterial& m, const FpcmDrive& drive, double amplitude, double frequency, double cycles,
                                double thermalResistance)
{
    using R = Result<FpcmCycleCost>;
    if (Status v = m.validate(); !v)
        return R::failure(v.message());
    if (!(drive.capacitance > 0.0) || !(frequency > 0.0) || !(cycles >= 0.0) || !(thermalResistance >= 0.0))
        return R::failure("a positive capacitance and frequency, and a cycle count and thermal resistance of zero or more");
    FpcmCycleCost c;
    c.amplitude = amplitude;
    c.frequency = frequency;
    c.perCycle = drive.capacitance * amplitude * amplitude;
    c.recoverable = 0.5 * drive.capacitance * amplitude * amplitude;
    c.averagePower = frequency * c.perCycle;
    c.temperatureRise = c.averagePower * thermalResistance;
    auto classify = [&](const char* quantity, double value) {
        const fpcm::Envelope e = m.envelope.classify(quantity, value);
        c.envelope[quantity] = std::string(fpcm::toString(e));
        if (e != fpcm::Envelope::Validated)
            c.warnings.push_back(std::string(quantity) + " = " + std::to_string(value) + " is " + std::string(fpcm::toString(e)));
    };
    classify("switching-frequency", frequency);
    if (cycles > 0.0)
        classify("cycles", cycles);
    if (thermalResistance > 0.0)
        classify("temperature-rise", c.temperatureRise);
    else
        c.assumptions.push_back("the temperature rise is not computed: no thermal resistance is given");
    c.assumptions.push_back("a full cycle 0 -> V -> 0 through a resistive drive: C V^2 supplied and dissipated; an energy-recovering drive could return up to "
                            "1/2 C V^2 per cycle (not modelled)");
    c.assumptions.push_back("the layer's dielectric loss is not included (the solid states none)");
    return c;
}

json FpcmSpread::toJson() const
{
    return {{"property", property}, {"component", component}, {"samples", samples}, {"nominal", nominal}, {"mean", mean},
            {"standardDeviation", standardDeviation}, {"interval95", {lower, upper}}, {"varied", varied}};
}

Result<FpcmSpread> propagateUncertainty(const fpcm::FieldResponsiveMaterial& m, const FpcmCellInput& input, const std::string& property, int component,
                                        int samples, unsigned seed)
{
    using R = Result<FpcmSpread>;
    if (samples < 20 || samples > 200000)
        return R::failure("20 to 200000 samples");
    auto nominal = evaluateMechanism(m, input);
    if (!nominal)
        return R::failure(nominal.message());
    const FpcmPropertyValue* p = nominal.value().property(property);
    if (!p || component < 0 || component >= int(p->values.size()))
        return R::failure("the mechanism gives no '" + property + "' component " + std::to_string(component));
    FpcmSpread out;
    out.property = property;
    out.component = component;
    out.samples = samples;
    out.nominal = p->values[size_t(component)];
    std::vector<std::string> keys;
    for (const auto& [k, v] : m.parameters)
        if (v.uncertainty && *v.uncertainty > 0.0) {
            keys.push_back(k);
            out.varied.push_back(k + " +- " + std::to_string(*v.uncertainty) + " " + v.unit + " (standard)");
        }
    if (keys.empty())
        return R::failure("no parameter of '" + m.id + "' states an uncertainty: there is nothing to propagate");
    std::mt19937 rng(seed);
    std::normal_distribution<double> normal(0.0, 1.0);
    std::vector<double> values;
    values.reserve(size_t(samples));
    fpcm::FieldResponsiveMaterial s = m;
    for (int i = 0; i < samples; ++i) {
        for (const auto& k : keys)
            s.parameters[k].value = m.parameters.at(k).value + *m.parameters.at(k).uncertainty * normal(rng);
        auto r = evaluateMechanism(s, input);
        if (!r)
            continue;  // a sample outside the model's validity (k31^2 >= 1 ...) is not counted
        values.push_back(r.value().property(property)->values[size_t(component)]);
    }
    if (values.size() < size_t(samples) / 2)
        return R::failure("most samples fall outside the model's validity: the uncertainty is too large for this model");
    double sum = 0.0, sq = 0.0;
    for (double v : values)
        sum += v;
    out.mean = sum / double(values.size());
    for (double v : values)
        sq += (v - out.mean) * (v - out.mean);
    out.standardDeviation = std::sqrt(sq / double(values.size() - 1));
    std::sort(values.begin(), values.end());
    out.lower = values[size_t(0.025 * double(values.size() - 1))];
    out.upper = values[size_t(0.975 * double(values.size() - 1))];
    out.samples = int(values.size());
    return out;
}

}  // namespace resonant::coupling
