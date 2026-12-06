// The cinematic camera in the running application (RES-DEMO-024, REQ-CHAT-20261128-036,
// ADR-000305): a camera shot is a step of its own that plays frame by frame on the recording's
// frame clock and ends where it was planned; the viewport's camera at each frame is the shot's
// camera at that frame's time; a focus on the field's peak finds the peak of the field the viewport
// shows; an unsafe shot fails its step and never moves the camera; Demo Studio moves the viewport to
// a bookmark and saves the user's own views. No expectation depends on how fast the machine is: the
// frame clock counts frames, and wall-clock runs are checked only where they end.
#include "CameraDirector.h"
#include "DemoController.h"
#include "DemoStudioPanel.h"
#include "MainWindow.h"
#include "PythonSession.h"
#include "ViewportWidget.h"
#include "render/Camera.h"
#include "render/CameraPath.h"
#include "render/ScalarMeshLayer.h"

#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>

#include <cmath>
#include <complex>
#include <functional>
#include <limits>
#include <map>

using namespace resonant;
using namespace resonant::demo;
using json = nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;
const char* kBeam = "examples/mechanics/a-vibrating-beam.resonant";
const char* kArray = "examples/acoustics/c-focused-planar-array.resonant";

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

json readJson(const QString& file)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return json::parse(f.readAll().toStdString(), nullptr, false);
}

class DemoCameraTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        window_ = std::make_unique<MainWindow>();
        window_->unsavedChangesPrompt = [] { return QMessageBox::Discard; };
        window_->resize(1000, 700);
        window_->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window_.get()));
        demos().setOutputDirectory(out_.path());
        demos().setUserBookmarkFile(bookmarks_.filePath(QStringLiteral("camera-bookmarks.json")));
        // Shots at their written tempo (other tests of this process may speed the demonstrations up).
        demos().cameraDirector().setTimeScale(1.0);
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
    DemoSequence sequenceOf(const json& steps)
    {
        auto s = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "camera"}, {"name", "Camera"}, {"steps", steps}});
        EXPECT_TRUE(s.ok()) << s.message();
        return s.take();
    }
    QString run(const json& steps)
    {
        QSignalSpy finished(&demos(), &DemoController::runFinished);
        if (!demos().start(sequenceOf(steps)))
            return QStringLiteral("not started");
        if (!waitUntil([&] { return finished.count() == 1; }, 240000))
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
    QTemporaryDir out_, bookmarks_;
    std::unique_ptr<MainWindow> window_;
};

}  // namespace

