// Adaptive-system studies and their service (REQ-CHAT-20261128-123, RES-ADS-006): the
// catalog, validation with reasons, results that repeat their configuration and run again
// from themselves, the excitation's schedules, and the service's permissions.
#include "coupling/AdaptiveStudies.h"
#include "foundation/Dimensions.h"
#include "project/Project.h"
#include "services/Services.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::coupling;
using namespace resonant::services;
using nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;

struct Fixture {
    OwnedProjectHost host;
    Session session{host};
    Services& s = session.services();
    Fixture() : host(Project::createNew("adaptive"), 2) { host.setSession(&session); }
    CallContext local() const { return CallContext{}; }
    CallContext remote(Permission p)
    {
        auto opened = session.openSession("client", Interface::Grpc, static_cast<std::uint32_t>(p), kDefaultRemotePermissions);
        CallContext c;
        c.sessionId = opened.value().id;
        c.source = Interface::Grpc;
        return c;
    }
};

json duffingStudy()
{
    return {{"kind", "nonlinear-transient"},
            {"name", "hardening ring-down"},
            {"model", {{"type", "duffing"}, {"mass", 1.0}, {"damping", 0.05}, {"stiffness", 4.0}, {"cubic", 10.0}}},
            {"initial", {{"displacement", {0.5}}}},
            {"duration", 20.0},
            {"samples", 200}};
}

}  // namespace

TEST(AdaptiveStudies, TheCatalogListsKindsComponentsMethodsAndLimits)
{
    const json c = adaptiveCatalog();
    ASSERT_GE(c.at("studyKinds").size(), 1u);
    for (const json& k : c.at("studyKinds")) {
        EXPECT_NE(findAdaptiveStudyKind(k.at("id").get<std::string>()), nullptr);
        EXPECT_FALSE(k.at("description").get<std::string>().empty());
        EXPECT_FALSE(k.at("reference").get<std::string>().empty()) << k.at("id");  // every kind names its independent reference
        EXPECT_FALSE(k.at("fields").empty());
    }
    EXPECT_EQ(c.at("nonlinearComponents").size(), oscillators::nonlinearComponents().size());
    for (const json& comp : c.at("nonlinearComponents"))
        for (const json& p : comp.at("parameters"))
            EXPECT_TRUE(parseUnit(p.at("unit").get<std::string>())) << comp.at("kind") << " " << p.at("name");
    EXPECT_EQ(c.at("integrationMethods").size(), 2u);
    EXPECT_FALSE(c.at("notImplemented").empty());
    EXPECT_NE(c.at("safety").get<std::string>().find("no study drives a hardware output"), std::string::npos);
}

TEST(AdaptiveStudies, InvalidStudiesAreRefusedWithTheReason)
{
    const auto reason = [](json study) { return validateAdaptiveStudy(study).message(); };
    EXPECT_NE(reason(json::array()).find("object"), std::string::npos);
    EXPECT_NE(reason({{"kind", "magic"}}).find("unknown study kind"), std::string::npos);
    json s = duffingStudy();
    s.erase("duration");
    EXPECT_NE(reason(s).find("duration"), std::string::npos);
    s = duffingStudy();
    s["model"]["mass"] = -1.0;
    EXPECT_NE(reason(s).find("positive mass"), std::string::npos);
    s = duffingStudy();
    s["model"]["expression"] = "x^7";
    EXPECT_NE(reason(s).find("no field 'expression'"), std::string::npos);
    s = duffingStudy();
    s["solver"] = {{"method", "euler"}};
    EXPECT_NE(reason(s).find("unknown integration method"), std::string::npos);
    s = duffingStudy();
    s["solver"] = {{"method", "dopri45"}};
    s["convergence"] = {{"levels", 3}};
    EXPECT_NE(reason(s).find("rk4"), std::string::npos);
    s = duffingStudy();
    s["excitation"] = {{"frequencyHz", 1.0}};
    EXPECT_NE(reason(s).find("both"), std::string::npos);
    s = duffingStudy();
    s["excitation"] = {{"coordinate", "y"}, {"frequencyHz", 1.0}, {"amplitude", 1.0}};
    EXPECT_NE(reason(s).find("'y'"), std::string::npos);
    s = duffingStudy();
    s["model"] = {{"type", "network"},
                  {"coordinates", {{{"name", "a"}, {"mass", 1.0}}}},
                  {"elements", {{{"kind", "polynomial-stiffness"}, {"from", "a"}, {"parameters", {{"cubic", "3*x"}}}}}}};
    EXPECT_NE(reason(s).find("expressions are not accepted"), std::string::npos);
    s["model"]["elements"][0]["parameters"] = {{"cubic", 3.0}};
    s["model"]["elements"][0].erase("from");
    EXPECT_NE(reason(s).find("'from'"), std::string::npos);
    EXPECT_TRUE(validateAdaptiveStudy(duffingStudy()));
}

