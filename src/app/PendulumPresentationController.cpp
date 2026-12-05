#include "PendulumPresentationController.h"

#include "DocumentController.h"
#include "PresentationOverlay.h"
#include "ViewportWidget.h"
#include "demo/Demo.h"
#include "project/Project.h"

#include <QDir>
#include <QFile>
#include <QFontMetrics>
#include <QPainter>

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>

using namespace resonant;
using namespace resonant::coupling;
using namespace presentation;
using json = nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;

QString qs(const std::string& s)
{
    return QString::fromStdString(s);
}

QString degrees(double radians, int decimals = 1)
{
    return QStringLiteral("%1°").arg(radians * 180.0 / kPi, 0, 'f', decimals);
}

// The colours of the two pendulums, of the rod and of the losses, in the viewport and in the plots.
const Eigen::Vector4f kOne(1.0f, 0.62f, 0.25f, 1.0f), kTwo(0.35f, 0.72f, 1.0f, 1.0f), kSteel(0.70f, 0.72f, 0.76f, 1.0f),
    kFrame(0.42f, 0.36f, 0.30f, 1.0f), kDamper(0.55f, 0.85f, 0.6f, 1.0f), kRodTick(0.95f, 0.85f, 0.35f, 1.0f);
QColor colourOf(const Eigen::Vector4f& c)
{
    return QColor::fromRgbF(c.x(), c.y(), c.z(), c.w());
}
const QColor kOneQ = colourOf(kOne), kTwoQ = colourOf(kTwo), kRodQ(240, 210, 90), kTotalQ(232, 238, 245), kLossQ(140, 230, 160), kDragQ(200, 150, 255);

Eigen::Matrix3d aboutX(double angle)
{
    return Eigen::AngleAxisd(angle, Vec3::UnitX()).toRotationMatrix();
}

}  // namespace

// --- the calculation as a background job --------------------------------------------------------

class ResonantPendulumJob final : public Job {
public:
    ResonantPendulumJob(PendulumApparatus apparatus, MaterialLibrary materials) : apparatus_(std::move(apparatus)), materials_(std::move(materials)) {}
    std::string name() const override { return "The Resonant Pendulum: the modes, the runs and the resonance sweep"; }
    JobEnd run(JobContext& context) override
    {
        auto r = computeResonantPendulum(apparatus_, materials_, &context);
        if (context.cancelRequested())
            return JobEnd::cancelled();
        if (!r.ok())
            return JobEnd::failed(r.message());
        result = std::make_shared<const ResonantPendulumResult>(r.take());
        return JobEnd::completed("calculated in " + std::to_string(result->seconds) + " s");
    }
    std::shared_ptr<const ResonantPendulumResult> result;

private:
    PendulumApparatus apparatus_;
    MaterialLibrary materials_;
};

// --- construction --------------------------------------------------------------------------------

PendulumPresentationController::PendulumPresentationController(DocumentController* document, ViewportWidget* viewport, QObject* parent)
    : QObject(parent), document_(document), viewport_(viewport)
{
    timer_.setInterval(16);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &PendulumPresentationController::tick);
    connect(document_, &DocumentController::projectReplaced, this, &PendulumPresentationController::reload);
    connect(document_, &DocumentController::jobChanged, this, &PendulumPresentationController::onJobChanged);
    // The documented playback hook of the demonstrations (docs/demos/LIVING_WAVE_ENGINE.md).
    bool ok = false;
    const double faster = qEnvironmentVariable("RESONANT_WAVE_PLAYBACK_SCALE").toDouble(&ok);
    if (ok && faster > 0.0)
        segmentTimeScale_ = faster;
    reload();
}

PendulumPresentationController::~PendulumPresentationController() = default;

void PendulumPresentationController::setStatus(const QString& text)
{
    status_ = text;
    emit changed();
}

size_t PendulumPresentationController::fingerprint() const
{
    if (!apparatus_)
        return 0;
    std::string key = toJson(*apparatus_).dump();
    for (const std::string& id : {apparatus_->bobMaterial, apparatus_->rodMaterial, apparatus_->airMaterial})
        if (const Material* m = materials_.find(Id(id)))
            for (const auto& [domain, keys] : std::vector<std::pair<PhysicsDomain, std::vector<const char*>>>{
                     {PhysicsDomain::Mechanical, {"density", "youngsModulus", "poissonsRatio"}}, {PhysicsDomain::Acoustic, {"density"}}})
                for (const char* k : keys)
                    if (const PropertyValue* v = m->property(domain, k))
                        key += "|" + id + "." + k + "=" + std::to_string(v->value);
    return std::hash<std::string>{}(key);
}

void PendulumPresentationController::reload()
{
    if (active_)
        setActive(false);
    segment_.reset();
    if (awaiting_) {
        awaiting_ = false;
        emit preparationFinished(false);
    }
    const size_t before = fingerprint();
    apparatus_.reset();
    problem_.clear();
    materials_ = document_->project().materials;
    auto a = pendulumApparatusOf(document_->project());
    if (a.ok())
        apparatus_ = a.take();
    else
        problem_ = qs(a.message());
    if (!apparatus_ || fingerprint() != before) {
        cancel();
        job_.reset();
        result_.reset();
        resultFingerprint_ = 0;
    }
    run_ = "free";
    time_ = 0.0;
    sweepHz_ = 0.0;
    setStatus(apparatus_ ? (hasResult() ? QStringLiteral("calculated earlier in this session from the same apparatus")
                                        : QStringLiteral("%1: not calculated yet").arg(qs(apparatus_->name)))
                         : problem_);
    if (apparatus_)
        prepare();
}

bool PendulumPresentationController::prepare()
{
    if (!apparatus_) {
        setStatus(problem_);
        return false;
    }
    if (result_ && resultFingerprint_ == fingerprint())
        return true;
    if (!job_) {
        job_ = std::make_shared<ResonantPendulumJob>(*apparatus_, materials_);
        jobId_ = document_->submitJob(job_);
    }
    setStatus(QStringLiteral("calculating: the modes, the free, damped and driven runs and the resonance sweep ..."));
    return true;
}

void PendulumPresentationController::cancel()
{
    if (job_)
        document_->cancelJob(jobId_);
}

void PendulumPresentationController::onJobChanged(const JobInfo& info)
{
    if (!job_ || info.id != jobId_ || !isFinished(info.state))
        return;
    const std::shared_ptr<ResonantPendulumJob> job = std::move(job_);
    job_.reset();
    if (info.state != JobState::Completed || !job->result) {
        setStatus(QStringLiteral("the resonant pendulum's calculation did not finish: %1").arg(qs(info.message)));
        if (awaiting_) {
            awaiting_ = false;
            emit preparationFinished(false);
        }
        return;
    }
    result_ = job->result;
    resultFingerprint_ = fingerprint();
    buildParts();
    setStatus(QStringLiteral("calculated in this run (%1 s)").arg(result_->seconds, 0, 'f', 2));
    if (active_)
        applyFrame();
    if (awaiting_) {
        awaiting_ = false;
        emit preparationFinished(true);
    }
}