// On the frame clock an orbit is in exactly its seconds' worth of frames, and every frame shows the
// shot's camera at that frame's time: the same eye distance, the yaw advanced by the eased fraction.
TEST_F(DemoCameraTest, AShotPlaysFrameByFrameOnTheFrameClockAndEndsWhereItWasPlanned)
{
    const double fps = 10.0, seconds = 2.0, sweep = 90.0;
    demos().setFrameRate(fps);
    demos().setClock(RecordingClock::Frames);
    const QString status = run({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kBeam}}}},
                                {{"id", "stage"}, {"action", "workspace"}, {"params", {{"panel", "viewport"}, {"only", true}, {"docks", json::array()}}}},
                                {{"id", "overview"}, {"action", "camera"}, {"params", {{"bookmark", "overview"}, {"transition", "cut"}}}},
                                {{"id", "orbit"}, {"action", "camera"}, {"params", {{"op", "orbit"}, {"around", "Aluminium cantilever"}, {"degrees", sweep}, {"seconds", seconds}}}},
                                {{"id", "tip"}, {"action", "camera"}, {"params", {{"op", "dolly"}, {"factor", 1.5}, {"seconds", 1.0}, {"easing", "ease-in-out"}}}}});
    ASSERT_EQ(status, QStringLiteral("completed")) << demos().lastRun().message;
    const StepRun* orbit = stepRun("orbit");
    ASSERT_NE(orbit, nullptr);
    EXPECT_TRUE(orbit->result["safety"]["ok"].get<bool>()) << orbit->result.dump();
    EXPECT_EQ(orbit->result["shot"]["op"], "orbit");
    EXPECT_EQ(orbit->result["safety"]["samples"].get<int>(), 121);  // 60 a second
    EXPECT_NE(std::find(orbit->operations.begin(), orbit->operations.end(), "camera"), orbit->operations.end());

    const json frames = readJson(QFileInfo(demos().manifestPath()).absolutePath() + QStringLiteral("/frames/frames.json"))["frames"];
    std::map<std::string, std::vector<json>> ofStep;
    for (const json& f : frames) {
        ofStep[f["step"].get<std::string>()].push_back(f);
        // Every frame records its camera, and every number of it is finite (REQ-CHAT-20261204-001).
        ASSERT_TRUE(f.contains("camera")) << f.dump();
        for (const char* key : {"yaw", "pitch", "distance", "fov"})
            EXPECT_TRUE(f["camera"][key].is_number() && std::isfinite(f["camera"][key].get<double>())) << key << ": " << f.dump();
        for (const json& x : f["camera"]["target"])
            EXPECT_TRUE(x.is_number() && std::isfinite(x.get<double>())) << f.dump();
    }
    // The cut is in one frame; the orbit in its two seconds at ten frames a second.
    ASSERT_EQ(ofStep["overview"].size(), 1u);
    const std::vector<json>& turn = ofStep["orbit"];
    // Its two seconds at ten frames a second (and at most the frame the step's end is shown in).
    ASSERT_GE(turn.size(), static_cast<size_t>(seconds * fps)) << "frames of the orbit";
    ASSERT_LE(turn.size(), static_cast<size_t>(seconds * fps) + 1) << "frames of the orbit";
    const json& before = ofStep["overview"].back()["camera"];
    const double yaw0 = before["yaw"].get<double>();
    const json centre = orbit->result["shot"]["subject"]["centre"];
    const Vec3 c(centre[0].get<double>(), centre[1].get<double>(), centre[2].get<double>());
    // The eye of a recorded camera. The lambda returns a Vec3, not Eigen's expression of the sum: an
    // expression returned from it (`auto`) would refer to its two vectors after they are gone, and
    // read whatever is on the stack by then - NaN in an optimized build (REQ-CHAT-20261204-001).
    const auto eyeOf = [](const json& cam) -> Vec3 {
        const double y = cam["yaw"].get<double>() * kPi / 180.0, p = cam["pitch"].get<double>() * kPi / 180.0, d = cam["distance"].get<double>();
        return Vec3(cam["target"][0].get<double>(), cam["target"][1].get<double>(), cam["target"][2].get<double>()) +
               d * Vec3(std::cos(p) * std::cos(y), std::cos(p) * std::sin(y), std::sin(p));
    };
    const double radius = (eyeOf(before) - c).norm();
    for (size_t n = 0; n < turn.size(); ++n) {
        // Frame n of the step shows the shot (n + 1) / fps seconds in: the first frame after one frame's time.
        const double s = std::min(1.0, (static_cast<double>(n) + 1.0) / (seconds * fps));
        const double eased = s * s * s * (s * (6.0 * s - 15.0) + 10.0);
        const Vec3 eye = eyeOf(turn[n]["camera"]);
        EXPECT_NEAR((eye - c).norm(), radius, 1e-6 * radius) << "frame " << n << ": the eye stays on its circle";
        const Vec3 d0 = eyeOf(before) - c, d = eye - c;
        double turned = std::atan2(d0.x() * d.y() - d0.y() * d.x(), d0.x() * d.x() + d0.y() * d.y()) * 180.0 / kPi;
        EXPECT_NEAR(turned, sweep * eased, 1e-6) << "frame " << n;
    }
    // It ends where it was planned, and the run's keyframes hold that camera with its field of view.
    const json end = orbit->result["shot"]["end"];
    const json last = turn[static_cast<size_t>(seconds * fps) - 1]["camera"];
    EXPECT_NEAR(last["distance"].get<double>(), end["distance"].get<double>(), 1e-9);
    EXPECT_NEAR(std::remainder(last["yaw"].get<double>() - end["yaw"].get<double>(), 360.0), 0.0, 1e-9);
    EXPECT_NEAR(last["fov"].get<double>(), 45.0, 1e-9);
    EXPECT_NEAR(std::remainder(last["yaw"].get<double>() - (yaw0 + sweep), 360.0), 0.0, 1.0) << "about the beam, not the old target";
    const json manifest = readJson(demos().manifestPath());
    bool keyed = false;
    for (const json& k : manifest["reproduction"]["camera"])
        keyed = keyed || (k["step"] == "orbit" && k["camera"].contains("fov"));
    EXPECT_TRUE(keyed) << manifest["reproduction"]["camera"].dump();
    // The dolly: one second, closer by half again, the direction kept.
    EXPECT_GE(ofStep["tip"].size(), static_cast<size_t>(fps));
    EXPECT_LE(ofStep["tip"].size(), static_cast<size_t>(fps) + 1);
    EXPECT_NEAR(ofStep["tip"].back()["camera"]["distance"].get<double>(), last["distance"].get<double>() / 1.5, 1e-9);
    // The animations follow their own timers again: so does the camera.
    EXPECT_FALSE(demos().cameraDirector().frameLocked());
}

