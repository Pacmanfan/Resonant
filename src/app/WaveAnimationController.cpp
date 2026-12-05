#include "WaveAnimationController.h"

#include "AcousticController.h"
#include "DocumentController.h"
#include "ViewportWidget.h"
#include "acoustics/Components.h"
#include "demo/Demo.h"
#include "foundation/Log.h"
#include "foundation/Version.h"
#include "project/ProjectSerializer.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>
#include <functional>

using namespace resonant;
using namespace resonant::fdtd;
using json = nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;

QString qs(const std::string& s)
{
    return QString::fromStdString(s);
}

// "123.4 µs", "1.234 ms": simulated times of ultrasonic experiments.
QString timeText(double seconds)
{
    return std::abs(seconds) < 1e-3 ? QStringLiteral("%1 µs").arg(seconds * 1e6, 0, 'f', 1) : QStringLiteral("%1 ms").arg(seconds * 1e3, 0, 'f', 3);
}

QString frequencyText(double hertz)
{
    return hertz >= 1e3 ? QStringLiteral("%1 kHz").arg(hertz * 1e-3, 0, 'f', 1) : QStringLiteral("%1 Hz").arg(hertz, 0, 'f', 1);
}

QColor toColor(const Eigen::Vector3f& c, int alpha = 255)
{
    return QColor::fromRgbF(std::clamp(c.x(), 0.0f, 1.0f), std::clamp(c.y(), 0.0f, 1.0f), std::clamp(c.z(), 0.0f, 1.0f), alpha / 255.0f);
}

const char* quantityName(WaveAnimationController::Quantity q)
{
    switch (q) {
    case WaveAnimationController::Quantity::InstantaneousPressure: return "instantaneous pressure";
    case WaveAnimationController::Quantity::PeakPressure: return "peak pressure (largest |p| of the run)";
    case WaveAnimationController::Quantity::Exposure: return "exposure (integral of p² dt)";
    }
    return "";
}

const char* modeName(WaveAnimationController::Mode m)
{
    switch (m) {
    case WaveAnimationController::Mode::Cinematic: return "cinematic";
    case WaveAnimationController::Mode::Engineering: return "engineering";
    case WaveAnimationController::Mode::Analytical: return "analytical";
    }
    return "";
}

// A circle of line segments around `centre` in the plane spanned by a and b.
void addCircle(std::vector<render::LineItem>& lines, const Vec3& centre, const Vec3& a, const Vec3& b, double radius, const Eigen::Vector4f& color,
               int segments = 64)
{
    for (int s = 0; s < segments; ++s) {
        const double u = 2.0 * kPi * s / segments, v = 2.0 * kPi * (s + 1) / segments;
        lines.push_back({centre + radius * (std::cos(u) * a + std::sin(u) * b), centre + radius * (std::cos(v) * a + std::sin(v) * b), color});
    }
}

// The material map as display levels: the refractive index relative to the surrounding medium,
// 0 for the medium itself, 255 at `largest` contrast (and for rigid cells).
std::shared_ptr<const std::vector<std::uint8_t>> displayLevels(const std::vector<CellMaterial>& materials, const std::vector<std::uint8_t>& map,
                                                               double c0, double largest)
{
    std::vector<std::uint8_t> table(materials.size(), 0);
    for (size_t m = 1; m < materials.size(); ++m) {
        const CellMaterial& material = materials[m];
        if (!material.isFluid())
            table[m] = 255;
        else if (largest > 0.0)
            table[m] = static_cast<std::uint8_t>(std::clamp(std::lround(255.0 * std::max(0.0, c0 / material.soundSpeed - 1.0) / largest), 10l, 255l));
    }
    auto levels = std::make_shared<std::vector<std::uint8_t>>(map.size(), 0);
    for (size_t c = 0; c < levels->size(); ++c)
        (*levels)[c] = map[c] < table.size() ? table[map[c]] : 0;
    return levels;
}

// The largest refractive-index contrast of a configuration's fluid materials against the medium.
double largestContrast(const std::vector<CellMaterial>& materials, double c0)
{
    double largest = 0.0;
    for (const CellMaterial& m : materials)
        if (m.isFluid() && m.soundSpeed > 0.0)
            largest = std::max(largest, c0 / m.soundSpeed - 1.0);
    return largest;
}

// "62 500": a whole number in groups of three.
QString grouped(double value)
{
    QString digits = QString::number(std::llround(value));
    for (int at = static_cast<int>(digits.size()) - 3; at > 0; at -= 3)
        digits.insert(at, QLatin1Char(' '));
    return digits;
}

void addBox(std::vector<render::LineItem>& lines, const Vec3& o, const Vec3& u, const Vec3& v, const Vec3& w, const Eigen::Vector4f& color)
{
    const Vec3 c[8] = {o, o + u, o + u + v, o + v, o + w, o + u + w, o + u + v + w, o + v + w};
    const int edges[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6}, {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (const auto& e : edges)
        lines.push_back({c[e[0]], c[e[1]], color});
}

}  // namespace

// One configuration's run with everything that is derived from it, calculated
// on the worker thread: the solver's run, the measurements, the material map as
// display levels and the events read from the probes. The user interface
// thread only takes the finished record over.
class WaveRunJob final : public Job {
public:
    WaveRunJob(PreparedConfiguration configuration, Result<MetricsRequest> request, Id target, double largestContrast)
        : configuration_(std::move(configuration)), request_(std::move(request)), target_(std::move(target)), largestContrast_(largestContrast)
    {
        materials = configuration_.prepared.problem.grid.materials;
    }
    std::string name() const override { return configuration_.name; }
    JobEnd run(JobContext& context) override
    {
        auto simulated = simulate(configuration_.name, std::move(configuration_.prepared), configuration_.settings, configuration_.medium,
                                  configuration_.metadata, &context);
        if (!simulated)
            return simulated.message() == "cancelled" ? JobEnd::cancelled() : JobEnd::failed(simulated.message());
        result = simulated.take();
        if (request_)
            metrics = transientMetrics(*result, request_.value());
        else
            metrics.problem = request_.message();

        // The material map as display levels, on the largest contrast of any configuration so far
        // (the controller rescales the others when a later one has a larger contrast).
        contrast = std::max(largestContrast_, largestContrast(materials, result->medium.soundSpeed));
        levels = displayLevels(materials, result->materialMap, result->medium.soundSpeed, contrast);

        // The stages: when the wave arrived where the experiment watches (10 % of that probe's own maximum).
        const RunOutput& out = result->output;
        for (size_t p = 0; p < out.probes.size(); ++p) {
            const ProbeTrace& trace = out.probes[p];
            const bool isTarget = trace.objectId == target_;
            if (isTarget)
                targetProbe = static_cast<int>(p);
            double largestP = 0.0;
            size_t at = 0;
            for (size_t n = 0; n < trace.pressure.size(); ++n)
                if (std::abs(trace.pressure[n]) > largestP) {
                    largestP = std::abs(trace.pressure[n]);
                    at = n;
                }
            if (largestP <= 0.0)
                continue;
            for (size_t n = 0; n < trace.pressure.size(); ++n)
                if (std::abs(trace.pressure[n]) >= 0.1 * largestP) {
                    events.push_back({"The wave reaches '" + trace.label + "'", trace.label, "arrival:" + trace.objectId.str(),
                                      static_cast<double>(n + 1) * out.dt});
                    break;
                }
            if (isTarget)
                events.push_back({"Largest pressure at the target", trace.label, "target-peak", static_cast<double>(at + 1) * out.dt});
        }
        std::sort(events.begin(), events.end(), [](const WaveAnimationController::Event& a, const WaveAnimationController::Event& b) { return a.time < b.time; });
        return JobEnd::completed(std::to_string(out.steps) + " steps, peak " + std::to_string(metrics.peak) + " Pa in the observation region");
    }

    // What the run produced (read after the job has completed).
    std::shared_ptr<const FdtdResult> result;
    TransientMetrics metrics;
    std::vector<CellMaterial> materials;
    std::shared_ptr<const std::vector<std::uint8_t>> levels;
    double contrast = 0.0;
    std::vector<WaveAnimationController::Event> events;
    int targetProbe = -1;

private:
    PreparedConfiguration configuration_;
    Result<MetricsRequest> request_;
    Id target_;
    double largestContrast_;
};

WaveAnimationController::WaveAnimationController(DocumentController* document, ViewportWidget* viewport, QObject* parent)
    : QObject(parent), document_(document), viewport_(viewport)
{
    timer_.setInterval(16);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &WaveAnimationController::tick);
    staleTimer_.setSingleShot(true);
    staleTimer_.setInterval(150);
    connect(&staleTimer_, &QTimer::timeout, this, &WaveAnimationController::refreshStaleness);
    connect(document_, &DocumentController::projectReplaced, this, &WaveAnimationController::reload);
    connect(document_, &DocumentController::documentStateChanged, this, [this] { staleTimer_.start(); });
    connect(document_, &DocumentController::jobChanged, this, &WaveAnimationController::onJobChanged);
    // A documented test and preview hook (docs/demos/LIVING_WAVE_ENGINE.md): the frequency
    // scale of every calculation, recorded with each run and shown in the overlay.
    bool ok = false;
    const double scale = qEnvironmentVariable("RESONANT_WAVE_EXPERIMENT_SCALE").toDouble(&ok);
    if (ok && scale > 0.0 && scale <= 4.0)
        frequencyScale_ = scale;
    const double faster = qEnvironmentVariable("RESONANT_WAVE_PLAYBACK_SCALE").toDouble(&ok);
    if (ok && faster > 0.0)
        segmentTimeScale_ = faster;
    reload();
}

WaveAnimationController::~WaveAnimationController() = default;

// --- the experiment ------------------------------------------------------------------

void WaveAnimationController::reload()
{
    if (pending_) {
        document_->cancelJob(pendingId_);
        pending_.reset();
    }
    queue_.clear();
    if (awaiting_)
        checkAwait(true, false);
    const bool wasActive = active_;
    if (wasActive)
        setActive(false);
    slots_.clear();
    experiment_.reset();
    experimentProblem_.clear();
    segment_.reset();
    playing_ = false;
    simTime_ = 0.0;
    progress_ = 0.0;
    auto parsed = waveExperimentOf(document_->project());
    if (!parsed) {
        experimentProblem_ = qs(parsed.message());
        setStatus(experimentProblem_);
    } else {
        experiment_ = parsed.take();
        for (const WaveConfiguration& c : experiment_->configurations) {
            Slot slot;
            slot.configuration = c;
            slots_.push_back(std::move(slot));
        }
        shown_ = std::max(0, slotOf("engineered"));
        if (const SceneObject* target = experimentObject(document_->project(), experiment_->target))
            inspection_ = transformPoint(document_->scene().worldMatrix(*target), Vec3::Zero());
        setStatus(QStringLiteral("%1: not calculated yet").arg(qs(experiment_->id)));
    }
    emit changed();
}

