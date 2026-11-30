// A runnable example study of every kind (REQ-CHAT-20261128-131, RES-ADS-029): what the
// Adaptive Systems panel offers as a starting point, and what the catalog's "example" is.
// Each is small enough to run in about a second, and each is run in the tests.
#include "coupling/AdaptiveHarvester.h"
#include "coupling/AdaptiveStudies.h"

#include <cmath>

namespace resonant::coupling {

using nlohmann::json;

namespace {
constexpr double kTwoPi = 6.28318530717958647692;

// A weakly coupled harvester at 60 Hz with a tuning spring and its loop, under a drifting excitation.
json adaptiveResonator()
{
    const double m = 0.005, k = m * std::pow(kTwoPi * 60.0, 2), c = 2 * 0.01 * std::sqrt(k * m), theta = 3e-4, cap = 30e-9;
    return {{"kind", "adaptive-resonator"},
            {"name", "A tuned harvester following a drifting excitation"},
            {"plant", {{"units", {{{"name", "harvester"}, {"mass", m}, {"damping", c}, {"stiffness", k}, {"coupling", theta}, {"capacitance", cap},
                                   {"load", 1.0 / (kTwoPi * 60.0 * cap)}, {"tuning", {{"minimum", 0.0}, {"maximum", 0.25 * k}}}}}}}},
            {"loop",
             {{"sensor", {{"sampleRateHz", 2000.0}, {"noiseRms", 0.01}, {"seed", 2}}},
              {"tracker", {{"windowSeconds", 0.4}, {"updateSeconds", 0.2}, {"minHz", 30.0}, {"maxHz", 120.0}}},
              {"actuator", {{"minimum", 0.0}, {"maximum", 0.25 * k}, {"timeConstant", 0.05}, {"rateLimit", 0.1 * k}, {"holdingPower", 2e-7}}},
              {"controlPeriod", 0.2},
              {"target", "mid"},
              {"deadbandHz", 0.2},
              {"verifySeconds", 1.0},
              {"sensorPower", 5e-7},
              {"electronicsPower", 5e-7}}},
            {"environment", {{"baseAcceleration", {{"frequencyHz", {{2.0, 60.0}, {10.0, 63.0}}}, {"amplitude", 2.0}}}}},
            {"duration", 12.0},
            {"samples", 120}};
}
}  // namespace

json adaptiveStudyTemplate(std::string_view kind)
{
    const json duffing = {{"type", "duffing"}, {"mass", 1.0}, {"damping", 0.05}, {"stiffness", 1.0}, {"cubic", 0.5}};
    if (kind == "nonlinear-transient")
        return {{"kind", "nonlinear-transient"},
                {"name", "A hardening Duffing oscillator driven above its linear resonance"},
                {"model", duffing},
                {"initial", {{"displacement", {1.2}}}},
                {"excitation", {{"frequencyHz", 1.2 / kTwoPi}, {"amplitude", 0.08}}},
                {"duration", 400.0},
                {"samples", 2000},
                {"poincare", true}};
    if (kind == "nonlinear-frequency-sweep")
        return {{"kind", "nonlinear-frequency-sweep"},
                {"name", "Hysteresis of a hardening Duffing oscillator"},
                {"model", duffing},
                {"force", 0.08},
                {"frequencyHz", {{"from", 0.8 / kTwoPi}, {"to", 1.6 / kTwoPi}, {"points", 41}}},
                {"tolerance", 1e-4}};
    if (kind == "nonlinear-amplitude-sweep")
        return {{"kind", "nonlinear-amplitude-sweep"},
                {"name", "Amplitude response above resonance"},
                {"model", duffing},
                {"frequencyHz", 1.2 / kTwoPi},
                {"force", {{"from", 0.01}, {"to", 0.26}, {"points", 26}}},
                {"tolerance", 1e-4}};
    if (kind == "stability")
        return {{"kind", "stability"},
                {"name", "Two wells and a saddle"},
                {"model",
                 {{"type", "network"},
                  {"coordinates", {{{"name", "x"}, {"mass", 1.0}}}},
                  {"dampers", {{{"mechanism", "viscous"}, {"from", "x"}, {"coefficient", 0.3}}}},
                  {"elements", {{{"kind", "polynomial-stiffness"}, {"name", "snap-through"}, {"from", "x"}, {"parameters", {{"linear", -2.0}, {"cubic", 0.5}}}}}}}},
                {"guesses", {{-2.5}, {0.2}, {1.5}}}};
    if (kind == "coupled-resonators")
        return {{"kind", "coupled-resonators"},
                {"name", "Energy exchange between two coupled Duffing resonators"},
                {"model",
                 {{"type", "network"},
                  {"coordinates", {{{"name", "a"}, {"mass", 1.0}}, {{"name", "b"}, {"mass", 1.0}}}},
                  {"springs", {{{"name", "ka"}, {"from", "a"}, {"stiffness", 1.0}}, {{"name", "kb"}, {"from", "b"}, {"stiffness", 1.0}},
                               {{"name", "kc"}, {"from", "a"}, {"to", "b"}, {"stiffness", 0.02}}}},
                  {"elements", {{{"kind", "polynomial-stiffness"}, {"name", "cubic a"}, {"from", "a"}, {"parameters", {{"cubic", 0.1}}}},
                                {{"kind", "polynomial-stiffness"}, {"name", "cubic b"}, {"from", "b"}, {"parameters", {{"cubic", 0.1}}}}}}}},
                {"initial", {{"displacement", {0.5, 0.0}}}},
                {"duration", 950.0},
                {"samples", 2000}};
    if (kind == "resonance-tracking") {
        const double k = std::pow(kTwoPi * 50.0, 2);
        return {{"kind", "resonance-tracking"},
                {"name", "Tracking a drifting drive in a simulated (synthetic) signal"},
                {"tracker", {{"method", "spectral-peak"}, {"windowSeconds", 0.5}, {"updateSeconds", 0.25}, {"minHz", 20.0}, {"maxHz", 120.0}}},
                {"simulate",
                 {{"model", {{"type", "duffing"}, {"mass", 1.0}, {"damping", 2 * 0.02 * std::sqrt(k)}, {"stiffness", k}}},
                  {"excitation", {{"frequencyHz", {{1.0, 46.0}, {5.0, 54.0}}}, {"amplitude", 1.0}}},
                  {"duration", 6.0},
                  {"sampleRateHz", 2000.0},
                  {"noiseRms", 2e-7},
                  {"seed", 4}}}};
    }
    if (kind == "closed-loop")
        return {{"kind", "closed-loop"},
                {"name", "PID position control of a mass on a spring"},
                {"plant", {{"model", {{"type", "duffing"}, {"mass", 1.0}, {"damping", 0.4}, {"stiffness", 20.0}}}}},
                {"sensor", {{"sampleRateHz", 200.0}, {"noiseRms", 1e-5}, {"seed", 3}}},
                {"controller", {{"kp", 60.0}, {"ki", 120.0}, {"kd", 6.0}, {"outputMin", -50.0}, {"outputMax", 50.0}, {"derivativeFilterTime", 0.01}}},
                {"actuator", {{"minimum", -50.0}, {"maximum", 50.0}, {"timeConstant", 0.01}, {"holdingPower", 0.1}}},
                {"setpoint", {{0.0, 0.0}, {0.5, 0.1}}},
                {"duration", 6.0},
                {"controlSampleTime", 0.005},
                {"samples", 600}};
    if (kind == "linear-analysis")
        return {{"kind", "linear-analysis"}, {"name", "Linearization of a Duffing oscillator at rest"}, {"model", duffing}};
    if (kind == "adaptive-resonator")
        return adaptiveResonator();
    if (kind == "tunable-bandgap")
        return {{"kind", "tunable-bandgap"},
                {"name", "A band gap moved across a probe frequency"},
                {"cell", {{"hostMass", 1.0}, {"hostStiffness", 1000.0}, {"resonatorMass", 0.5}, {"resonatorStiffness", 100.0}, {"spacing", 0.1}}},
                {"tuning", {{"from", 50.0}, {"to", 200.0}, {"points", 16}}},
                {"cells", 16},
                {"probeHz", 2.6}};
    if (kind == "adaptive-harvester") {
        const auto reference = referenceCantilever();
        if (!reference)
            return nullptr;
        const double f0 = reference.value().shortCircuitHz, k = reference.value().unit.stiffness;
        const double amplitude = harmonicResponse(reference.value().unit, 0.0, f0, 2.0).displacement;
        return {{"kind", "adaptive-harvester"},
                {"name", "REH-1A under a drifting excitation"},
                {"modes", {"fixed", "passive-nonlinear", "active", "multi-resonator"}},
                {"nonlinear", {{"cubic", 0.3 * k / (amplitude * amplitude)}}},
                {"tuning", {{"fraction", 0.2}}},
                {"array", {{"count", 3}}},
                {"loop",
                 {{"sensor", {{"sampleRateHz", 4000.0}, {"noiseRms", 0.01}}},
                  {"tracker", {{"windowSeconds", 0.25}, {"updateSeconds", 0.125}, {"minHz", 0.5 * f0}, {"maxHz", 2.0 * f0}}},
                  {"actuator", {{"timeConstant", 0.05}, {"rateLimit", 0.1 * k}, {"holdingPower", 1e-6}}},
                  {"controlPeriod", 0.125},
                  {"deadbandHz", 0.5},
                  {"target", "mid"},
                  {"verifySeconds", 0.5},
                  {"sensorPower", 2e-6},
                  {"electronicsPower", 3e-6}}},
                {"environment", {{"baseAcceleration", {{"frequencyHz", {{1.0, f0}, {9.0, 1.06 * f0}}}, {"amplitude", 2.0}}}}},
                {"duration", 12.0},
                {"samples", 60}};
    }
    if (kind == "ars-1")
        return {{"kind", "ars-1"}, {"name", "ARS-1: adaptive resonance under variable excitation"}, {"depth", "cases"}, {"duration", 24.0}};
    return nullptr;
}

}  // namespace resonant::coupling
