// Plot data and example studies (REQ-CHAT-20261128-131, RES-ADS-028, RES-ADS-029): every
// study kind has a runnable example whose result offers views built from its own numbers;
// the views of each kind; a shared time axis read at one time; the Poincare section.
#include "coupling/AdaptiveStudies.h"
#include "coupling/AdaptiveViews.h"

#include <gtest/gtest.h>

#include <cmath>
#include <map>
#include <set>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {
const AdaptiveView* find(const std::vector<AdaptiveView>& views, const std::string& id)
{
    for (const auto& v : views)
        if (v.id == id)
            return &v;
    return nullptr;
}
const ViewCurve* curve(const AdaptiveView& v, const std::string& label)
{
    for (const auto& c : v.curves)
        if (c.label == label)
            return &c;
    return nullptr;
}
// The example results, run once.
const json& example(const char* kind)
{
    static std::map<std::string, json> cache;
    auto it = cache.find(kind);
    if (it == cache.end()) {
        auto run = runAdaptiveStudy(adaptiveStudyTemplate(kind));
        EXPECT_TRUE(run) << kind << ": " << run.message();
        it = cache.emplace(kind, run ? run.take() : json::object()).first;
    }
    return it->second;
}
}  // namespace

TEST(AdaptiveViews, EveryStudyKindHasARunnableExampleWithViewsFromItsOwnNumbers)
{
    for (const AdaptiveStudyKind& kind : adaptiveStudyKinds()) {
        if (kind.id == "ars-1")
            continue;  // the reference study has its own test (it runs many cases)
        const json study = adaptiveStudyTemplate(kind.id);
        ASSERT_FALSE(study.is_null()) << kind.id << " has no example";
        EXPECT_EQ(study.at("kind"), kind.id);
        ASSERT_TRUE(validateAdaptiveStudy(study)) << kind.id << ": " << validateAdaptiveStudy(study).message();
        const json& result = example(kind.id.c_str());
        ASSERT_TRUE(result.contains("kind")) << kind.id;
        const std::vector<AdaptiveView> views = adaptiveViews(result);
        ASSERT_FALSE(views.empty()) << kind.id << " offers no view";
        std::set<std::string> ids;
        for (const AdaptiveView& v : views) {
            EXPECT_TRUE(ids.insert(v.id).second) << kind.id << "/" << v.id;
            EXPECT_FALSE(v.title.empty());
            EXPECT_FALSE(v.xLabel.empty());
            ASSERT_FALSE(v.curves.empty()) << kind.id << "/" << v.id;
            for (const ViewCurve& c : v.curves) {
                EXPECT_FALSE(c.label.empty());
                ASSERT_EQ(c.x.size(), c.y.size()) << kind.id << "/" << v.id << "/" << c.label;
                ASSERT_FALSE(c.x.empty());
                for (size_t i = 0; i < c.x.size(); ++i)
                    ASSERT_TRUE(std::isfinite(c.x[i]) && std::isfinite(c.y[i])) << kind.id << "/" << v.id << "/" << c.label;
            }
            EXPECT_EQ(v.markers.size(), v.markerLabels.size());
        }
        // The catalog carries the same example.
        bool listed = false;
        const json catalog = adaptiveCatalog();
        for (const json& k : catalog.at("studyKinds"))
            listed = listed || (k.at("id") == kind.id && k.at("example") == study);
        EXPECT_TRUE(listed) << kind.id;
    }
    EXPECT_TRUE(adaptiveStudyTemplate("no-such-kind").is_null());
    EXPECT_TRUE(adaptiveViews(json::object()).empty());
    EXPECT_TRUE(adaptiveViews({{"kind", "unknown"}}).empty());
}

