// Scientific animation in the running application (RES-DEMO-027, REQ-CHAT-20261128-039): a `playback`
// step plays simulation data on one clock that every view follows, frame by frame on the frame clock -
// a transient structural result calculated in the run with a field series, a particle population and a
// graph on the same simulated time; a calculated acoustic field animated by its phase with the phase
// reference at a point and the amplitude scaled; calculated modes one after the other at their natural
// frequencies. What would mix one kind of data with another is refused with the reason. The field and
// particle series registered by the test are synthetic and labelled so; the structure's and the
// acoustic field's values are calculated by the run.
#include "AcousticController.h"
#include "DemoController.h"
#include "MainWindow.h"
#include "MechanicsController.h"
#include "PythonSession.h"
#include "SimulationAnimator.h"
#include "VisualizationWorkspace.h"

#include <QElapsedTimer>
#include <QMessageBox>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

#include <cmath>
#include <functional>
#include <set>

using namespace resonant;
using namespace resonant::demo;
namespace vis = resonant::visualization;
using json = nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;

bool waitUntil(const std::function<bool()>& condition, int ms = 120000)
{
    QElapsedTimer t;
    t.start();
    while (!condition()) {
        if (t.elapsed() > ms)
            return false;
        QTest::qWait(10);
    }
    return true;
}

json step(const std::string& id, const std::string& action, json params)
{
    return {{"id", id}, {"action", action}, {"params", std::move(params)}};
}

double phaseGap(double a, double b)
{
    double d = std::fmod(a - b, 2.0 * kPi);
    if (d < 0.0)
        d += 2.0 * kPi;
    return std::min(d, 2.0 * kPi - d);
}

std::size_t atOrBefore(const std::vector<double>& times, double t)
{
    std::size_t f = 0;
    for (std::size_t i = 0; i < times.size(); ++i)
        if (times[i] <= t)
            f = i;
    return f;
}

void synthetic(vis::Metadata& m)
{
    m.sourceSolver = "test.synthetic";
    m.sourceResult = "synthetic series on the structure's snapshot times";
    m.spacing = 0.5;
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Synthetic;
    m.declareUnknown("uncertainty", "synthetic test data");
    m.time = {vis::TimeKind::Series, 0.0, "", "", "simulated time from the start of the run (synthetic)", ""};
}

// p(x, t) = (1 + x) sin(2 pi 50 t) on a 3 x 3 grid at the given times.
std::shared_ptr<const vis::FieldDataset> fieldSeries(const std::vector<double>& times)
{
    auto d = std::make_shared<vis::FieldDataset>();
    d->id = d->name = "synthetic field";
    synthetic(d->metadata);
    d->metadata.quantity = {"acoustic_pressure", "acoustic pressure", "Pa"};
    vis::StructuredGrid g;
    g.axisU = Vec3(1, 0, 0);
    g.axisV = Vec3(0, 1, 0);
    g.nu = g.nv = 3;
    d->geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(g));
    for (double t : times) {
        std::vector<double> v;
        for (std::size_t i = 0; i < 9; ++i)
            v.push_back((1.0 + d->geometry->position(i).x()) * std::sin(2.0 * kPi * 50.0 * t));
        d->frames.push_back({t, {vis::ValueView::own(v)}});
    }
    return d;
}

// Four tracers drifting along x by t metres per second.
std::shared_ptr<const vis::ParticleDataset> tracers(const std::vector<double>& times)
{
    auto d = std::make_shared<vis::ParticleDataset>();
    d->id = d->name = "synthetic tracers";
    synthetic(d->metadata);
    d->metadata.quantity = {"position", "tracer position", "m"};
    d->metadata.interpolation = vis::Interpolation::None;
    d->simulated = false;
    d->representation = "tracer";
    d->tracedField = "synthetic field";
    for (double t : times) {
        vis::ParticleFrame f;
        f.time = t;
        f.count = 4;
        f.position = {vis::ValueView::own(std::vector<double>{t, 0.5 + t, t, 0.5 + t}), vis::ValueView::own(std::vector<double>{0.0, 0.0, 1.0, 1.0}),
                      vis::ValueView::own(std::vector<double>(4, 0.0))};
        d->frames.push_back(f);
    }
    return d;
}

class ScientificAnimationTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1000, 700);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        demos().setOutputDirectory(out_.path());
        demos().setUserBookmarkFile(out_.filePath(QStringLiteral("camera-bookmarks.json")));
        demos().simulationAnimator().setTimeScale(1.0);  // at the written tempo
    }
    void TearDown() override
    {
        if (!window_)
            return;
        if (demos().isRunning())
            demos().stop();
        waitUntil([&] { return !demos().isRunning(); }, 30000);
        window_->pythonSession().stop();
        window_->close();
        window_.reset();
    }
    DemoController& demos() { return window_->demos(); }
    VisualizationWorkspace& workspace() { return window_->visualization(); }
    SimulationAnimator& animator() { return demos().simulationAnimator(); }
    QString run(const json& steps, double fps = 0.0)
    {
        demos().setFrameRate(fps);
        demos().setClock(fps > 0.0 ? RecordingClock::Frames : RecordingClock::Wall);
        auto s = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "animation"}, {"steps", steps}});
        EXPECT_TRUE(s.ok()) << s.message();
        QSignalSpy finished(&demos(), &DemoController::runFinished);
        if (!demos().start(s.value()))
            return QStringLiteral("not started");
        if (!waitUntil([&] { return finished.count() == 1; }, 600000))
            return QStringLiteral("timed out");
        return finished.front().at(0).toString();
    }
    const StepRun* stepRun(const std::string& id) const
    {
        for (const StepRun& s : window_->demos().lastRun().steps)
            if (s.id == id)
                return &s;
        return nullptr;
    }
    // What every view showed at a frame of a playback step (taken when the frame was saved).
    struct Seen {
        double clock = 0.0, scene = 0.0, phase = 0.0, cursor = 0.0, layerPhase = 0.0, acousticPhase = 0.0;
        int item = -1;
        bool ok = false, overlay = false;
    };
    QTemporaryDir out_;
    std::unique_ptr<MainWindow> window_;
};

}  // namespace