// A camera that is not a number (a NaN or an infinity in any of its numbers) is never applied, never
// played and never recorded (REQ-CHAT-20261204-001): the viewport keeps the camera it had, a shot from
// such a camera is refused, and a recording's frames carry no pose for it but say so.
TEST_F(DemoCameraTest, ACameraThatIsNotANumberIsNeverAppliedPlayedOrRecorded)
{
    ASSERT_EQ(run({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kBeam}}}}}), QStringLiteral("completed"));
    render::Camera& camera = window_->viewport().camera();
    const CameraState good = CameraDirector::stateOf(camera);
    ASSERT_TRUE(good.finite());
    const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
    // Not applied, whichever of its numbers is not finite.
    for (int field = 0; field < 6; ++field) {
        CameraState bad = good;
        if (field == 0)
            bad.target.y() = nan;
        else if (field == 1)
            bad.distance = nan;
        else if (field == 2)
            bad.yaw = inf;
        else if (field == 3)
            bad.pitch = nan;
        else if (field == 4)
            bad.fov = nan;
        else
            bad.nearClip = nan;
        EXPECT_FALSE(bad.finite()) << field;
        EXPECT_FALSE(CameraDirector::apply(bad, camera)) << field;
        EXPECT_EQ(CameraDirector::stateOf(camera).eye(), good.eye()) << field;
        EXPECT_EQ(CameraDirector::stateOf(camera).fov, good.fov) << field;
    }
    // Nor through a presentation controller's pose (render::CameraPose, the eases of the Living Wave
    // Engine, the bell, the pendulum and the visualization workspace).
    render::CameraPose pose = render::CameraPose::of(camera);
    ASSERT_TRUE(pose.finite());
    pose.yaw = nan;
    EXPECT_FALSE(pose.finite());
    EXPECT_FALSE(pose.applyTo(camera));
    EXPECT_EQ(CameraDirector::stateOf(camera).eye(), good.eye());
    // Not played: a shot that was never checked and gives no number leaves the viewport's camera as it was
    // (checkShot refuses it, so no step ever plays it; the director refuses it too).
    CameraState lost = good;
    lost.distance = nan;
    CameraShot shot;
    shot.op = "move";
    shot.seconds = 1.0;
    shot.initial = good;
    shot.safety.mode = SafetyMode::Off;
    shot.segments.push_back({0.0, 1.0, Easing::Linear, Transition::Blend, good, lost, nullptr});
    const CameraSafetyReport report = checkShot(shot);
    EXPECT_FALSE(report.ok);
    ASSERT_FALSE(report.violations.empty());
    EXPECT_NE(report.violations.front().find("not a number"), std::string::npos) << report.violations.front();
    CameraDirector& director = demos().cameraDirector();
    director.setFrameLocked(true);  // moved only by advance()
    director.play(shot);
    for (int k = 0; k < 20 && director.active(); ++k)
        director.advance(0.1);
    director.setFrameLocked(false);
    EXPECT_FALSE(director.active());
    EXPECT_GT(director.refusedCameras(), 0);
    EXPECT_TRUE(CameraDirector::stateOf(camera).finite());
    EXPECT_EQ(CameraDirector::stateOf(camera).eye(), good.eye());

    // Not recorded: a recording made while the viewport's camera is not a number (another view's own
    // controller could leave it so) records no pose for those frames and says so; a shot from that
    // camera is refused with the reason, and the camera is left as it was.
    camera.distance = nan;
    demos().setFrameRate(10.0);
    demos().setClock(RecordingClock::Frames);
    EXPECT_EQ(run({{{"id", "spin"}, {"action", "camera"}, {"params", {{"op", "orbit"}, {"degrees", 30.0}, {"seconds", 1.0}}}}}), QStringLiteral("failed"));
    const StepRun* spin = stepRun("spin");
    ASSERT_NE(spin, nullptr);
    EXPECT_EQ(spin->outcome, StepOutcome::Failed);
    EXPECT_NE(spin->message.find("not a number"), std::string::npos) << spin->message;
    EXPECT_TRUE(std::isnan(camera.distance)) << "the refused shot moved nothing";
    const json frames = readJson(QFileInfo(demos().manifestPath()).absolutePath() + QStringLiteral("/frames/frames.json"))["frames"];
    ASSERT_FALSE(frames.empty());
    for (const json& f : frames)
        EXPECT_FALSE(f.contains("camera")) << f.dump();
    bool said = false;
    for (const QString& e : demos().recordingStatus().errors)
        said = said || e.contains(QStringLiteral("the camera is not a number"));
    EXPECT_TRUE(said) << demos().recordingStatus().errors.join(QStringLiteral("; ")).toStdString();
    const json reproduction = readJson(demos().manifestPath()).value("reproduction", json::object());
    const json keyed = reproduction.value("camera", json::array());
    for (const json& k : keyed)
        EXPECT_TRUE(k["camera"]["distance"].is_number()) << k.dump();
    // A cut to a bookmark gives it a camera again.
    EXPECT_EQ(run({{{"id", "back"}, {"action", "camera"}, {"params", {{"bookmark", "overview"}, {"transition", "cut"}}}}}), QStringLiteral("completed"))
        << demos().lastRun().message;
    EXPECT_TRUE(CameraDirector::stateOf(camera).finite());
}