int WaveAnimationController::slotOf(const std::string& idOrRole) const
{
    for (size_t s = 0; s < slots_.size(); ++s)
        if (slots_[s].configuration.id == idOrRole)
            return static_cast<int>(s);
    for (size_t s = 0; s < slots_.size(); ++s)
        if (slots_[s].configuration.role == idOrRole)
            return static_cast<int>(s);
    return -1;
}

size_t WaveAnimationController::fingerprintOf(const WaveConfiguration& configuration) const
{
    // What a run of this configuration depends on: the whole project with the configuration's
    // visibility applied (so showing or hiding its objects by hand changes nothing), and the frequency scale.
    auto copy = deserializeProject(serializeProject(document_->project()));
    if (!copy)
        return 0;
    if (!applyConfiguration(*copy.value().project, configuration))
        return 0;
    // Other configurations' objects do not matter either: hide what this one hides, show what it shows - done above.
    json document = serializeProject(*copy.value().project);
    document.erase("project");  // name and modification time
    return std::hash<std::string>{}(document.dump()) ^ std::hash<double>{}(frequencyScale_);
}

void WaveAnimationController::refreshStaleness()
{
    if (!experiment_)
        return;
    bool any = false;
    for (Slot& slot : slots_) {
        if (!slot.result)
            continue;
        const bool stale = fingerprintOf(slot.configuration) != slot.fingerprint;
        any = any || stale != slot.stale;
        slot.stale = stale;
    }
    if (any) {
        if (!isPreparing())
            setStatus(isCurrent() ? QStringLiteral("results are current") :
                                    QStringLiteral("the project changed: the results shown are the LAST VALID ones, not of the project as it is now - recalculate"));
        emit changed();
        viewport_->update();
    }
}

bool WaveAnimationController::isCurrent() const
{
    if (slots_.empty())
        return false;
    for (const Slot& slot : slots_)
        if (!slot.result || slot.stale)
            return false;
    return true;
}

bool WaveAnimationController::hasResults() const
{
    for (const Slot& slot : slots_)
        if (slot.result)
            return true;
    return false;
}

void WaveAnimationController::setStatus(const QString& text)
{
    status_ = text;
    emit statusChanged();
}

void WaveAnimationController::setFrequencyScale(double scale)
{
    if (!(scale > 0.0) || scale == frequencyScale_)
        return;
    frequencyScale_ = scale;
    refreshStaleness();
    emit changed();
}

void WaveAnimationController::setBackend(const QString& backend)
{
    // Not part of what makes a result stale: the backends solve the same equations on the same grid.
    backend_ = backend;
    emit changed();
}

// --- calculation -----------------------------------------------------------------------

QString WaveAnimationController::planText() const
{
    if (!experiment_ || slots_.empty())
        return experimentProblem_;
    auto prepared = prepareConfiguration(document_->project(), *experiment_, slots_.front().configuration.id, runOptions());
    if (!prepared)
        return qs(prepared.message());
    const FdtdPlan& plan = prepared.value().prepared.plan;
    return QStringLiteral("%1 configurations, each: %2").arg(slots_.size()).arg(qs(plan.summary()));
}

std::string WaveAnimationController::cacheKey(const WaveConfiguration& configuration) const
{
    auto copy = deserializeProject(serializeProject(document_->project()));
    if (!copy || !applyConfiguration(*copy.value().project, configuration))
        return {};
    json document = serializeProject(*copy.value().project);
    document.erase("project");  // name and modification time
    // The cache lives in this process, so its build is this one; the executable's time names it anyway.
    const QFileInfo executable(QCoreApplication::applicationFilePath());
    const json key = {{"project", document},
                      {"frequencyScale", frequencyScale_},
                      {"backend", backend_.toStdString()},
                      {"version", kApplicationVersion},
                      {"build", executable.lastModified().toUTC().toString(Qt::ISODateWithMs).toStdString()}};
    return QCryptographicHash::hash(QByteArray::fromStdString(key.dump()), QCryptographicHash::Sha256).toHex().toStdString();
}

bool WaveAnimationController::isReady(int index) const
{
    return index >= 0 && index < static_cast<int>(slots_.size()) && slots_[static_cast<size_t>(index)].result &&
           !slots_[static_cast<size_t>(index)].stale;
}

QString WaveAnimationController::originText(int index, bool brief) const
{
    if (index < 0 || index >= static_cast<int>(slots_.size()) || !slots_[static_cast<size_t>(index)].result)
        return {};
    const Origin& o = slots_[static_cast<size_t>(index)].origin;
    const QString what = o.cached ? QStringLiteral("loaded from a cached computation of the same configuration (key %1)").arg(qs(o.key.substr(0, 12)))
                                  : QStringLiteral("computed in this run");
    if (brief)
        return what;
    return QStringLiteral("%1, %2%3 in %4 s on %5")
        .arg(what, o.cached ? QStringLiteral("computed ") : QString(), qs(o.computedAtUtc))
        .arg(o.solverSeconds, 0, 'f', 1)
        .arg(qs(o.backend));
}

json WaveAnimationController::originJson(int index) const
{
    const Slot& slot = slots_[static_cast<size_t>(index)];
    if (!slot.result)
        return {{"calculated", false}};
    const Origin& o = slot.origin;
    return {{"origin", o.cached ? "loaded from a cached computation of the same configuration" : "computed in this run"},
            {"cacheKey", o.key}, {"computedAtUtc", o.computedAtUtc}, {"solverSeconds", o.solverSeconds}, {"backend", o.backend},
            {"text", originText(index).toStdString()}};
}

json WaveAnimationController::origins() const
{
    json out = json::object();
    for (size_t s = 0; s < slots_.size(); ++s)
        out[slots_[s].configuration.id] = originJson(static_cast<int>(s));
    return out;
}

bool WaveAnimationController::adoptCached(int index)
{
    Slot& slot = slots_[static_cast<size_t>(index)];
    const std::string key = cacheKey(slot.configuration);
    if (key.empty())
        return false;
    const auto it = std::find_if(cache_.begin(), cache_.end(), [&](const CacheEntry& e) { return e.key == key; });
    if (it == cache_.end())
        return false;
    const WaveConfiguration configuration = slot.configuration;
    slot = it->slot;
    slot.configuration = configuration;
    slot.fingerprint = fingerprintOf(configuration);
    slot.stale = false;
    slot.origin.cached = true;
    // Most recently used last.
    CacheEntry entry = std::move(*it);
    cache_.erase(it);
    cache_.push_back(std::move(entry));
    logInfo("wave", "loaded " + slot.result->name + " from the session's cache (key " + key.substr(0, 12) + ")");
    return true;
}

void WaveAnimationController::remember(int index)
{
    const Slot& slot = slots_[static_cast<size_t>(index)];
    if (!slot.result || slot.origin.key.empty())
        return;
    cache_.erase(std::remove_if(cache_.begin(), cache_.end(), [&](const CacheEntry& e) { return e.key == slot.origin.key; }), cache_.end());
    cache_.push_back({slot.origin.key, slot});
    while (static_cast<int>(cache_.size()) > kCacheCapacity)
        cache_.erase(cache_.begin());
}

void WaveAnimationController::relevel()
{
    // One material scale for every configuration, whatever order they were calculated in.
    double largest = 0.0;
    for (const Slot& slot : slots_)
        if (slot.result)
            largest = std::max(largest, std::max(slot.levelContrast, largestContrast(slot.materials, slot.result->medium.soundSpeed)));
    for (Slot& slot : slots_)
        if (slot.result && slot.levelContrast != largest) {
            slot.levels = displayLevels(slot.materials, slot.result->materialMap, slot.result->medium.soundSpeed, largest);
            slot.levelContrast = largest;
        }
}

std::vector<int> WaveAnimationController::awaitedSlots(const json& configurations, std::string& unknown) const
{
    std::vector<int> out;
    if (!configurations.is_array() || configurations.empty()) {
        for (size_t s = 0; s < slots_.size(); ++s)
            out.push_back(static_cast<int>(s));
        return out;
    }
    for (const json& c : configurations) {
        const int slot = slotOf(c.get<std::string>());
        if (slot < 0) {
            unknown = c.get<std::string>();
            return {};
        }
        out.push_back(slot);
    }
    return out;
}

void WaveAnimationController::checkAwait(bool calculationEnded, bool ok)
{
    if (!awaiting_)
        return;
    bool all = true;
    for (const int s : awaited_)
        all = all && isReady(s);
    const bool end = all || (calculationEnded && (!ok || !isPreparing()));
    if (!end)
        return;
    awaiting_ = false;
    awaited_.clear();
    if (!active_) {
        viewport_->setOverlay(nullptr);
        viewport_->update();
    }
    emit awaitFinished(all);
}

bool WaveAnimationController::prepare()
{
    if (!experiment_) {
        setStatus(experimentProblem_);
        return false;
    }
    if (isPreparing())
        return true;
    refreshStaleness();
    queue_.clear();
    for (size_t s = 0; s < slots_.size(); ++s)
        if (!slots_[s].result || slots_[s].stale)
            queue_.push_back(static_cast<int>(s));
    // The configuration the presentation shows first is calculated first.
    std::stable_partition(queue_.begin(), queue_.end(), [this](int s) { return s == shown_; });
    // What the session has calculated already, exactly so, is taken over at once.
    if (cacheEnabled_) {
        bool adopted = false;
        for (auto it = queue_.begin(); it != queue_.end();) {
            if (adoptCached(*it)) {
                adopted = true;
                it = queue_.erase(it);
            } else {
                ++it;
            }
        }
        if (adopted) {
            relevel();
            updateScale();
            if (active_) {
                applyPresentation();
                applyFrame();
            }
            emit changed();
        }
    }
    if (queue_.empty()) {
        setStatus(QStringLiteral("results are current"));
        emit preparationFinished(true);
        return true;
    }
    cancelling_ = false;
    progress_ = 0.0;
    startNext();
    return pending_ != nullptr;
}