// --- presentation -------------------------------------------------------------------------------

const char* PendulumPresentationController::sceneName(Scene scene)
{
    switch (scene) {
    case Scene::Geometry: return "geometry";
    case Scene::Initial: return "initial";
    case Scene::Excitation: return "excitation";
    case Scene::Motion: return "motion";
    case Scene::Coupled: return "coupled";
    case Scene::Transfer: return "transfer";
    case Scene::Resonance: return "resonance";
    case Scene::Phase: return "phase";
    case Scene::Damping: return "damping";
    case Scene::Dissipation: return "dissipation";
    case Scene::Conclusion: return "conclusion";
    }
    return "geometry";
}

std::optional<PendulumPresentationController::Scene> PendulumPresentationController::sceneOf(const std::string& name)
{
    for (Scene s : {Scene::Geometry, Scene::Initial, Scene::Excitation, Scene::Motion, Scene::Coupled, Scene::Transfer, Scene::Resonance, Scene::Phase,
                    Scene::Damping, Scene::Dissipation, Scene::Conclusion})
        if (name == sceneName(s))
            return s;
    return std::nullopt;
}

void PendulumPresentationController::setActive(bool active)
{
    if (active == active_)
        return;
    active_ = active;
    render::Renderer& renderer = viewport_->renderer();
    if (active_) {
        savedBackground_ = renderer.background;
        savedGrid_ = viewport_->gridVisible();
        savedAxes_ = viewport_->axesVisible();
        renderer.background = Eigen::Vector3f(0.05f, 0.06f, 0.08f);
        viewport_->setSceneVisible(false);
        viewport_->setGridVisible(true);
        viewport_->setAxesVisible(false);
        viewport_->setOverlay([this](QPainter& painter, const QSize& size) { paintOverlay(painter, size); });
        if (parts_.bob == nullptr)
            buildParts();
        applyFrame();
    } else {
        segment_.reset();
        timer_.stop();
        renderer.background = savedBackground_;
        viewport_->setGridVisible(savedGrid_);
        viewport_->setAxesVisible(savedAxes_);
        viewport_->setOverlay(nullptr);
        viewport_->setPresentationLines({});
        viewport_->setPresentationItems({});
        viewport_->setSceneVisible(true);
    }
    emit changed();
    viewport_->update();
}

void PendulumPresentationController::setScene(Scene scene)
{
    scene_ = scene;
    if (active_)
        applyFrame();
    emit changed();
}

bool PendulumPresentationController::setRun(const std::string& id)
{
    if (!result_ || !result_->run(id))
        return false;
    run_ = id;
    time_ = std::clamp(time_, 0.0, result_->run(id)->record.time.back());
    if (active_)
        applyFrame();
    return true;
}

void PendulumPresentationController::setTime(double seconds)
{
    time_ = std::max(0.0, seconds);
    if (const PendulumRun* r = shownRun(); r && !r->record.time.empty())
        time_ = std::min(time_, r->record.time.back());
    if (active_)
        applyFrame();
}

const PendulumRun* PendulumPresentationController::shownRun() const
{
    return result_ ? result_->run(run_) : nullptr;
}

PendulumState PendulumPresentationController::shownState() const
{
    if (scene_ == Scene::Geometry)
        return PendulumState{};  // the apparatus at rest: both pendulums hanging
    if (const PendulumRun* r = shownRun())
        return pendulumStateAt(*r, time_);
    PendulumState s;
    if (apparatus_ && (scene_ == Scene::Initial || scene_ == Scene::Excitation))
        s.angle[0] = apparatus_->releaseAngle;
    return s;
}

Vec3 PendulumPresentationController::pivot(int pendulum) const
{
    const double s = apparatus_ ? apparatus_->spacing : 0.3, h = apparatus_ ? apparatus_->pivotHeight : 0.7;
    return Vec3(pendulum == 0 ? -0.5 * s : 0.5 * s, 0.0, h);
}

Vec3 PendulumPresentationController::bobCentre(int pendulum) const
{
    const double L = apparatus_ ? apparatus_->length : 0.5;
    return pivot(pendulum) + aboutX(shownState().angle[pendulum]) * Vec3(0.0, 0.0, -L);
}

// The solids of the apparatus at their true size (nothing is drawn larger than it is).
void PendulumPresentationController::buildParts()
{
    if (!apparatus_)
        return;
    const PendulumApparatus& a = *apparatus_;
    const double reach = 0.5 * a.spacing + 0.2;  // the bearings stand beyond the clamps
    parts_.base = boxMesh(Vec3(-reach - 0.05, -0.16, 0.0), Vec3(reach + 0.05, 0.16, 0.02));
    parts_.post = boxMesh(Vec3(-0.0125, -0.02, 0.02), Vec3(0.0125, 0.02, a.pivotHeight + 0.02));
    parts_.rod = primitive("cylinder", {{"radius", 0.5 * a.rodDiameter}, {"height", 2.0 * reach}});
    parts_.clamp = boxMesh(Vec3(-0.012, -0.012, -0.014), Vec3(0.012, 0.012, 0.014));
    parts_.arm = primitive("cylinder", {{"radius", 0.002}, {"height", a.length - a.bobRadius}});
    parts_.bob = primitive("sphere", {{"radius", a.bobRadius}});
    parts_.damper = primitive("cylinder", {{"radius", 0.022}, {"height", 0.025}});
    parts_.marker = primitive("sphere", {{"radius", 0.004}});
}

