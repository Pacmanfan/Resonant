// Scientific animation (RES-DEMO-027, REQ-CHAT-20261128-039): what a dataset's time is (a transient,
// a reconstruction from phasors, a steady-state solution, a mode shape), the one clock that reads
// simulated time or phase at every moment of playback, how the visualization workspace's layers
// follow it - and what is refused because it would present one kind of data as another - and a graph
// that reads the same data as the view. Pure functions; the datasets are synthetic and every
// expectation is computed from the case.
#include "demo/Demo.h"
#include "demo/PresentationTimeline.h"
#include "demo/RunState.h"
#include "demo/ScientificAnimation.h"
#include "visualization/WaveAnalysis.h"

#include <gtest/gtest.h>

#include <cmath>
#include <memory>

using namespace resonant;
using namespace resonant::demo;
namespace vis = resonant::visualization;
using json = nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;

vis::StructuredGrid grid()
{
    vis::StructuredGrid g;
    g.axisU = Vec3(1, 0, 0);
    g.axisV = Vec3(0, 1, 0);
    g.nu = g.nv = 3;
    return g;
}

void common(vis::FieldDataset& d, const std::string& name)
{
    d.id = d.name = name;
    d.metadata.sourceSolver = "test.closed-form";
    d.metadata.sourceResult = "test";
    d.metadata.quantity = {"acoustic_pressure", "acoustic pressure", "Pa"};
    d.metadata.spacing = 0.5;
    d.metadata.computedPrecision = "double";
    d.metadata.provenance = vis::Provenance::Synthetic;
    d.metadata.declareUnknown("uncertainty", "constructed for the test");
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(grid()));
}

// p(x, t) = (1 + x) sin(2 pi 100 t) at frames t = 0, 1, ..., 10 ms: a transient.
std::shared_ptr<vis::FieldDataset> transient()
{
    auto d = std::make_shared<vis::FieldDataset>();
    common(*d, "transient");
    d->metadata.time = {vis::TimeKind::Series, 0.0, "", "", "simulated time from the start of the run", ""};
    for (int k = 0; k <= 10; ++k) {
        const double t = k * 1e-3;
        std::vector<double> v;
        for (std::size_t i = 0; i < 9; ++i)
            v.push_back((1.0 + d->geometry->position(i).x()) * std::sin(2.0 * kPi * 100.0 * t));
        d->frames.push_back({t, {vis::ValueView::own(v)}});
    }
    return d;
}

// P(x) = (1 + x) e^{j x} at `f`: a steady-state solution (or, with `meaning`, a mode shape).
std::shared_ptr<vis::FieldDataset> phasors(double f, const std::string& name, const std::string& meaning = {})
{
    auto d = std::make_shared<vis::FieldDataset>();
    common(*d, name);
    d->metadata.time = {vis::TimeKind::Harmonic, f, "e^{+j omega t}", "peak", "", meaning};
    d->complex = true;
    std::vector<std::complex<double>> v;
    for (std::size_t i = 0; i < 9; ++i) {
        const double x = d->geometry->position(i).x();
        v.push_back(std::polar(1.0 + x, x));
    }
    d->frames.push_back({0.0, {vis::ValueView::own(v)}});
    return d;
}

vis::Layer layer(const std::string& id, const std::string& dataset, const std::string& derivation = "as-is")
{
    vis::Layer l;
    l.id = l.name = id;
    l.dataset = dataset;
    l.technique = vis::Technique::ColorMap;
    l.quantity.derivation = derivation;
    return l;
}

json step(const std::string& id, const std::string& action, json params)
{
    return {{"id", id}, {"action", action}, {"params", std::move(params)}};
}

}  // namespace