void WaveAnimationController::startNext()
{
    if (queue_.empty()) {
        progress_ = 1.0;
        setStatus(QStringLiteral("calculated: %1 configurations").arg(slots_.size()));
        updateScale();
        if (active_) {
            applyPresentation();
            applyFrame();
        }
        emit changed();
        emit preparationFinished(true);
        return;
    }
    const int slot = queue_.front();
    queue_.erase(queue_.begin());
    auto prepared = prepareConfiguration(document_->project(), *experiment_, slots_[static_cast<size_t>(slot)].configuration.id, runOptions());
    if (!prepared) {
        queue_.clear();
        setStatus(QStringLiteral("the solver refused: %1").arg(qs(prepared.message())));
        emit changed();
        emit preparationFinished(false);
        checkAwait(true, false);
        return;
    }
    PreparedConfiguration c = prepared.take();
    pendingInfo_ = Slot{};
    pendingInfo_.fingerprint = fingerprintOf(c.configuration);
    pendingInfo_.frequencyScale = frequencyScale_;
    pendingInfo_.frequencyHz = c.frequencyHz;
    pendingInfo_.amplitudePa = c.amplitudePa;
    pendingSlot_ = slot;
    setStatus(QStringLiteral("calculating '%1': %2 cells, %3 time steps, on %4")
                  .arg(qs(c.configuration.name)).arg(c.prepared.plan.cellCount).arg(c.prepared.plan.steps).arg(qs(c.prepared.plan.backend)));
    pendingInfo_.origin.key = cacheKey(c.configuration);
    // One material scale for every configuration: the largest contrast any of them has had so far (relevel() follows up).
    double largest = 0.0;
    for (const Slot& other : slots_)
        largest = std::max(largest, largestContrast(other.materials, c.medium.soundSpeed));
    const SceneObject* target = experimentObject(document_->project(), experiment_->target);
    pending_ = std::make_shared<WaveRunJob>(std::move(c), metricsRequestOf(document_->project(), *experiment_), target ? target->id() : Id(), largest);
    pendingId_ = document_->submitJob(pending_);
    emit changed();
}

void WaveAnimationController::cancel()
{
    queue_.clear();
    if (pending_) {
        cancelling_ = true;
        document_->cancelJob(pendingId_);
    }
}

void WaveAnimationController::onJobChanged(const JobInfo& info)
{
    if (!pending_ || info.id != pendingId_)
        return;
    if (!isFinished(info.state)) {
        const double total = static_cast<double>(slots_.size());
        const double done = total - static_cast<double>(queue_.size()) - 1.0;
        progress_ = total > 0.0 ? std::clamp((done + info.progress) / total, 0.0, 1.0) : 0.0;
        setStatus(QStringLiteral("calculating '%1': %2 %  (%3)")
                      .arg(qs(slots_[static_cast<size_t>(pendingSlot_)].configuration.name))
                      .arg(100.0 * info.progress, 0, 'f', 0)
                      .arg(qs(info.message)));
        if (awaiting_ || active_)
            viewport_->update();  // the progress is part of the overlay
        return;
    }
    const std::shared_ptr<WaveRunJob> job = std::move(pending_);
    pending_.reset();
    if (info.state != JobState::Completed || !job->result) {
        queue_.clear();
        setStatus(cancelling_ ? QStringLiteral("cancelled; the last valid results are kept") :
                                QStringLiteral("the calculation failed: %1").arg(qs(info.message)));
        cancelling_ = false;
        emit changed();
        emit preparationFinished(false);
        checkAwait(true, false);
        return;
    }
    adopt(pendingSlot_, *job);
    remember(pendingSlot_);
    relevel();
    if (active_ && !queue_.empty()) {
        // A configuration finished while others still run: show it now if it is on screen.
        updateScale();
        applyPresentation();
        applyFrame();
    }
    startNext();
    checkAwait(true, true);
}

void WaveAnimationController::adopt(int index, const WaveRunJob& job)
{
    Slot& slot = slots_[static_cast<size_t>(index)];
    const WaveConfiguration configuration = slot.configuration;
    slot = pendingInfo_;
    slot.configuration = configuration;
    slot.result = job.result;
    slot.metrics = job.metrics;
    slot.materials = job.materials;
    slot.levels = job.levels;
    slot.levelContrast = job.contrast;
    slot.events = job.events;
    slot.targetProbe = job.targetProbe;
    slot.stale = false;
    slot.origin.cached = false;
    slot.origin.computedAtUtc = QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss 'UTC'")).toStdString();
    slot.origin.solverSeconds = job.result->output.elapsedSeconds;
    slot.origin.backend = job.result->output.backend;
    logInfo("wave", "calculated " + job.result->name + ": peak " + std::to_string(slot.metrics.peak) + " Pa");
}

// --- physical parameters ---------------------------------------------------------------

namespace {
const acoustics::EmitterComponent* emitterOf(const Project& project, const WaveExperiment* experiment, const SceneObject** objectOut = nullptr)
{
    const SceneObject* object = experiment ? experimentObject(project, experiment->source) : nullptr;
    if (objectOut)
        *objectOut = object;
    return object ? dynamic_cast<const acoustics::EmitterComponent*>(object->state.component.get()) : nullptr;
}
}  // namespace

double WaveAnimationController::sourceFrequency() const
{
    const auto* e = emitterOf(document_->project(), experiment());
    return e ? e->settings.frequencyHz : 0.0;
}

double WaveAnimationController::sourceAmplitude() const
{
    const auto* e = emitterOf(document_->project(), experiment());
    return e ? e->settings.amplitudePa : 0.0;
}

Vec3 WaveAnimationController::targetPosition() const
{
    const SceneObject* target = experiment_ ? experimentObject(document_->project(), experiment_->target) : nullptr;
    return target ? transformPoint(document_->scene().worldMatrix(*target), Vec3::Zero()) : Vec3::Zero().eval();
}

Status WaveAnimationController::setSourceFrequency(double hertz)
{
    const SceneObject* object = nullptr;
    const auto* e = emitterOf(document_->project(), experiment(), &object);
    if (!e)
        return Status::failure("the experiment has no source emitter");
    if (!(std::isfinite(hertz) && hertz > 0.0))
        return Status::failure("the frequency must be positive");
    auto changed = std::make_shared<acoustics::EmitterComponent>(*e);
    changed->settings.frequencyHz = hertz;
    ObjectState state = object->state;
    state.component = changed;
    return document_->setObjectState(object->id(), std::move(state), QStringLiteral("Set the source frequency"));
}

Status WaveAnimationController::setSourceAmplitude(double pascal)
{
    const SceneObject* object = nullptr;
    const auto* e = emitterOf(document_->project(), experiment(), &object);
    if (!e)
        return Status::failure("the experiment has no source emitter");
    if (!(std::isfinite(pascal) && pascal > 0.0))
        return Status::failure("the amplitude must be positive");
    auto changed = std::make_shared<acoustics::EmitterComponent>(*e);
    changed->settings.amplitudePa = pascal;
    ObjectState state = object->state;
    state.component = changed;
    return document_->setObjectState(object->id(), std::move(state), QStringLiteral("Set the source amplitude"));
}

Status WaveAnimationController::setTargetPosition(const Vec3& position)
{
    const SceneObject* target = experiment_ ? experimentObject(document_->project(), experiment_->target) : nullptr;
    if (!target)
        return Status::failure("the experiment has no target");
    Transform transform = target->state.local;
    transform.position = position;  // the target is a child of the scene root in an experiment
    return document_->setTransform(target->id(), transform, QStringLiteral("Move"));
}

// --- presentation -------------------------------------------------------------------------

std::vector<int> WaveAnimationController::displayedSlots() const
{
    std::vector<int> out;
    if (layout_ == Layout::SideBySide) {
        const int a = slotOf("reference"), b = slotOf("engineered");
        if (a >= 0 && slots_[static_cast<size_t>(a)].result)
            out.push_back(a);
        if (b >= 0 && b != a && slots_[static_cast<size_t>(b)].result)
            out.push_back(b);
        if (!out.empty())
            return out;
    }
    if (shown_ >= 0 && shown_ < static_cast<int>(slots_.size()) && slots_[static_cast<size_t>(shown_)].result)
        out.push_back(shown_);
    else
        for (size_t s = 0; s < slots_.size() && out.empty(); ++s)
            if (slots_[s].result)
                out.push_back(static_cast<int>(s));
    return out;
}

Vec3 WaveAnimationController::offsetOf(int slot) const
{
    const std::vector<int> shown = displayedSlots();
    if (shown.size() < 2)
        return Vec3::Zero();
    // Side by side along the region's second axis, the engineered configuration at its true place.
    const FdtdResult& r = *slots_[static_cast<size_t>(slot)].result;
    const Vec3 across = r.plan.frame.axisV;
    return slot == shown.front() ? (1.25 * across).eval() : Vec3::Zero().eval();
}

void WaveAnimationController::setActive(bool active)
{
    if (active == active_)
        return;
    active_ = active;
    render::Renderer& renderer = viewport_->renderer();
    if (active_) {
        savedBackground_ = renderer.background;
        savedGrid_ = viewport_->gridVisible();
        savedAxes_ = viewport_->axesVisible();
        viewport_->setOverlay([this](QPainter& painter, const QSize& size) { paintOverlay(painter, size); });
        viewport_->setFrameTiming(true);
        updateScale();
        applyPresentation();
        applyFrame();
    } else {
        pause();
        segment_.reset();
        for (int v = 0; v < render::Renderer::kVolumeCount; ++v) {
            renderer.volume(v).setField({});
            renderer.volume(v).setMaterial({});
        }
        renderer.background = savedBackground_;
        viewport_->setGridVisible(savedGrid_);
        viewport_->setAxesVisible(savedAxes_);
        viewport_->setOverlay(nullptr);
        viewport_->setPresentationLines({});
        viewport_->setFrameTiming(false);
        viewport_->setSceneVisible(true);
    }
    emit changed();
    viewport_->update();
}

void WaveAnimationController::setMode(Mode mode)
{
    mode_ = mode;
    // The mode is a way of looking: it selects display options and never touches a result.
    if (mode == Mode::Cinematic) {
        crossSection_ = false;
    } else if (mode == Mode::Analytical) {
        crossSection_ = true;
    }
    applyPresentation();
    emit changed();
}

void WaveAnimationController::setQuantity(Quantity quantity)
{
    quantity_ = quantity;
    updateScale();
    applyPresentation();
    applyFrame();
    emit changed();
}

void WaveAnimationController::setLayout(Layout layout)
{
    layout_ = layout;
    applyPresentation();
    applyFrame();
    emit changed();
}

void WaveAnimationController::setShownSlot(int slot)
{
    if (slot < 0 || slot >= static_cast<int>(slots_.size()))
        return;
    shown_ = slot;
    applyPresentation();
    applyFrame();
    emit changed();
}

void WaveAnimationController::setMaterialOpacity(double opacity)
{
    materialOpacity_ = std::clamp(opacity, 0.0, 1.0);
    applyPresentation();
    emit changed();
}

void WaveAnimationController::setFieldVisible(bool visible)
{
    fieldVisible_ = visible;
    applyPresentation();
    emit changed();
}

