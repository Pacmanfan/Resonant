// Programmable structures in the Experimental Laboratory (REQ-CHAT-20261128-141, RES-PGM-044): the
// laboratory's predictions are the structure's models, checked against closed forms; a
// measurement is compared only with the prediction for the state it was acquired in, a
// transition by its time history; a changed design makes a model link stale.
#include "acoustics/DuctNetwork.h"
#include "coupling/LaboratoryModels.h"
#include "coupling/LaboratoryStudies.h"
#include "coupling/ProgrammableLaboratory.h"
#include "coupling/Pws1.h"
#include "laboratory/Laboratory.h"
#include "programmable/Configurations.h"
#include "programmable/Serialization.h"
#include "programmable/TransitionPlanning.h"
#include "project/Project.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

using namespace resonant;
using nlohmann::json;
using Complex = std::complex<double>;
namespace ex = resonant::experiments;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double W = 0.04, S = W * W;

json ports()
{
    return json::array({{{"id", "source"}, {"channel", "inlet"}, {"end", 0}, {"kind", "source"}, {"amplitude", 1.0}},
                        {{"id", "through"}, {"channel", "through-4"}, {"end", 1}, {"kind", "anechoic"}},
                        {{"id", "side"}, {"channel", "side-b"}, {"end", 1}, {"kind", "anechoic"}}});
}

coupling::Prediction predict(const std::string& model, const json& cfg, const std::vector<double>& axis, const Project& project)
{
    auto p = coupling::predictLaboratoryModel(model, cfg, {}, axis, project, nullptr);
    EXPECT_TRUE(p.ok()) << p.message();
    return p.ok() ? p.value() : coupling::Prediction{};
}

// The trapezoidal profile of a gate's drive: 0.04 m at 0.1 m/s and 1 m/s^2 (PWS-1's stated drive).
double trapezoid(double t)
{
    const double a = 1.0, v = 0.1, d = W, ta = v / a, T = d / v + ta;
    if (t <= 0)
        return 0.0;
    if (t < ta)
        return 0.5 * a * t * t;
    if (t < T - ta)
        return 0.5 * a * ta * ta + v * (t - ta);
    if (t < T)
        return d - 0.5 * a * (T - t) * (T - t);
    return d;
}

}  // namespace