TEST(AdaptiveStudies, AResultRepeatsItsConfigurationAndRunsAgainFromItself)
{
    auto run = runAdaptiveStudy(duffingStudy());
    ASSERT_TRUE(run) << run.message();
    const json& r = run.value();
    EXPECT_EQ(r.at("format"), kAdaptiveResultFormat);
    EXPECT_NE(r.at("provenance").get<std::string>().find("simulation"), std::string::npos);
    // Every default is written out: the model as a network, the solver with the step used,
    // the initial velocity, the excitation (none).
    const json& study = r.at("study");
    EXPECT_EQ(study.at("model").at("type"), "network");
    EXPECT_EQ(study.at("model").at("elements")[0].at("parameters").at("cubic"), 10.0);
    EXPECT_EQ(study.at("model").at("elements")[0].at("parameters").at("quintic"), 0.0);
    EXPECT_EQ(study.at("model").at("elements")[0].at("parameters").at("linear"), 0.0);
    EXPECT_EQ(study.at("solver").at("method"), "rk4");
    EXPECT_GT(study.at("solver").at("step").get<double>(), 0.0);
    EXPECT_EQ(study.at("initial").at("velocity"), json::array({0.0}));
    // The ring-down: the damper took what the oscillator lost.
    const json& m = r.at("metrics");
    EXPECT_NEAR(m.at("initialStoredEnergy").get<double>(), 0.5 * 4.0 * 0.25 + 0.25 * 10.0 * 0.0625, 1e-12);
    EXPECT_NEAR(m.at("dissipatedEnergy").get<double>(), m.at("initialStoredEnergy").get<double>() - m.at("storedEnergy").get<double>(), 1e-7);
    EXPECT_LT(m.at("energyResidual").get<double>(), 1e-6);
    EXPECT_EQ(r.at("series").at("time").size(), 201u);
    EXPECT_EQ(r.at("series").at("displacement").at("x").size(), 201u);
    EXPECT_EQ(r.at("units").at("displacement"), "m");
    EXPECT_GT(r.at("diagnostics").at("steps").get<long>(), 200);
    EXPECT_EQ(r.at("model").at("states").size(), 2u);
    EXPECT_EQ(r.at("model").at("inputs")[0].at("role"), "excitation");
    // The result's own study gives the same result (run time aside).
    auto again = runAdaptiveStudy(study);
    ASSERT_TRUE(again) << again.message();
    EXPECT_EQ(again.value().at("study"), study);
    EXPECT_EQ(again.value().at("series"), r.at("series"));
    EXPECT_EQ(again.value().at("metrics"), m);
}