void PendulumPresentationController::applyFrame()
{
    if (!active_ || !apparatus_)
        return;
    const PendulumApparatus& a = *apparatus_;
    const PendulumState s = shownState();
    const PendulumRun* run = shownRun();
    const bool losses = run && run->losses;
    const bool sweeping = segment_ && segment_->sweep;
    const bool driven = losses && run->driveHz > 0.0 && !sweeping;
    const double reach = 0.5 * a.spacing + 0.2;
    std::vector<render::DrawItem> items;
    const auto add = [&](const std::shared_ptr<TriangleMesh>& mesh, const Eigen::Matrix4d& model, const Eigen::Vector4f& colour) {
        if (!mesh)
            return;
        render::DrawItem item;
        item.mesh = mesh;
        item.model = model;
        item.color = colour;
        items.push_back(item);
    };
    const Eigen::Matrix3d alongX = Eigen::AngleAxisd(kPi / 2.0, Vec3::UnitY()).toRotationMatrix();
    add(parts_.base, placed(Vec3::Zero()), kFrame);
    add(parts_.post, placed(Vec3(-reach, 0.0, 0.0)), kFrame);
    add(parts_.post, placed(Vec3(reach, 0.0, 0.0)), kFrame);
    add(parts_.rod, placed(Vec3(0.0, 0.0, a.pivotHeight), alongX), kSteel);
    for (int k = 0; k < 2; ++k) {
        const Eigen::Matrix3d turn = aboutX(s.angle[k]);
        const Vec3 p = pivot(k);
        const Eigen::Vector4f& colour = k == 0 ? kOne : kTwo;
        add(parts_.clamp, placed(p, turn), kSteel);
        add(parts_.arm, placed(p + turn * Vec3(0.0, 0.0, -0.5 * (a.length - a.bobRadius)), turn), kSteel);
        add(parts_.bob, placed(p + turn * Vec3(0.0, 0.0, -a.length), turn), colour);
        if (losses)
            add(parts_.damper, placed(p + Vec3(k == 0 ? -0.035 : 0.035, 0.0, 0.0), alongX), kDamper);
    }
    std::vector<render::LineItem> lines;
    // The rod's axis (the rod itself is drawn at its true diameter, a millimetre or two, which a line keeps visible).
    lines.push_back({Vec3(-reach, 0.0, a.pivotHeight), Vec3(reach, 0.0, a.pivotHeight), kSteel});
    // The rod's twist: ticks along its free piece, each turned by the rod's angle there (linear between the clamps).
    const int ticks = 13;
    for (int i = 0; i < ticks; ++i) {
        const double u = double(i) / (ticks - 1);
        const double x = -0.5 * a.spacing + u * a.spacing;
        const double phi = s.angle[0] + (s.angle[1] - s.angle[0]) * u;
        const Vec3 at(x, 0.0, a.pivotHeight);
        render::LineItem tick;
        tick.from = at;
        tick.to = at + aboutX(phi) * Vec3(0.0, 0.0, -0.03);
        tick.color = kRodTick;
        lines.push_back(tick);
    }
    // The bobs' trajectories over the last seconds (the calculated samples, then the shown point).
    if (run && trailSeconds_ > 0.0 && scene_ != Scene::Geometry && scene_ != Scene::Initial) {
        const auto& t = run->record.time;
        const size_t first = pendulumSampleAt(*run, std::max(0.0, time_ - trailSeconds_)), last = pendulumSampleAt(*run, time_);
        for (int k = 0; k < 2; ++k) {
            const Eigen::Vector4f& colour = k == 0 ? kOne : kTwo;
            const auto& x = run->record.displacement[static_cast<size_t>(k)];
            Vec3 previous = pivot(k) + aboutX(x[first]) * Vec3(0.0, 0.0, -a.length);
            for (size_t i = first + 1; i <= last + 1 && i <= t.size(); ++i) {
                const bool end = i == last + 1 || i == t.size();
                const double angle = end ? s.angle[k] : x[i];
                const double age = end ? 0.0 : (time_ - t[i]) / trailSeconds_;
                const Vec3 next = pivot(k) + aboutX(angle) * Vec3(0.0, 0.0, -a.length);
                // Markers on the trajectory every tenth of a second of the calculated samples.
                if (!end && i % std::max<size_t>(1, static_cast<size_t>(a.samplesPerSecond / 10)) == 0) {
                    const float shade = static_cast<float>(std::clamp(1.0 - 0.7 * age, 0.3, 1.0));
                    add(parts_.marker, placed(next), Eigen::Vector4f(colour.x() * shade, colour.y() * shade, colour.z() * shade, 1.0f));
                }
                render::LineItem segment;
                segment.from = previous;
                segment.to = next;
                const float fade = static_cast<float>(std::clamp(1.0 - 0.8 * age, 0.15, 1.0));
                segment.color = Eigen::Vector4f(colour.x() * fade, colour.y() * fade, colour.z() * fade, 1.0f);
                lines.push_back(segment);
                previous = next;
                if (end)
                    break;
            }
        }
    }
    // The drive: an arc at pendulum 1's pivot whose length and sense follow the torque applied now.
    if (driven) {
        const double torque = std::cos(2.0 * kPi * run->driveHz * time_);
        const double span = 0.9 * torque;  // rad of arc for the full amplitude
        const Vec3 centre = pivot(0) + Vec3(-0.06, 0.0, 0.0);
        const int n = 16;
        Vec3 previous = centre + aboutX(0.0) * Vec3(0.0, 0.0, 0.05);
        for (int i = 1; i <= n; ++i) {
            const Vec3 next = centre + aboutX(span * i / n) * Vec3(0.0, 0.0, 0.05);
            lines.push_back({previous, next, Eigen::Vector4f(1.0f, 0.35f, 0.3f, 1.0f)});
            previous = next;
        }
    }
    viewport_->setPresentationItems(std::move(items));
    viewport_->setPresentationLines(std::move(lines));
    emit frameChanged();
    viewport_->update();
}

// --- playback --------------------------------------------------------------------------------------

void PendulumPresentationController::playSegment(const Segment& segment)
{
    segment_ = segment;
    segment_->seconds = std::max(0.0, segment.seconds);
    if (!segment.run.empty() && !segment.sweep)
        setRun(segment.run);
    segmentElapsed_ = 0.0;
    segmentStart_ = render::CameraPose::of(viewport_->camera());
    if (segment_->sweep)
        sweepHz_ = segment_->from;
    else
        time_ = std::max(0.0, segment_->from);
    clockTimer_.restart();
    applyFrame();
    timer_.start();
    if (segment_->seconds <= 0.0)
        advance(0.0);
}

void PendulumPresentationController::tick()
{
    const double elapsed = static_cast<double>(clockTimer_.nsecsElapsed()) * 1e-9;
    clockTimer_.restart();
    if (frameLocked_)
        return;  // the recording's frames move it
    advance(std::min(elapsed, 1.0));
}

void PendulumPresentationController::advance(double playbackSeconds)
{
    if (!segment_) {
        timer_.stop();
        return;
    }
    segmentElapsed_ += playbackSeconds * segmentTimeScale_;
    const double s = segment_->seconds > 0.0 ? std::clamp(segmentElapsed_ / segment_->seconds, 0.0, 1.0) : 1.0;
    const double value = segment_->from + (segment_->to - segment_->from) * s;
    if (segment_->sweep)
        sweepHz_ = value;
    else
        time_ = value;
    if (const PendulumRun* r = shownRun(); r && !segment_->sweep && !r->record.time.empty())
        time_ = std::clamp(time_, 0.0, r->record.time.back());
    if (segment_->camera)
        render::blend(segmentStart_, *segment_->camera, render::smootherStep(s)).applyTo(viewport_->camera());
    applyFrame();
    if (s >= 1.0) {
        segment_.reset();
        timer_.stop();
        emit segmentFinished();
    }
}