TEST(ProgrammableLaboratory, ThePredictionsAreTheStructuresModelsAgainstClosedForms)
{
    auto project = coupling::pws1Project();
    const programmable::Structure s = coupling::pws1Structure();
    for (const char* id : {"programmable.transmission", "programmable.joint-trajectory", "programmable.transition-energy"})
        EXPECT_NE(coupling::findLaboratoryModel(id), nullptr) << id;

    // Configuration A, lossless walls: the inlet's wave meets the junction of the open through path
    // (0.05 m to the withdrawn gate, its 2 mm slot, then an anechoic run) and the side branch closed
    // by its gate 0.05 m away. Transfer matrices (exp(+j omega t)): Z_b = -j Z0 cot(k L), the gate a
    // series j omega rho t / S plus its viscous resistance (open to the channel's full area, no end
    // correction), T = |p_out / p_incident|^2.
    const json cfg{{"structure", coupling::kPws1Id}, {"configuration", "direct"}, {"port", "through"}, {"ports", ports()}, {"wallLosses", false}};
    const std::vector<double> f{400, 700, 1000};
    const auto p = predict("programmable.transmission", cfg, f, *project);
    ASSERT_EQ(p.values.size(), 3u);
    const acoustics::DuctMedium air;
    const double rho = air.density, c = air.soundSpeed, Z0 = rho * c / S;
    for (std::size_t i = 0; i < f.size(); ++i) {
        const double w = 2 * kPi * f[i], k = w / c, L = 0.05, t = 0.002, a = std::sqrt(S / kPi);
        const Complex Zgate(2 * t / (kPi * a * a * a) * std::sqrt(w * rho * air.viscosity / 2), w * rho * t / S);
        const Complex ZL = Zgate + Z0;  // the gate and the anechoic run beyond it
        const Complex j(0, 1);
        const Complex Za = Z0 * (ZL + j * Z0 * std::tan(k * L)) / (Z0 + j * ZL * std::tan(k * L));
        const Complex Zb = -j * Z0 / std::tan(k * L);
        const Complex Zj = 1.0 / (1.0 / Za + 1.0 / Zb);
        const Complex pj = 2.0 * Zj / (Zj + Z0);  // per unit incident amplitude at the junction
        const Complex Uj = pj / Za;
        const Complex pL = pj * std::cos(k * L) - j * Z0 * Uj * std::sin(k * L);
        const Complex pout = pL / ZL * Z0;
        EXPECT_NEAR(p.values[i].real(), std::norm(pout), 1e-9) << f[i];
    }
    EXPECT_EQ(p.axisQuantity, "frequency");
    EXPECT_EQ(p.details["configuration"], "direct");

    // The through gate's coordinate over B -> C follows the drive's trapezoid from the start of the
    // motion: 0.04 m in d / v + v / a = 0.5 s.
    auto plan = programmable::planTransition(s, "attenuate", "redirect");
    ASSERT_TRUE(plan.ok()) << plan.message();
    EXPECT_NEAR(plan.value().motionEnd - plan.value().motionStart, 0.5, 1e-9);
    std::vector<double> times;
    for (int i = 0; i <= 70; ++i)
        times.push_back(0.01 * i);
    const json move{{"structure", coupling::kPws1Id}, {"from", "attenuate"}, {"to", "redirect"}, {"joint", "through-gate-slide"}};
    const auto q = predict("programmable.joint-trajectory", move, times, *project);
    ASSERT_EQ(q.values.size(), times.size());
    for (std::size_t i = 0; i < times.size(); ++i)
        EXPECT_NEAR(q.values[i].real(), trapezoid(times[i] - plan.value().motionStart), 2e-6) << times[i];
    EXPECT_EQ(q.unit, "m");
    EXPECT_EQ(q.axisQuantity, "time");

    // Energy. A -> B only switches the three covers: 3 x 0.1 J, no drive moves. B -> C moves both
    // gates against 0.2 N of guide friction at 60 % efficiency with 0.5 W of holding power each,
    // and closes the covers: 2 (f d / eta + P_h T) + 3 x 0.1 J (the plates' kinetic energy is
    // returned within each stroke while the drive still motors: m a < f).
    const json ab{{"structure", coupling::kPws1Id}, {"from", "direct"}, {"to", "attenuate"}};
    EXPECT_NEAR(predict("programmable.transition-energy", ab, {}, *project).values.at(0).real(), 0.3, 1e-12);
    const json bc{{"structure", coupling::kPws1Id}, {"from", "attenuate"}, {"to", "redirect"}};
    // The drives hold until the simulation finds the target settled: within a few of its 1 ms
    // samples after the 0.5 s stroke.
    const double expected = 2 * (0.2 * W / 0.6 + 0.5 * 0.5) + 0.3;
    EXPECT_NEAR(predict("programmable.transition-energy", bc, {}, *project).values.at(0).real(), expected, 2 * 0.5 * 0.005);
    EXPECT_GE(predict("programmable.transition-energy", bc, {}, *project).values.at(0).real(), expected - 1e-9);
}