TEST(ScientificAnimation, EveryDatasetSaysWhatItsTimeIs)
{
    EXPECT_EQ(temporalNature(transient()->metadata), TemporalNature::Transient);
    EXPECT_EQ(temporalNature(phasors(1000.0, "p")->metadata), TemporalNature::Harmonic);
    // The library's own reconstruction (Re{X e^{j omega t}} at instants of one period) is not a transient.
    auto animation = vis::harmonicAnimation(*phasors(1000.0, "p"), 8);
    ASSERT_TRUE(animation) << animation.message();
    EXPECT_EQ(animation.value().metadata.time.kind, vis::TimeKind::Series);
    EXPECT_EQ(temporalNature(animation.value().metadata), TemporalNature::Reconstructed);
    // A mode is named by its quantity or its meaning ("model" is not a mode).
    EXPECT_EQ(temporalNature(phasors(50.0, "m", "mode shape 1 (normalized to unit modal mass)")->metadata), TemporalNature::Modal);
    vis::Metadata bloch = phasors(50.0, "b")->metadata;
    bloch.quantity.name = "Bloch mode pressure (normalized to a largest magnitude of one)";
    EXPECT_EQ(temporalNature(bloch), TemporalNature::Modal);
    bloch.quantity.name = "pressure of the reflector model";
    EXPECT_EQ(temporalNature(bloch), TemporalNature::Harmonic);
    vis::Metadata still = transient()->metadata;
    still.time = {vis::TimeKind::Static, 0.0, "", "", "", "the largest |p| over the run"};
    EXPECT_EQ(temporalNature(still), TemporalNature::Static);
    // What is said with each.
    EXPECT_NE(natureStatement(TemporalNature::Reconstructed).find("not a transient simulation"), std::string::npos);
    EXPECT_NE(natureStatement(TemporalNature::Harmonic).find("not a transient simulation"), std::string::npos);
    EXPECT_NE(natureStatement(TemporalNature::Modal).find("arbitrary"), std::string::npos);
    EXPECT_NE(natureStatement(TemporalNature::Modal).find("not a transient response"), std::string::npos);
    EXPECT_NE(natureStatement(TemporalNature::Transient).find("computed in time"), std::string::npos);
}

TEST(ScientificAnimation, OneClockReadsSimulatedTimeOrPhase)
{
    // Transient: 0 to 20 ms at 10 ms of simulated time per second of playback.
    AnimationPlan t = playbackPlanFromJson({{"kind", "transient"}, {"from", 0.0}, {"to", 0.02}, {"rate", 0.01}}).take();
    ASSERT_TRUE(t.validate()) << t.validate().message();
    EXPECT_DOUBLE_EQ(t.playbackSeconds(), 2.0);
    EXPECT_DOUBLE_EQ(readClock(t, 0.5).time, 0.005);
    EXPECT_DOUBLE_EQ(readClock(t, 7.0).time, 0.02);  // clamped: the end is exact
    EXPECT_EQ(readClock(t, 0.5).headline, "Transient simulation");
    // Harmonic: 1 kHz from 90 deg, half a period per second, two periods, the reference at 30 deg.
    AnimationPlan h = playbackPlanFromJson({{"kind", "harmonic"}, {"frequency", 1000.0}, {"phase", 90.0}, {"cyclesPerSecond", 0.5},
                                            {"cycles", 2.0}, {"phaseReference", 30.0}, {"amplitudeScale", 2.0}})
                          .take();
    ASSERT_TRUE(h.validate()) << h.validate().message();
    EXPECT_DOUBLE_EQ(h.playbackSeconds(), 4.0);
    const ClockReading r = readClock(h, 0.5);
    EXPECT_NEAR(r.phase, kPi, 1e-12);                    // 90 deg + a quarter period
    EXPECT_NEAR(r.applied, kPi - kPi / 6.0, 1e-12);      // less the reference
    EXPECT_NEAR(r.time, r.applied / (2.0 * kPi * 1000.0), 1e-18);  // the time within the period it stands for
    EXPECT_DOUBLE_EQ(r.cycle, 0.25);
    EXPECT_NE(r.statement.find("not a transient simulation"), std::string::npos);
    EXPECT_NE(r.headline.find("reconstructed"), std::string::npos);
    EXPECT_NEAR(readClock(h, 4.0).phase, kPi / 2.0, 1e-12);  // two whole periods later: where it began
    // Modal: three modes in turn, one period each at one period per second.
    AnimationPlan m = playbackPlanFromJson({{"kind", "modal"}, {"modes", {1, 2, 3}}, {"cyclesPerSecond", 1.0}}).take();
    m.modes[0].frequencyHz = 10.0;
    m.modes[1].frequencyHz = 60.0;
    m.modes[2].frequencyHz = 170.0;
    ASSERT_TRUE(m.validate()) << m.validate().message();
    EXPECT_DOUBLE_EQ(m.playbackSeconds(), 3.0);
    const ClockReading second = readClock(m, 1.25);
    EXPECT_EQ(second.mode, 1);
    EXPECT_DOUBLE_EQ(second.frequencyHz, 60.0);
    EXPECT_NEAR(second.phase, kPi / 2.0, 1e-12);
    EXPECT_EQ(second.headline.rfind("Mode 2 (2 of 3)", 0), 0u) << second.headline;
    EXPECT_NE(second.statement.find("arbitrary"), std::string::npos);
    EXPECT_EQ(readClock(m, 3.0).mode, 2);
    EXPECT_NEAR(readClock(m, 3.0).phase, 0.0, 1e-12);
    const json described = m.toJson();
    EXPECT_DOUBLE_EQ(described["modes"][2]["ratioToFirst"].get<double>(), 17.0);
    // Incomplete plans say what the data must give.
    EXPECT_FALSE(playbackPlanFromJson({{"kind", "harmonic"}}).take().validate());
    AnimationPlan noFrequency = playbackPlanFromJson({{"kind", "modal"}, {"mode", 2}}).take();
    EXPECT_NE(noFrequency.validate().message().find("mode 2"), std::string::npos);
}