// --- numbers ------------------------------------------------------------------------------------

std::optional<double> PendulumPresentationController::quantity(const std::string& key) const
{
    if (!result_)
        return std::nullopt;
    return pendulumQuantity(*result_, key);
}

json PendulumPresentationController::report() const
{
    if (!result_)
        return json::object();
    json r = pendulumReport(*result_);
    r["display"] = {{"trailSeconds", trailSeconds_},
                    {"drawn", "every part at its true size; the bobs at the calculated angles (cubic between stored samples, through their angles and "
                              "rates); the rod's ticks turned by the rod's angle along its free piece"}};
    return r;
}

// --- the overlay ------------------------------------------------------------------------------------

void PendulumPresentationController::paintOverlay(QPainter& painter, const QSize& size) const
{
    if (!active_)
        return;
    painter.setRenderHint(QPainter::Antialiasing, true);
    paintHeader(painter, size);
    if (!result_) {
        const Look l = lookFor(painter.font(), size);
        painter.setFont(l.normal);
        painter.setPen(isPreparing() ? l.accent : l.warn);
        painter.drawText(l.margin, l.margin + l.px(110), isPreparing() ? status_ : QStringLiteral("Not calculated yet: nothing is shown. ") + status_);
        return;
    }
    paintLabels(painter, size);
    paintPanels(painter, size);
}

void PendulumPresentationController::paintHeader(QPainter& p, const QSize& size) const
{
    const Look l = lookFor(p.font(), size);
    static const std::map<Scene, std::pair<const char*, const char*>> titles = {
        {Scene::Geometry, {"1  The apparatus", "two identical pendulums clamped on one steel rod: the rod's twist is their only link"}},
        {Scene::Initial, {"2  The initial state", "pendulum 1 held aside, pendulum 2 held hanging: the energy at the start"}},
        {Scene::Excitation, {"3  The excitation", "both let go at t = 0; no force acts after the release"}},
        {Scene::Motion, {"4  The motion", "the calculated swing, with the bobs' trajectories"}},
        {Scene::Coupled, {"5  The coupled response", "two modes: together at one frequency, opposite at another; the release is both at once"}},
        {Scene::Transfer, {"6  Energy transfer", "the energy moves through the twisting rod from one pendulum to the other and back"}},
        {Scene::Resonance, {"7  Resonance", "a torque on pendulum 1's pivot, swept in frequency, with the dampers on"}},
        {Scene::Phase, {"8  Phase space", "each pendulum's angle against its angular velocity"}},
        {Scene::Damping, {"9  Damping", "a damper at each pivot and the air's drag on the bobs"}},
        {Scene::Dissipation, {"10  Energy dissipation", "where the energy of the release goes, mechanism by mechanism"}},
        {Scene::Conclusion, {"The resonant pendulum", "what the model computed, and what it leaves out"}}};
    const auto& [title, subtitle] = titles.at(scene_);
    p.setPen(l.ink);
    p.setFont(l.large);
    p.drawText(l.margin, l.margin + l.px(28), QStringLiteral("THE RESONANT PENDULUM"));
    p.setFont(l.title);
    p.setPen(l.accent);
    p.drawText(l.margin, l.margin + l.px(58), QString::fromUtf8(title));
    p.setFont(l.normal);
    p.setPen(l.dim);
    p.drawText(l.margin, l.margin + l.px(82), QString::fromUtf8(subtitle));
    // The clock and what is played, on the right.
    QStringList clock;
    if (const PendulumRun* r = shownRun(); r && scene_ != Scene::Geometry && scene_ != Scene::Initial) {
        if (scene_ == Scene::Resonance && segment_ && segment_->sweep) {
            clock << QStringLiteral("drive %1").arg(si(sweepHz_, QStringLiteral("Hz"), 4));
            clock << QStringLiteral("the sweep: one computed steady state per frequency");
        } else {
            clock << QStringLiteral("t = %1 s").arg(time_, 0, 'f', 2);
            clock << qs(r->title);
        }
        if (segment_ && segment_->seconds > 0.0 && !segment_->sweep)
            clock << QStringLiteral("playback ×%1").arg((segment_->to - segment_->from) / segment_->seconds, 0, 'g', 3);
    }
    p.setFont(l.mono);
    double y = l.margin + l.px(22);
    for (const QString& line : clock) {
        p.setPen(line.startsWith(QStringLiteral("t =")) || line.startsWith(QStringLiteral("drive ")) ? l.accent : l.dim);
        p.drawText(QPointF(size.width() - l.margin - p.fontMetrics().horizontalAdvance(line), y), line);
        y += l.px(20);
    }
    // What every number on screen is.
    p.setFont(l.small);
    p.setPen(l.dim);
    const QString provenance = QStringLiteral(
        "Computed in this run from the apparatus and the project's materials: a lumped model (point-mass pendulums with their full gravity torque, an "
        "elastic torsion rod; dampers and the air's quadratic drag where shown). Nothing is measured. Every part is drawn at its true size.");
    const QRectF note(l.margin, l.margin + l.px(92), size.width() * 0.5, l.px(56));
    const QRectF used = p.boundingRect(note, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, provenance);
    panelBox(p, l, used.adjusted(-l.px(8), -l.px(4), l.px(8), l.px(4)));
    p.setPen(l.dim);
    p.drawText(note, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, provenance);
}