TEST_F(ScientificAnimationTest, ATransientPlaysTheStructureAFieldParticlesAndAGraphOnOneClock)
{
    ASSERT_EQ(run(json::array({step("open", "open-project", {{"path", "examples/mechanics/c-forced-resonance.resonant"}}),
                               step("transient", "run", {{"what", "mechanics.transient"}, {"structure", "ex-me-beam"}})})),
              QStringLiteral("completed"))
        << demos().lastRun().message;
    MechanicsController& mechanics = window_->mechanics();
    const int result = static_cast<int>(mechanics.results().size()) - 1;
    ASSERT_GE(result, 0);
    ASSERT_TRUE(mechanics.results()[static_cast<size_t>(result)]->transient);
    const std::vector<double> times = mechanics.results()[static_cast<size_t>(result)]->transient->snapshotTimes;
    ASSERT_GE(times.size(), 3u);
    // A field and a particle population on the structure's snapshot times (synthetic), shown with a layer each.
    workspace().registerField("test/field", fieldSeries(times));
    workspace().registerParticles("test/tracers", tracers(times));
    vis::Layer field;
    field.id = "field";
    field.dataset = "test/field";
    ASSERT_TRUE(workspace().addLayer(field));
    vis::Layer particles;
    particles.id = "tracers";
    particles.dataset = "test/tracers";
    particles.technique = vis::Technique::Particles;
    ASSERT_TRUE(workspace().addLayer(particles));
    mechanics.setAnimating(true);  // its own clock: stopped by the playback

    const double fps = 10.0, seconds = 2.0;
    std::vector<Seen> seen;
    {
        QObject::connect(&demos(), &DemoController::frameCaptured, window_.get(), [&](int, double) {
            if (demos().isRunning() && demos().currentStep() >= 0 && demos().currentStep() < demos().stepCount() &&
                demos().sequence().steps[static_cast<size_t>(demos().currentStep())].id == "play" && animator().active()) {
                Seen s;
                s.clock = animator().reading().time;
                s.scene = workspace().time();
                s.item = mechanics.displayedItem();
                s.cursor = animator().graphCursor() ? animator().graphCursor()->first : -1.0;
                s.ok = animator().lastSample().ok();
                s.overlay = animator().overlayShown();
                seen.push_back(s);
            }
        });
        const QString status = run(json::array({step("play", "playback", {{"kind", "transient"}, {"result", result}, {"seconds", seconds},
                                                                           {"graph", {{"dataset", "test/field"}, {"point", {1.0, 0.5, 0.0}}}}})}),
                                   fps);
        ASSERT_EQ(status, QStringLiteral("completed")) << demos().lastRun().message;
    }
    const double span = times.back() - times.front(), rate = span / seconds;
    // Every frame of the step: the workspace's scene time, the structure's snapshot and the graph's cursor are the clock's.
    ASSERT_GE(seen.size(), 15u);
    for (std::size_t k = 0; k < seen.size(); ++k) {
        const Seen& s = seen[k];
        EXPECT_TRUE(s.ok) << "frame " << k;
        EXPECT_TRUE(s.overlay) << "frame " << k;
        EXPECT_DOUBLE_EQ(s.scene, s.clock) << "frame " << k;
        EXPECT_DOUBLE_EQ(s.cursor, s.clock) << "frame " << k;
        EXPECT_EQ(s.item, static_cast<int>(atOrBefore(times, s.clock))) << "frame " << k;
        if (k > 0) {
            EXPECT_NEAR(s.clock - seen[k - 1].clock, rate / fps, 1e-12 * std::max(1.0, span)) << "frame " << k;  // one frame of playback
        }
    }
    // It ended at the last snapshot, with every sample agreeing, and recorded what it played and stopped.
    const json record = stepRun("play")->result;
    EXPECT_EQ(record["plan"]["kind"], "transient");
    EXPECT_DOUBLE_EQ(record["plan"]["from"].get<double>(), times.front());
    EXPECT_DOUBLE_EQ(record["plan"]["to"].get<double>(), times.back());
    EXPECT_NE(record["plan"]["statement"].get<std::string>().find("transient simulation"), std::string::npos);
    EXPECT_TRUE(record["ok"].get<bool>());
    EXPECT_EQ(mechanics.displayedItem(), static_cast<int>(times.size()) - 1);
    EXPECT_FALSE(mechanics.isAnimating());
    EXPECT_EQ(record["stopped"], json::array({"the mechanics view's own animation"}));
    bool magnified = false;
    for (const json& p : record["participants"])
        magnified = magnified || (p["id"] == "structure" && p["magnification"].get<double>() > 0.0);
    EXPECT_TRUE(magnified);  // one magnification for the whole transient
    const json last = record["samples"].back();
    EXPECT_TRUE(last["ok"].get<bool>());
    EXPECT_DOUBLE_EQ(last["clock"]["time"].get<double>(), times.back());
    std::set<std::string> ids;
    for (const json& p : last["participants"])
        ids.insert(p["id"].get<std::string>());
    for (const char* id : {"layer:field", "layer:tracers", "structure", "graph:test/field"})
        EXPECT_TRUE(ids.count(id)) << id << " in " << last.dump();
    EXPECT_FALSE(animator().overlayShown());  // the run took its statement and graph with it
}