TEST(ScientificAnimation, PlaybackStepsAreCheckedBeforeARun)
{
    for (const json& ok : {json{{"kind", "transient"}, {"rate", 0.01}}, json{{"kind", "transient"}, {"rate", 0.01}, {"result", 2}}, json{{"kind", "transient"}, {"seconds", 4}, {"from", 0}, {"to", 1}},
                           json{{"kind", "harmonic"}, {"frequency", 500}, {"phase", 45}, {"cycles", 3}, {"cyclesPerSecond", 1}},
                           json{{"kind", "harmonic"}, {"phaseReference", {{"point", {0, 0, 0}}}}},
                           json{{"kind", "modal"}, {"modes", {1, 2}}, {"amplitudeScale", 3}},
                           json{{"kind", "transient"}, {"rate", 1}, {"graph", {{"dataset", "d"}, {"point", {0, 0, 0}}, {"component", 0}}}},
                           json{{"op", "close"}}})
        EXPECT_TRUE(validatePlayback(ok)) << ok.dump() << ": " << validatePlayback(ok).message();
    const std::vector<std::pair<json, std::string>> refused = {
        {json{{"rate", 1}}, "kind"},
        {json{{"kind", "transient"}}, "either"},
        {json{{"kind", "transient"}, {"rate", 1}, {"seconds", 2}}, "either"},
        {json{{"kind", "transient"}, {"rate", 1}, {"from", 2}, {"to", 1}}, "forward"},
        {json{{"kind", "transient"}, {"rate", 1}, {"frequency", 100}}, "not a transient"},
        {json{{"kind", "harmonic"}, {"rate", 1}}, "transient"},
        {json{{"kind", "harmonic"}, {"modes", {1}}}, "not a mode shape"},
        {json{{"kind", "modal"}, {"frequency", 100}}, "natural frequency"},
        {json{{"kind", "modal"}, {"mode", 0}}, "mode number"},
        {json{{"kind", "harmonic"}, {"cyclesPerSecond", 0}}, "speed"},
        {json{{"kind", "harmonic"}, {"cycles", 0}}, "cycle count"},
        {json{{"kind", "harmonic"}, {"amplitudeScale", -1}}, "amplitude"},
        {json{{"kind", "harmonic"}, {"phaseReference", {{"at", 1}}}}, "not known"},
        {json{{"kind", "harmonic"}, {"speed", 1}}, "does not know"},
        {json{{"kind", "transient"}, {"rate", 1}, {"graph", {{"dataset", "d"}}}}, "point"},
        {json{{"op", "close"}, {"kind", "modal"}}, "no other"},
        {json{{"op", "rewind"}}, "play"},
    };
    for (const auto& [params, words] : refused) {
        const Status s = validatePlayback(params);
        EXPECT_FALSE(s) << params.dump();
        EXPECT_NE(s.message().find(words), std::string::npos) << params.dump() << ": " << s.message();
    }
    // Through a sequence: the action is known and checked, it shows data and waits while it plays.
    const auto& actions = stepActions();
    EXPECT_NE(std::find(actions.begin(), actions.end(), "playback"), actions.end());
    const json steps = json::array({step("open", "open-project", {{"path", "examples/mechanics/a-vibrating-beam.resonant"}}),
                                    step("play", "playback", {{"kind", "harmonic"}, {"cycles", 2}, {"cyclesPerSecond", 0.5},
                                                              {"graph", {{"dataset", "acoustics/pressure"}, {"point", {0, 0, 0}}}}}),
                                    step("close", "playback", {{"op", "close"}})});
    auto sequence = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "s"}, {"steps", steps}});
    ASSERT_TRUE(sequence) << sequence.message();
    EXPECT_FALSE(sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "s"},
                                   {"steps", json::array({step("play", "playback", {{"kind", "modal"}, {"frequency", 3}})})}}));
    const DemoStep& play = sequence.value().steps[1];
    EXPECT_EQ(primaryKind(play), "visualization");
    const std::vector<std::string> ops = stepOperations(play);
    EXPECT_NE(std::find(ops.begin(), ops.end(), "wait"), ops.end());
    EXPECT_EQ(stepOperations(sequence.value().steps[2]), std::vector<std::string>{"visualization"});
    // On the presentation timeline: four seconds of a played phase, a graph, a change of what is drawn.
    const PresentationTimeline timeline = buildTimeline(sequence.value());
    EXPECT_DOUBLE_EQ(timeline.steps[1].seconds, 4.0);
    bool simulation = false, graph = false;
    for (const TimelineItem& i : timeline.items) {
        if (i.step != 1)
            continue;
        simulation = simulation || (i.lane == TimelineLane::Simulation && i.seconds == 4.0);
        graph = graph || (i.lane == TimelineLane::Graphs && i.label == "playback graph acoustics/pressure");
    }
    EXPECT_TRUE(simulation);
    EXPECT_TRUE(graph);
}