TEST(AdaptiveStudies, TheStepConvergenceStudyIsPartOfTheResult)
{
    json s = duffingStudy();
    s["excitation"] = {{"frequencyHz", 0.4}, {"amplitude", 0.3}};
    s["solver"] = {{"method", "rk4"}, {"step", 0.02}};
    s["convergence"] = {{"levels", 3}, {"tolerance", 1e-4}};
    auto run = runAdaptiveStudy(s);
    ASSERT_TRUE(run) << run.message();
    const json& c = run.value().at("convergence");
    ASSERT_EQ(c.at("steps").size(), 3u);
    EXPECT_NEAR(c.at("steps")[0].get<double>(), 0.02, 1e-12);
    EXPECT_NEAR(c.at("steps")[2].get<double>(), 0.005, 1e-12);
    EXPECT_TRUE(c.at("converged").get<bool>());
    ASSERT_EQ(c.at("quantities").size(), 4u);
    for (const json& q : c.at("quantities"))
        EXPECT_LT(q.at("relativeChange").get<double>(), 1e-4) << q.at("name");
    // The energies converge with the method's order.
    EXPECT_NEAR(c.at("quantities")[1].at("observedOrder").get<double>(), 4.0, 0.6);
    // A step far too long for the tolerance is reported in the result, with a warning. (The
    // step taken is at most the sample interval, 0.1 s here: the study halves that.)
    s["solver"]["step"] = 0.4;
    s["convergence"] = {{"levels", 2}, {"tolerance", 1e-9}};
    auto coarse = runAdaptiveStudy(s);
    ASSERT_TRUE(coarse) << coarse.message();
    EXPECT_FALSE(coarse.value().at("convergence").at("converged").get<bool>());
    EXPECT_FALSE(coarse.value().at("warnings").empty());
    EXPECT_NEAR(coarse.value().at("convergence").at("steps")[0].get<double>(), 0.1, 1e-12);
    EXPECT_NEAR(coarse.value().at("study").at("solver").at("step").get<double>(), 0.1, 1e-12);
}

TEST(AdaptiveStudies, AnExcitationFollowsItsSchedulesWithAContinuousPhase)
{
    // A linear chirp from 2 Hz to 4 Hz between 1 s and 3 s: the phase is the integral of the
    // frequency, phi = 2 pi (2 t) up to 1 s, then 2 pi (2 + 2 tau + tau^2 / 2), then 4 Hz.
    auto e = excitationFromJson({{"frequencyHz", {{1.0, 2.0}, {3.0, 4.0}}}, {"amplitude", {{0.0, 1.0}, {4.0, 3.0}}}});
    ASSERT_TRUE(e) << e.message();
    const dynamics::Excitation& ex = e.value();
    EXPECT_NEAR(ex.value(0.3), (1.0 + 0.5 * 0.3) * std::cos(2 * kPi * 2.0 * 0.3), 1e-12);
    const double tau = 1.2;
    EXPECT_NEAR(ex.value(1.0 + tau), (1.0 + 0.5 * 2.2) * std::cos(2 * kPi * (2.0 + 2.0 * tau + 0.5 * tau * tau)), 1e-9);
    EXPECT_NEAR(ex.value(3.5), (1.0 + 0.5 * 3.5) * std::cos(2 * kPi * (2.0 + 4.0 + 2.0 + 4.0 * 0.5)), 1e-9);
    EXPECT_DOUBLE_EQ(ex.carrierFrequencyHz(2.0), 3.0);
    EXPECT_DOUBLE_EQ(ex.carrierAmplitude(10.0), 3.0);
    EXPECT_EQ(ex.corners(), (std::vector<double>{0.0, 1.0, 3.0, 4.0}));
    // The broadband component: the stated RMS, and the same signal for the same seed.
    const json noise = {{"noise", {{"rms", 0.2}, {"lowHz", 5.0}, {"highHz", 50.0}, {"lines", 128}, {"seed", 7}}}};
    auto a = excitationFromJson(noise), b = excitationFromJson(noise);
    json other = noise;
    other["noise"]["seed"] = 8;
    auto c = excitationFromJson(other);
    ASSERT_TRUE(a && b && c);
    double sum = 0.0, difference = 0.0;
    const int n = 200000;
    for (int i = 0; i < n; ++i) {
        const double t = i * 1e-3;
        sum += a.value().value(t) * a.value().value(t);
        difference = std::max(difference, std::abs(a.value().value(t) - c.value().value(t)));
        ASSERT_DOUBLE_EQ(a.value().value(t), b.value().value(t));
    }
    EXPECT_NEAR(std::sqrt(sum / n), 0.2, 0.004);
    EXPECT_GT(difference, 0.1);
    EXPECT_EQ(toJson(a.value()).at("noise").at("seed"), 7);
    EXPECT_FALSE(excitationFromJson({{"noise", {{"rms", 1.0}}}}));                                       // no band
    EXPECT_FALSE(excitationFromJson({{"frequencyHz", {{1.0, 2.0}, {1.0, 3.0}}}, {"amplitude", 1.0}}));   // times do not increase
    EXPECT_FALSE(excitationFromJson({{"frequencyHz", 0.0}, {"amplitude", 1.0}}));
}