TEST(ProgrammableLaboratory, AMeasurementIsComparedOnlyInTheStateItWasAcquiredIn)
{
    auto project = coupling::pws1Project();
    const programmable::Structure s = coupling::pws1Structure();
    auto plan = programmable::planTransition(s, "attenuate", "redirect");
    ASSERT_TRUE(plan.ok());
    // A synthetic gate-position trace (the trapezoid, sampled at 1 kHz): it verifies the method and
    // is labelled so; it is not a measurement.
    ex::ProcessingItem trace;
    trace.record.id = "gate-trace";
    trace.record.kind = ex::MeasurementKind::TimeSeries;
    trace.record.domain = PhysicsDomain::Mechanical;
    trace.record.quantity.quantity = ex::Quantity::Displacement;
    trace.record.timeBase.sampleRateHz = 1000.0;
    trace.record.acquisition = {{"provenance", "synthetic"}};
    for (int i = 0; i <= 700; ++i)
        trace.data.real.push_back(trapezoid(i / 1000.0 - plan.value().motionStart));
    std::map<std::string, ex::ProcessingItem> store{{"gate-trace", trace}};
    const coupling::DatasetLoader load = [&](const std::string& id) -> Result<ex::ProcessingItem> {
        auto it = store.find(id);
        return it == store.end() ? Result<ex::ProcessingItem>::failure("no dataset " + id) : Result<ex::ProcessingItem>(it->second);
    };
    const json spec{{"id", "cmp-gate"},
                    {"kind", "transient"},
                    {"measured", "gate-trace"},
                    {"predicted",
                     {{"model", "programmable.joint-trajectory"},
                      {"configuration", {{"structure", coupling::kPws1Id}, {"from", "attenuate"}, {"to", "redirect"}, {"joint", "through-gate-slide"}}}}}};
    // Not said which state it was acquired in: refused.
    auto unknown = coupling::runComparison(spec, *project, load, nullptr);
    ASSERT_FALSE(unknown.ok());
    EXPECT_NE(unknown.message().find("does not record the configuration state"), std::string::npos) << unknown.message();
    // Another transition: refused.
    store["gate-trace"].record.acquisition["programmable"] = coupling::acquisitionTransition(s, "redirect", "attenuate");
    EXPECT_FALSE(coupling::runComparison(spec, *project, load, nullptr).ok());
    // The transition it was acquired in: compared over its whole time history, and called synthetic.
    store["gate-trace"].record.acquisition["programmable"] = coupling::acquisitionTransition(s, "attenuate", "redirect");
    auto same = coupling::runComparison(spec, *project, load, nullptr);
    ASSERT_TRUE(same.ok()) << same.message();
    EXPECT_EQ(same.value()["acquisitionState"]["transition"]["to"], "redirect");
    EXPECT_NE(same.value()["notes"].dump().find("synthetic"), std::string::npos);
    EXPECT_EQ(same.value()["measured"]["provenance"], "synthetic");
    EXPECT_EQ(same.value()["predicted"]["category"], "simulated");
    // An imported file says the same in its metadata lines.
    store["gate-trace"].record.acquisition = {{"provenance", "synthetic"},
                                              {"metadata", {{"structure", coupling::kPws1Id}, {"transition", "attenuate -> redirect"}}}};
    EXPECT_TRUE(coupling::runComparison(spec, *project, load, nullptr).ok());

    // A transmission measured in configuration C is not compared with configuration A's prediction,
    // nor one acquired in a geometry the configuration no longer has.
    const json acquired = coupling::acquisitionState(s, s.configuration("redirect")->state);
    EXPECT_EQ(acquired["configuration"], "redirect");
    ex::MeasurementRecord r;
    r.id = "transmission";
    r.acquisition["programmable"] = acquired;
    const json direct{{"structure", coupling::kPws1Id}, {"configuration", "direct"}, {"port", "side"}, {"ports", ports()}};
    EXPECT_FALSE(coupling::checkAcquisition(r, "programmable.transmission", direct, *project).ok());
    json redirect = direct;
    redirect["configuration"] = "redirect";
    EXPECT_TRUE(coupling::checkAcquisition(r, "programmable.transmission", redirect, *project).ok());
    r.acquisition["programmable"]["geometryRevision"] = "0000000000000000";
    EXPECT_FALSE(coupling::checkAcquisition(r, "programmable.transmission", redirect, *project).ok());

    // The model link follows the design and the saved configurations, not the state the structure is in.
    laboratory::ModelLink link;
    link.kind = "programmable-structure";
    link.id = coupling::kPws1Id;
    const std::string before = coupling::currentRevision(*project, link);
    EXPECT_FALSE(before.empty());
    programmable::Structure moved = programmable::structuresOf(*project).value().front();  // as stored, with its scene objects
    ASSERT_TRUE(programmable::restoreConfiguration(moved, "redirect", "test").ok());
    ASSERT_TRUE(programmable::storeStructure(*project, moved).ok());
    EXPECT_EQ(coupling::currentRevision(*project, link), before);
    programmable::Structure redefined = moved;
    redefined.configurations.back().state.joints["side-gate-slide"] = 0.01;
    ASSERT_TRUE(programmable::storeStructure(*project, redefined).ok());
    EXPECT_NE(coupling::currentRevision(*project, link), before);
    link.id = "none";
    EXPECT_TRUE(coupling::currentRevision(*project, link).empty());
}