TEST(AdaptiveViews, TheSweepViewDrawsTheBranchByItsComputedStability)
{
    const json& r = example("nonlinear-frequency-sweep");
    const std::vector<AdaptiveView> views = adaptiveViews(r);
    const AdaptiveView* response = find(views, "response");
    ASSERT_NE(response, nullptr);
    // Linear prediction, both sweeps, and the branch in runs: stable, unstable, stable.
    EXPECT_NE(curve(*response, "linear prediction"), nullptr);
    EXPECT_NE(curve(*response, "sweep up"), nullptr);
    EXPECT_NE(curve(*response, "sweep down"), nullptr);
    std::vector<std::string> runs;
    size_t points = 0;
    for (const ViewCurve& c : response->curves)
        if (c.label.rfind("branch", 0) == 0) {
            runs.push_back(c.label);
            EXPECT_EQ(c.style, c.label == "branch (stable)" ? "line" : "dashed");
            points += c.x.size();
        }
    EXPECT_EQ(runs, (std::vector<std::string>{"branch (stable)", "branch (unstable)", "branch (stable)"}));
    // Every branch point of the result is drawn (runs share their end points).
    EXPECT_EQ(points, r.at("curves").at("branch").at("amplitude").size() + 2);
    // The unstable run is the one between the two saddle-nodes, and they are the markers.
    ASSERT_EQ(response->markers.size(), 2u);
    EXPECT_EQ(response->markerLabels[0], "saddle-node");
    for (const ViewCurve& c : response->curves)
        if (c.label == "branch (unstable)") {
            const auto [lo, hi] = std::minmax_element(c.x.begin(), c.x.end());
            EXPECT_NEAR(*hi, response->markers[0], 2e-3);
            EXPECT_NEAR(*lo, response->markers[1], 2e-3);
        }
    EXPECT_FALSE(response->timeAxis);
    EXPECT_NE(find(views, "phase"), nullptr);
}

TEST(AdaptiveViews, APhasePortraitAndItsPoincareSectionComeFromTheTrajectory)
{
    // The example: a hardening Duffing oscillator started on its upper branch above resonance.
    const json& r = example("nonlinear-transient");
    ASSERT_TRUE(r.contains("poincare"));
    const json& section = r.at("poincare");
    const std::vector<double> x = section.at("displacement").at("x").get<std::vector<double>>(), v = section.at("velocity").at("x").get<std::vector<double>>();
    ASSERT_GT(x.size(), 20u);
    // A response periodic with the drive is one point of the section: the points gather.
    EXPECT_NEAR(x.back(), x[x.size() - 2], 1e-3 * std::abs(x.back()) + 1e-6);
    EXPECT_NEAR(v.back(), v[v.size() - 2], 1e-3 * std::abs(x.back()) + 1e-6);
    const std::vector<AdaptiveView> views = adaptiveViews(r);
    const AdaptiveView* portrait = find(views, "phase-portrait");
    ASSERT_NE(portrait, nullptr);
    ASSERT_EQ(portrait->curves.size(), 2u);
    EXPECT_EQ(portrait->curves[0].x, r.at("series").at("displacement").at("x").get<std::vector<double>>());
    EXPECT_EQ(portrait->curves[0].y, r.at("series").at("velocity").at("x").get<std::vector<double>>());
    EXPECT_EQ(portrait->curves[1].style, "points");
    EXPECT_EQ(portrait->curves[1].x, x);
    EXPECT_NE(portrait->note.find("no attractor or stability boundary is drawn that was not computed"), std::string::npos);
    // A section needs one drive period: a schedule or no excitation is refused.
    json swept = adaptiveStudyTemplate("nonlinear-transient");
    swept["excitation"]["frequencyHz"] = {{0.0, 0.1}, {100.0, 0.3}};
    EXPECT_NE(validateAdaptiveStudy(swept).message().find("constant frequency"), std::string::npos);
    json free = adaptiveStudyTemplate("nonlinear-transient");
    free.erase("excitation");
    EXPECT_FALSE(validateAdaptiveStudy(free));
}