TEST(ScientificAnimation, TheWorkspacesLayersFollowTheClockOrAreRefused)
{
    vis::DatasetRegistry registry;
    registry.add("transient", std::shared_ptr<const vis::FieldDataset>(transient()));
    registry.add("phasors", std::shared_ptr<const vis::FieldDataset>(phasors(1000.0, "phasors")));
    registry.add("mode", std::shared_ptr<const vis::FieldDataset>(phasors(50.0, "mode", "mode shape 1")));
    auto reconstruction = vis::harmonicAnimation(*phasors(1000.0, "phasors"), 8);
    ASSERT_TRUE(reconstruction);
    registry.add("reconstruction", std::make_shared<const vis::FieldDataset>(reconstruction.take()));

    // A transient: the series follows the clock, the steady-state field is held; outside the frames is a problem.
    vis::LayerStack stack;
    ASSERT_TRUE(stack.add(layer("t", "transient")));
    ASSERT_TRUE(stack.add(layer("h", "phasors", "instantaneous")));
    AnimationPlan transientPlan = playbackPlanFromJson({{"kind", "transient"}, {"rate", 0.005}}).take();
    LayerDrives drives = planLayerDrives(transientPlan, stack, registry);
    ASSERT_TRUE(drives.problems.empty()) << drives.problems.front();
    ASSERT_EQ(drives.layers.size(), 2u);
    EXPECT_EQ(drives.layers[0].mode, LayerDriveMode::SceneTime);
    EXPECT_EQ(drives.layers[1].mode, LayerDriveMode::Held);
    EXPECT_TRUE(drives.hasRange);
    EXPECT_DOUBLE_EQ(drives.first, 0.0);
    EXPECT_DOUBLE_EQ(drives.last, 0.01);
    transientPlan.from = 0.0;
    transientPlan.to = 0.01;
    const ClockReading at = readClock(transientPlan, 0.7);  // 3.5 ms
    ASSERT_TRUE(sceneTimeAt(drives, at));
    EXPECT_DOUBLE_EQ(*sceneTimeAt(drives, at), 0.0035);
    std::vector<ParticipantReading> read = readLayers(drives, at, 0.0035, stack, registry);
    EXPECT_EQ(read[0].frame, 3);
    EXPECT_DOUBLE_EQ(read[0].time, 0.003);
    EXPECT_TRUE(read[0].agrees);
    read = readLayers(drives, at, 0.012, stack, registry);  // a view at a time the series does not reach
    EXPECT_FALSE(read[0].agrees);
    EXPECT_NE(read[0].problem.find("no frame"), std::string::npos);
    // A reconstruction is never played as a transient.
    ASSERT_TRUE(stack.add(layer("r", "reconstruction")));
    drives = planLayerDrives(transientPlan, stack, registry);
    ASSERT_EQ(drives.problems.size(), 1u);
    EXPECT_NE(drives.problems[0].find("reconstructed from a time-harmonic solution"), std::string::npos);

    // A frequency-domain animation: the phasors take the phase; the reconstruction follows the time the phase
    // stands for; a transient on the scene's time would then show a simulated instant that is not one.
    AnimationPlan harmonic = playbackPlanFromJson({{"kind", "harmonic"}, {"cyclesPerSecond", 1.0}, {"amplitudeScale", 2.0}}).take();
    drives = planLayerDrives(harmonic, stack, registry);
    ASSERT_EQ(drives.problems.size(), 1u);
    EXPECT_NE(drives.problems[0].find("transient simulation on the scene's time"), std::string::npos);
    ASSERT_TRUE(stack.setVisible("t", false));
    drives = planLayerDrives(harmonic, stack, registry);
    ASSERT_TRUE(drives.problems.empty()) << drives.problems.front();
    EXPECT_TRUE(drives.setsSceneTime);
    ASSERT_EQ(drives.frequencies.size(), 2u);
    harmonic.frequencyHz = drives.frequencies.front();
    EXPECT_DOUBLE_EQ(harmonic.frequencyHz, 1000.0);
    const ClockReading quarter = readClock(harmonic, 0.3);  // omega t = 108 deg
    EXPECT_NEAR(*sceneTimeAt(drives, quarter), 0.3e-3, 1e-15);
    const std::vector<vis::Layer> changed = drivenLayers(drives, quarter, harmonic, stack);
    ASSERT_EQ(changed.size(), 1u);
    EXPECT_EQ(changed[0].id, "h");
    EXPECT_NEAR(changed[0].quantity.phase, 0.6 * kPi, 1e-12);
    // One colour range over the period: +-|X|max / amplitudeScale (|X|max = 2 at x = 1).
    EXPECT_FALSE(changed[0].scale.automaticRange);
    EXPECT_DOUBLE_EQ(changed[0].scale.maximum, 1.0);
    EXPECT_DOUBLE_EQ(changed[0].scale.minimum, -1.0);
    ASSERT_TRUE(stack.update(changed[0]));
    read = readLayers(drives, quarter, *sceneTimeAt(drives, quarter), stack, registry);
    for (const ParticipantReading& p : read)
        EXPECT_TRUE(p.agrees) << p.id << ": " << p.problem;
    ASSERT_EQ(read.size(), 2u);   // the hidden transient is not a view
    EXPECT_EQ(read[1].frame, 2);  // the reconstruction's frame at or before 108 deg: 2 of 8, omega t = 90 deg
    EXPECT_NEAR(read[1].phase, kPi / 2.0, 1e-12);
    read = readLayers(drives, readClock(harmonic, 0.5), *sceneTimeAt(drives, quarter), stack, registry);
    EXPECT_FALSE(read[0].agrees);  // the layer still shows 108 deg, the clock 180 deg
    // Another frequency, or a mode shape, is not part of this animation.
    harmonic.frequencyHz = 500.0;
    drives = planLayerDrives(harmonic, stack, registry);
    ASSERT_FALSE(drives.problems.empty());
    EXPECT_NE(drives.problems[0].find("the animation is at 500 Hz"), std::string::npos) << drives.problems[0];
    ASSERT_TRUE(stack.add(layer("m", "mode", "instantaneous")));
    harmonic.frequencyHz = 1000.0;
    drives = planLayerDrives(harmonic, stack, registry);
    ASSERT_FALSE(drives.problems.empty());
    EXPECT_NE(drives.problems[0].find("mode shape"), std::string::npos);

    // A modal animation moves the mode's phase; it refuses to present a steady-state solution as a mode.
    AnimationPlan modal = playbackPlanFromJson({{"kind", "modal"}, {"mode", 1}}).take();
    modal.modes[0].frequencyHz = 50.0;
    drives = planLayerDrives(modal, stack, registry);
    ASSERT_FALSE(drives.problems.empty());
    EXPECT_NE(drives.problems[0].find("not a mode shape"), std::string::npos);
    ASSERT_TRUE(stack.setVisible("h", false));
    ASSERT_TRUE(stack.setVisible("r", false));
    drives = planLayerDrives(modal, stack, registry);
    ASSERT_TRUE(drives.problems.empty()) << drives.problems.front();
    EXPECT_FALSE(drives.setsSceneTime);
    const std::vector<vis::Layer> moved = drivenLayers(drives, readClock(modal, 0.5), modal, stack);
    ASSERT_EQ(moved.size(), 1u);
    EXPECT_NEAR(moved[0].quantity.phase, kPi / 2.0, 1e-12);  // a quarter period at half a period per second
}

