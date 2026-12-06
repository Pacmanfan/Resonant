// Angular multiplexing (REQ-CHAT-20261206-004, RES-COPT-021, RES-COPT-024, demonstration D): one
// element designed for several illuminations shows each one's own picture, the transitions
// between them are traced, and the separation is limited as the source predicts. Set
// RESONANT_OPTICS_OUTPUT to a folder to keep the pictures and reports.
#include "optics/MultiConditionDesign.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <memory>

using namespace resonant;
using namespace resonant::optics;
using nlohmann::json;

namespace {
constexpr double kPi = 3.14159265358979323846;

json example(const std::string& name)
{
    std::ifstream f(std::string(RESONANT_SOURCE_DIR) + "/examples/optics/" + name);
    return json::parse(f);
}

std::string examples()
{
    return std::string(RESONANT_SOURCE_DIR) + "/examples/optics";
}

// Demonstration D at preview fidelity, changed by `edit`, its pictures kept when asked.
MultiConditionResult designD(const std::string& label, int corrections, int sweepSteps, const std::function<void(json&)>& edit = {})
{
    json j = example("d-angular-multiplexing.json");
    j["settings"]["fidelity"] = "preview";
    j["settings"]["corrections"] = corrections;
    j["sweep"]["steps"] = sweepSteps;
    if (edit)
        edit(j);
    auto spec = MultiConditionSpec::fromJson(j, examples());
    EXPECT_TRUE(spec) << spec.message();
    auto r = runMultiConditionDesign(spec.value());
    EXPECT_TRUE(r) << r.message();
    if (const char* out = std::getenv("RESONANT_OPTICS_OUTPUT")) {
        EXPECT_TRUE(writeMultiConditionOutputs(r.value(), std::string(out) + "/" + label));
    }
    return r.take();
}

// The largest NCC of row `a` of a matrix other than its diagonal.
double offDiagonal(const std::vector<std::vector<double>>& m, std::size_t a)
{
    double best = -1;
    for (std::size_t b = 0; b < m[a].size(); ++b)
        if (b != a)
            best = std::max(best, m[a][b]);
    return best;
}

class OpticsMultiCondition : public ::testing::Test {
protected:
    // The demonstration as given (three conditions, joint correction, a 13-frame transition),
    // designed once for the tests that read it.
    static void SetUpTestSuite() { d_ = std::make_unique<MultiConditionResult>(designD("d-angular-multiplexing", 2, 13)); }
    static void TearDownTestSuite() { d_.reset(); }
    static std::unique_ptr<MultiConditionResult> d_;
};
std::unique_ptr<MultiConditionResult> OpticsMultiCondition::d_;
}  // namespace

TEST_F(OpticsMultiCondition, TheMirrorShowsEachConditionsOwnPicture)
{
    const MultiConditionResult& r = *d_;
    ASSERT_EQ(r.conditions.size(), 3u);
    EXPECT_EQ(r.axis, "x");
    // The conditions in order along the axis: 15 degrees (one hour of the sun) apart.
    EXPECT_NEAR(r.conditions[0].angle - r.conditions[1].angle, 15 * kPi / 180, 1e-6);
    EXPECT_NEAR(r.conditions[1].angle - r.conditions[2].angle, 15 * kPi / 180, 1e-6);
    // The targets differ from each other; each picture matches its own target, and no other picture
    // matches that target as well.
    for (std::size_t a = 0; a < 3; ++a) {
        const ConditionOutcome& c = r.conditions[a];
        SCOPED_TRACE(c.id);
        EXPECT_LT(offDiagonal(r.targetSimilarity, a), 0.25);
        EXPECT_GT(r.separation[a][a], 0.6);
        EXPECT_GT(r.separation[a][a] - offDiagonal(r.separation, a), 0.25);
        for (std::size_t b = 0; b < 3; ++b) {
            if (b != a) {
                EXPECT_GT(r.separation[a][a], r.separation[b][a] + 0.25) << "picture " << b << " against target " << a;
            }
        }
        // Its band is a third of the aperture, and almost all the window's light comes through it.
        EXPECT_NEAR(c.share, 1.0 / 3.0, 1e-12);
        EXPECT_GT(c.ownFraction, 0.9);
        EXPECT_GT(c.efficiency, 0.25);  // a third of the light, less the aluminium's absorption
        EXPECT_NEAR(c.trace.ledger.closure(), 0.0, 1e-9 * c.trace.ledger.incident);
        EXPECT_LT(c.trace.ledger.lost, 1e-9 * c.trace.ledger.incident);
    }
    // The bands tile the aperture, in the order of the light's direction along the axis.
    std::vector<std::pair<double, double>> bands;
    for (const ConditionOutcome& c : r.conditions)
        bands.push_back({c.bandFrom, c.bandTo});
    std::sort(bands.begin(), bands.end());
    EXPECT_NEAR(bands.front().first, -0.05, 1e-12);
    EXPECT_NEAR(bands[0].second, bands[1].first, 1e-12);
    EXPECT_NEAR(bands[1].second, bands[2].first, 1e-12);
    EXPECT_NEAR(bands.back().second, 0.05, 1e-12);
    EXPECT_NEAR(r.conditions[1].bandFrom, bands[1].first, 1e-12);  // the middle condition in the middle
    // The kept round is the best, and a mirror of a few millimetres' relief is enough.
    EXPECT_GE(r.score, r.firstScore - 1e-12);
    EXPECT_LT(r.sag, 0.01);
    EXPECT_LT(r.maxSlope, 0.5);
    EXPECT_LT(r.seamStep, 1e-3);
    // One geometry: every condition traced the same element.
    for (const ConditionOutcome& c : r.conditions) {
        auto cs = compile(c.scene);
        ASSERT_TRUE(cs) << cs.message();
        bool found = false;
        for (const OpticalBoundary& b : cs.value().boundaries)
            if (b.kind == "mirror") {
                found = true;
                ASSERT_EQ(b.surface.shape(), SurfaceShape::HeightField);
                EXPECT_EQ(b.surface.field().z, r.field.z) << c.id;
            }
        EXPECT_TRUE(found);
    }
    // The report carries the separation and the bound on resolution.
    EXPECT_EQ(r.report["format"], "resonant.multi-condition-report");
    EXPECT_EQ(r.report["separation"]["matrix"].size(), 3u);
    EXPECT_FALSE(r.report["limitations"].empty());
}