TEST(AdaptiveStudies, ANetworkModelWithElementsRunsWithItsLedger)
{
    const json study = {
        {"kind", "nonlinear-transient"},
        {"model",
         {{"type", "network"},
          {"coordinates", {{{"name", "a"}, {"mass", 1.0}}, {{"name", "b"}, {"mass", 1.0}}}},
          {"springs", {{{"name", "ka"}, {"from", "a"}, {"stiffness", 100.0}}, {{"name", "kb"}, {"from", "b"}, {"stiffness", 100.0}},
                       {{"name", "kc"}, {"from", "a"}, {"to", "b"}, {"stiffness", 5.0}}}},
          {"dampers", {{{"mechanism", "viscous"}, {"from", "b"}, {"coefficient", 0.1}}}},
          {"elements", {{{"kind", "polynomial-stiffness"}, {"name", "hardening"}, {"from", "a"}, {"parameters", {{"cubic", 2000.0}}}},
                        {{"kind", "quadratic-drag"}, {"name", "drag"}, {"from", "b"}, {"parameters", {{"coefficient", 0.5}}}}}}}},
        {"excitation", {{"coordinate", "a"}, {"frequencyHz", {{0.0, 1.2}, {20.0, 2.0}}}, {"amplitude", 2.0}}},
        {"duration", 20.0},
        {"samples", 400},
        {"solver", {{"method", "dopri45"}, {"relativeTolerance", 1e-9}, {"absoluteTolerance", 1e-11}}}};
    auto run = runAdaptiveStudy(study);
    ASSERT_TRUE(run) << run.message();
    const json& r = run.value();
    EXPECT_LT(r.at("metrics").at("energyResidual").get<double>(), 1e-6);
    EXPECT_GT(r.at("dissipatedByMechanism").at("drag").get<double>(), 0.0);
    EXPECT_GT(r.at("dissipatedByMechanism").at("viscous").get<double>(), 0.0);
    EXPECT_EQ(r.at("elements").size(), 2u);
    EXPECT_GT(r.at("diagnostics").at("rejectedSteps").get<long>() + r.at("diagnostics").at("steps").get<long>(), 400);
    EXPECT_EQ(r.at("study").at("excitation").at("coordinate"), "a");
    EXPECT_GT(r.at("metrics").at("peakDisplacement.b").get<double>(), 0.0);
    EXPECT_NEAR(r.at("metrics").at("suppliedEnergy").get<double>(),
                r.at("metrics").at("storedEnergy").get<double>() + r.at("metrics").at("dissipatedEnergy").get<double>(), 1e-5);
}

