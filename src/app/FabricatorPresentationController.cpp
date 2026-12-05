#include "FabricatorPresentationController.h"

#include "DocumentController.h"
#include "MatterFabricatorController.h"
#include "PresentationOverlay.h"
#include "ViewportWidget.h"
#include "VisualizationWorkspace.h"

#include "project/Project.h"
#include "project/ProjectSerializer.h"
#include "visualization/ColorMap.h"

#include <QFontMetrics>
#include <QPainter>

#include <algorithm>
#include <cmath>
#include <mutex>
#include <set>
#include <thread>
#include <tuple>

using nlohmann::json;
using resonant::Result;
using resonant::Status;
using resonant::Vec3;
namespace coupling = resonant::coupling;
namespace vis = resonant::visualization;
using presentation::Look;

namespace {

QString qs(const std::string& s)
{
    return QString::fromStdString(s);
}

std::string text(const json& j, const char* key)
{
    return j.contains(key) && j[key].is_string() ? j[key].get<std::string>() : std::string();
}

// A quantity's value as the panel writes it: an SI prefix for a unit that takes one, a plain number for a ratio, a
// whole number when it is one, a percentage when asked.
QString valueText(const json& q, bool percent)
{
    const double v = q.value("value", 0.0);
    std::string unit = q.value("unit", std::string());
    if (percent)
        return presentation::percent(v, 0);
    if (unit == "1" || unit.empty()) {
        if (std::abs(v - std::round(v)) < 1e-9 && std::abs(v) < 1e7)
            return QString::number(static_cast<long long>(std::llround(v)));
        return QString::number(v, 'g', 3);
    }
    if (unit.find('/') != std::string::npos || unit.find('^') != std::string::npos) {
        QString u = qs(unit);
        u.replace(QStringLiteral("^3"), QStringLiteral("³")).replace(QStringLiteral("^2"), QStringLiteral("²"));
        return QStringLiteral("%1 %2").arg(v, 0, 'g', 4).arg(u);
    }
    return presentation::si(v, qs(unit), 3);
}

const json* quantityIn(const json& summary, const std::string& name)
{
    if (!summary.contains("quantities"))
        return nullptr;
    for (const json& q : summary["quantities"])
        if (q.value("name", std::string()) == name)
            return &q;
    return nullptr;
}

// The pose with its target placed at a fraction of the viewport (`at`: [x, y] from the top left; [0.5, 0.5] is the
// centre): the camera moves parallel to its view so that the stated target appears there, clear of the panels.
resonant::render::CameraPose placed(resonant::render::CameraPose pose, const json& c, double aspect, double fov)
{
    if (!c.contains("at") || !c["at"].is_array() || c["at"].size() != 2 || !c["at"][0].is_number() || !c["at"][1].is_number())
        return pose;
    const double ax = c["at"][0].get<double>(), ay = c["at"][1].get<double>();
    const double cp = std::cos(pose.pitch);
    const Vec3 forward = -Vec3(cp * std::cos(pose.yaw), cp * std::sin(pose.yaw), std::sin(pose.pitch));
    Vec3 right = forward.cross(Vec3::UnitZ());
    if (right.norm() < 1e-9)
        right = Vec3::UnitX();
    right.normalize();
    const Vec3 up = right.cross(forward).normalized();
    const double h = 2.0 * pose.distance * std::tan(0.5 * fov), w = h * aspect;
    pose.target = pose.target - right * ((ax - 0.5) * w) + up * ((ay - 0.5) * h);
    return pose;
}

}  // namespace

// --- the runs, in the background ----------------------------------------------------------------------