TEST_F(OpticsMultiCondition, TheTransitionMovesThePicturesThroughTheWindow)
{
    const MultiConditionResult& r = *d_;
    ASSERT_EQ(r.sweep.size(), 13u);
    // At the conditions the window shows their pictures; halfway between, it shows none of them
    // well, because the pictures are sliding across the window rather than being swapped.
    for (const TransitionFrame& f : r.sweep) {
        const double at = f.position;
        if (std::abs(at - std::round(at)) < 1e-9) {
            const int k = int(std::lround(at));
            EXPECT_EQ(f.nearest, k) << at;
            EXPECT_NEAR(f.ncc[std::size_t(k)], r.separation[std::size_t(k)][std::size_t(k)], 0.08) << at;
        }
        if (std::abs(std::abs(at - std::floor(at)) - 0.5) < 1e-9) {
            EXPECT_LT(*std::max_element(f.ncc.begin(), f.ncc.end()), 0.45) << at;
        }
    }
    // The angle changes steadily from the first condition to the last.
    EXPECT_NEAR(r.sweep.front().angle, r.conditions.front().angle, 1e-9);
    EXPECT_NEAR(r.sweep.back().angle, r.conditions.back().angle, 1e-9);
    for (std::size_t i = 1; i < r.sweep.size(); ++i)
        EXPECT_LT(r.sweep[i].angle, r.sweep[i - 1].angle);
    // In the wide view the pictures move together: the light's centroid moves one way.
    auto centroidX = [](const Raster& w) {
        double s = 0, x = 0;
        for (int j = 0; j < w.ny; ++j)
            for (int i = 0; i < w.nx; ++i) {
                s += w.at(i, j);
                x += w.at(i, j) * (i + 0.5);
            }
        return x / s;
    };
    ASSERT_GT(r.sweep.front().wide.nx, r.sweep.front().window.nx);
    const double first = centroidX(r.sweep.front().wide), last = centroidX(r.sweep.back().wide);
    const double sign = last > first ? 1.0 : -1.0;
    EXPECT_GT(std::abs(last - first), 0.2 * r.sweep.front().wide.nx);
    for (std::size_t i = 1; i < r.sweep.size(); ++i)
        EXPECT_GT(sign * (centroidX(r.sweep[i].wide) - centroidX(r.sweep[i - 1].wide)), 0.0) << i;
}

TEST_F(OpticsMultiCondition, TheResolutionBoundFollowsTheSourcesSize)
{
    const MultiConditionResult& r = *d_;
    const json& res = r.report["resolution"];
    ASSERT_EQ(res.size(), 2u);
    const double alpha2 = 2 * 0.2665 * kPi / 180;  // the sun's angular diameter
    for (const json& e : res) {
        EXPECT_NEAR(e["deltaTan"].get<double>(), std::tan(15 * kPi / 180), 1e-9);
        EXPECT_NEAR(e["sourceAngularDiameter"].get<double>(), alpha2, 2e-4);
        EXPECT_NEAR(e["resolvableCells"].get<double>(), std::tan(15 * kPi / 180) / e["sourceAngularDiameter"].get<double>(), 1e-9);
        EXPECT_GT(e["resolvableCells"].get<double>(), 25.0);
        EXPECT_LT(e["resolvableCells"].get<double>(), 32.0);
    }
}