void WaveAnimationController::setCutAway(bool cut)
{
    cutAway_ = cut;
    applyPresentation();
    emit changed();
}

void WaveAnimationController::setCrossSection(bool on)
{
    crossSection_ = on;
    applyPresentation();
    emit changed();
}

void WaveAnimationController::setInspectionPoint(const Vec3& point)
{
    inspection_ = point;
    applyPresentation();
    emit changed();
}

void WaveAnimationController::setInspectionVisible(bool on)
{
    inspectionVisible_ = on;
    applyPresentation();
    emit changed();
}

void WaveAnimationController::updateScale()
{
    // One colour scale for every configuration and for the whole run, so brightness can be compared
    // between them and between instants. Pressure: half of the largest peak pressure found in the
    // observation region of any configuration (the monopole's own near field is brighter and clips).
    double peak = 0.0, exposure = 0.0;
    for (const Slot& slot : slots_) {
        if (!slot.result || !slot.metrics.valid)
            continue;
        peak = std::max(peak, slot.metrics.peak);
        exposure = std::max(exposure, slot.metrics.targetMeanExposure);
    }
    if (quantity_ == Quantity::InstantaneousPressure)
        scale_ = peak > 0.0 ? 0.5 * peak : 1.0;
    else if (quantity_ == Quantity::PeakPressure)
        scale_ = peak > 0.0 ? peak : 1.0;
    else
        scale_ = exposure > 0.0 ? 2.0 * exposure : 1.0;
}

void WaveAnimationController::applyPresentation()
{
    if (!active_)
        return;
    render::Renderer& renderer = viewport_->renderer();
    const std::vector<int> shown = displayedSlots();
    viewport_->setSceneVisible(false);
    const bool cinematic = mode_ == Mode::Cinematic;
    renderer.background = cinematic ? Eigen::Vector3f(0.012f, 0.014f, 0.022f)
                                    : mode_ == Mode::Engineering ? Eigen::Vector3f(0.07f, 0.08f, 0.10f) : Eigen::Vector3f(0.05f, 0.055f, 0.07f);
    viewport_->setGridVisible(mode_ == Mode::Engineering);
    viewport_->setAxesVisible(mode_ != Mode::Cinematic);

    std::vector<render::LineItem> lines;
    // Opaque colours: the frame is composited with its alpha, and these are drawn without blending.
    const Eigen::Vector4f faint = cinematic ? Eigen::Vector4f(0.16f, 0.20f, 0.26f, 1.0f) : Eigen::Vector4f(0.38f, 0.46f, 0.55f, 1.0f);
    const Eigen::Vector4f targetColor(1.0f, 0.82f, 0.25f, 1.0f);
    const Eigen::Vector4f sourceColor(1.0f, 1.0f, 1.0f, 1.0f);
    const Eigen::Vector4f probeColor(0.55f, 0.95f, 0.65f, 1.0f);
    for (int v = 0; v < render::Renderer::kVolumeCount; ++v) {
        render::VolumeLayer& layer = renderer.volume(v);
        render::VolumeDisplay d = layer.display();
        d.visible = v < static_cast<int>(shown.size());
        if (!d.visible) {
            layer.setDisplay(d);
            layer.setField({});
            layer.setMaterial({});
            continue;
        }
        const Slot& slot = slots_[static_cast<size_t>(shown[static_cast<size_t>(v)])];
        const FdtdResult& r = *slot.result;
        const Vec3 offset = offsetOf(shown[static_cast<size_t>(v)]);
        d.quantity = quantity_ == Quantity::InstantaneousPressure ? render::VolumeQuantity::Signed : render::VolumeQuantity::Magnitude;
        d.scale = scale_;
        d.showField = fieldVisible_;
        d.showVolume = mode_ != Mode::Analytical;
        d.fieldOpacity = mode_ == Mode::Engineering ? 0.75 : 1.0;
        d.opacityExponent = quantity_ == Quantity::InstantaneousPressure ? 1.25 : 2.2;
        d.materialOpacity = materialOpacity_;
        d.edgeStrength = 0.7;
        d.cutAxis = cutAway_ ? 1 : -1;  // the half towards the default camera side is removed
        d.cutPosition = 0.5;
        // Without the ray-marching program (an old or limited graphics driver) the cross-section stands in for the volume.
        d.showSliceW = crossSection_ || !layer.volumeAvailable();
        d.sliceW = 0.5;
        d.showSliceU = false;
        d.showSliceV = false;
        d.steps = raySamples_;
        layer.setDisplay(d);
        render::MaterialGrid material;
        material.nu = r.plan.nx;
        material.nv = r.plan.ny;
        material.nw = r.plan.nz;
        material.levels = slot.levels;
        layer.setMaterial(material);

        // What marks the experiment in space: the simulated region, the source, the target region, the probes.
        const acoustics::GridFrame& f = r.plan.frame;
        addBox(lines, f.origin + offset, f.axisU, f.axisV, f.axisW, faint);
        const Vec3 x = Vec3::UnitX(), y = Vec3::UnitY(), z = Vec3::UnitZ();
        if (auto request = metricsRequestOf(document_->project(), *experiment_)) {
            const MetricsRequest& q = request.value();
            for (const auto& [a, b] : {std::pair{x, y}, std::pair{x, z}, std::pair{y, z}})
                addCircle(lines, q.target + offset, a, b, q.targetRadius, targetColor, 48);
            const double s = 0.6 * q.targetRadius;
            for (const Vec3& axis : {x, y, z})
                lines.push_back({q.sources.front() + offset - s * axis, q.sources.front() + offset + s * axis, sourceColor});
        }
        if (!cinematic) {
            for (const ProbeTrace& probe : r.output.probes) {
                const double s = 0.0015;
                for (const Vec3& axis : {x, y, z})
                    lines.push_back({probe.position + offset - s * axis, probe.position + offset + s * axis, probeColor});
            }
            if (experiment_->structureRadius > 0.0)
                for (const auto& [a, b] : {std::pair{x, y}, std::pair{x, z}, std::pair{y, z}})
                    addCircle(lines, experiment_->structureCentre + offset, a, b, experiment_->structureRadius, Eigen::Vector4f(0.55f, 0.72f, 0.78f, 1.0f));
        }
        if (inspectionVisible_) {
            const double s = 0.004;
            for (const Vec3& axis : {x, y, z})
                lines.push_back({inspection_ + offset - s * axis, inspection_ + offset + s * axis, Eigen::Vector4f(1.0f, 0.4f, 0.9f, 1.0f)});
        }
    }
    viewport_->setPresentationLines(std::move(lines));
    viewport_->update();
}

int WaveAnimationController::snapshotCount() const
{
    for (const Slot& slot : slots_)
        if (slot.result)
            return static_cast<int>(slot.result->output.snapshots.size());
    return 0;
}

int WaveAnimationController::snapshotIndex(int index) const
{
    if (index < 0 || index >= static_cast<int>(slots_.size()) || !slots_[static_cast<size_t>(index)].result)
        return -1;
    const std::vector<double>& times = slots_[static_cast<size_t>(index)].result->output.snapshotTimes;
    if (times.empty())
        return -1;
    // The latest recorded instant not after the clock (the first one before it has been reached).
    const auto after = std::upper_bound(times.begin(), times.end(), simTime_ + 1e-15);
    return after == times.begin() ? 0 : static_cast<int>(after - times.begin()) - 1;
}

void WaveAnimationController::applyFrame()
{
    if (!active_)
        return;
    render::Renderer& renderer = viewport_->renderer();
    const std::vector<int> shown = displayedSlots();
    for (size_t v = 0; v < shown.size() && v < static_cast<size_t>(render::Renderer::kVolumeCount); ++v) {
        const Slot& slot = slots_[static_cast<size_t>(shown[v])];
        const FdtdResult& r = *slot.result;
        const Vec3 offset = offsetOf(shown[v]);
        render::ScalarFieldGrid grid;
        acoustics::GridFrame frame = r.plan.frame;
        if (quantity_ == Quantity::InstantaneousPressure) {
            const int index = snapshotIndex(shown[v]);
            if (index < 0)
                continue;
            frame = r.snapshotFrame();
            grid.samples = r.output.snapshots[static_cast<size_t>(index)].data();
        } else {
            const std::vector<float>& map = quantity_ == Quantity::PeakPressure ? r.output.peakMap : r.output.exposure;
            if (map.empty())
                continue;
            grid.samples = map.data();
        }
        grid.origin = frame.origin + offset;
        grid.axisU = frame.axisU;
        grid.axisV = frame.axisV;
        grid.axisW = frame.axisW;
        grid.nu = frame.nu;
        grid.nv = frame.nv;
        grid.nw = frame.nw;
        grid.owner = slot.result;
        renderer.volume(static_cast<int>(v)).setField(grid);
    }
    viewport_->update();
    emit frameChanged();
}

std::optional<double> WaveAnimationController::inspectedPressure(int index) const
{
    const int snapshot = snapshotIndex(index);
    if (snapshot < 0)
        return std::nullopt;
    const FdtdResult& r = *slots_[static_cast<size_t>(index)].result;
    const acoustics::GridFrame f = r.snapshotFrame();
    int cell[3];
    const Vec3 axes[3] = {f.axisU, f.axisV, f.axisW};
    const int counts[3] = {f.nu, f.nv, f.nw};
    for (int a = 0; a < 3; ++a) {
        const double fraction = (inspection_ - f.origin).dot(axes[a]) / axes[a].squaredNorm();
        if (fraction < -1e-9 || fraction > 1.0 + 1e-9)
            return std::nullopt;
        cell[a] = std::clamp(static_cast<int>(std::lround(fraction * (counts[a] - 1))), 0, counts[a] - 1);
    }
    return r.output.snapshots[static_cast<size_t>(snapshot)][f.index(cell[0], cell[1], cell[2])];
}

std::optional<double> WaveAnimationController::inspectedPeak(int index) const
{
    if (index < 0 || index >= static_cast<int>(slots_.size()) || !slots_[static_cast<size_t>(index)].result)
        return std::nullopt;
    const FdtdResult& r = *slots_[static_cast<size_t>(index)].result;
    const acoustics::GridFrame& f = r.plan.frame;
    if (r.output.peakMap.empty())
        return std::nullopt;
    int cell[3];
    const Vec3 axes[3] = {f.axisU, f.axisV, f.axisW};
    const int counts[3] = {f.nu, f.nv, f.nw};
    for (int a = 0; a < 3; ++a) {
        const double fraction = (inspection_ - f.origin).dot(axes[a]) / axes[a].squaredNorm();
        if (fraction < -1e-9 || fraction > 1.0 + 1e-9)
            return std::nullopt;
        cell[a] = std::clamp(static_cast<int>(std::lround(fraction * (counts[a] - 1))), 0, counts[a] - 1);
    }
    return r.output.peakMap[f.index(cell[0], cell[1], cell[2])];
}