TEST(AdaptiveViews, TimeBasedViewsShareOneTimeAxis)
{
    const json& r = example("adaptive-resonator");
    const std::vector<AdaptiveView> views = adaptiveViews(r);
    for (const char* id : {"frequencies", "tuning", "power", "energy"}) {
        const AdaptiveView* v = find(views, id);
        ASSERT_NE(v, nullptr) << id;
        EXPECT_TRUE(v->timeAxis);
    }
    const auto [from, to] = timeRange(views);
    EXPECT_GT(from, 0.0);
    EXPECT_NEAR(to, 12.0, 1e-9);
    // One time, every signal: the cursor's values are the result's own, interpolated between its samples.
    const std::vector<double> t = r.at("series").at("time").get<std::vector<double>>(), net = r.at("series").at("netEnergy").get<std::vector<double>>();
    const double time = 0.5 * (t[40] + t[41]);
    const json at = valuesAt(views, time);
    EXPECT_DOUBLE_EQ(at.at("time").get<double>(), time);
    std::map<std::string, double> values;
    for (const json& v : at.at("values"))
        values[v.at("view").get<std::string>() + "/" + v.at("curve").get<std::string>()] = v.at("value").get<double>();
    EXPECT_NEAR(values.at("energy/net"), 0.5 * (net[40] + net[41]), 1e-15);
    EXPECT_NEAR(values.at("frequencies/excitation"), 0.5 * (r.at("series").at("excitationHz")[40].get<double>() + r.at("series").at("excitationHz")[41].get<double>()), 1e-12);
    EXPECT_TRUE(values.count("tuning/actuator state"));
    EXPECT_TRUE(values.count("power/harvester"));
    // Outside the samples nothing is extrapolated.
    EXPECT_TRUE(valuesAt(views, 1e6).at("values").empty());
    // The adjustments listed in the result are the markers of the frequency view.
    EXPECT_EQ(find(views, "frequencies")->markers.size(), r.at("events").size());
    // Views without a time axis take no part.
    const std::vector<AdaptiveView> sweep = adaptiveViews(example("nonlinear-frequency-sweep"));
    EXPECT_TRUE(valuesAt(sweep, 0.2).at("values").empty());
    EXPECT_EQ(timeRange(sweep), (std::pair<double, double>{0.0, 0.0}));
    EXPECT_EQ(toJson(views).size(), views.size());
}

TEST(AdaptiveViews, InvalidEstimatesAndFailedRunsDrawNothingInvented)
{
    // Tracking: only valid estimates are drawn, with the model's truth beside them.
    const json& r = example("resonance-tracking");
    const std::vector<AdaptiveView> trackingViews = adaptiveViews(r);
    const AdaptiveView* f = find(trackingViews, "frequency");
    ASSERT_NE(f, nullptr);
    size_t valid = 0;
    for (const json& v : r.at("estimates").at("valid"))
        valid += v.get<bool>();
    EXPECT_EQ(curve(*f, "estimate")->x.size(), valid);
    ASSERT_NE(curve(*f, "truth of the model"), nullptr);
    // A result without valid estimates offers no frequency view at all.
    json none = r;
    for (json& v : none["estimates"]["valid"])
        v = false;
    EXPECT_EQ(find(adaptiveViews(none), "frequency"), nullptr);
    // The closed loop keeps the true output, the measurement and the setpoint as three curves.
    const std::vector<AdaptiveView> loopViews = adaptiveViews(example("closed-loop"));
    const AdaptiveView* tracking = find(loopViews, "tracking");
    ASSERT_NE(tracking, nullptr);
    EXPECT_NE(curve(*tracking, "output (true)"), nullptr);
    EXPECT_NE(curve(*tracking, "measured"), nullptr);
    EXPECT_NE(curve(*tracking, "setpoint"), nullptr);
    // The harvester comparison has one net-energy curve per mode.
    const json& h = example("adaptive-harvester");
    EXPECT_EQ(find(adaptiveViews(h), "net-energy")->curves.size(), h.at("table").size());
}