// The experiments of one `prepare`, side by side in one job: each run is published as soon as it has finished
// (a progress report tells the GUI), so the first act can start while the last one is still calculating.
class FabricatorPrepareJob final : public resonant::Job {
public:
    FabricatorPrepareJob(std::vector<coupling::MatterExperiment> experiments, coupling::MatterFabricatorWorkspace workspace,
                         std::shared_ptr<const resonant::Project> project)
        : experiments_(std::move(experiments)), workspace_(std::move(workspace)), project_(std::move(project))
    {
    }
    std::string name() const override { return "Demo W: the Matter Fabricator's runs"; }
    resonant::JobEnd run(resonant::JobContext& context) override
    {
        context.reportProgress(0.0, "calculating " + std::to_string(experiments_.size()) + " experiments");
        std::vector<std::thread> threads;
        int done = 0;
        for (const coupling::MatterExperiment& e : experiments_)
            threads.emplace_back([this, &context, &done, e] {
                auto r = coupling::runMatterExperiment(e, workspace_, project_.get(), &context);
                int finished = 0;
                {
                    std::lock_guard lock(mutex_);
                    if (r)
                        ready_[e.id] = std::make_shared<const coupling::MatterRun>(r.take());
                    else
                        failed_[e.id] = r.message();
                    finished = ++done;
                }
                context.reportProgress(static_cast<double>(finished) / static_cast<double>(experiments_.size()), "finished: " + e.id);
            });
        for (std::thread& t : threads)
            t.join();
        if (context.cancelRequested())
            return resonant::JobEnd::cancelled();
        std::lock_guard lock(mutex_);
        return resonant::JobEnd::completed(std::to_string(ready_.size()) + " of " + std::to_string(experiments_.size()) + " calculated");
    }
    std::map<std::string, std::shared_ptr<const coupling::MatterRun>> ready() const
    {
        std::lock_guard lock(mutex_);
        return ready_;
    }
    std::map<std::string, std::string> failed() const
    {
        std::lock_guard lock(mutex_);
        return failed_;
    }
    std::vector<std::string> ids() const
    {
        std::vector<std::string> out;
        for (const auto& e : experiments_)
            out.push_back(e.id);
        return out;
    }

private:
    std::vector<coupling::MatterExperiment> experiments_;
    coupling::MatterFabricatorWorkspace workspace_;
    std::shared_ptr<const resonant::Project> project_;  // a copy: the materials the experiments name
    mutable std::mutex mutex_;
    std::map<std::string, std::shared_ptr<const coupling::MatterRun>> ready_;
    std::map<std::string, std::string> failed_;
};

// --- the controller -------------------------------------------------------------------------------------

FabricatorPresentationController::FabricatorPresentationController(DocumentController* document, MatterFabricatorController* studio,
                                                                   ViewportWidget* viewport, QObject* parent)
    : QObject(parent), document_(document), studio_(studio), viewport_(viewport)
{
    timer_.setInterval(16);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &FabricatorPresentationController::tick);
    connect(document_, &DocumentController::jobChanged, this, &FabricatorPresentationController::onJobChanged);
    connect(document_, &DocumentController::projectReplaced, this, [this] {
        // The runs belong to the project they were calculated from.
        cancel();
        runs_.clear();
        failures_.clear();
    });
    // The documented playback hook of the demonstrations (docs/demos/LIVING_WAVE_ENGINE.md).
    bool ok = false;
    const double faster = qEnvironmentVariable("RESONANT_WAVE_PLAYBACK_SCALE").toDouble(&ok);
    if (ok && faster > 0.0)
        segmentTimeScale_ = faster;
}

FabricatorPresentationController::~FabricatorPresentationController()
{
    if (viewport_ && active_)
        viewport_->setOverlay(nullptr);
}

std::shared_ptr<const coupling::MatterRun> FabricatorPresentationController::runOf(const std::string& experiment) const
{
    const auto it = runs_.find(experiment);
    return it == runs_.end() ? nullptr : it->second;
}

std::string FabricatorPresentationController::failureOf(const std::string& experiment) const
{
    const auto it = failures_.find(experiment);
    return it == failures_.end() ? std::string() : it->second;
}

std::shared_ptr<const coupling::MatterRun> FabricatorPresentationController::shownRun() const
{
    return shown_.empty() ? nullptr : runOf(shown_);
}

Status FabricatorPresentationController::prepare(std::vector<std::string> ids)
{
    const coupling::MatterFabricatorWorkspace workspace = studio_->workspace();
    if (ids.empty())
        for (const auto& e : workspace.experiments)
            ids.push_back(e.id);
    if (ids.empty())
        return Status::failure("the project has no Matter Fabricator Studio experiment");
    std::vector<coupling::MatterExperiment> todo;
    for (const std::string& id : ids) {
        const auto it = std::find_if(workspace.experiments.begin(), workspace.experiments.end(), [&](const auto& e) { return e.id == id; });
        if (it == workspace.experiments.end())
            return Status::failure("the project has no Matter Fabricator Studio experiment '" + id + "'");
        if (runs_.count(id) || std::find(requested_.begin(), requested_.end(), id) != requested_.end())
            continue;  // calculated, or being calculated
        failures_.erase(id);
        todo.push_back(*it);
    }
    if (todo.empty())
        return Status::success();
    // The worker reads a copy of the project (the materials the experiments name), never the document itself.
    auto copy = resonant::deserializeProject(resonant::serializeProject(document_->project()));
    if (!copy)
        return Status::failure("the project could not be copied for the runs: " + copy.message());
    auto loaded = copy.take();
    std::shared_ptr<const resonant::Project> project(std::move(loaded.project));
    for (const auto& e : todo)
        requested_.push_back(e.id);
    // One job at a time: a second prepare waits in the job queue until the first has finished.
    auto job = std::make_shared<FabricatorPrepareJob>(std::move(todo), workspace, std::move(project));
    jobId_ = document_->submitJob(job);
    job_ = std::move(job);
    return Status::success();
}