TEST(AdaptiveServices, StudiesAreKeptInTheProjectAndViewsComeFromAResult)
{
    Fixture f;
    // Nothing stored at first; a study needs an id and must be valid.
    ASSERT_TRUE(f.s.adaptive.studies(f.local()));
    EXPECT_TRUE(f.s.adaptive.studies(f.local()).value().empty());
    EXPECT_FALSE(f.s.adaptive.setStudy(f.local(), duffingStudy()));
    json study = duffingStudy();
    study["id"] = "duffing-1";
    json invalid = study;
    invalid["model"]["stiffness"] = 0.0;
    EXPECT_FALSE(f.s.adaptive.setStudy(f.local(), invalid));
    // Reading rights do not store.
    EXPECT_FALSE(f.s.adaptive.setStudy(f.remote(Permission::Read), study));
    const auto before = f.session.projectRevision();
    ASSERT_TRUE(f.s.adaptive.setStudy(f.local(), study));
    EXPECT_NE(f.session.projectRevision(), before);
    ASSERT_EQ(f.s.adaptive.studies(f.local()).value().size(), 1u);
    // The same id replaces; one undo step takes the change back.
    study["name"] = "Renamed";
    ASSERT_TRUE(f.s.adaptive.setStudy(f.local(), study));
    EXPECT_EQ(f.s.adaptive.studies(f.local()).value()[0].at("name"), "Renamed");
    ASSERT_TRUE(f.s.project.undo(f.local()));
    EXPECT_EQ(f.s.adaptive.studies(f.local()).value()[0].at("name"), "hardening ring-down");
    // A stored study runs by its id, and its result has views from its own numbers.
    auto run = f.s.adaptive.runStored(f.remote(Permission::Read), "duffing-1");
    ASSERT_TRUE(run) << run.error().message;
    auto views = f.s.adaptive.views(f.remote(Permission::Read), run.value());
    ASSERT_TRUE(views) << views.error().message;
    bool found = false;
    for (const json& v : views.value())
        if (v.at("id") == "displacement") {
            found = true;
            EXPECT_EQ(v.at("curves")[0].at("y"), run.value().at("series").at("displacement").at("x"));
        }
    EXPECT_TRUE(found);
    EXPECT_FALSE(f.s.adaptive.views(f.local(), json{{"kind", "nonlinear-transient"}}));
    EXPECT_FALSE(f.s.adaptive.runStored(f.local(), "no-such"));
    // Deleting.
    EXPECT_FALSE(f.s.adaptive.deleteStudy(f.local(), "no-such"));
    ASSERT_TRUE(f.s.adaptive.deleteStudy(f.local(), "duffing-1"));
    EXPECT_TRUE(f.s.adaptive.studies(f.local()).value().empty());
}

TEST(AdaptiveServices, DescribeAndRunNeedOnlyReadingAndChangeNothing)
{
    Fixture f;
    const auto revision = f.session.projectRevision();
    auto catalog = f.s.adaptive.describe(f.remote(Permission::Read));
    ASSERT_TRUE(catalog) << catalog.error().message;
    EXPECT_EQ(catalog.value().at("format"), "resonant.adaptive-catalog");
    auto run = f.s.adaptive.run(f.remote(Permission::Read), duffingStudy());
    ASSERT_TRUE(run) << run.error().message;
    EXPECT_EQ(run.value().at("kind"), "nonlinear-transient");
    EXPECT_EQ(f.session.projectRevision(), revision);  // nothing of the project changed
    // An invalid study is an invalid argument naming the field; an escape is reported as such.
    json bad = duffingStudy();
    bad["model"]["stiffness"] = 0.0;
    auto refused = f.s.adaptive.run(f.local(), bad);
    ASSERT_FALSE(refused);
    EXPECT_EQ(refused.error().code, ErrorCode::InvalidArgument);
    json escaping = duffingStudy();
    escaping["model"]["cubic"] = -40.0;  // hilltop sqrt(4 / 40) = 0.316 < the initial 0.5
    auto escaped = f.s.adaptive.run(f.local(), escaping);
    ASSERT_FALSE(escaped);
    EXPECT_NE(escaped.error().message.find("left its potential well"), std::string::npos);
}
