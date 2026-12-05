// Requests, views and the service of physical computing (REQ-CHAT-20261128-149, RES-PHC-036..038):
// every request kind runs from its JSON on the catalog's example; views come from the result's
// numbers and the wave field from the field evaluator; designs are kept in the project, requests
// run synchronously and as jobs.
#include "computing/ComputingDesign.h"
#include "coupling/ComputingRequests.h"
#include "coupling/ComputingViews.h"
#include "project/Project.h"
#include "services/Services.h"
#include "services/Session.h"
#include "simulation/Job.h"

#include <gtest/gtest.h>

#include <chrono>
#include <cmath>
#include <numbers>
#include <thread>

using namespace resonant;
using namespace resonant::computing;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

PhysicalComputingDesign example()
{
    auto d = designFromJson(exampleDesignJson());
    EXPECT_TRUE(d) << d.message();
    return d.take();
}

// The example with a free-field device of two sources, for the field and interference requests.
PhysicalComputingDesign withField()
{
    json j = exampleDesignJson();
    j["devices"].push_back({{"id", "field"},
                            {"backend", "acoustic.free-field"},
                            {"network",
                             {{"nodes", json::array({{{"id", "s1"}, {"kind", "source-point"}, {"parameters", {{"position", {-0.3, 0.0, 0.0}}}}},
                                                     {{"id", "s2"}, {"kind", "source-point"}, {"parameters", {{"position", {0.3, 0.0, 0.0}}}}},
                                                     {{"id", "mid"}, {"kind", "field-point"}, {"parameters", {{"position", {0.0, 1.0, 0.0}}}}}})},
                              {"inputs", json::array({{{"id", "q1"}, {"node", "s1"}, {"quantity", "volume-velocity"}}, {{"id", "q2"}, {"node", "s2"}, {"quantity", "volume-velocity"}}})},
                              {"outputs", json::array({{{"id", "pm"}, {"node", "mid"}, {"quantity", "pressure"}}})}}}});
    j["configurations"].push_back({{"id", "free"}, {"device", "field"}});
    auto d = designFromJson(j);
    EXPECT_TRUE(d) << d.message();
    EXPECT_TRUE(validateDesign(d.value()).empty());
    return d.take();
}

}  // namespace

TEST(ComputingRequests, EveryKindRunsFromItsRequestAndUnknownFieldsAreRefused)
{
    const auto d = example();
    const std::vector<json> requests = {
        {{"kind", "operation"}, {"operation", "select"}, {"configuration", "coupled"}, {"output", "out1"}},
        {{"kind", "compare"}, {"operation", "select"}, {"configurations", {"coupled", "detuned"}}, {"output", "out1"}},
        {{"kind", "topology"}, {"configuration", "coupled"}},
        {{"kind", "transition"}, {"from", "coupled"}, {"to", "uncoupled"}, {"rateLimit", 20.0}},
        {{"kind", "integrity"}, {"configuration", "coupled"}, {"frequency", 110.0}},
    };
    for (const auto& q : requests) {
        auto r = runComputingRequest(d, q);
        ASSERT_TRUE(r) << q["kind"] << ": " << r.message();
        EXPECT_EQ(r.value()["format"], kComputingResultFormat);
        EXPECT_EQ(r.value()["request"], q);
        EXPECT_EQ(r.value()["designKey"], contentKey(d));
    }
    EXPECT_FALSE(runComputingRequest(d, {{"kind", "operation"}, {"operation", "select"}, {"configuraton", "coupled"}}));
    EXPECT_FALSE(runComputingRequest(d, {{"kind", "telepathy"}}));
    EXPECT_FALSE(runComputingRequest(d, {{"kind", "characterize"}, {"configuration", "coupled"}}));  // a linear device has no states to characterize
    // ten, the Studio's six (REQ-CHAT-20261128-170), four of field-programmable networks (REQ-CHAT-20261128-166) and
    // the nonlinear response (REQ-CHAT-20261128-169)
    EXPECT_EQ(computingRequestCatalog()["requests"].size(), 21u);
    // A fixed device has nothing to program: every change is reported unsupported, with the reason.
    auto fixed = runComputingRequest(d, {{"kind", "programmability"}, {"device", "mech-pair"}});
    ASSERT_TRUE(fixed) << fixed.message();
    EXPECT_EQ(fixed.value()["result"]["programmable"], false);
    EXPECT_EQ(fixed.value()["result"]["changes"].size(), 10u);
}