void FabricatorPresentationController::onJobChanged(const resonant::JobInfo& info)
{
    if (!job_ || info.id != jobId_)
        return;
    collect();
    if (resonant::isFinished(info.state)) {
        const std::shared_ptr<FabricatorPrepareJob> job = std::move(job_);
        job_.reset();
        for (const std::string& id : job->ids()) {
            requested_.erase(std::remove(requested_.begin(), requested_.end(), id), requested_.end());
            if (!runs_.count(id) && !failures_.count(id)) {
                failures_[id] = info.state == resonant::JobState::Cancelled ? "cancelled" : info.message;
                emit runReady(qs(id), false);
            }
        }
    }
    settle();
}

void FabricatorPresentationController::collect()
{
    if (!job_)
        return;
    for (const auto& [id, run] : job_->ready())
        if (!runs_.count(id)) {
            runs_[id] = run;
            emit runReady(qs(id), true);
        }
    for (const auto& [id, why] : job_->failed())
        if (!failures_.count(id)) {
            failures_[id] = why;
            emit runReady(qs(id), false);
        }
}

void FabricatorPresentationController::settle()
{
    if (waiting_ == Waiting::Run) {
        if (runs_.count(waitFor_)) {
            if (pendingShow_.is_object()) {
                json shown = json::object();
                const json params = pendingShow_;
                const Status s = show(params, shown);
                finishWait(s.ok(), s.ok() ? QString() : qs(s.message()));
            } else {
                lastResult_ = {{"experiment", waitFor_}, {"quantities", quantitiesOf(*runs_.at(waitFor_))}, {"seconds", runs_.at(waitFor_)->seconds}};
                finishWait(true, QString());
            }
        } else if (failures_.count(waitFor_))
            finishWait(false, qs("the run of '" + waitFor_ + "' failed: " + failures_.at(waitFor_)));
        else if (!job_)
            finishWait(false, qs("the run of '" + waitFor_ + "' is not being calculated"));
    } else if (waiting_ == Waiting::All && !job_) {
        std::string failed;
        for (const auto& [id, why] : failures_)
            failed += (failed.empty() ? "" : "; ") + id + ": " + why;
        json ready = json::array();
        for (const auto& [id, run] : runs_)
            ready.push_back(id);
        lastResult_ = {{"ready", ready}};
        finishWait(failed.empty(), failed.empty() ? QString() : qs("runs failed: " + failed));
    }
}

void FabricatorPresentationController::finishWait(bool ok, const QString& message)
{
    waiting_ = Waiting::None;
    waitFor_.clear();
    pendingShow_ = nullptr;
    emit finished(ok, message);
}

json FabricatorPresentationController::quantitiesOf(const coupling::MatterRun& run) const
{
    json out = json::object();
    if (run.summary.contains("quantities"))
        for (const json& q : run.summary["quantities"])
            out[q.value("name", std::string())] = q.value("value", 0.0);
    return out;
}

void FabricatorPresentationController::cancel()
{
    if (job_)
        document_->cancelJob(jobId_);
    if (segment_) {
        segment_.reset();
        timer_.stop();
    }
    waiting_ = Waiting::None;
    pendingShow_ = nullptr;
}

void FabricatorPresentationController::close()
{
    if (segment_) {
        segment_.reset();
        timer_.stop();
    }
    studio_->pause();
    studio_->clearLayers();
    shown_.clear();
    setActive(false);
}

void FabricatorPresentationController::setActive(bool active)
{
    if (active == active_ || !viewport_) {
        if (viewport_)
            viewport_->update();
        return;
    }
    active_ = active;
    if (active)
        viewport_->setOverlay([this](QPainter& painter, const QSize& size) { paintOverlay(painter, size); });
    else
        viewport_->setOverlay(nullptr);
    viewport_->update();
}