// A focus on the field's peak finds the maximum of the field the viewport shows, and the wall-clock
// shot ends there (checked where it ends, not how fast it got there).
TEST_F(DemoCameraTest, AFocusOnTheFieldsPeakFindsTheFieldTheViewportShows)
{
    const QString status = run({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kArray}}}},
                                {{"id", "field"}, {"action", "run"}, {"params", {{"what", "acoustics.field"}, {"region", "ex-c-region"}}}},
                                {{"id", "peak"}, {"action", "camera"}, {"params", {{"feature", "peak"}, {"seconds", 2.0}}}}});
    ASSERT_EQ(status, QStringLiteral("completed")) << demos().lastRun().message;
    // The peak, found here independently from the grid the viewport shows (read at every sample, or at the
    // stride that keeps a large grid to about 200 000 samples, as the camera reads it).
    const render::ComplexFieldGrid& grid = window_->viewport().shownField();
    ASSERT_FALSE(grid.empty());
    double best = -1.0;
    Vec3 peak = Vec3::Zero();
    const int nw = std::max(grid.nw, 1);
    const int stride = static_cast<int>(std::max(1.0, std::ceil(std::cbrt(static_cast<double>(grid.nu) * grid.nv * nw / 200000.0))));
    for (int k = 0; k < nw; k += stride)
        for (int j = 0; j < grid.nv; j += stride)
            for (int i = 0; i < grid.nu; i += stride) {
                const double m = std::abs(grid.samples[static_cast<size_t>(i) + static_cast<size_t>(grid.nu) * (static_cast<size_t>(j) + static_cast<size_t>(grid.nv) * static_cast<size_t>(k))]);
                if (m > best) {
                    best = m;
                    peak = grid.origin + (grid.nu > 1 ? double(i) / (grid.nu - 1) : 0.0) * grid.axisU + (grid.nv > 1 ? double(j) / (grid.nv - 1) : 0.0) * grid.axisV +
                           (nw > 1 ? double(k) / (nw - 1) : 0.0) * grid.axisW;
                }
            }
    ASSERT_GT(best, 0.0);
    const render::Camera& camera = window_->viewport().camera();
    EXPECT_LT((camera.target - peak).norm(), 1e-9) << camera.target.transpose() << " vs " << peak.transpose();
    const StepRun* step = stepRun("peak");
    ASSERT_NE(step, nullptr);
    EXPECT_EQ(step->result["shot"]["subject"]["name"], "the field's peak");
    EXPECT_TRUE(step->result["safety"]["ok"].get<bool>()) << step->result["safety"].dump();
}