// --- playback --------------------------------------------------------------------------------

double WaveAnimationController::duration() const
{
    for (const Slot& slot : slots_)
        if (slot.result)
            return static_cast<double>(slot.result->output.steps) * slot.result->output.dt;
    return 0.0;
}

double WaveAnimationController::nominalRate() const
{
    return duration() / 20.0;
}

void WaveAnimationController::setSimulationTime(double seconds)
{
    simTime_ = std::clamp(seconds, 0.0, duration());
    applyFrame();
}

void WaveAnimationController::setSpeed(double factor)
{
    // The rate between simulated and playback time is a display choice: it changes no result.
    speed_ = std::clamp(factor, 0.05, 20.0);
    emit changed();
}

void WaveAnimationController::play()
{
    if (!hasResults())
        return;
    if (simTime_ >= duration())
        simTime_ = 0.0;
    playing_ = true;
    restartClock();
    lastFrameCount_ = viewport_->frameCount();
    if (!frameLocked_)
        timer_.start();
    emit changed();
}

void WaveAnimationController::pause()
{
    playing_ = false;
    if (!segment_)
        timer_.stop();
    emit changed();
}

void WaveAnimationController::restart()
{
    segment_.reset();
    simTime_ = 0.0;
    applyFrame();
    emit changed();
}

void WaveAnimationController::step(int snapshots)
{
    pause();
    for (const Slot& slot : slots_) {
        if (!slot.result || slot.result->output.snapshotTimes.empty())
            continue;
        const std::vector<double>& times = slot.result->output.snapshotTimes;
        const int index = static_cast<int>(&slot - slots_.data());
        const int next = std::clamp(snapshotIndex(index) + snapshots, 0, static_cast<int>(times.size()) - 1);
        simTime_ = times[static_cast<size_t>(next)];
        break;
    }
    applyFrame();
    emit changed();
}

void WaveAnimationController::playSegment(const Segment& segment)
{
    segment_ = segment;
    segment_->seconds = std::max(0.0, segment.seconds);
    segmentElapsed_ = 0.0;
    segmentStart_ = render::CameraPose::of(viewport_->camera());
    simTime_ = std::clamp(segment.simFrom, 0.0, std::max(duration(), segment.simFrom));
    playing_ = false;
    restartClock();
    applyFrame();
    if (!frameLocked_)
        timer_.start();
    if (segment_->seconds <= 0.0)
        advance(0.0);
}

void WaveAnimationController::setRaySamples(int samples)
{
    const int clamped = std::clamp(samples, 16, 1024);
    if (clamped == raySamples_)
        return;
    raySamples_ = clamped;
    if (active_)
        applyPresentation();  // drawn again with the new number of samples
}

void WaveAnimationController::setFrameLocked(bool locked)
{
    frameLocked_ = locked;
    restartClock();
    if (locked)
        timer_.stop();
    else if (playing_ || segment_)
        timer_.start();
}

void WaveAnimationController::restartClock()
{
    clock_.restart();
    frameMark_ = 0;
}

void WaveAnimationController::advanceToFrame()
{
    // A recording's frame: the clock moves by the wall-clock time since the previous frame (or since the
    // segment or playback began). The video holds the previous frame exactly that long, so playback time
    // is the video's time; no cap, because a long gap is a long hold in the video too. Every frame is
    // measured from the previous frame's reading of the one running clock (not by reading and then
    // restarting it, which loses the time between the two, however long the thread is held up there), so
    // the frames' times add up to exactly the wall-clock time since the segment or playback began.
    if (!clock_.isValid()) {
        restartClock();
        advance(0.0);
        return;
    }
    const qint64 now = clock_.nsecsElapsed();
    const double elapsed = static_cast<double>(now - frameMark_) * 1e-9;
    frameMark_ = now;
    advance(elapsed);
}

double WaveAnimationController::playbackRate() const
{
    if (segment_)
        return segment_->seconds > 0.0 ? (segment_->simTo - segment_->simFrom) * segmentTimeScale_ / segment_->seconds : 0.0;
    return playing_ ? nominalRate() * speed_ : 0.0;
}

QString WaveAnimationController::playbackText() const
{
    const double rate = playbackRate();
    if (rate == 0.0) {
        if (segment_ && segment_->camera && choreography_)
            return QStringLiteral("simulated time stands still; the camera moves");
        return playing_ ? QStringLiteral("simulated time stands still") : QStringLiteral("held at this instant");
    }
    // One second of playback shows `rate` seconds of the experiment: slowed down 1/rate times.
    const double factor = 1.0 / std::abs(rate);
    const double magnitude = std::pow(10.0, std::floor(std::log10(factor)) - 2.0);
    const QString slowed = factor >= 1000.0 ? grouped(std::round(factor / magnitude) * magnitude) : QString::number(factor, 'g', 3);
    return QStringLiteral("1 s shows %1%2  (%3× slow motion)").arg(timeText(std::abs(rate)), rate < 0.0 ? QStringLiteral(" backwards") : QString(), slowed);
}

void WaveAnimationController::tick()
{
    if (frameLocked_)
        return;
    const double elapsed = static_cast<double>(clock_.nsecsElapsed()) * 1e-9;
    restartClock();
    // A long pause of the event loop (a dialog, a job finishing) is not played back in one jump.
    advance(std::min(elapsed, 0.1));
}

void WaveAnimationController::advance(double playbackSeconds)
{
    if (segment_) {
        segmentElapsed_ += playbackSeconds * segmentTimeScale_;
        const double s = segment_->seconds > 0.0 ? std::clamp(segmentElapsed_ / segment_->seconds, 0.0, 1.0) : 1.0;
        simTime_ = segment_->simFrom + (segment_->simTo - segment_->simFrom) * s;  // simulated time runs uniformly
        if (segment_->camera && choreography_) {
            render::blend(segmentStart_, *segment_->camera, render::smootherStep(s)).applyTo(viewport_->camera());
            viewport_->update();  // also over the scene, before anything is presented
        }
        applyFrame();
        if (s >= 1.0) {
            segment_.reset();
            if (!playing_)
                timer_.stop();
            emit segmentFinished();
        }
        return;
    }
    if (!playing_)
        return;
    simTime_ += playbackSeconds * nominalRate() * speed_;
    playSeconds_ += playbackSeconds;
    playFrames_ += viewport_->frameCount() - lastFrameCount_;
    lastFrameCount_ = viewport_->frameCount();
    if (simTime_ >= duration()) {
        simTime_ = duration();
        applyFrame();
        pause();  // the final state stays on screen
        return;
    }
    applyFrame();
}

// --- records ----------------------------------------------------------------------------------

std::optional<double> WaveAnimationController::eventTime(const std::string& key) const
{
    if (key == "start")
        return 0.0;
    if (key == "end")
        return duration();
    const int engineered = slotOf("engineered");
    std::vector<int> order;
    if (engineered >= 0)
        order.push_back(engineered);
    for (size_t s = 0; s < slots_.size(); ++s)
        order.push_back(static_cast<int>(s));
    for (const int s : order)
        for (const Event& e : slots_[static_cast<size_t>(s)].events)
            if (e.key == key)
                return e.time;
    return std::nullopt;
}

QString WaveAnimationController::stageText() const
{
    const std::vector<int> shown = displayedSlots();
    if (shown.empty())
        return {};
    const Slot& slot = slots_[static_cast<size_t>(shown.back())];
    QString text = QStringLiteral("Wave generation");
    for (const Event& e : slot.events)
        if (e.time <= simTime_)
            text = qs(e.label);
    return text;
}

json WaveAnimationController::report() const
{
    json j = json::object();
    if (!experiment_) {
        j["problem"] = experimentProblem_.toStdString();
        return j;
    }
    const WaveExperiment& e = *experiment_;
    j["format"] = "resonant.wave-experiment-report";
    j["version"] = 1;
    j["provenance"] = "computed";
    j["experiment"] = {{"id", e.id}, {"title", e.title}, {"summary", e.summary}, {"design", e.design}, {"fidelity", e.fidelity},
                       {"targetRadiusM", e.targetRadius}, {"sourceExclusionM", e.sourceExclusion}};
    j["frequencyScale"] = frequencyScale_;
    json configurations = json::array();
    const Slot* reference = nullptr;
    const Slot* engineered = nullptr;
    for (const Slot& slot : slots_) {
        json c = {{"id", slot.configuration.id}, {"name", slot.configuration.name}, {"role", slot.configuration.role},
                  {"description", slot.configuration.description}, {"calculated", slot.result != nullptr}, {"stale", slot.stale},
                  {"provenance", originJson(static_cast<int>(&slot - slots_.data()))}};
        if (slot.result) {
            const FdtdResult& r = *slot.result;
            const FdtdPlan& p = r.plan;
            c["source"] = {{"frequencyHz", slot.frequencyHz}, {"amplitudeAt1mPa", slot.amplitudePa}, {"signal", r.settings.waveform.describe()},
                           {"frequencyScale", slot.frequencyScale}};
            c["numerics"] = {{"cells", {p.nx, p.ny, p.nz}}, {"cellSizeM", p.dx}, {"timeStepS", p.dt}, {"steps", p.steps},
                             {"simulatedTimeS", static_cast<double>(r.output.steps) * r.output.dt},
                             {"cellsPerWavelength", p.pointsPerWavelength}, {"phaseVelocityError", p.phaseVelocityError},
                             {"courantNumber", p.courantNumber}, {"totalCells", p.cellCount}, {"materialCells", p.materialCells},
                             {"backend", r.output.backend}, {"snapshots", r.output.snapshots.size()},
                             {"snapshotStride", r.output.snapshotStride},
                             {"visualizationCells", {r.output.snapshotCells[0], r.output.snapshotCells[1], r.output.snapshotCells[2]}}};
            c["performance"] = {{"solverSeconds", r.output.elapsedSeconds}, {"cellUpdatesPerSecond", r.output.cellUpdatesPerSecond},
                                {"stateBytes", p.stateBytes}, {"recordingBytes", p.recordingBytes}};
            json materials = json::array();
            for (const CellMaterial& m : slot.materials)
                materials.push_back({{"name", m.name}, {"densityKgPerM3", m.density}, {"soundSpeedMPerS", m.soundSpeed},
                                     {"attenuationNpPerM", m.attenuation}, {"rigid", m.rigid}});
            c["materials"] = materials;
            c["metrics"] = toJson(slot.metrics);
            json events = json::array();
            for (const Event& event : slot.events)
                events.push_back({{"label", event.label}, {"probe", event.object}, {"key", event.key}, {"timeS", event.time}});
            c["events"] = events;
            c["assumptions"] = p.assumptions;
            c["warnings"] = p.warnings;
            c["objects"] = p.objects;
            if (slot.configuration.role == "reference")
                reference = &slot;
            if (slot.configuration.role == "engineered")
                engineered = &slot;
        }
        configurations.push_back(std::move(c));
    }
    j["configurations"] = configurations;
    if (reference && engineered) {
        json comparison = compareMetrics(reference->metrics, engineered->metrics);
        const std::string difference = comparability(*reference->result, *engineered->result);
        comparison["comparable"] = difference.empty();
        if (!difference.empty())
            comparison["notComparableBecause"] = difference;
        j["comparison"] = comparison;
    }
    j["display"] = {{"mode", modeName(mode_)}, {"quantity", quantityName(quantity_)}, {"colourScale", scale_},
                    {"colourScaleUnit", quantity_ == Quantity::Exposure ? "Pa^2 s" : "Pa"},
                    {"temporalInterpolation", "none: every frame is one recorded snapshot"},
                    {"lastFrameMilliseconds", viewport_->lastFrameMilliseconds()},
                    {"playbackFramesPerSecond", playSeconds_ > 0.0 ? static_cast<double>(playFrames_) / playSeconds_ : 0.0},
                    {"nominalRateSimulatedSecondsPerSecond", nominalRate()}, {"speed", speed_},
                    {"playbackRateSimulatedSecondsPerSecond", playbackRate()}, {"playback", playbackText().toStdString()},
                    {"demonstrationTempo", segmentTimeScale_},
                    {"playbackClock", frameLocked_ ? "a recording's frames: each advances the presentation by the time since the previous one, "
                                                     "the time the video holds it"
                                                   : "the wall clock"}};
    j["cache"] = {{"enabled", cacheEnabled_}, {"entries", cache_.size()}, {"capacity", kCacheCapacity}, {"scope", "this application session, in memory"}};
    return j;
}