// --- the steps ------------------------------------------------------------------------------------------

Status FabricatorPresentationController::demoStep(const json& p, json& result, bool& waits)
{
    waits = false;
    lastResult_ = json::object();
    if (waiting_ != Waiting::None) {
        // A step that waited and was given up (its time limit): this one starts afresh.
        if (segment_) {
            segment_.reset();
            timer_.stop();
        }
        waiting_ = Waiting::None;
        pendingShow_ = nullptr;
    }
    const std::string op = text(p, "op");
    if (op == "prepare") {
        std::vector<std::string> ids;
        if (p.contains("experiments") && p["experiments"].is_array())
            for (const json& id : p["experiments"])
                if (id.is_string())
                    ids.push_back(id.get<std::string>());
        if (Status s = prepare(ids); !s)
            return s;
        json pending = json::array(), ready = json::array();
        for (const std::string& id : requested_)
            pending.push_back(id);
        for (const auto& [id, run] : runs_)
            ready.push_back(id);
        result = {{"background", true}, {"calculating", pending}, {"ready", ready}};
        return Status::success();
    }
    if (op == "await") {
        const std::string id = text(p, "experiment");
        if (id.empty()) {
            waiting_ = Waiting::All;
            settle();
            if (waiting_ == Waiting::None) {  // nothing to wait for
                result = lastResult_;
                return Status::success();
            }
            waits = true;
            return Status::success();
        }
        if (failures_.count(id) && !std::count(requested_.begin(), requested_.end(), id))
            return Status::failure("the run of '" + id + "' failed: " + failures_.at(id));
        if (!runs_.count(id) && !std::count(requested_.begin(), requested_.end(), id))
            if (Status s = prepare({id}); !s)
                return s;
        if (const auto run = runOf(id)) {
            result = {{"experiment", id}, {"quantities", quantitiesOf(*run)}, {"seconds", run->seconds}};
            return Status::success();
        }
        waiting_ = Waiting::Run;
        waitFor_ = id;
        waits = true;
        result = {{"waiting", id}};
        return Status::success();
    }
    if (op == "show") {
        const std::string id = text(p, "experiment");
        if (id.empty())
            return Status::failure("show names the experiment");
        if (runOf(id))
            return show(p, result);
        if (failures_.count(id) && !std::count(requested_.begin(), requested_.end(), id))
            return Status::failure("the run of '" + id + "' failed: " + failures_.at(id));
        if (!std::count(requested_.begin(), requested_.end(), id))
            if (Status s = prepare({id}); !s)
                return s;
        waiting_ = Waiting::Run;
        waitFor_ = id;
        pendingShow_ = p;
        waits = true;
        result = {{"waiting", id}};
        return Status::success();
    }
    if (op == "play")
        return play(p, result, waits);
    if (op == "close") {
        close();
        result = json::object();
        return Status::success();
    }
    return Status::failure("unknown fabricator operation '" + op + "' (prepare, await, show, play, close)");
}

Status FabricatorPresentationController::showAgain(const json& p)
{
    const std::string op = text(p, "op");
    if (op == "show") {
        if (!runOf(text(p, "experiment")))
            return Status::failure("the run of '" + text(p, "experiment") + "' is not calculated yet");
        json shown;
        return show(p, shown);
    }
    if (op == "play") {
        const auto run = shownRun();
        if (!run)
            return Status::failure("no run is shown");
        auto to = timeOf(p.contains("to") ? p["to"] : json("end"), true);
        if (!to)
            return Status::failure(to.message());
        studio_->seek(to.value());
        viewport_->update();
        return Status::success();
    }
    return Status::success();
}

Result<double> FabricatorPresentationController::timeOf(const json& value, bool end) const
{
    using R = Result<double>;
    const auto run = shownRun();
    if (!run)
        return R::failure("no run is shown");
    if (value.is_number()) {
        const double t = value.get<double>();
        if (!(t >= run->startTime - 1e-12 && t <= run->endTime + 1e-12))
            return R::failure("the time " + std::to_string(t) + " s is outside the run's span (" + std::to_string(run->startTime) + " to " +
                              std::to_string(run->endTime) + " s)");
        return t;
    }
    if (!value.is_string())
        return R::failure("a time is a number of seconds, \"start\", \"end\" or a phase of the program");
    const std::string name = value.get<std::string>();
    if (name == "start")
        return run->startTime;
    if (name == "end")
        return run->endTime;
    for (size_t k = 0; k < run->marks.size(); ++k)
        if (run->marks[k].first == name)
            return end ? (k + 1 < run->marks.size() ? run->marks[k + 1].second : run->endTime) : run->marks[k].second;
    std::string phases;
    for (const auto& [n, t] : run->marks)
        phases += (phases.empty() ? "" : ", ") + n;
    return R::failure("the run has no phase '" + name + "'" + (phases.empty() ? std::string(" (it has none)") : " (its phases: " + phases + ")"));
}