// A shot that is not safe never plays: its step fails with the reason and the camera stays.
TEST_F(DemoCameraTest, AnUnsafeShotFailsItsStepAndLeavesTheCameraWhereItWas)
{
    ASSERT_EQ(run({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kBeam}}}},
                   {{"id", "frame"}, {"action", "camera"}, {"params", {{"preset", "frame-all"}}}}}),
              QStringLiteral("completed"));
    const CameraState before = CameraDirector::stateOf(window_->viewport().camera());
    const QString status = run({{{"id", "away"}, {"action", "camera"},
                                 {"params", {{"op", "pan"}, {"by", {3.0, 0.0}}, {"seconds", 20.0}, {"safety", {{"subject", "Aluminium cantilever"}}}}}}});
    EXPECT_EQ(status, QStringLiteral("failed"));
    const StepRun* away = stepRun("away");
    ASSERT_NE(away, nullptr);
    EXPECT_EQ(away->outcome, StepOutcome::Failed);
    EXPECT_NE(away->message.find("not safe"), std::string::npos) << away->message;
    EXPECT_NE(away->message.find("loses Aluminium cantilever"), std::string::npos) << away->message;
    EXPECT_FALSE(away->result["safety"]["ok"].get<bool>());
    const CameraState after = CameraDirector::stateOf(window_->viewport().camera());
    EXPECT_EQ(after.eye(), before.eye());
    EXPECT_EQ(after.target, before.target);
    // An orbit without its time is refused before the run starts.
    DemoSequence broken;
    broken.id = "broken";
    DemoStep spin;
    spin.id = "spin";
    spin.action = "camera";
    spin.params = {{"op", "orbit"}};
    broken.steps.push_back(spin);
    EXPECT_FALSE(demos().start(broken));
    EXPECT_FALSE(demos().isRunning());
}

// Demo Studio: the bookmarks offered, the viewport moved to one, the user's own view saved and kept.
TEST_F(DemoCameraTest, DemoStudioMovesToBookmarksAndSavesTheUsersOwnViews)
{
    DemoStudioPanel& panel = window_->demoStudioPanel();
    for (const std::string& id : standardBookmarks())
        EXPECT_TRUE(panel.bookmarkIds().contains(QString::fromStdString(id))) << id;
    ASSERT_EQ(run({{{"id", "open"}, {"action", "open-project"}, {"params", {{"path", kBeam}}}}}), QStringLiteral("completed"));
    // Front: eased over two seconds, ending looking along +Y, level, at the scene's centre.
    QSignalSpy moved(&demos().cameraDirector(), &CameraDirector::finished);
    ASSERT_TRUE(panel.goToBookmark(QStringLiteral("front")));
    EXPECT_TRUE(demos().cameraDirector().active()) << "a move, not a jump";
    ASSERT_TRUE(waitUntil([&] { return moved.count() == 1; }, 30000));
    const render::Camera& camera = window_->viewport().camera();
    EXPECT_NEAR(camera.yaw, -kPi / 2.0, 1e-9);
    EXPECT_NEAR(camera.pitch, 0.0, 1e-9);
    EXPECT_LT((camera.target - window_->viewport().sceneBounds().center()).norm(), 1e-9);
    // A close-up needs a selection: refused with the reason, nothing moves.
    EXPECT_FALSE(panel.goToBookmark(QStringLiteral("close-up")));
    EXPECT_NE(panel.statusText().indexOf(QStringLiteral("nothing is selected")), -1) << panel.statusText().toStdString();
    // The user's own view: saved under a name, offered, written to the user's file, and kept by a new session.
    window_->viewport().camera().yaw = 0.3;
    window_->viewport().camera().verticalFov = 0.6;
    ASSERT_TRUE(panel.saveBookmark(QStringLiteral("My Beam View")));
    EXPECT_TRUE(panel.bookmarkIds().contains(QStringLiteral("my-beam-view")));
    const json saved = readJson(demos().userBookmarkFile());
    ASSERT_EQ(saved["format"], kCameraBookmarksFormat);
    ASSERT_EQ(saved["bookmarks"].size(), 1u);
    EXPECT_NEAR(saved["bookmarks"][0]["camera"]["yaw"].get<double>(), 0.3 * 180.0 / kPi, 1e-9);
    const QString file = demos().userBookmarkFile();
    TearDown();
    SetUp();
    demos().setUserBookmarkFile(file);
    const CameraBookmark* mine = findBookmark(demos().cameraBookmarks(), "my-beam-view");
    ASSERT_NE(mine, nullptr);
    EXPECT_EQ(mine->origin, "user");
    EXPECT_NEAR(mine->state->fov, 0.6, 1e-12);
    // At once (a cut) to the saved view.
    QString error;
    ASSERT_TRUE(demos().goToBookmark(QStringLiteral("my-beam-view"), 0.0, &error)) << error.toStdString();
    EXPECT_NEAR(window_->viewport().camera().yaw, 0.3, 1e-12);
    EXPECT_NEAR(window_->viewport().camera().verticalFov, 0.6, 1e-12);
}