void PendulumPresentationController::paintLabels(QPainter& p, const QSize& size) const
{
    if (scene_ != Scene::Geometry && scene_ != Scene::Initial && scene_ != Scene::Damping)
        return;
    const Look l = lookFor(p.font(), size);
    const PendulumApparatus& a = *apparatus_;
    const PendulumModel& m = result_->model;
    const auto label = [&](const Vec3& world, const QString& title, const QString& detail, const QColor& colour, const QPointF& offset) {
        QPointF at;
        if (!viewport_->project(world, at) || at.x() < 0 || at.y() < 0 || at.x() > size.width() || at.y() > size.height())
            return;
        const QPointF to = at + offset;
        p.setPen(QPen(QColor(colour.red(), colour.green(), colour.blue(), 160), 1));
        p.drawLine(at, to);
        const double w = std::max(QFontMetrics(l.normal).horizontalAdvance(title), QFontMetrics(l.small).horizontalAdvance(detail)) + l.px(16);
        const QRectF box(offset.x() >= 0 ? to.x() : to.x() - w, to.y() - l.px(20), w, detail.isEmpty() ? l.px(26) : l.px(44));
        panelBox(p, l, box);
        p.setFont(l.normal);
        p.setPen(colour);
        p.drawText(QPointF(box.left() + l.px(8), box.top() + l.px(19)), title);
        if (!detail.isEmpty()) {
            p.setFont(l.small);
            p.setPen(l.ink);
            p.drawText(QPointF(box.left() + l.px(8), box.top() + l.px(37)), detail);
        }
    };
    const PendulumState s = shownState();
    if (scene_ == Scene::Geometry || scene_ == Scene::Initial) {
        label(bobCentre(0), QStringLiteral("Pendulum 1"),
              QStringLiteral("steel sphere %1, %2 on %3").arg(si(2.0 * a.bobRadius, QStringLiteral("m"), 2), si(m.mass * 1e3, QStringLiteral("g"), 3),
                                                              si(a.length, QStringLiteral("m"), 3)),
              kOneQ, QPointF(-l.px(90), l.px(40)));
        label(bobCentre(1), QStringLiteral("Pendulum 2"), QStringLiteral("the same"), kTwoQ, QPointF(l.px(90), l.px(40)));
        label(Vec3(0.0, 0.0, a.pivotHeight), QStringLiteral("Torsion rod (steel)"),
              QStringLiteral("%1 thick, %2 between the clamps").arg(si(a.rodDiameter, QStringLiteral("m"), 2), si(a.spacing, QStringLiteral("m"), 3)), kRodQ,
              QPointF(l.px(40), -l.px(70)));
        if (scene_ == Scene::Initial) {
            label(pivot(0) + aboutX(s.angle[0]) * Vec3(0.0, 0.0, -0.5 * a.length), QStringLiteral("held at %1").arg(degrees(s.angle[0])), QString(), kOneQ,
                  QPointF(-l.px(120), -l.px(20)));
        }
    } else if (scene_ == Scene::Damping) {
        label(pivot(0) + Vec3(-0.035, 0.0, 0.0), QStringLiteral("Pivot damper"), QStringLiteral("viscous, at each pivot"), kLossQ, QPointF(-l.px(80), -l.px(60)));
        label(bobCentre(1), QStringLiteral("Air drag"), QStringLiteral("quadratic, on each bob"), kDragQ, QPointF(l.px(90), l.px(30)));
    }
}