Status FabricatorPresentationController::show(const json& p, json& result)
{
    const std::string id = text(p, "experiment");
    const auto run = runOf(id);
    if (!run)
        return Status::failure("the run of '" + id + "' is not calculated");
    if (segment_) {
        segment_.reset();
        timer_.stop();
    }
    studio_->pause();
    if (Status s = studio_->show(run); !s)
        return s;
    shown_ = id;
    framed_ = resonant::render::CameraPose::of(viewport_->camera());  // the run's framing: every zoom is relative to it
    if (const std::string style = text(p, "style"); !style.empty())
        if (Status s = studio_->setStyle(style); !s)
            return s;
    if (const std::string field = text(p, "field"); !field.empty())
        if (Status s = studio_->showField(field); !s)
            return s;
    double t = run->startTime;
    if (p.contains("time")) {
        auto at = timeOf(p["time"], false);
        if (!at)
            return Status::failure(at.message());
        t = at.value();
    }
    studio_->seek(t);
    if (p.contains("camera") && p["camera"].is_object()) {
        const json& c = p["camera"];
        resonant::render::CameraPose pose = presentation::poseOf(c, framed_);
        if (c.contains("zoom") && c["zoom"].is_number() && c["zoom"].get<double>() > 0.0)
            pose.distance = framed_.distance / c["zoom"].get<double>();
        pose = placed(pose, c, aspect(), viewport_->camera().verticalFov);
        pose.applyTo(viewport_->camera());
    }
    if (Status s = hideLayers(p); !s)
        return s;
    title_ = qs(text(p, "title"));
    subtitle_ = qs(text(p, "subtitle"));
    panel_ = p.contains("quantities") && p["quantities"].is_array() ? p["quantities"] : json::array();
    notCalculated_ = p.value("notCalculated", true);
    showPanel_ = p.value("panel", true);
    setActive(true);
    result = {{"experiment", id},
              {"title", run->summary.value("title", std::string())},
              {"model", run->summary.value("model", std::string())},
              {"quantities", quantitiesOf(*run)},
              {"labels", run->summary.value("labels", json::array())},
              {"notCalculated", run->summary.value("notCalculated", json::array())},
              {"withinValidity", run->summary.value("withinValidity", true)},
              {"time", t},
              {"layers", studio_->layerIds().size()},
              {"style", studio_->style()},
              {"seconds", run->seconds}};
    lastResult_ = result;
    return Status::success();
}

Status FabricatorPresentationController::play(const json& p, json& result, bool& waits)
{
    const auto run = shownRun();
    if (!run)
        return Status::failure("no run is shown: a show step comes first");
    auto from = timeOf(p.contains("from") ? p["from"] : json("start"), false);
    auto to = timeOf(p.contains("to") ? p["to"] : json("end"), true);
    if (!from || !to)
        return Status::failure(!from ? from.message() : to.message());
    if (to.value() < from.value())
        return Status::failure("a segment plays forwards: its end is before its start");
    if (p.contains("title"))  // a segment may say what it shows
        title_ = qs(text(p, "title"));
    if (p.contains("subtitle"))
        subtitle_ = qs(text(p, "subtitle"));
    const double seconds = p.value("seconds", 6.0);
    if (!(seconds >= 0.0 && seconds <= 600.0))
        return Status::failure("a segment lasts between 0 and 600 s of playback");
    Segment segment;
    segment.from = from.value();
    segment.to = to.value();
    segment.seconds = seconds;
    if (p.contains("camera") && p["camera"].is_object()) {
        const json& c = p["camera"];
        // What the step does not state stays as it is now; a zoom is relative to the run's framing (not compounded).
        const resonant::render::CameraPose now = resonant::render::CameraPose::of(viewport_->camera());
        resonant::render::CameraPose pose = presentation::poseOf(c, now);
        if (c.contains("zoom") && c["zoom"].is_number() && c["zoom"].get<double>() > 0.0)
            pose.distance = framed_.distance / c["zoom"].get<double>();
        segment.camera = placed(pose, c, aspect(), viewport_->camera().verticalFov);
    }
    if (Status s = hideLayers(p); !s)
        return s;
    result = {{"experiment", shown_}, {"from", segment.from}, {"to", segment.to}, {"seconds", seconds}};
    lastResult_ = result;
    studio_->pause();
    studio_->seek(segment.from);
    if (seconds <= 0.0) {
        studio_->seek(segment.to);
        if (segment.camera)
            segment.camera->applyTo(viewport_->camera());
        viewport_->update();
        return Status::success();
    }
    segment_ = segment;
    segmentElapsed_ = 0.0;
    segmentStart_ = resonant::render::CameraPose::of(viewport_->camera());
    clock_.restart();
    timer_.start();
    waiting_ = Waiting::Segment;
    waits = true;
    return Status::success();
}