TEST_F(ScientificAnimationTest, AHarmonicFieldIsAnimatedByItsPhaseAndModesOneAfterTheOther)
{
    ASSERT_EQ(run(json::array({step("open", "open-project", {{"path", "examples/acoustics/b-linear-array.resonant"}}),
                               step("field", "run", {{"what", "acoustics.field"}, {"region", "ex-b-region"}}),
                               step("import", "layers", {{"op", "import"}}),
                               step("add", "layers", {{"op", "add"}, {"layer", {{"id", "p"}, {"name", "p"}, {"technique", "color-map"},
                                                                                {"dataset", "acoustics/pressure"}, {"quantity", {{"derivation", "instantaneous"}}}}}})})),
              QStringLiteral("completed"))
        << demos().lastRun().message;
    const auto pressure = workspace().registry().field("acoustics/pressure");
    ASSERT_TRUE(pressure);
    const double f = window_->acoustics().displayedResult()->frequencyHz;
    // A point of the field where it is not zero: the reference and the graph read it.
    std::size_t at = 0;
    double largest = 0.0;
    for (std::size_t t = 0; t < pressure->tupleCount(); ++t)
        if (pressure->valid(t) && std::abs(pressure->value(0, t)) > largest) {
            largest = std::abs(pressure->value(0, t));
            at = t;
        }
    const Vec3 point = pressure->geometry->position(at);
    const std::complex<double> x = pressure->value(0, at);
    const json where = {point.x(), point.y(), point.z()};

    std::vector<Seen> seen;
    QObject::connect(&demos(), &DemoController::frameCaptured, window_.get(), [&](int, double) {
        if (demos().isRunning() && demos().currentStep() >= 0 && demos().currentStep() < demos().stepCount() &&
            demos().sequence().steps[static_cast<size_t>(demos().currentStep())].id == "phase" && animator().active()) {
            Seen s;
            s.phase = animator().reading().applied;
            s.layerPhase = workspace().stack().find("p")->quantity.phase;
            s.acousticPhase = window_->acoustics().display().animationPhase;
            s.cursor = animator().graphCursor() ? animator().graphCursor()->first : -1.0;
            s.ok = animator().lastSample().ok();
            seen.push_back(s);
        }
    });
    ASSERT_EQ(run(json::array({step("phase", "playback", {{"kind", "harmonic"}, {"cycles", 1}, {"cyclesPerSecond", 1.0}, {"amplitudeScale", 2.0},
                                                          {"phaseReference", {{"point", where}}},
                                                          {"graph", {{"dataset", "acoustics/pressure"}, {"point", where}}}})}),
                  10.0),
              QStringLiteral("completed"))
        << demos().lastRun().message;
    ASSERT_GE(seen.size(), 8u);
    for (std::size_t k = 0; k < seen.size(); ++k) {
        EXPECT_TRUE(seen[k].ok) << "frame " << k;
        EXPECT_LT(phaseGap(seen[k].layerPhase, seen[k].phase), 1e-9) << "frame " << k;
        EXPECT_LT(phaseGap(seen[k].acousticPhase, seen[k].phase), 1e-9) << "frame " << k;
        EXPECT_NEAR(seen[k].cursor, seen[k].phase * 180.0 / kPi, 1e-9) << "frame " << k;
        if (k > 0) {
            EXPECT_LT(std::abs(phaseGap(seen[k].phase, seen[k - 1].phase) - 2.0 * kPi / 10.0), 1e-9) << "frame " << k;  // a tenth of a period per frame
        }
    }
    const json record = stepRun("phase")->result;
    EXPECT_DOUBLE_EQ(record["plan"]["frequency"].get<double>(), f);
    EXPECT_NE(record["plan"]["statement"].get<std::string>().find("not a transient simulation"), std::string::npos);
    EXPECT_NE(record["plan"]["phaseReference"].get<std::string>().find("peaks at omega t = 0"), std::string::npos);
    // After one whole period omega t is back at 0: the reference point is at its peak, |X|.
    ASSERT_TRUE(animator().graphCursor());
    EXPECT_NEAR(animator().reading().phase, 0.0, 1e-9);
    EXPECT_NEAR(animator().graphCursor()->second, std::abs(x), 1e-9 * std::abs(x));
    // One colour range over the period: +-|X|max / 2.
    double top = 0.0;
    for (std::size_t t = 0; t < pressure->tupleCount(); ++t)
        if (pressure->valid(t))
            top = std::max(top, std::abs(pressure->value(0, t)));
    const vis::Layer* shown = workspace().stack().find("p");
    EXPECT_FALSE(shown->scale.automaticRange);
    EXPECT_DOUBLE_EQ(shown->scale.maximum, top / 2.0);
    EXPECT_DOUBLE_EQ(shown->scale.minimum, -top / 2.0);
    // Another frequency than the field's is refused, and nothing moves.
    EXPECT_EQ(run(json::array({step("other", "playback", {{"kind", "harmonic"}, {"frequency", f * 1.5}})})), QStringLiteral("failed"));
    EXPECT_NE(stepRun("other")->message.find("the animation is at"), std::string::npos) << stepRun("other")->message;
    // A transient animation has nothing to play here: the field is a steady-state solution.
    EXPECT_EQ(run(json::array({step("t", "playback", {{"kind", "transient"}, {"seconds", 1}})})), QStringLiteral("failed"));
    EXPECT_NE(stepRun("t")->message.find("nothing to play in simulated time"), std::string::npos) << stepRun("t")->message;

    // Modes one after the other at their natural frequencies, the reference shape outlined. (The steady-state
    // field's layer would be refused by a modal animation: it is not a mode shape.)
    workspace().clearLayers();
    ASSERT_EQ(run(json::array({step("open", "open-project", {{"path", "examples/mechanics/a-vibrating-beam.resonant"}}),
                               step("modal", "run", {{"what", "mechanics.modal"}, {"structure", "ex-me-beam"}})})),
              QStringLiteral("completed"))
        << demos().lastRun().message;
    MechanicsController& mechanics = window_->mechanics();
    const int result = static_cast<int>(mechanics.results().size()) - 1;
    ASSERT_TRUE(mechanics.results()[static_cast<size_t>(result)]->modal);
    const auto& modes = mechanics.results()[static_cast<size_t>(result)]->modal->modes;
    ASSERT_GE(modes.size(), 2u);
    std::vector<std::pair<int, double>> shownModes;  // the item and phase at each frame
    std::vector<double> clockPhases;
    QObject::connect(&demos(), &DemoController::frameCaptured, window_.get(), [&](int, double) {
        if (demos().isRunning() && demos().currentStep() >= 0 && demos().currentStep() < demos().stepCount() &&
            demos().sequence().steps[static_cast<size_t>(demos().currentStep())].id == "modes" && animator().active()) {
            shownModes.emplace_back(mechanics.displayedItem(), mechanics.phase());
            clockPhases.push_back(animator().reading().applied);
            EXPECT_TRUE(animator().lastSample().ok());
        }
    });
    ASSERT_EQ(run(json::array({step("modes", "playback", {{"kind", "modal"}, {"result", result}, {"modes", {1, 2}}, {"cycles", 1}, {"cyclesPerSecond", 2.0}})}),
                  10.0),
              QStringLiteral("completed"))
        << demos().lastRun().message;
    ASSERT_GE(shownModes.size(), 8u);
    bool first = false, second = false;
    for (std::size_t k = 0; k < shownModes.size(); ++k) {
        EXPECT_LT(phaseGap(shownModes[k].second, clockPhases[k]), 1e-9) << "frame " << k;
        first = first || shownModes[k].first == 0;
        second = second || shownModes[k].first == 1;
    }
    EXPECT_TRUE(first);
    EXPECT_TRUE(second);
    const json plan = stepRun("modes")->result["plan"];
    ASSERT_EQ(plan["modes"].size(), 2u);
    EXPECT_DOUBLE_EQ(plan["modes"][0]["frequency"].get<double>(), modes[0].frequencyHz);
    EXPECT_DOUBLE_EQ(plan["modes"][1]["frequency"].get<double>(), modes[1].frequencyHz);
    EXPECT_NE(plan["statement"].get<std::string>().find("arbitrary"), std::string::npos);
    EXPECT_EQ(stepRun("modes")->result["participants"][0]["referenceGeometry"], "the undeformed shape is outlined");
    // A mode the result does not have is refused with the count it has.
    EXPECT_EQ(run(json::array({step("none", "playback", {{"kind", "modal"}, {"result", result}, {"mode", 99}})})), QStringLiteral("failed"));
    EXPECT_NE(stepRun("none")->message.find("modes, not 99"), std::string::npos) << stepRun("none")->message;
}