void WaveAnimationController::paintOverlay(QPainter& painter, const QSize& size) const
{
    if (!experiment_)
        return;
    const double k = std::clamp(size.height() / 900.0, 0.6, 2.2);  // text follows the frame's height
    if (!active_) {
        // A demonstration waits for a result before anything is presented: it says so, over the scene.
        if (awaiting_) {
            QFont font = painter.font();
            font.setPixelSize(static_cast<int>(std::lround(18 * k)));
            painter.setFont(font);
            const QString text = QStringLiteral("Waiting for the calculation running in the background: ") + status_;
            const int margin = static_cast<int>(std::lround(26 * k));
            const QRect box(margin, margin, painter.fontMetrics().horizontalAdvance(text) + 2 * margin, static_cast<int>(std::lround(38 * k)));
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(8, 12, 20, 190));
            painter.drawRoundedRect(box, 6 * k, 6 * k);
            painter.setPen(QColor(255, 209, 64));
            painter.drawText(box, Qt::AlignCenter, text);
        }
        return;
    }
    const auto px = [k](double v) { return static_cast<int>(std::lround(v * k)); };
    QFont small = painter.font();
    small.setPixelSize(px(15));
    QFont normal = small;
    normal.setPixelSize(px(18));
    QFont large = small;
    large.setPixelSize(px(30));
    large.setLetterSpacing(QFont::AbsoluteSpacing, 2.0 * k);
    QFont mono(QStringLiteral("monospace"));
    mono.setStyleHint(QFont::Monospace);
    mono.setPixelSize(px(15));
    const QColor ink(232, 238, 245), dim(150, 165, 182), accent(255, 209, 64), warn(255, 120, 90);
    const int margin = px(26);
    const std::vector<int> shown = displayedSlots();
    const bool cinematic = mode_ == Mode::Cinematic;

    // --- title and configuration ---
    painter.setPen(ink);
    painter.setFont(large);
    painter.drawText(margin, margin + px(28), qs(experiment_->title).toUpper());
    painter.setFont(normal);
    painter.setPen(dim);
    QString sub = qs(experiment_->id);
    if (shown.size() == 1)
        sub += QStringLiteral("  ·  ") + qs(slots_[static_cast<size_t>(shown.front())].configuration.name);
    if (frequencyScale_ != 1.0)
        sub += QStringLiteral("  ·  PREVIEW: every frequency × %1").arg(frequencyScale_);
    painter.drawText(margin, margin + px(54), sub);

    if (shown.empty()) {
        painter.setPen(isPreparing() ? accent : warn);
        painter.drawText(margin, margin + px(84), isPreparing() ? status_ : QStringLiteral("Not calculated yet: nothing is shown. ") + status_);
        return;
    }
    bool anyStale = false;
    for (const int s : shown)
        anyStale = anyStale || slots_[static_cast<size_t>(s)].stale;
    int line = margin + px(84);
    if (anyStale) {
        painter.setPen(warn);
        painter.drawText(margin, line, QStringLiteral("LAST VALID RESULT - the project has changed since; recalculate"));
        line += px(26);
    }
    // Where the results shown come from: computed in this run, or loaded from the session's cache.
    {
        QStringList origins;
        for (const int s : shown) {
            const QString text = originText(s, false);
            const QString tag = shown.size() == 2 ? (slots_[static_cast<size_t>(s)].configuration.role == "engineered" ? QStringLiteral("engineered: ")
                                                                                                                     : QStringLiteral("reference: "))
                                                  : QString();
            if (!text.isEmpty())
                origins << tag + (cinematic ? originText(s, true) : text);
        }
        // Both from the same kind of source: one line says it for both.
        if (shown.size() == 2 && originText(shown[0], true) == originText(shown[1], true) && cinematic)
            origins = QStringList{originText(shown[0], true)};
        painter.setFont(small);
        painter.setPen(dim);
        for (const QString& o : origins) {
            painter.drawText(margin, line - px(4), o);
            line += px(22);
        }
        painter.setFont(normal);
    }
    if (isPreparing()) {
        painter.setPen(accent);
        painter.drawText(margin, line, QStringLiteral("in the background: ") + status_);
        line += px(26);
    }
    if (!viewport_->renderer().volume(0).volumeAvailable()) {
        painter.setPen(warn);
        painter.drawText(margin, line, QStringLiteral("Volume display is not available with this graphics driver: cross-sections are shown instead."));
    }

    // --- labels of the two boxes in the comparison ---
    if (shown.size() == 2) {
        painter.setFont(normal);
        for (const int s : shown) {
            const Slot& slot = slots_[static_cast<size_t>(s)];
            const acoustics::GridFrame& f = slot.result->plan.frame;
            QPointF at;
            if (viewport_->project(f.origin + offsetOf(s) + 0.5 * f.axisU + f.axisW + 0.5 * f.axisV, at)) {
                const QString label = qs(slot.configuration.name);
                const QRectF box(at.x() - painter.fontMetrics().horizontalAdvance(label) / 2.0 - px(8), at.y() - px(34),
                                 painter.fontMetrics().horizontalAdvance(label) + px(16), px(26));
                painter.setPen(Qt::NoPen);
                painter.setBrush(QColor(8, 12, 20, 170));
                painter.drawRoundedRect(box, px(4), px(4));
                painter.setPen(slot.configuration.role == "engineered" ? accent : ink);
                painter.drawText(box, Qt::AlignCenter, label);
            }
        }
    }

    // --- the instrument panel (top right) ---
    const Slot& lead = slots_[static_cast<size_t>(shown.back())];
    const FdtdResult& r = *lead.result;
    QStringList rows;
    const int index = snapshotIndex(shown.back());
    rows << QStringLiteral("simulated time   %1 of %2").arg(timeText(simTime_), timeText(duration()));
    rows << QStringLiteral("playback         %1").arg(playbackText());
    rows << QStringLiteral("source           %1, %2 Pa at 1 m").arg(frequencyText(lead.frequencyHz)).arg(lead.amplitudePa, 0, 'g', 3);
    if (!cinematic) {
        rows << QStringLiteral("signal           %1").arg(qs(r.settings.waveform.describe()).left(46));
        rows << QStringLiteral("quantity         %1").arg(QString::fromUtf8(quantityName(quantity_)));
        rows << QStringLiteral("solver           FDTD %1×%2×%3, cell %4 mm").arg(r.plan.nx).arg(r.plan.ny).arg(r.plan.nz).arg(r.plan.dx * 1e3, 0, 'f', 3);
        rows << QStringLiteral("computed on      %1 in %2 s").arg(qs(r.output.backend).left(40)).arg(r.output.elapsedSeconds, 0, 'f', 1);
        rows << QStringLiteral("frame            snapshot %1 of %2, every %3%4 cell")
                    .arg(index + 1).arg(r.output.snapshots.size()).arg(r.output.snapshotStride)
                    .arg(r.output.snapshotStride == 1 ? "st" : r.output.snapshotStride == 2 ? "nd" : r.output.snapshotStride == 3 ? "rd" : "th");
        rows << QStringLiteral("boundaries       absorbing layers, %1 cells").arg(r.settings.absorbingCells);
    }
    for (const int s : shown) {
        const Slot& slot = slots_[static_cast<size_t>(s)];
        const RunOutput& out = slot.result->output;
        const QString tag = shown.size() == 2 ? (slot.configuration.role == "engineered" ? QStringLiteral(" [eng]") : QStringLiteral(" [ref]")) : QString();
        if (slot.targetProbe >= 0) {
            const std::vector<double>& p = out.probes[static_cast<size_t>(slot.targetProbe)].pressure;
            const size_t n = std::min(p.size() - 1, static_cast<size_t>(std::max(0.0, simTime_ / out.dt - 1.0)));
            double envelope = 0.0;
            for (size_t i = 0; i <= n; ++i)
                envelope = std::max(envelope, std::abs(p[i]));
            rows << QStringLiteral("target%1   p %2 Pa, largest so far %3 Pa").arg(tag, -6).arg(p[n], 7, 'f', 1).arg(envelope, 0, 'f', 1);
        }
        if (!cinematic && !out.energy.empty()) {
            const auto after = std::upper_bound(out.energyTimes.begin(), out.energyTimes.end(), simTime_);
            const size_t e = after == out.energyTimes.begin() ? 0 : static_cast<size_t>(after - out.energyTimes.begin()) - 1;
            rows << QStringLiteral("energy%1   %2 µJ in the grid, residual %3").arg(tag, -6).arg(out.energy[e] * 1e6, 0, 'f', 3).arg(slot.metrics.energyGrowth, 0, 'e', 1);
        }
        if (inspectionVisible_)
            if (const auto p = inspectedPressure(s))
                rows << QStringLiteral("inspect%1  p %2 Pa, peak of run %3 Pa").arg(tag, -6).arg(*p, 0, 'f', 1).arg(inspectedPeak(s).value_or(0.0), 0, 'f', 1);
    }
    painter.setFont(mono);
    int width = 0;
    for (const QString& row : rows)
        width = std::max(width, painter.fontMetrics().horizontalAdvance(row));
    const int rowHeight = px(22);
    const QRect panel(size.width() - margin - width - px(28), margin, width + px(28), rowHeight * static_cast<int>(rows.size()) + px(18));
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(8, 12, 20, 165));
    painter.drawRoundedRect(panel, px(6), px(6));
    painter.setPen(ink);
    for (int row = 0; row < rows.size(); ++row)
        painter.drawText(panel.left() + px(14), panel.top() + px(26) + row * rowHeight, rows[row]);

    // --- the colour scale (bottom left) ---
    const int barWidth = px(300), barHeight = px(14);
    const QRect bar(margin, size.height() - margin - px(34), barWidth, barHeight);
    const bool isSigned = quantity_ == Quantity::InstantaneousPressure;
    for (int x = 0; x < barWidth; ++x) {
        const float t = static_cast<float>(x) / static_cast<float>(barWidth - 1);
        const float v = isSigned ? 2.0f * t - 1.0f : t;
        Eigen::Vector3f c = isSigned ? render::signedColor(v) : render::magnitudeColor(v);
        if (isSigned)
            c *= std::min(1.0f, 0.15f + std::abs(v));  // as in the volume: quiet is dark
        painter.setPen(toColor(c));
        painter.drawLine(bar.left() + x, bar.top(), bar.left() + x, bar.bottom());
    }
    painter.setPen(dim);
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(bar);
    painter.setFont(small);
    const QString unit = quantity_ == Quantity::Exposure ? QStringLiteral("Pa² s") : QStringLiteral("Pa");
    painter.setPen(ink);
    painter.drawText(bar.left(), bar.top() - px(8), QString::fromUtf8(quantityName(quantity_)) + QStringLiteral(", ") + unit + QStringLiteral(" (clipped beyond the scale)"));
    painter.drawText(bar.left(), bar.bottom() + px(20), isSigned ? QStringLiteral("−%1").arg(scale_, 0, 'g', 3) : QStringLiteral("0"));
    const QString top = isSigned ? QStringLiteral("+%1").arg(scale_, 0, 'g', 3) : QStringLiteral("%1").arg(scale_, 0, 'g', 3);
    painter.drawText(bar.right() - painter.fontMetrics().horizontalAdvance(top), bar.bottom() + px(20), top);
    if (isSigned)
        painter.drawText(bar.center().x() - px(4), bar.bottom() + px(20), QStringLiteral("0"));

    // --- the stage (bottom centre) ---
    const QString stage = stageText();
    if (!stage.isEmpty() && quantity_ == Quantity::InstantaneousPressure) {
        painter.setFont(normal);
        const int w = painter.fontMetrics().horizontalAdvance(stage) + px(36);
        const QRect box((size.width() - w) / 2, size.height() - margin - px(40), w, px(36));
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(8, 12, 20, 170));
        painter.drawRoundedRect(box, px(18), px(18));
        painter.setPen(accent);
        painter.drawText(box, Qt::AlignCenter, stage);
    }

    // --- analytical: the target's pressure over time and the measured comparison ---
    if (mode_ == Mode::Analytical || mode_ == Mode::Engineering) {
        const QRect plot(size.width() - margin - px(430), size.height() - margin - px(190), px(430), px(150));
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(8, 12, 20, 180));
        painter.drawRoundedRect(plot.adjusted(-px(10), -px(30), px(10), px(34)), px(6), px(6));
        double fullScale = 0.0;
        for (const int s : shown) {
            const Slot& slot = slots_[static_cast<size_t>(s)];
            if (slot.targetProbe >= 0)
                for (const double p : slot.result->output.probes[static_cast<size_t>(slot.targetProbe)].pressure)
                    fullScale = std::max(fullScale, std::abs(p));
        }
        painter.setFont(small);
        painter.setPen(ink);
        painter.drawText(plot.left(), plot.top() - px(10), QStringLiteral("pressure at the target centre, Pa (probe recording, every time step)"));
        painter.setPen(QPen(dim, 1));
        painter.drawLine(plot.left(), plot.center().y(), plot.right(), plot.center().y());
        painter.drawText(plot.left(), plot.bottom() + px(22), QStringLiteral("0"));
        const QString end = timeText(duration());
        painter.drawText(plot.right() - painter.fontMetrics().horizontalAdvance(end), plot.bottom() + px(22), end);
        painter.drawText(plot.left() + px(40), plot.bottom() + px(22), QStringLiteral("± %1 Pa full scale").arg(fullScale, 0, 'g', 3));
        if (fullScale > 0.0) {
            for (const int s : shown) {
                const Slot& slot = slots_[static_cast<size_t>(s)];
                if (slot.targetProbe < 0)
                    continue;
                const std::vector<double>& p = slot.result->output.probes[static_cast<size_t>(slot.targetProbe)].pressure;
                QPainterPath path;
                const size_t stride = std::max<size_t>(1, p.size() / static_cast<size_t>(plot.width() * 2));
                for (size_t n = 0; n < p.size(); n += stride) {
                    const QPointF q(plot.left() + plot.width() * static_cast<double>(n) / static_cast<double>(p.size() - 1),
                                    plot.center().y() - 0.5 * plot.height() * p[n] / fullScale);
                    n == 0 ? path.moveTo(q) : path.lineTo(q);
                }
                painter.setPen(QPen(slot.configuration.role == "engineered" ? accent : QColor(120, 200, 255), 1.3));
                painter.drawPath(path);
            }
            const double x = plot.left() + plot.width() * (duration() > 0.0 ? simTime_ / duration() : 0.0);
            painter.setPen(QPen(ink, 1, Qt::DashLine));
            painter.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
        }
    }
    if (mode_ == Mode::Analytical) {
        // The measured comparison, one column per configuration shown.
        QStringList table;
        QString header = QStringLiteral("%1").arg(QStringLiteral("measured (whole run)"), -30);
        for (const int s : shown)
            header += QStringLiteral("%1").arg(slots_[static_cast<size_t>(s)].configuration.role == "engineered" ? QStringLiteral("engineered") : QStringLiteral("reference"), 13);
        table << header;
        const auto row = [&](const QString& name, const std::function<QString(const TransientMetrics&)>& value) {
            QString text = QStringLiteral("%1").arg(name, -30);
            for (const int s : shown)
                text += QStringLiteral("%1").arg(slots_[static_cast<size_t>(s)].metrics.valid ? value(slots_[static_cast<size_t>(s)].metrics) : QStringLiteral("-"), 13);
            table << text;
        };
        const auto number = [](double v, int digits = 3) { return QString::number(v, 'g', digits); };
        row(QStringLiteral("peak pressure, Pa"), [&](const TransientMetrics& m) { return number(m.peak, 4); });
        row(QStringLiteral("  its distance to target, mm"), [&](const TransientMetrics& m) { return number(m.peakToTarget * 1e3); });
        row(QStringLiteral("target: largest |p|, Pa"), [&](const TransientMetrics& m) { return number(m.targetPeak, 4); });
        row(QStringLiteral("target: mean peak |p|, Pa"), [&](const TransientMetrics& m) { return number(m.targetMeanPeak, 4); });
        row(QStringLiteral("target: exposure, Pa² s"), [&](const TransientMetrics& m) { return number(m.targetMeanExposure); });
        row(QStringLiteral("share of plane exposure in it"), [&](const TransientMetrics& m) { return number(m.concentration); });
        row(QStringLiteral("spot width along axis, mm"), [&](const TransientMetrics& m) { return m.focalWidth[0] > 0.0 ? number(m.focalWidth[0] * 1e3) : QStringLiteral("unbounded"); });
        row(QStringLiteral("spot width across, mm"), [&](const TransientMetrics& m) { return m.focalWidth[1] > 0.0 ? number(m.focalWidth[1] * 1e3) : QStringLiteral("unbounded"); });
        row(QStringLiteral("highest sidelobe, dB"), [&](const TransientMetrics& m) { return m.hasSidelobe ? number(m.sidelobeLevel) : QStringLiteral("none"); });
        row(QStringLiteral("energy left at the end"), [&](const TransientMetrics& m) { return number(m.energyFinalFraction, 2); });
        row(QStringLiteral("energy residual (growth)"), [&](const TransientMetrics& m) { return number(m.energyGrowth, 2); });
        painter.setFont(mono);
        int tableWidth = 0;
        for (const QString& t : table)
            tableWidth = std::max(tableWidth, painter.fontMetrics().horizontalAdvance(t));
        const QRect box(margin, margin + px(110), tableWidth + px(28), rowHeight * static_cast<int>(table.size()) + px(18));
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(8, 12, 20, 180));
        painter.drawRoundedRect(box, px(6), px(6));
        for (int t = 0; t < table.size(); ++t) {
            painter.setPen(t == 0 ? accent : ink);
            painter.drawText(box.left() + px(14), box.top() + px(26) + t * rowHeight, table[t]);
        }
    }
    if (mode_ == Mode::Engineering) {
        // Names at the places they belong to.
        painter.setFont(small);
        const Vec3 offset = offsetOf(shown.back());
        const auto label = [&](const Vec3& world, const QString& text, const QColor& color) {
            QPointF at;
            if (!viewport_->project(world + offset, at))
                return;
            painter.setPen(color);
            painter.drawText(at + QPointF(px(8), -px(6)), text);
        };
        if (auto request = metricsRequestOf(document_->project(), *experiment_)) {
            label(request.value().sources.front(), QStringLiteral("source"), ink);
            label(request.value().target, QStringLiteral("target region, r = %1 mm").arg(request.value().targetRadius * 1e3, 0, 'f', 1), accent);
        }
        for (const ProbeTrace& probe : r.output.probes)
            label(probe.position, qs(probe.label), QColor(140, 242, 166));
        if (experiment_->structureRadius > 0.0)
            label(experiment_->structureCentre + Vec3(0.0, 0.0, experiment_->structureRadius),
                  QStringLiteral("structure, r = %1 mm; %2 materials").arg(experiment_->structureRadius * 1e3, 0, 'f', 1).arg(lead.materials.size() - 1), QColor(180, 230, 242));
    }
}