void FabricatorPresentationController::tick()
{
    const double elapsed = static_cast<double>(clock_.nsecsElapsed()) * 1e-9;
    clock_.restart();
    if (frameLocked_)
        return;  // the recording's frames move it
    advance(std::min(elapsed, 1.0));
}

void FabricatorPresentationController::advance(double playbackSeconds)
{
    if (!segment_) {
        timer_.stop();
        return;
    }
    segmentElapsed_ += playbackSeconds * segmentTimeScale_;
    const double s = segment_->seconds > 0.0 ? std::clamp(segmentElapsed_ / segment_->seconds, 0.0, 1.0) : 1.0;
    studio_->seek(segment_->from + (segment_->to - segment_->from) * s);
    if (segment_->camera)
        resonant::render::blend(segmentStart_, *segment_->camera, resonant::render::smootherStep(s)).applyTo(viewport_->camera());
    viewport_->update();
    if (s >= 1.0) {
        segment_.reset();
        timer_.stop();
        if (waiting_ == Waiting::Segment)
            finishWait(true, QString());
    }
}

double FabricatorPresentationController::aspect() const
{
    return viewport_->height() > 0 ? static_cast<double>(viewport_->width()) / viewport_->height() : 1.0;
}

// `hide`: the Studio's layers not to draw, by the last part of their id ("force", "arrays", ...); every other layer of
// the run is drawn. Without `hide` the layers stay as they are.
Status FabricatorPresentationController::hideLayers(const json& p)
{
    if (!p.contains("hide"))
        return Status::success();
    if (!p["hide"].is_array())
        return Status::failure("'hide' is a list of the run's layer names");
    VisualizationWorkspace* w = studio_->visualization();
    if (!w)
        return Status::failure("no visualization workspace");
    const std::vector<std::string> ids = studio_->layerIds();
    const auto nameOf = [](const std::string& id) { return id.substr(id.find_last_of('/') + 1); };
    std::vector<std::string> hidden;
    for (const json& h : p["hide"]) {
        if (!h.is_string())
            return Status::failure("'hide' is a list of the run's layer names");
        const std::string name = h.get<std::string>();
        if (std::none_of(ids.begin(), ids.end(), [&](const std::string& id) { return nameOf(id) == name; })) {
            std::string names;
            for (const std::string& id : ids)
                names += (names.empty() ? "" : ", ") + nameOf(id);
            return Status::failure("the run has no layer '" + name + "' (its layers: " + names + ")");
        }
        hidden.push_back(name);
    }
    for (const std::string& id : ids)
        if (Status s = w->setLayerVisible(id, std::find(hidden.begin(), hidden.end(), nameOf(id)) == hidden.end()); !s)
            return s;
    viewport_->update();
    return Status::success();
}

// --- the panel --------------------------------------------------------------------------------------------

double FabricatorPresentationController::time() const
{
    return studio_->time();
}

QString FabricatorPresentationController::panelHeading() const
{
    const auto run = shownRun();
    return run ? qs(run->summary.value("title", std::string())) + QStringLiteral(" - computed in this run") : QString();
}