void PendulumPresentationController::paintPanels(QPainter& p, const QSize& size) const
{
    const Look l = lookFor(p.font(), size);
    const ResonantPendulumResult& r = *result_;
    const PendulumApparatus& a = r.apparatus;
    const PendulumModel& m = r.model;
    const double W = size.width();
    const double panelW = std::min<double>(l.px(540), W * 0.42), right = W - l.margin;
    const PendulumRun* run = shownRun();
    const auto q = [&](const char* key) { return pendulumQuantity(r, key).value_or(std::nan("")); };
    const auto energy = [](double joules) { return si(joules, QStringLiteral("J"), 3); };

    // The time window of the plots: the shown run from its start to the time shown.
    const auto timeSeries = [&](const QRectF& box, const PendulumRun& shown, bool energies) {
        const auto& t = shown.record.time;
        const size_t last = pendulumSampleAt(shown, time_);
        const double t1 = std::max(segment_ && !segment_->sweep ? segment_->to : time_, std::min(10.0, t.back()));
        const size_t stride = std::max<size_t>(1, t.size() / 1200);
        std::vector<Series> series;
        if (!energies) {
            double peak = 0.0;
            for (int k = 0; k < 2; ++k)
                for (double x : shown.record.displacement[static_cast<size_t>(k)])
                    peak = std::max(peak, std::abs(x));
            for (int k = 0; k < 2; ++k) {
                Series s;
                s.color = k == 0 ? kOneQ : kTwoQ;
                s.name = k == 0 ? QStringLiteral("pendulum 1") : QStringLiteral("pendulum 2");
                for (size_t i = 0; i <= last; i += stride)
                    s.points.emplace_back(t[i], shown.record.displacement[static_cast<size_t>(k)][i] * 180.0 / kPi);
                s.points.emplace_back(time_, shownState().angle[k] * 180.0 / kPi);
                series.push_back(std::move(s));
            }
            const double y = std::max(1.0, std::ceil(peak * 180.0 / kPi * 1.1));
            plot(p, l, box, QStringLiteral("angle from hanging"), QStringLiteral("s"), QStringLiteral("deg"), 0.0, t1, -y, y, series, {}, time_);
            return;
        }
        Series e1{{}, kOneQ, QStringLiteral("pendulum 1"), 1.6, false}, e2{{}, kTwoQ, QStringLiteral("pendulum 2"), 1.6, false},
            rod{{}, kRodQ, QStringLiteral("rod"), 1.4, false}, total{{}, kTotalQ, QStringLiteral("all three"), 1.2, true};
        Series lost{{}, kLossQ, QStringLiteral("dissipated"), 1.4, false}, given{{}, QColor(255, 120, 90), QStringLiteral("supplied"), 1.4, true};
        double top = 0.0;
        for (size_t i = 0; i < t.size(); ++i)
            top = std::max({top, shown.record.energy[0][i] + shown.record.energy[1][i] + shown.record.couplingEnergy[i], shown.record.dissipated[i],
                            shown.record.supplied[i]});
        for (size_t i = 0; i <= last; i += stride) {
            const double a1 = shown.record.energy[0][i], a2 = shown.record.energy[1][i], c = shown.record.couplingEnergy[i];
            e1.points.emplace_back(t[i], a1 * 1e3);
            e2.points.emplace_back(t[i], a2 * 1e3);
            rod.points.emplace_back(t[i], c * 1e3);
            total.points.emplace_back(t[i], (a1 + a2 + c) * 1e3);
            lost.points.emplace_back(t[i], shown.record.dissipated[i] * 1e3);
            given.points.emplace_back(t[i], shown.record.supplied[i] * 1e3);
        }
        series = {e1, e2, rod, total};
        if (shown.losses)
            series.push_back(lost);
        if (shown.driveHz > 0.0)
            series.push_back(given);
        plot(p, l, box, QStringLiteral("energy (the model's ledger)"), QStringLiteral("s"), QStringLiteral("mJ"), 0.0, t1, 0.0, top * 1e3 * 1.08, series, {}, time_);
    };
    const auto phasePortrait = [&](const QRectF& box, const PendulumRun& shown) {
        const auto& t = shown.record.time;
        const size_t last = pendulumSampleAt(shown, time_);
        double xPeak = 0.0, vPeak = 0.0;
        for (int k = 0; k < 2; ++k) {
            for (double x : shown.record.displacement[static_cast<size_t>(k)])
                xPeak = std::max(xPeak, std::abs(x));
            for (double v : shown.record.velocity[static_cast<size_t>(k)])
                vPeak = std::max(vPeak, std::abs(v));
        }
        const size_t stride = std::max<size_t>(1, t.size() / 2400);
        std::vector<Series> series;
        const PendulumState now = shownState();
        for (int k = 0; k < 2; ++k) {
            Series s;
            s.color = k == 0 ? kOneQ : kTwoQ;
            s.name = k == 0 ? QStringLiteral("pendulum 1") : QStringLiteral("pendulum 2");
            s.width = 1.1;
            for (size_t i = 0; i <= last; i += stride)
                s.points.emplace_back(shown.record.displacement[static_cast<size_t>(k)][i] * 180.0 / kPi, shown.record.velocity[static_cast<size_t>(k)][i] * 180.0 / kPi);
            s.points.emplace_back(now.angle[k] * 180.0 / kPi, now.rate[k] * 180.0 / kPi);
            series.push_back(std::move(s));
        }
        const double xs = std::max(1.0, xPeak * 180.0 / kPi * 1.1), vs = std::max(1.0, vPeak * 180.0 / kPi * 1.1);
        plot(p, l, box, QStringLiteral("phase space: angular velocity against angle"), QStringLiteral("deg"), QStringLiteral("deg/s"), -xs, xs, -vs, vs, series);
        // The state now: a dot on each trajectory.
        const QRectF inner = box.adjusted(l.px(54), l.px(34), -l.px(16), -l.px(40));
        for (int k = 0; k < 2; ++k) {
            const double x = inner.left() + inner.width() * (now.angle[k] * 180.0 / kPi + xs) / (2.0 * xs);
            const double y = inner.bottom() - inner.height() * (now.rate[k] * 180.0 / kPi + vs) / (2.0 * vs);
            p.setPen(Qt::NoPen);
            p.setBrush(k == 0 ? kOneQ : kTwoQ);
            p.drawEllipse(QPointF(x, y), l.px(5), l.px(5));
        }
    };
    const auto resonanceCurve = [&](const QRectF& box) {
        const PendulumResonance& s = r.resonance;
        Series a1{{}, kOneQ, QStringLiteral("pendulum 1"), 1.8, false}, a2{{}, kTwoQ, QStringLiteral("pendulum 2"), 1.8, false};
        Series l1{{}, kOneQ, QStringLiteral("linearized"), 1.0, true};
        double top = 0.0;
        for (size_t i = 0; i < s.frequencyHz.size(); ++i) {
            const bool shownPoint = !(segment_ && segment_->sweep) || s.frequencyHz[i] <= sweepHz_ + 1e-12;
            if (shownPoint) {
                a1.points.emplace_back(s.frequencyHz[i], s.amplitude1[i] * 180.0 / kPi);
                a2.points.emplace_back(s.frequencyHz[i], s.amplitude2[i] * 180.0 / kPi);
            }
            l1.points.emplace_back(s.frequencyHz[i], s.linear1[i] * 180.0 / kPi);
            top = std::max({top, s.amplitude1[i], s.amplitude2[i], s.linear1[i]});
        }
        std::vector<Marker> markers = {{r.inPhaseHz, QStringLiteral("in-phase mode"), l.dim}, {r.antiPhaseHz, QStringLiteral("anti-phase mode"), l.dim}};
        std::optional<double> cursor;
        if (segment_ && segment_->sweep)
            cursor = sweepHz_;
        else if (run && run->driveHz > 0.0)
            cursor = run->driveHz;
        plot(p, l, box, QStringLiteral("steady swing under the drive (first harmonic)"), QStringLiteral("Hz"), QStringLiteral("deg"), s.frequencyHz.front(),
             s.frequencyHz.back(), 0.0, top * 180.0 / kPi * 1.1, {l1, a1, a2}, markers, cursor);
    };

    const auto line = [](const QString& label, const QString& value) { return row(label, value, 31); };
    QStringList rows;
    QString heading;
    std::vector<std::function<void(const QRectF&)>> plots;
    switch (scene_) {
    case Scene::Geometry:
        heading = QStringLiteral("The apparatus and its model");
        rows << line(QStringLiteral("pendulum length L"), si(a.length, QStringLiteral("m"), 3));
        rows << line(QStringLiteral("bob: steel sphere"), si(2.0 * a.bobRadius, QStringLiteral("m"), 2) + QStringLiteral(" across"));
        rows << line(QStringLiteral("  its mass m"), si(m.mass * 1e3, QStringLiteral("g"), 3));
        rows << line(QStringLiteral("torsion rod: steel"), si(a.rodDiameter, QStringLiteral("m"), 2) + QStringLiteral(" thick"));
        rows << line(QStringLiteral("  between the clamps"), si(a.spacing, QStringLiteral("m"), 3));
        rows << line(QStringLiteral("  shear modulus G"), si(m.shearModulus, QStringLiteral("Pa"), 3));
        rows << line(QStringLiteral("  twist stiffness κ"), QStringLiteral("%1 N m/rad").arg(m.coupling, 0, 'g', 3));
        rows << line(QStringLiteral("gravity's stiffness mgL"), QStringLiteral("%1 N m/rad").arg(m.gravityStiffness, 0, 'g', 3));
        rows << line(QStringLiteral("coupling 2κ / mgL"), QString::number(2.0 * m.coupling / m.gravityStiffness, 'g', 3));
        break;
    case Scene::Initial:
    case Scene::Excitation: {
        const PendulumRun* free = r.run("free");
        heading = QStringLiteral("At the release");
        rows << line(QStringLiteral("pendulum 1 held at"), degrees(a.releaseAngle));
        rows << line(QStringLiteral("pendulum 2 held at"), degrees(0.0));
        rows << line(QStringLiteral("energy: pendulum 1"), energy(free->record.energy[0].front()));
        rows << line(QStringLiteral("        the rod's twist"), energy(free->record.couplingEnergy.front()));
        rows << line(QStringLiteral("        total"), energy(r.initialEnergy));
        if (scene_ == Scene::Excitation) {
            rows << line(QStringLiteral("force after the release"), QStringLiteral("none"));
            plots.push_back([&, free](const QRectF& b) { timeSeries(b, *free, false); });
        }
        break;
    }
    case Scene::Motion:
        heading = QStringLiteral("The swing");
        if (run) {
            const PendulumState now = shownState();
            rows << line(QStringLiteral("pendulum 1"), QStringLiteral("%1, %2/s").arg(degrees(now.angle[0]), degrees(now.rate[0], 0)));
            rows << line(QStringLiteral("pendulum 2"), QStringLiteral("%1, %2/s").arg(degrees(now.angle[1]), degrees(now.rate[1], 0)));
            rows << line(QStringLiteral("trajectories drawn"), QStringLiteral("the last %1 s").arg(trailSeconds_, 0, 'g', 3));
            plots.push_back([&](const QRectF& b) { timeSeries(b, *run, false); });
        }
        break;
    case Scene::Coupled:
        heading = QStringLiteral("The two modes (small amplitude)");
        rows << line(QStringLiteral("in phase"), si(r.inPhaseHz, QStringLiteral("Hz"), 5));
        rows << line(QStringLiteral("  closed form √(g/L)/2π"), si(r.inPhaseClosedFormHz, QStringLiteral("Hz"), 5));
        rows << line(QStringLiteral("opposite"), si(r.antiPhaseHz, QStringLiteral("Hz"), 5));
        rows << line(QStringLiteral("  closed form"), si(r.antiPhaseClosedFormHz, QStringLiteral("Hz"), 5));
        rows << line(QStringLiteral("beat period 1/(f₂ − f₁)"), si(r.beatPeriod, QStringLiteral("s"), 4));
        if (run) {
            double rodMax = 0.0;
            for (double e : run->record.couplingEnergy)
                rodMax = std::max(rodMax, e);
            rows << line(QStringLiteral("rod's largest energy"), energy(rodMax) + QStringLiteral(" (this run)"));
            plots.push_back([&](const QRectF& b) { timeSeries(b, *run, false); });
        }
        break;
    case Scene::Transfer:
        heading = QStringLiteral("Energy through the rod");
        rows << line(QStringLiteral("energy at the release"), energy(r.initialEnergy));
        rows << line(QStringLiteral("largest share on pendulum 2"), percent(r.transfer.maximumTransferFraction, 1));
        rows << line(QStringLiteral("  first reached at"), si(r.transfer.transferTime, QStringLiteral("s"), 3));
        rows << line(QStringLiteral("  half a beat period"), si(0.5 * r.beatPeriod, QStringLiteral("s"), 3));
        rows << line(QStringLiteral("  left on pendulum 1"), percent(r.transfer.remainingFraction, 2));
        rows << line(QStringLiteral("exchange period"), si(r.transfer.exchangePeriod, QStringLiteral("s"), 3));
        rows << line(QStringLiteral("ledger residual"), QString::number(q("free.residual"), 'e', 1) + QStringLiteral(" (relative)"));
        if (run) {
            plots.push_back([&](const QRectF& b) { timeSeries(b, *run, true); });
            plots.push_back([&](const QRectF& b) { timeSeries(b, *run, false); });
        }
        break;
    case Scene::Resonance: {
        const PendulumResonance& s = r.resonance;
        heading = QStringLiteral("Resonance (drive %1 on pendulum 1)").arg(QStringLiteral("%1 N m").arg(a.driveTorque, 0, 'g', 3));
        rows << line(QStringLiteral("lower peak"), si(s.peakLowHz, QStringLiteral("Hz"), 4) + QStringLiteral(", ") + degrees(s.peakLowAmplitude));
        rows << line(QStringLiteral("  phase between them"), degrees(q("resonance.low.phase-difference"), 0));
        rows << line(QStringLiteral("  drive's power"), si(s.suppliedLow, QStringLiteral("W"), 3));
        rows << line(QStringLiteral("  dissipated"), si(s.dissipatedLow, QStringLiteral("W"), 3));
        rows << line(QStringLiteral("upper peak"), si(s.peakHighHz, QStringLiteral("Hz"), 4) + QStringLiteral(", ") + degrees(s.peakHighAmplitude));
        rows << line(QStringLiteral("  phase between them"), degrees(q("resonance.high.phase-difference"), 0));
        rows << line(QStringLiteral("  drive's power"), si(s.suppliedHigh, QStringLiteral("W"), 3));
        rows << line(QStringLiteral("  dissipated"), si(s.dissipatedHigh, QStringLiteral("W"), 3));
        if (run && run->driveHz > 0.0 && !(segment_ && segment_->sweep)) {
            const size_t i = pendulumSampleAt(*run, time_);
            rows << line(QStringLiteral("this run: supplied"), energy(run->record.supplied[i]));
            rows << line(QStringLiteral("  stored now"), energy(run->record.energy[0][i] + run->record.energy[1][i] + run->record.couplingEnergy[i]));
            rows << line(QStringLiteral("  dissipated"), energy(run->record.dissipated[i]));
            plots.push_back([&](const QRectF& b) { resonanceCurve(b); });
            plots.push_back([&](const QRectF& b) { timeSeries(b, *run, false); });
        } else {
            plots.push_back([&](const QRectF& b) { resonanceCurve(b); });
        }
        break;
    }
    case Scene::Phase:
        heading = QStringLiteral("Phase space");
        if (run) {
            const PendulumState now = shownState();
            rows << line(QStringLiteral("pendulum 1"), QStringLiteral("%1, %2/s").arg(degrees(now.angle[0]), degrees(now.rate[0], 0)));
            rows << line(QStringLiteral("pendulum 2"), QStringLiteral("%1, %2/s").arg(degrees(now.angle[1]), degrees(now.rate[1], 0)));
            plots.push_back([&](const QRectF& b) { phasePortrait(b, *run); });
            plots.push_back([&](const QRectF& b) { timeSeries(b, *run, false); });
        }
        break;
    case Scene::Damping:
        heading = QStringLiteral("The losses switched on");
        rows << line(QStringLiteral("pivot damper c"), QStringLiteral("%1 N m s/rad").arg(m.damping, 0, 'g', 3));
        rows << line(QStringLiteral("air drag c₂ = ρC_dAL³/2"), QStringLiteral("%1 N m s²").arg(m.drag, 0, 'g', 3));
        rows << line(QStringLiteral("  air density"), QStringLiteral("%1 kg/m³").arg(m.airDensity, 0, 'g', 4));
        rows << line(QStringLiteral("  drag coefficient C_d"), QString::number(a.dragCoefficient, 'g', 3) + QStringLiteral(" (sphere, handbook)"));
        if (run)
            plots.push_back([&](const QRectF& b) { timeSeries(b, *run, false); });
        break;
    case Scene::Dissipation: {
        const PendulumRun* damped = r.run("damped");
        heading = QStringLiteral("The ledger of the damped release");
        rows << line(QStringLiteral("energy at the release"), energy(q("damped.initial")));
        if (run && run->id == "damped") {
            const size_t i = pendulumSampleAt(*run, time_);
            rows << line(QStringLiteral("now: still stored"), energy(run->record.energy[0][i] + run->record.energy[1][i] + run->record.couplingEnergy[i]));
            rows << line(QStringLiteral("     dissipated"), energy(run->record.dissipated[i]));
        }
        rows << line(QStringLiteral("at the end: stored"), energy(q("damped.remaining")));
        for (const auto& [name, value] : damped->record.dissipatedByMechanism)
            rows << line(QStringLiteral("  ") + qs(name), energy(value) + QStringLiteral(" (") + percent(value / q("damped.initial"), 1) + QStringLiteral(")"));
        rows << line(QStringLiteral("ledger residual"), QString::number(q("damped.residual"), 'e', 1) + QStringLiteral(" (relative)"));
        if (run) {
            plots.push_back([&](const QRectF& b) { timeSeries(b, *run, true); });
            plots.push_back([&](const QRectF& b) { phasePortrait(b, *run); });
        }
        break;
    }
    case Scene::Conclusion:
        heading = QStringLiteral("Computed in this run");
        rows << line(QStringLiteral("modes"), si(r.inPhaseHz, QStringLiteral("Hz"), 4) + QStringLiteral(" and ") + si(r.antiPhaseHz, QStringLiteral("Hz"), 4));
        rows << line(QStringLiteral("energy moved to pendulum 2"), percent(r.transfer.maximumTransferFraction, 1));
        rows << line(QStringLiteral("resonance peaks"), si(r.resonance.peakLowHz, QStringLiteral("Hz"), 4) + QStringLiteral(" and ") +
                                                            si(r.resonance.peakHighHz, QStringLiteral("Hz"), 4));
        rows << line(QStringLiteral("dissipated in the dampers"), percent(q("damped.dissipated.dampers") / q("damped.initial"), 1));
        rows << line(QStringLiteral("dissipated by the air"), percent(q("damped.dissipated.drag") / q("damped.initial"), 2));
        rows << line(QStringLiteral("largest ledger residual"), QString::number(q("residual.largest"), 'e', 1));
        rows << line(QStringLiteral("not modelled"), QStringLiteral("rod inertia, bearing friction,"));
        rows << line(QString(), QStringLiteral("the rods' drag, any measurement"));
        break;
    }
    double y = l.px(110);
    if (!rows.isEmpty()) {
        const QRectF box = table(p, l, QPointF(0.0, y), rows, heading, true, right);
        y = box.bottom() + l.px(12);
    }
    // The plots share the height left under the table, above the narration's band at the bottom.
    const double h = plots.empty() ? 0.0 : std::min<double>(l.px(250), (size.height() - y - l.px(150)) / plots.size() - l.px(10));
    for (const auto& draw : plots) {
        if (h < l.px(110))
            break;
        draw(QRectF(right - panelW, y, panelW, h));
        y += h + l.px(10);
    }
}