TEST(ComputingRequests, ViewsComeFromTheResultAndTheFieldFromTheSolver)
{
    const auto d = withField();
    auto r = runComputingRequest(d, {{"kind", "operation"}, {"operation", "select"}, {"configuration", "coupled"}, {"output", "out1"}});
    ASSERT_TRUE(r);
    const auto views = computingViews(r.value()["result"]);
    ASSERT_FALSE(views.empty());
    const auto& transfer = views.front();
    EXPECT_EQ(transfer.id, "transfer");
    const json& samples = r.value()["result"]["physical"]["outputs"][0]["transfer"];
    ASSERT_EQ(transfer.curves[0].y.size(), samples.size());
    EXPECT_DOUBLE_EQ(transfer.curves[0].y[5], std::abs(std::complex<double>(samples[5][1].get<double>(), samples[5][2].get<double>())));
    const json pipeline = computingPipeline(r.value()["result"], views);
    ASSERT_EQ(pipeline.size(), 7u);
    EXPECT_EQ(pipeline[0]["stage"], "input");
    EXPECT_EQ(pipeline[6]["stage"], "error");
    // The field: the pressure on the plane at the field point is the closed-form superposition.
    auto f = runComputingRequest(d, {{"kind", "field"}, {"configuration", "free"}, {"frequency", 1000.0}, {"inputs", {{"q1", {1e-6, 0.0}}, {"q2", {1e-6, 0.0}}}}, {"samples", 61}, {"margin", 0.3}});
    ASSERT_TRUE(f) << f.message();
    const json& field = f.value()["result"];
    EXPECT_EQ(field["record"]["computation"], "reduced-order");
    ASSERT_TRUE(field["dataset"].is_object());
    EXPECT_EQ(field["sources"].size(), 2u);
}

TEST(PhysicalComputingService, DesignsAreKeptRequestsRunAndJobsFinish)
{
    services::OwnedProjectHost host(Project::createNew("computing"));
    services::Session session(host);
    auto& svc = session.services().computing;
    const services::CallContext c;
    ASSERT_TRUE(svc.setDesign(c, exampleDesignJson()));
    auto stored = svc.designs(c);
    ASSERT_TRUE(stored);
    ASSERT_EQ(stored.value().size(), 1u);
    json broken = exampleDesignJson();
    broken["devices"][0]["network"]["couplings"][0]["to"] = "nowhere";
    EXPECT_FALSE(svc.setDesign(c, broken)) << "an invalid design is not kept";
    // A run on the stored design, then its views.
    auto r = svc.run(c, {{"kind", "topology"}, {"designId", "example-two-resonator-filter"}, {"configuration", "coupled"}});
    ASSERT_TRUE(r) << r.error().message;
    auto run = svc.run(c, {{"kind", "operation"}, {"designId", "example-two-resonator-filter"}, {"operation", "select"}, {"configuration", "coupled"}, {"output", "out1"}});
    ASSERT_TRUE(run);
    auto v = svc.views(c, run.value());
    ASSERT_TRUE(v);
    EXPECT_FALSE(v.value()["views"].empty());
    EXPECT_EQ(v.value()["pipeline"].size(), 7u);
    // The same request as a job: it finishes and its result is kept in the session.
    auto job = svc.start(c, {{"kind", "topology"}, {"designId", "example-two-resonator-filter"}, {"configuration", "coupled"}});
    ASSERT_TRUE(job) << job.error().message;
    std::string resultId;
    for (int i = 0; i < 600 && resultId.empty(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        auto info = session.services().jobs.get(c, job.value().id);
        if (info && !info.value().resultIds.empty())
            resultId = info.value().resultIds.front();
    }
    ASSERT_FALSE(resultId.empty());
    auto doc = svc.result(c, resultId);
    ASSERT_TRUE(doc);
    EXPECT_EQ(doc.value()["kind"], "topology");
    ASSERT_TRUE(svc.deleteDesign(c, "example-two-resonator-filter"));
    EXPECT_FALSE(svc.deleteDesign(c, "example-two-resonator-filter"));
}