QStringList FabricatorPresentationController::panelRows() const
{
    QStringList rows;
    const auto run = shownRun();
    if (!run)
        return rows;
    std::vector<std::pair<QString, QString>> pairs;
    json entries = panel_;
    if (entries.empty())  // the run's first quantities
        for (size_t k = 0; k < std::min<size_t>(6, run->summary.value("quantities", json::array()).size()); ++k)
            entries.push_back(run->summary["quantities"][k].value("name", std::string()));
    for (const json& entry : entries) {
        const std::string name = entry.is_string() ? entry.get<std::string>() : entry.value("name", std::string());
        const json* q = quantityIn(run->summary, name);
        if (!q)
            continue;
        const QString label = entry.is_object() && entry.contains("label") ? qs(entry["label"].get<std::string>()) : qs(name);
        pairs.emplace_back(label, valueText(*q, entry.is_object() && entry.value("percent", false)));
    }
    int width = 0;
    for (const auto& [label, value] : pairs)
        width = std::max(width, static_cast<int>(label.size()));
    for (const auto& [label, value] : pairs)
        rows << presentation::row(label, value, width + 2);
    return rows;
}

QString FabricatorPresentationController::timeRow() const
{
    const auto run = shownRun();
    if (!run)
        return {};
    const double t = studio_->time();
    QString phase;
    for (const auto& [name, at] : run->marks)
        if (t + 1e-12 >= at)
            phase = qs(name);
    const QString clock = presentation::si(t, QStringLiteral("s"), 3);
    return phase.isEmpty() ? QStringLiteral("t = %1").arg(clock) : QStringLiteral("t = %1  (%2)").arg(clock, phase);
}