TEST(ScientificAnimation, AGraphReadsTheSameDataAsTheView)
{
    const auto series = transient();
    const Vec3 at(1.0, 0.5, 0.0);
    auto graph = clockGraph(*series, at, 0);
    ASSERT_TRUE(graph) << graph.message();
    EXPECT_FALSE(graph.value().phaseAxis);
    ASSERT_EQ(graph.value().x.size(), 11u);
    for (std::size_t k = 0; k < 11; ++k)
        EXPECT_NEAR(graph.value().y[k], 2.0 * std::sin(2.0 * kPi * 100.0 * k * 1e-3), 1e-12) << k;
    AnimationPlan plan = playbackPlanFromJson({{"kind", "transient"}, {"from", 0.0}, {"to", 0.01}, {"rate", 0.005}}).take();
    const auto [cursor, value] = graphCursor(graph.value(), readClock(plan, 0.7));  // 3.5 ms: frame 3
    EXPECT_DOUBLE_EQ(cursor, 0.0035);
    EXPECT_NEAR(value, 2.0 * std::sin(2.0 * kPi * 100.0 * 0.003), 1e-12);
    // A steady-state solution: Re{X e^{j theta}} over one period, the cursor at the applied phase.
    auto harmonic = clockGraph(*phasors(1000.0, "phasors"), at, 0);
    ASSERT_TRUE(harmonic) << harmonic.message();
    EXPECT_TRUE(harmonic.value().phaseAxis);
    const std::complex<double> x = std::polar(2.0, 1.0);
    EXPECT_NEAR(harmonic.value().y[18], (x * std::polar(1.0, kPi / 2.0)).real(), 1e-12);  // 90 deg
    AnimationPlan h = playbackPlanFromJson({{"kind", "harmonic"}, {"frequency", 1000.0}, {"cyclesPerSecond", 1.0}}).take();
    const auto [deg, v] = graphCursor(harmonic.value(), readClock(h, 0.125));
    EXPECT_NEAR(deg, 45.0, 1e-9);
    EXPECT_NEAR(v, (x * std::polar(1.0, kPi / 4.0)).real(), 1e-12);
    // A single state has no curve; a missing component is refused.
    auto still = phasors(1000.0, "still");
    still->metadata.time = {vis::TimeKind::Static, 0.0, "", "", "", "the largest |p|"};
    still->complex = false;
    still->frames[0].components = {vis::ValueView::own(std::vector<double>(9, 1.0))};
    EXPECT_FALSE(clockGraph(*still, at, 0));
    EXPECT_FALSE(clockGraph(*series, at, 1));
}