// --- Demo Studio --------------------------------------------------------------------------------

Status PendulumPresentationController::demoStep(const json& params, const QString& runDirectory, json& result, bool& waits)
{
    waits = false;
    const std::string op = params.value("op", std::string());
    result["op"] = op;
    if (op == "prepare") {
        if (!apparatus_)
            return Status::failure(problem_.toStdString());
        if (!prepare())
            return Status::failure(status_.toStdString());
        if (!result_ || resultFingerprint_ != fingerprint()) {
            awaiting_ = true;
            waits = true;
            return Status::success();
        }
        json quantities = json::object();
        for (const std::string& key : pendulumQuantityKeys())
            if (auto v = pendulumQuantity(*result_, key))
                quantities[key] = *v;
        result["quantities"] = quantities;
        result["provenance"] = "computed in this run (a lumped model of the apparatus; nothing measured)";
        return Status::success();
    }
    if (op == "close") {
        setActive(false);
        return Status::success();
    }
    if (!result_)
        return Status::failure("the resonant pendulum is not calculated: " + status_.toStdString());
    if (op == "export") {
        const std::string file = params.value("file", std::string("resonant-pendulum-report.json"));
        if (file.empty() || file.find('/') != std::string::npos || file.find("..") != std::string::npos)
            return Status::failure("an export's file is a plain name inside the run folder");
        const QString path = QDir(runDirectory).absoluteFilePath(qs(file));
        const std::string content = report().dump(2);
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return Status::failure("the report could not be written: " + file);
        f.write(QByteArray::fromStdString(content));
        f.close();
        result["exported"] = true;
        result["file"] = file;
        result["method"] = "the Resonant Pendulum's calculation (coupling::computeResonantPendulum), its report";
        result["sha256"] = demo::sha256OfFile(path.toStdString());
        result["bytes"] = static_cast<std::uint64_t>(content.size());
        return Status::success();
    }
    if (op != "show" && op != "play")
        return Status::failure("unknown pendulum operation '" + op + "' (prepare, show, play, export, close)");
    setActive(true);
    if (params.contains("scene")) {
        const auto scene = sceneOf(params.value("scene", std::string()));
        if (!scene)
            return Status::failure("unknown pendulum scene '" + params.value("scene", std::string()) + "'");
        setScene(*scene);
    }
    if (params.contains("trail"))
        setTrailSeconds(params.value("trail", trailSeconds_));
    const std::string runId = params.value("run", std::string());
    if (!runId.empty() && !setRun(runId))
        return Status::failure("the resonant pendulum has no run '" + runId + "'");
    if (op == "show") {
        if (params.contains("time"))
            setTime(params.value("time", 0.0));
        if (params.contains("camera"))
            poseOf(params["camera"], render::CameraPose::of(viewport_->camera())).applyTo(viewport_->camera());
        applyFrame();
        result["scene"] = sceneName(scene_);
        result["run"] = run_;
        result["time"] = time_;
        return Status::success();
    }
    Segment segment;
    segment.seconds = params.value("seconds", 4.0);
    segment.sweep = params.value("sweep", false);
    segment.run = runId;
    if (segment.sweep) {
        // The pendulums stay at rest at the start of the named run: a sweep has one steady state per frequency, no motion of its own.
        setTime(params.value("time", 0.0));
        segment.from = params.value("from", result_->resonance.frequencyHz.front());
        segment.to = params.value("to", result_->resonance.frequencyHz.back());
    } else {
        const PendulumRun* shown = shownRun();
        if (!shown)
            return Status::failure("no run to play");
        segment.from = params.value("from", 0.0);
        segment.to = params.value("to", shown->record.time.back());
        if (segment.from < 0.0 || segment.to > shown->record.time.back() + 1e-9 || segment.to < segment.from)
            return Status::failure("a played interval lies inside the run (0 .. " + std::to_string(shown->record.time.back()) + " s) and runs forward");
    }
    if (!(segment.seconds >= 0.0 && segment.seconds <= 600.0))
        return Status::failure("a segment lasts between 0 and 600 s of playback");
    if (params.contains("camera"))
        segment.camera = poseOf(params["camera"], render::CameraPose::of(viewport_->camera()));
    result["scene"] = sceneName(scene_);
    result["run"] = run_;
    result["from"] = segment.from;
    result["to"] = segment.to;
    result["seconds"] = segment.seconds;
    playSegment(segment);
    waits = segment_.has_value();
    return Status::success();
}