void FabricatorPresentationController::paintOverlay(QPainter& p, const QSize& size) const
{
    const auto run = shownRun();
    if (!active_ || !run)
        return;
    p.setRenderHint(QPainter::Antialiasing, true);
    const Look l = presentation::lookFor(p.font(), size);
    // The run's numbers, on the right; the time with its phase last.
    double left = size.width() - l.margin;  // where the heading must stop
    if (showPanel_) {
        QStringList rows = panelRows();
        rows << QString() << timeRow();
        const QRectF box = presentation::table(p, l, QPointF(0.0, l.margin), rows, panelHeading(), true, size.width() - l.margin);
        left = box.left() - l.px(18);
        // The model, and what it does not calculate, under it.
        QString note = QStringLiteral("Model: ") + qs(run->summary.value("model", std::string()));
        QString missing;
        if (notCalculated_ && run->summary.contains("notCalculated"))
            for (const json& item : run->summary["notCalculated"])
                missing += (missing.isEmpty() ? QString() : QStringLiteral("; ")) + qs(item.get<std::string>());
        const double width = std::max(box.width(), static_cast<double>(l.px(380)));
        const QRectF area(size.width() - l.margin - width + l.px(12), box.bottom() + l.px(10), width - l.px(24), size.height());
        left = std::min(left, area.left() - l.px(30));
        p.setFont(l.small);
        const QRectF modelRect = p.fontMetrics().boundingRect(area.toRect(), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, note);
        QRectF missingRect;
        if (!missing.isEmpty())
            missingRect = p.fontMetrics().boundingRect(QRectF(area.left(), modelRect.bottom() + l.px(6), area.width(), size.height()).toRect(),
                                                       Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, QStringLiteral("Not calculated: ") + missing);
        const double bottom = missing.isEmpty() ? modelRect.bottom() : missingRect.bottom();
        presentation::panelBox(p, l, QRectF(area.left() - l.px(12), area.top() - l.px(8), width, bottom - area.top() + l.px(18)));
        p.setPen(l.dim);
        p.drawText(QRectF(area.left(), area.top(), area.width(), modelRect.height() + 2), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, note);
        if (!missing.isEmpty()) {
            p.setPen(l.warn);
            p.drawText(QRectF(area.left(), missingRect.top(), area.width(), missingRect.height() + 2), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                       QStringLiteral("Not calculated: ") + missing);
        }
    }
    // The heading, in the room left of the panel: the demonstration (its font shrunk to fit), the act and what it shows,
    // wrapped.
    const double room = std::max(left - l.margin, static_cast<double>(l.px(200)));
    QFont heading = l.large;
    {
        p.setFont(heading);
        const QString name = QStringLiteral("THE VIBRATIONAL MATTER FABRICATOR");
        const double advance = p.fontMetrics().horizontalAdvance(name);
        if (advance > room) {  // the look's fonts are sized in pixels or in points; shrunk until the name fits
            if (heading.pixelSize() > 0)
                heading.setPixelSize(std::max(static_cast<int>(heading.pixelSize() * room / advance), 8));
            else
                heading.setPointSizeF(std::max(heading.pointSizeF() * room / advance, 6.0));
            for (int k = 0; k < 40; ++k) {
                p.setFont(heading);
                if (p.fontMetrics().horizontalAdvance(name) <= room)
                    break;
                if (heading.pixelSize() > 8)
                    heading.setPixelSize(heading.pixelSize() - 1);
                else if (heading.pointSizeF() > 6.0)
                    heading.setPointSizeF(heading.pointSizeF() - 0.5);
                else
                    break;
            }
        }
    }
    // Measured first, so that a backdrop keeps the heading legible over a bright scene; then drawn.
    struct Line {
        QString text;
        QFont font;
        QColor colour;
        QRectF rect;
    };
    std::vector<Line> lines;
    double y = l.margin, widest = 0.0;
    for (const auto& [text, font, colour] : {std::tuple<QString, QFont, QColor>{QStringLiteral("THE VIBRATIONAL MATTER FABRICATOR"), heading, l.ink},
                                             {title_, l.title, l.accent},
                                             {subtitle_, l.normal, l.ink}}) {
        if (text.isEmpty())
            continue;
        p.setFont(font);
        const QRectF r = p.fontMetrics().boundingRect(QRectF(l.margin, y, room, size.height()).toRect(), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, text);
        lines.push_back({text, font, colour, QRectF(l.margin, y, room, r.height() + 2)});
        widest = std::max(widest, static_cast<double>(r.width()));
        y += r.height() + l.px(lines.size() == 1 ? 8 : 6);
    }
    presentation::panelBox(p, l, QRectF(l.margin - l.px(14), l.margin - l.px(10), widest + l.px(28), y - l.margin + l.px(8)));
    for (const Line& line : lines) {
        p.setFont(line.font);
        p.setPen(line.colour);
        p.drawText(line.rect, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, line.text);
    }
    // A colour bar for each colour map the Studio shows: its layer, its unit and the range it spans.
    VisualizationWorkspace* w = studio_->visualization();
    if (!w)
        return;
    const std::vector<std::string> ids = studio_->layerIds();
    y += l.px(18);
    for (const vis::Layer& layer : w->stack().layers()) {
        if (layer.technique != vis::Technique::ColorMap || !layer.visible || std::find(ids.begin(), ids.end(), layer.id) == ids.end())
            continue;
        const auto dataset = w->registry().field(layer.dataset);
        if (!dataset)
            continue;
        auto scale = vis::resolve(layer.scale, *dataset);
        const vis::ColorMap* map = vis::findColorMap(layer.scale.colorMap);
        if (!scale || !map)
            continue;
        double lo = scale.value().minimum, hi = scale.value().maximum;
        if (scale.value().scaling == vis::Scaling::Symmetric) {
            hi = std::max(std::abs(lo), std::abs(hi));
            lo = -hi;
        }
        if (std::abs(lo) < 1e-9 * std::abs(hi))  // a minimum at round-off is zero
            lo = 0.0;
        const QString unit = qs(dataset->metadata.quantity.unit);
        const auto number = [&](double v) {
            return unit == QLatin1String("1") || unit.isEmpty() ? QString::number(v, 'g', 3) : presentation::si(v, unit, 3);
        };
        const int barWidth = l.px(260), barHeight = l.px(12);
        const QRect bar(l.margin, static_cast<int>(y + l.px(20)), barWidth, barHeight);
        presentation::panelBox(p, l, QRectF(bar.left() - l.px(10), y - l.px(2), barWidth + l.px(20), l.px(62)));
        for (int x = 0; x < barWidth; ++x) {
            const auto c = map->at(static_cast<double>(x) / (barWidth - 1));
            p.setPen(QColor::fromRgbF(static_cast<float>(c.r), static_cast<float>(c.g), static_cast<float>(c.b)));
            p.drawLine(bar.left() + x, bar.top(), bar.left() + x, bar.bottom());
        }
        p.setPen(l.dim);
        p.setBrush(Qt::NoBrush);
        p.drawRect(bar);
        p.setFont(l.small);
        p.setPen(l.ink);
        p.drawText(bar.left(), bar.top() - l.px(6), qs(layer.name));
        const QString a = number(lo), b = number(hi);
        p.drawText(bar.left(), bar.bottom() + l.px(16), a);
        p.drawText(bar.right() - p.fontMetrics().horizontalAdvance(b), bar.bottom() + l.px(16), b);
        y += l.px(72);
    }
}