// --- Demo Studio ------------------------------------------------------------------------------

Status WaveAnimationController::demoStep(const json& p, const QString& runDirectory, json& result, bool& waits)
{
    waits = false;
    const std::string op = p.value("op", std::string());
    if (!experiment_)
        return Status::failure("the project has no wave experiment: " + experimentProblem_.toStdString());
    const auto pose = [&](const json& c) {
        render::CameraPose q = render::CameraPose::of(viewport_->camera());
        if (c.contains("yaw"))
            q.yaw = c["yaw"].get<double>() * kPi / 180.0;
        if (c.contains("pitch"))
            q.pitch = c["pitch"].get<double>() * kPi / 180.0;
        if (c.contains("distance"))
            q.distance = c["distance"].get<double>();
        if (c.contains("target") && c["target"].is_array() && c["target"].size() == 3)
            q.target = Vec3(c["target"][0].get<double>(), c["target"][1].get<double>(), c["target"][2].get<double>());
        return q;
    };
    if (op == "prepare") {
        if (p.contains("frequencyScale"))
            setFrequencyScale(p["frequencyScale"].get<double>());
        if (p.contains("backend"))
            setBackend(qs(p["backend"].get<std::string>()));
        setCacheEnabled(p.value("cache", true));
        // The plan before anything starts: what would run, cells, steps and memory.
        const std::string plan = planText().toStdString();
        if (!prepare())
            return Status::failure(status_.toStdString());
        const bool wait = p.value("wait", true);
        result = {{"plan", plan}, {"frequencyScale", frequencyScale_}, {"backendRequest", backend_.toStdString()}, {"cache", cacheEnabled_},
                  {"waits", wait}};
        json started = json::array(), cached = json::array();
        if (pending_)
            started.push_back(slots_[static_cast<size_t>(pendingSlot_)].configuration.id);
        for (const int q : queue_)
            started.push_back(slots_[static_cast<size_t>(q)].configuration.id);
        for (size_t s = 0; s < slots_.size(); ++s)
            if (isReady(static_cast<int>(s)))
                cached.push_back(slots_[s].configuration.id);
        result["calculating"] = started;  // in the order they run: the configuration shown first, first
        result["alreadyAvailable"] = cached;
        waits = wait && isPreparing();
        if (!waits)
            result["status"] = isPreparing() ? "calculating in the background: " + status_.toStdString() : status_.toStdString();
        return Status::success();
    }
    if (op == "await") {
        // Waits for the configurations named (all by default) to have current results; their origin goes into the step's record.
        std::string unknown;
        const std::vector<int> wanted = awaitedSlots(p.value("configurations", json::array()), unknown);
        if (!unknown.empty())
            return Status::failure("the experiment has no configuration '" + unknown + "'");
        json origins = json::object();
        bool all = true;
        for (const int s : wanted) {
            all = all && isReady(s);
            origins[slots_[static_cast<size_t>(s)].configuration.id] = originJson(s);
        }
        result = {{"configurations", origins}};
        if (all) {
            result["waited"] = false;
            return Status::success();
        }
        if (!isPreparing())
            return Status::failure("nothing is being calculated for this step to wait for: a 'prepare' step comes first");
        awaited_ = wanted;
        awaiting_ = true;
        waits = true;
        result["waited"] = true;
        if (!active_) {
            viewport_->setOverlay([this](QPainter& painter, const QSize& size) { paintOverlay(painter, size); });
            viewport_->update();
        }
        return Status::success();
    }
    if (op == "move") {
        // The camera alone, over the scene or the presentation: needs no result.
        Segment segment;
        segment.seconds = p.value("seconds", 4.0);
        segment.simFrom = segment.simTo = simTime_;
        if (!p.contains("camera"))
            return Status::failure("a move names the camera pose it goes to");
        segment.camera = pose(p["camera"]);
        result = {{"playbackSeconds", segment.seconds}, {"camera", "eased to the pose; simulated time stands still"}};
        waits = segment.seconds > 0.0;
        playSegment(segment);
        return Status::success();
    }
    if (op == "present") {
        if (!hasResults())
            return Status::failure("nothing has been calculated yet: a 'prepare' step comes first");
        static const std::map<std::string, Mode> modes = {{"cinematic", Mode::Cinematic}, {"engineering", Mode::Engineering}, {"analytical", Mode::Analytical}};
        static const std::map<std::string, Quantity> quantities = {{"pressure", Quantity::InstantaneousPressure}, {"peak", Quantity::PeakPressure},
                                                                   {"exposure", Quantity::Exposure}};
        if (p.contains("mode")) {
            const auto it = modes.find(p["mode"].get<std::string>());
            if (it == modes.end())
                return Status::failure("unknown presentation mode '" + p["mode"].get<std::string>() + "'");
            mode_ = it->second;
            crossSection_ = mode_ == Mode::Analytical;
        }
        if (p.contains("quantity")) {
            const auto it = quantities.find(p["quantity"].get<std::string>());
            if (it == quantities.end())
                return Status::failure("unknown quantity '" + p["quantity"].get<std::string>() + "'");
            quantity_ = it->second;
        }
        if (p.contains("layout"))
            layout_ = p["layout"].get<std::string>() == "side-by-side" ? Layout::SideBySide : Layout::Single;
        if (p.contains("configuration")) {
            const int slot = slotOf(p["configuration"].get<std::string>());
            if (slot < 0)
                return Status::failure("the experiment has no configuration '" + p["configuration"].get<std::string>() + "'");
            shown_ = slot;
        }
        if (p.contains("materialOpacity"))
            materialOpacity_ = std::clamp(p["materialOpacity"].get<double>(), 0.0, 1.0);
        if (p.contains("field"))
            fieldVisible_ = p["field"].get<bool>();
        if (p.contains("cutAway"))
            cutAway_ = p["cutAway"].get<bool>();
        if (p.contains("crossSection"))
            crossSection_ = p["crossSection"].get<bool>();
        if (p.contains("choreography"))
            choreography_ = p["choreography"].get<bool>();
        if (p.contains("timeMs"))
            simTime_ = std::clamp(p["timeMs"].get<double>() * 1e-3, 0.0, duration());
        if (p.contains("timeFraction"))
            simTime_ = std::clamp(p["timeFraction"].get<double>(), 0.0, 1.0) * duration();
        if (p.contains("timeEvent")) {
            const auto t = eventTime(p["timeEvent"].get<std::string>());
            if (!t)
                return Status::failure("the run recorded no event '" + p["timeEvent"].get<std::string>() + "'");
            simTime_ = *t;
        }
        if (p.contains("camera"))
            pose(p["camera"]).applyTo(viewport_->camera());
        updateScale();
        if (!active_)
            setActive(true);
        applyPresentation();
        applyFrame();
        emit changed();
        result = {{"mode", modeName(mode_)}, {"quantity", quantityName(quantity_)}, {"simulatedTimeS", simTime_},
                  {"layout", layout_ == Layout::SideBySide ? "side-by-side" : "single"}};
        return Status::success();
    }
    if (op == "play") {
        if (!active_ || !hasResults())
            return Status::failure("the presentation is not shown: a 'present' step comes first");
        Segment segment;
        segment.seconds = p.value("seconds", 4.0);
        // Simulated times in milliseconds, or as fractions of the run.
        // Simulated times in milliseconds, as fractions of the run, or as events the run recorded.
        std::string unknown;
        const auto time = [&](const char* ms, const char* fraction, const char* event, double fallback) {
            if (p.contains(ms))
                return p[ms].get<double>() * 1e-3;
            if (p.contains(fraction))
                return p[fraction].get<double>() * duration();
            if (p.contains(event)) {
                if (const auto t = eventTime(p[event].get<std::string>()))
                    return *t;
                unknown = p[event].get<std::string>();
            }
            return fallback;
        };
        segment.simFrom = time("fromMs", "fromFraction", "fromEvent", simTime_);
        segment.simTo = time("toMs", "toFraction", "toEvent", segment.simFrom);
        if (!unknown.empty())
            return Status::failure("the run recorded no event '" + unknown + "'");
        if (segment.simTo < segment.simFrom && !p.value("backwards", false))
            return Status::failure("the segment would play simulated time backwards, from " + timeText(segment.simFrom).toStdString() + " to " +
                                   timeText(segment.simTo).toStdString() + " (say \"backwards\": true if that is meant)");
        if (p.contains("camera"))
            segment.camera = pose(p["camera"]);
        result = {{"playbackSeconds", segment.seconds}, {"simulatedFromS", segment.simFrom}, {"simulatedToS", segment.simTo},
                  {"tempo", segmentTimeScale_}};
        waits = segment.seconds > 0.0;
        playSegment(segment);
        result["playback"] = playbackText().toStdString();  // the true rate the overlay states during the segment
        return Status::success();
    }
    if (op == "export") {
        const std::string file = p.value("file", std::string("wave-experiment.json"));
        if (!hasResults())
            return Status::failure("nothing has been calculated yet");
        const QString path = QDir(runDirectory).absoluteFilePath(qs(file));
        QFile out(path);
        if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return Status::failure("the report could not be written");
        const QByteArray bytes = QByteArray::fromStdString(report().dump(2));
        out.write(bytes);
        out.close();
        result = {{"file", file}, {"method", "wave-experiment.report"}, {"bytes", bytes.size()}, {"sha256", demo::sha256OfFile(path.toStdString())},
                  {"exported", true}};
        return Status::success();
    }
    if (op == "expect") {
        // Checks of what was calculated - never of who "won".
        const int a = slotOf("reference"), b = slotOf("engineered");
        if (a < 0 || b < 0 || !slots_[static_cast<size_t>(a)].result || !slots_[static_cast<size_t>(b)].result)
            return Status::failure("both configurations must have been calculated");
        const Slot& ref = slots_[static_cast<size_t>(a)];
        const Slot& eng = slots_[static_cast<size_t>(b)];
        const std::string difference = comparability(*ref.result, *eng.result);
        if (!difference.empty())
            return Status::failure("the two runs are not comparable: " + difference);
        if (!ref.metrics.valid || !eng.metrics.valid)
            return Status::failure("the metrics are not available: " + ref.metrics.problem + eng.metrics.problem);
        if (ref.stale || eng.stale)
            return Status::failure("the results are stale");
        const double residual = std::max(ref.metrics.energyGrowth, eng.metrics.energyGrowth);
        if (residual > p.value("maxEnergyResidual", 1e-6))
            return Status::failure("the energy of a passive run grew by " + std::to_string(residual) + " of its maximum");
        result = {{"comparable", true}, {"energyResidual", residual}, {"referencePeakPa", ref.metrics.peak}, {"engineeredPeakPa", eng.metrics.peak},
                  {"referenceTargetMeanPeakPa", ref.metrics.targetMeanPeak}, {"engineeredTargetMeanPeakPa", eng.metrics.targetMeanPeak}};
        return Status::success();
    }
    if (op == "close") {
        setActive(false);
        return Status::success();
    }
    return Status::failure("unknown animate operation '" + op + "'");
}