// Demonstration E frames its dipole's 3D pattern (REQ-AUTO-20261206-003): its camera framed the 0.15 m wire, and the
// pattern, drawn larger, filled the view as a wall. While its pattern is narrated ("And its radiation pattern, in three
// dimensions") and after the orbit ("The pattern is a doughnut") every vertex of the drawn pattern projects inside the
// view, and the doughnut is large enough to read (more than a third of the view across). The bundled sequence itself
// runs, up to each of those steps, in a window as wide as its video's (1920 px, the standard profile). The docked
// Electromagnetics panel makes the window taller than the video's 1080 px and the viewport narrower than the video's
// (about 0.54 against 0.88 wide for tall): the horizontal check is the stricter for it, and the vertical one the same.
TEST_F(DemoCameraTest, DemonstrationEShowsTheWholeOfItsDipolesPattern)
{
    window_->resize(1920, 1080);
    QTest::qWait(50);
    const json bundled = readJson(QString::fromUtf8(RESONANT_SOURCE_DIR) + QStringLiteral("/demos/sequences/demo-e-rf-antennas.json"));
    ASSERT_TRUE(bundled.contains("steps"));
    for (const char* last : {"pattern", "orbit-pattern"}) {
        json steps = json::array();
        for (const json& step : bundled["steps"]) {
            steps.push_back(step);
            if (step["id"] == last)
                break;
        }
        ASSERT_EQ(steps.back()["id"], last);
        ASSERT_EQ(run(steps), QStringLiteral("completed")) << demos().lastRun().message;
        ViewportWidget& view = window_->viewport();
        const render::ScalarMesh* pattern = view.scalarMesh();
        ASSERT_NE(pattern, nullptr) << last;
        ASSERT_FALSE(pattern->positions.empty());
        const double aspect = double(view.width()) / double(view.height());
        SCOPED_TRACE(::testing::Message() << last << ": the viewport is " << view.width() << " x " << view.height() << " in a window of " << window_->width() << " x " << window_->height());
        const Eigen::Matrix4d clip = view.camera().projectionMatrix(aspect) * view.camera().viewMatrix();
        double xMin = 1e9, xMax = -1e9, yMin = 1e9, yMax = -1e9;
        for (const Eigen::Vector3f& p : pattern->positions) {
            const Eigen::Vector4d c = clip * Eigen::Vector4d(p.x(), p.y(), p.z(), 1.0);
            ASSERT_GT(c.w(), 0.0) << last << ": a vertex of the pattern is behind the camera";
            xMin = std::min(xMin, c.x() / c.w());
            xMax = std::max(xMax, c.x() / c.w());
            yMin = std::min(yMin, c.y() / c.w());
            yMax = std::max(yMax, c.y() / c.w());
        }
        EXPECT_GE(xMin, -1.0) << last;
        EXPECT_LE(xMax, 1.0) << last;
        EXPECT_GE(yMin, -1.0) << last;
        EXPECT_LE(yMax, 1.0) << last;
        EXPECT_GT(std::max(xMax - xMin, yMax - yMin), 2.0 / 3.0) << last << ": the pattern is drawn too small to read";
    }
}