TEST_F(OpticsMultiCondition, JointCorrectionIsComparedWithSeparateDesigns)
{
    // Both start from the same first round; each keeps its best round.
    const MultiConditionResult separate = designD("d-separate", 2, 0, [](json& j) { j["joint"] = false; });
    const MultiConditionResult& joint = *d_;
    EXPECT_NEAR(separate.firstScore, joint.firstScore, 1e-9);
    EXPECT_GE(separate.score, separate.firstScore - 1e-12);
    EXPECT_GE(joint.score, joint.firstScore - 1e-12);
    EXPECT_EQ(separate.report["joint"], false);
    EXPECT_EQ(joint.report["joint"], true);
    EXPECT_EQ(separate.rounds.size(), 3u);
    EXPECT_TRUE(separate.sweep.empty());
    for (std::size_t a = 0; a < 3; ++a)
        EXPECT_GT(separate.separation[a][a] - offDiagonal(separate.separation, a), 0.2);
}

TEST(OpticsMultiConditionDesign, WeightsShareTheApertureAndTheScore)
{
    const MultiConditionResult r = designD("d-weights", 0, 0, [](json& j) { j["conditions"][1]["weight"] = 2.0; });
    ASSERT_EQ(r.conditions.size(), 3u);
    EXPECT_NEAR(r.conditions[0].share, 0.25, 1e-12);
    EXPECT_NEAR(r.conditions[1].share, 0.50, 1e-12);
    EXPECT_NEAR(r.conditions[2].share, 0.25, 1e-12);
    EXPECT_NEAR(r.conditions[1].bandTo - r.conditions[1].bandFrom, 0.05, 1e-12);
    // Twice the aperture gathers about twice the light.
    EXPECT_GT(r.conditions[1].efficiency, 1.6 * r.conditions[0].efficiency);
    EXPECT_GT(r.conditions[1].efficiency, 1.6 * r.conditions[2].efficiency);
    // The score is the weighted mean of the conditions' scores.
    EXPECT_NEAR(r.score, (r.conditions[0].score + 2 * r.conditions[1].score + r.conditions[2].score) / 4, 1e-9);
}

TEST(OpticsMultiConditionDesign, ThreeLampPositionsAreMultiplexedToo)
{
    // Point sources 0.5 m from the mirror along the three directions: the bands are designed for
    // diverging light, and the transition moves the lamp between the positions.
    const MultiConditionResult r = designD("d-lamps", 0, 3, [](json& j) {
        for (json& c : j["conditions"]) {
            const json d = c["source"]["direction"];
            c["source"] = {{"kind", "point"},
                           {"power", 1.0},
                           {"spectrum", {{"kind", "monochromatic"}, {"wavelength", 550e-9}}},
                           {"position", {-0.5 * d[0].get<double>(), -0.5 * d[1].get<double>(), -0.5 * d[2].get<double>()}}};
        }
    });
    ASSERT_EQ(r.conditions.size(), 3u);
    for (std::size_t a = 0; a < 3; ++a) {
        SCOPED_TRACE(r.conditions[a].id);
        EXPECT_GT(r.separation[a][a] - offDiagonal(r.separation, a), 0.2);
        EXPECT_EQ(r.conditions[a].ownFraction, -1.0);  // measured for parallel light only
        EXPECT_GT(r.conditions[a].efficiency, 0.05);
    }
    EXPECT_EQ(r.sweep.size(), 3u);
    EXPECT_EQ(r.sweep.front().nearest, 0);
    EXPECT_EQ(r.sweep.back().nearest, 2);
}

TEST(OpticsMultiConditionDesign, AnInvalidSpecificationIsRefusedWithItsReason)
{
    const json d = example("d-angular-multiplexing.json");
    auto refused = [&](const std::function<void(json&)>& edit, const std::string& reason) {
        json j = d;
        edit(j);
        auto s = MultiConditionSpec::fromJson(j, examples());
        ASSERT_FALSE(s) << reason;
        EXPECT_NE(s.message().find(reason), std::string::npos) << s.message();
    };
    refused([](json& j) { j["conditions"].erase(1); j["conditions"].erase(1); }, "at least two conditions");
    refused([](json& j) { j["conditions"][1]["id"] = "earlier"; }, "two conditions are called 'earlier'");
    refused([](json& j) { j["conditions"][0]["target"] = "missing"; }, "which is not in \"targets\"");
    refused([](json& j) { j["conditions"][2]["weight"] = 0.0; }, "weight must be positive");
    refused([](json& j) { j["partition"]["axis"] = "z"; }, "auto, x or y");
    refused([](json& j) { j["sweep"]["steps"] = 1; }, "2 to 400 steps");
    refused([](json& j) { j["format"] = "resonant.caustic-design"; }, "not a resonant.multi-condition-design");
    refused([](json& j) { j["conditions"][0].erase("source"); }, "needs a source");
    // A valid one round-trips its definition.
    auto ok = MultiConditionSpec::fromJson(d, examples());
    ASSERT_TRUE(ok) << ok.message();
    EXPECT_EQ(ok.value().toJson(), d);
    EXPECT_EQ(ok.value().conditions.size(), 3u);
    EXPECT_EQ(ok.value().designs.size(), 3u);
}
