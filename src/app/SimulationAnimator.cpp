#include "SimulationAnimator.h"

#include "AcousticController.h"
#include "MainWindow.h"
#include "MechanicsController.h"
#include "PresentationOverlay.h"
#include "ViewportWidget.h"
#include "VisualizationWorkspace.h"
#include "mechanics/DisplayMesh.h"
#include "visualization/Exploration.h"

#include <QEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QWidget>

#include <algorithm>
#include <cmath>
#include <limits>

using namespace resonant;
using namespace resonant::demo;
namespace vis = resonant::visualization;
using json = nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr std::size_t kSampleBound = 600;  // samples recorded in full; beyond, every tenth and the last

QString qs(const std::string& s)
{
    return QString::fromStdString(s);
}

double distanceOfPhases(double a, double b)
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

}  // namespace

// The clock's statement and graph, painted over the window where the viewport is.
class SimulationClockOverlay : public QWidget {
public:
    SimulationClockOverlay(QWidget* host, SimulationAnimator& animator) : QWidget(host), host_(host), animator_(animator)
    {
        setObjectName(QStringLiteral("simulationClockOverlay"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        host_->installEventFilter(this);
        hide();
    }
    void present()
    {
        setGeometry(host_->rect());
        show();
        raise();
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        animator_.paint(painter);
    }
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched == host_ && event->type() == QEvent::Resize)
            setGeometry(host_->rect());
        return QWidget::eventFilter(watched, event);
    }

private:
    QWidget* host_;
    SimulationAnimator& animator_;
};

SimulationAnimator::SimulationAnimator(MainWindow& window, QObject* parent) : QObject(parent), window_(window)
{
    timer_.setInterval(16);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &SimulationAnimator::tick);
    bool ok = false;
    const double faster = qEnvironmentVariable("RESONANT_WAVE_PLAYBACK_SCALE").toDouble(&ok);
    if (ok && faster > 0.0)
        timeScale_ = faster;
    overlay_ = new SimulationClockOverlay(&window_, *this);
}

SimulationAnimator::~SimulationAnimator() = default;

bool SimulationAnimator::overlayShown() const
{
    return overlay_ && overlay_->isVisible();
}

Status SimulationAnimator::prepare(const json& params)
{
    auto planned = playbackPlanFromJson(params);
    if (!planned)
        return Status::failure(planned.message());
    AnimationPlan plan = planned.take();
    VisualizationWorkspace& ws = window_.visualization();
    MechanicsController& mechanics = window_.mechanics();
    AcousticController& acoustics = window_.acoustics();
    json participants = json::array();
    json stopped = json::array();

    // --- the structure (the mechanics view) ---
    structure_ = -1;
    structureNature_.clear();
    snapshotTimes_.clear();
    harmonicItem_ = -1;
    shownMode_ = -2;
    structureScale_ = 0.0;
    const int index = plan.result >= 0 ? plan.result : mechanics.displayedIndex();
    if (plan.result >= 0 && plan.result >= static_cast<int>(mechanics.results().size()))
        return Status::failure("there is no structural result " + std::to_string(plan.result));
    const mechanics::StructuralResult* r = index >= 0 && index < static_cast<int>(mechanics.results().size()) ? mechanics.results()[static_cast<size_t>(index)].get() : nullptr;
    bool structureDriven = false;
    if (plan.kind == AnimationKind::Transient && r && r->transient && !r->transient->snapshotTimes.empty()) {
        structureDriven = true;
        structureNature_ = "transient";
        snapshotTimes_ = r->transient->snapshotTimes;
        // One magnification for the whole animation, from its largest displacement: a larger displacement looks larger.
        const mechanics::StructuralModel& model = *r->study->model;
        double largest = 0.0;
        std::size_t at = 0;
        for (std::size_t k = 0; k < r->transient->snapshots.size(); ++k)
            for (size_t n = 0; n < model.nodes.size(); ++n) {
                const double v = model.translation(r->transient->snapshots[k], n).norm();
                if (v > largest) {
                    largest = v;
                    at = k;
                }
            }
        structureScale_ = mechanics::automaticScale(model, r->transient->snapshots[at]);
    } else if (plan.kind == AnimationKind::Harmonic && r && r->harmonic && !r->harmonic->frequenciesHz.empty()) {
        structureDriven = true;
        structureNature_ = "harmonic";
        const auto& f = r->harmonic->frequenciesHz;
        if (plan.frequencyHz > 0.0) {
            // The frequency selected: the computed one nearest to it, said as it is.
            std::size_t best = 0;
            for (std::size_t k = 1; k < f.size(); ++k)
                if (std::abs(f[k] - plan.frequencyHz) < std::abs(f[best] - plan.frequencyHz))
                    best = k;
            harmonicItem_ = static_cast<int>(best);
            participants.push_back({{"id", "structure"}, {"selected", plan.frequencyHz}, {"computed", f[best]}});
        } else {
            harmonicItem_ = index == mechanics.displayedIndex() ? mechanics.displayedItem() : 0;
        }
        plan.frequencyHz = f[static_cast<std::size_t>(harmonicItem_)];
    } else if (plan.kind == AnimationKind::Modal && plan.dataset.empty()) {
        if (!r || !r->modal || r->modal->modes.empty())
            return Status::failure("a modal animation needs a modal result shown (run mechanics.modal and show it) or a mode dataset of the visualization workspace");
        structureDriven = true;
        structureNature_ = "modal";
        for (AnimatedMode& m : plan.modes) {
            if (m.number > static_cast<int>(r->modal->modes.size()))
                return Status::failure("the modal result has " + std::to_string(r->modal->modes.size()) + " modes, not " + std::to_string(m.number));
            m.frequencyHz = r->modal->modes[static_cast<size_t>(m.number - 1)].frequencyHz;
        }
    } else if (plan.result >= 0) {
        return Status::failure("structural result " + std::to_string(plan.result) + " is not a " + std::string(toString(plan.kind)) + " result");
    }
    if (structureDriven)
        structure_ = index;

    // --- the workspace's layers ---
    drives_ = planLayerDrives(plan, ws.stack(), ws.registry());
    if (plan.kind == AnimationKind::Harmonic && !(plan.frequencyHz > 0.0)) {
        // The frequency of the data: the dataset named, a layer's, the acoustic field's.
        if (!plan.dataset.empty())
            if (const auto d = ws.registry().field(plan.dataset); d && d->metadata.time.kind == vis::TimeKind::Harmonic)
                plan.frequencyHz = d->metadata.time.frequencyHz;
        if (!(plan.frequencyHz > 0.0) && !drives_.frequencies.empty())
            plan.frequencyHz = drives_.frequencies.front();
        if (!(plan.frequencyHz > 0.0) && acoustics.displayedResult())
            plan.frequencyHz = acoustics.displayedResult()->frequencyHz;
        drives_ = planLayerDrives(plan, ws.stack(), ws.registry());
    }
    if (plan.kind == AnimationKind::Modal && !plan.dataset.empty()) {
        // A mode of the visualization workspace (a Bloch mode, a mode shape imported): one mode, its frequency.
        const auto d = ws.registry().field(plan.dataset);
        if (!d)
            return Status::failure("the visualization has no dataset '" + plan.dataset + "'");
        if (temporalNature(d->metadata) != TemporalNature::Modal)
            return Status::failure("'" + plan.dataset + "' is not a mode shape (" + std::string(toString(temporalNature(d->metadata))) + " data)");
        plan.modes = {{plan.modes.empty() ? 1 : plan.modes.front().number, d->metadata.time.frequencyHz}};
        drives_ = planLayerDrives(plan, ws.stack(), ws.registry());
    }
    if (plan.kind == AnimationKind::Harmonic && !plan.dataset.empty()) {
        const auto d = ws.registry().field(plan.dataset);
        if (!d)
            return Status::failure("the visualization has no dataset '" + plan.dataset + "'");
        if (temporalNature(d->metadata) != TemporalNature::Harmonic)
            return Status::failure("'" + plan.dataset + "' is not a time-harmonic solution (" + std::string(toString(temporalNature(d->metadata))) + " data)");
        if (std::abs(d->metadata.time.frequencyHz - plan.frequencyHz) > 1e-6 * plan.frequencyHz)
            return Status::failure("'" + plan.dataset + "' is at " + std::to_string(d->metadata.time.frequencyHz) + " Hz, the animation at " +
                                   std::to_string(plan.frequencyHz) + " Hz");
    }
    if (!drives_.problems.empty()) {
        std::string all;
        for (const std::string& p : drives_.problems)
            all += (all.empty() ? "" : "; ") + p;
        return Status::failure(all);
    }

    // --- the acoustic field view ---
    acoustic_ = plan.kind == AnimationKind::Harmonic && acoustics.displayedResult() &&
                std::abs(acoustics.displayedResult()->frequencyHz - plan.frequencyHz) <= 1e-6 * plan.frequencyHz;

    // --- the transient range: what every driven participant covers ---
    if (plan.kind == AnimationKind::Transient) {
        bool any = drives_.hasRange;
        double first = drives_.first, last = drives_.last;
        if (structure_ >= 0) {
            first = any ? std::max(first, snapshotTimes_.front()) : snapshotTimes_.front();
            last = any ? std::min(last, snapshotTimes_.back()) : snapshotTimes_.back();
            any = true;
        }
        if (!any)
            return Status::failure("nothing to play in simulated time: no layer follows the scene's time on a transient series, and no transient "
                                   "structural result is shown");
        const double eps = 1e-12 * std::max(1.0, std::abs(last));
        const double from = plan.from.value_or(first), to = plan.to.value_or(last);
        if (from < first - eps || to > last + eps || !(to > from))
            return Status::failure("the animation plays " + std::to_string(from) + " s to " + std::to_string(to) + " s; every participant covers only " +
                                   std::to_string(first) + " s to " + std::to_string(last) + " s");
        plan.from = from;
        plan.to = to;
        if (plan.seconds > 0.0)
            plan.rate = (to - from) / plan.seconds;
    }

    // --- the phase reference at a point ---
    if (plan.referencePoint) {
        std::string id = !plan.referenceDataset.empty() ? plan.referenceDataset : plan.dataset;
        if (id.empty())
            for (const LayerDrive& d : drives_.layers)
                if (d.mode == LayerDriveMode::Phase) {
                    id = d.dataset;
                    break;
                }
        const auto d = id.empty() ? nullptr : ws.registry().field(id);
        if (!d || d->metadata.time.kind != vis::TimeKind::Harmonic)
            return Status::failure("a phase reference at a point reads a time-harmonic dataset or a mode of the visualization workspace" +
                                   (id.empty() ? std::string() : " ('" + id + "' is not one)"));
        const vis::Probe probed = vis::probe({d.get()}, *plan.referencePoint, 0.0);
        if (probed.readings.empty() || !probed.readings[0].valid || probed.readings[0].values.empty())
            return Status::failure("'" + id + "' has no value at the phase reference's point");
        const std::complex<double> x = probed.readings[0].values[0];
        plan.phaseReference = std::arg(x);  // Re{X e^{j(omega t - reference)}} = abs(X) cos(omega t): it peaks at omega t = 0
        const Vec3& at = *plan.referencePoint;
        plan.referenceLabel = "the phase of '" + id + "' at (" + std::to_string(at.x()) + ", " + std::to_string(at.y()) + ", " + std::to_string(at.z()) +
                              ") m, which peaks at omega t = 0";
    }
    if (Status s = plan.validate(); !s)
        return s;

    // --- the graph ---
    graph_.reset();
    cursor_.reset();
    if (params.contains("graph")) {
        const json g = params["graph"];
        const std::string id = g.value("dataset", std::string());
        const auto d = ws.registry().field(id);
        if (!d)
            return Status::failure("the graph's dataset '" + id + "' is not in the visualization workspace");
        const TemporalNature nature = temporalNature(d->metadata);
        const bool fits = (plan.kind == AnimationKind::Transient && nature == TemporalNature::Transient) ||
                          (plan.kind == AnimationKind::Harmonic && (nature == TemporalNature::Harmonic || nature == TemporalNature::Reconstructed)) ||
                          (plan.kind == AnimationKind::Modal && nature == TemporalNature::Modal);
        if (!fits)
            return Status::failure("the graph's dataset '" + id + "' is " + std::string(toString(nature)) + " data: a " + std::string(toString(plan.kind)) +
                                   " clock cannot drive it");
        const json point = g["point"];
        auto graph = clockGraph(*d, Vec3(point[0].get<double>(), point[1].get<double>(), point[2].get<double>()), g.value("component", 0));
        if (!graph)
            return Status::failure(graph.message());
        graph_ = graph.take();
        graph_->dataset = id;
    }

    // --- nothing runs on another clock while this plays ---
    if (mechanics.isAnimating()) {
        mechanics.setAnimating(false);
        stopped.push_back("the mechanics view's own animation");
    }
    if (acoustics.isAnimating()) {
        acoustics.setAnimating(false);
        stopped.push_back("the acoustic field view's own animation");
    }

    plan_ = plan;
    json layers = json::array();
    for (const LayerDrive& d : drives_.layers) {
        json l = {{"layer", d.layer}, {"dataset", d.dataset}, {"nature", std::string(toString(d.nature))}, {"drive", std::string(toString(d.mode))}};
        if (!d.note.empty())
            l["note"] = d.note;
        layers.push_back(l);
    }
    if (structure_ >= 0) {
        json s = {{"id", "structure"}, {"result", structure_}, {"nature", structureNature_},
                  {"referenceGeometry", "the undeformed shape is outlined"}};
        if (structureScale_ > 0.0)
            s["magnification"] = structureScale_;
        for (const json& p : participants)
            if (p["id"] == "structure")
                s.update(p);
        participants = json::array({s});
    } else {
        participants = json::array();
    }
    if (acoustic_)
        participants.push_back({{"id", "acoustic-field"}, {"nature", "harmonic"}, {"frequency", acoustics.displayedResult()->frequencyHz}});
    if (graph_)
        participants.push_back({{"id", "graph"}, {"dataset", graph_->dataset}, {"note", graph_->note}, {"points", graph_->x.size()}});
    record_ = {{"plan", plan_.toJson()}, {"layers", layers}, {"participants", participants}, {"stopped", stopped}, {"samples", json::array()}};
    overlayWanted_ = params.value("overlay", true);
    return Status::success();
}

Status SimulationAnimator::play(const json& params)
{
    stop();
    problem_.clear();
    samplesSeen_ = 0;
    if (Status s = prepare(params); !s)
        return s;
    length_ = plan_.playbackSeconds();
    elapsed_ = 0.0;
    playing_ = true;
    if (overlayWanted_)
        static_cast<SimulationClockOverlay*>(overlay_)->present();
    else
        overlay_->hide();
    apply(0.0);
    clock_.start();
    clockAtLastTick_ = 0.0;
    timer_.start();
    return Status::success();
}

void SimulationAnimator::stop()
{
    timer_.stop();
    playing_ = false;
}

void SimulationAnimator::close()
{
    stop();
    if (overlay_)
        overlay_->hide();
}

void SimulationAnimator::setFrameLocked(bool locked)
{
    frameLocked_ = locked;
    if (!locked && playing_) {
        clock_.start();
        clockAtLastTick_ = 0.0;
    }
}

void SimulationAnimator::tick()
{
    if (!playing_) {
        timer_.stop();
        return;
    }
    // Measured from the previous tick's reading of one running clock: the ticks add up to the wall-clock time.
    const double now = static_cast<double>(clock_.nsecsElapsed()) * 1e-9;
    const double step = now - clockAtLastTick_;
    clockAtLastTick_ = now;
    if (frameLocked_)
        return;  // the recording's frames move it
    advance(step);
}

void SimulationAnimator::advance(double playbackSeconds)
{
    if (!playing_)
        return;
    elapsed_ = std::min(length_, elapsed_ + std::max(0.0, playbackSeconds) * timeScale_);
    // Frames of 1/fps add up to the length only to the last bit: within that, it has ended.
    if (elapsed_ >= length_ * (1.0 - 1e-12) - 1e-12)
        elapsed_ = length_;
    apply(elapsed_);
    if (elapsed_ >= length_) {
        stop();
        record_["ok"] = problem_.isEmpty();
        emit finished();
    }
}

Status SimulationAnimator::showEnd(const json& params)
{
    stop();
    problem_.clear();
    samplesSeen_ = 0;
    if (Status s = prepare(params); !s)
        return s;
    length_ = elapsed_ = plan_.playbackSeconds();
    if (overlayWanted_)
        static_cast<SimulationClockOverlay*>(overlay_)->present();
    else
        overlay_->hide();
    apply(length_);
    return Status::success();
}

void SimulationAnimator::setStructureItem(int item)
{
    MechanicsController& mechanics = window_.mechanics();
    if (mechanics.displayedIndex() != structure_ || mechanics.displayedItem() != item)
        mechanics.display(structure_, item);
}

void SimulationAnimator::apply(double playback)
{
    reading_ = readClock(plan_, playback);
    VisualizationWorkspace& ws = window_.visualization();
    if (const auto t = sceneTimeAt(drives_, reading_))
        ws.setTime(*t);
    for (const vis::Layer& l : drivenLayers(drives_, reading_, plan_, ws.stack()))
        if (Status s = ws.updateLayer(l); !s && problem_.isEmpty())
            problem_ = qs("layer '" + l.id + "': " + s.message());
    MechanicsController& mechanics = window_.mechanics();
    if (structure_ >= 0) {
        if (plan_.kind == AnimationKind::Transient) {
            setStructureItem(static_cast<int>(atOrBefore(snapshotTimes_, reading_.time)));
            if (structureScale_ > 0.0 && (mechanics.automaticScale() || mechanics.scaleFactor() != structureScale_))
                mechanics.setScale(false, structureScale_);
        } else if (plan_.kind == AnimationKind::Harmonic) {
            if (mechanics.displayedIndex() != structure_ || mechanics.displayedItem() != harmonicItem_) {
                mechanics.display(structure_, harmonicItem_);
                mechanics.setScale(true, 0.0);
                if (plan_.amplitudeScale != 1.0)
                    mechanics.setScale(false, mechanics.scaleFactor() * plan_.amplitudeScale);
            }
            mechanics.setPhase(reading_.applied);
        } else {
            if (shownMode_ != reading_.mode) {
                shownMode_ = reading_.mode;
                mechanics.display(structure_, plan_.modes[static_cast<size_t>(reading_.mode)].number - 1);
                mechanics.setScale(true, 0.0);
                if (plan_.amplitudeScale != 1.0)
                    mechanics.setScale(false, mechanics.scaleFactor() * plan_.amplitudeScale);
            }
            mechanics.setPhase(reading_.applied);
        }
    }
    if (acoustic_)
        window_.acoustics().setAnimationPhase(reading_.applied);
    if (graph_)
        cursor_ = demo::graphCursor(*graph_, reading_);
    readBack();
    if (overlay_ && overlay_->isVisible())
        overlay_->update();
}

void SimulationAnimator::readBack()
{
    VisualizationWorkspace& ws = window_.visualization();
    MechanicsController& mechanics = window_.mechanics();
    sample_ = ClockSample{};
    sample_.clock = reading_;
    sample_.participants = readLayers(drives_, reading_, ws.time(), ws.stack(), ws.registry());
    if (const auto t = sceneTimeAt(drives_, reading_); t && std::abs(ws.time() - *t) > 0.0) {
        ParticipantReading p;
        p.id = "scene-time";
        p.kind = "field";
        p.drive = "time";
        p.time = ws.time();
        p.agrees = false;
        p.problem = "the workspace shows " + std::to_string(ws.time()) + " s";
        sample_.participants.push_back(p);
    }
    if (structure_ >= 0) {
        ParticipantReading p;
        p.id = "structure";
        p.kind = "deformation";
        p.nature = structureNature_;
        p.frame = mechanics.displayedItem();
        if (mechanics.displayedIndex() != structure_) {
            p.agrees = false;
            p.problem = "the mechanics view shows another result";
        } else if (plan_.kind == AnimationKind::Transient) {
            p.drive = "time";
            const std::size_t expected = atOrBefore(snapshotTimes_, reading_.time);
            p.time = p.frame >= 0 && p.frame < static_cast<long long>(snapshotTimes_.size()) ? snapshotTimes_[static_cast<size_t>(p.frame)] : -1.0;
            if (p.frame != static_cast<long long>(expected)) {
                p.agrees = false;
                p.problem = "shows snapshot " + std::to_string(p.frame) + ", the clock's is " + std::to_string(expected);
            } else if (reading_.time < snapshotTimes_.front() - 1e-15 || reading_.time > snapshotTimes_.back() * (1.0 + 1e-12) + 1e-15) {
                p.agrees = false;
                p.problem = "the clock is outside the transient's snapshots";
            }
        } else {
            p.drive = "phase";
            p.phase = mechanics.phase();
            const int item = plan_.kind == AnimationKind::Harmonic ? harmonicItem_ : plan_.modes[static_cast<size_t>(reading_.mode)].number - 1;
            if (p.frame != item || distanceOfPhases(mechanics.phase(), reading_.applied) > 1e-9) {
                p.agrees = false;
                p.problem = "shows item " + std::to_string(p.frame) + " at another phase than the clock";
            }
        }
        sample_.participants.push_back(p);
    }
    if (acoustic_) {
        ParticipantReading p;
        p.id = "acoustic-field";
        p.kind = "field";
        p.nature = "harmonic";
        p.drive = "phase";
        p.phase = window_.acoustics().display().animationPhase;
        if (distanceOfPhases(p.phase, reading_.applied) > 1e-9) {
            p.agrees = false;
            p.problem = "the acoustic field view shows another phase";
        }
        sample_.participants.push_back(p);
    }
    if (graph_ && cursor_) {
        ParticipantReading p;
        p.id = "graph:" + graph_->dataset;
        p.kind = "graph";
        p.nature = std::string(toString(temporalNature(ws.registry().field(graph_->dataset) ? ws.registry().field(graph_->dataset)->metadata : vis::Metadata{})));
        p.drive = graph_->phaseAxis ? "phase" : "time";
        p.value = cursor_->second;
        if (graph_->phaseAxis) {
            p.phase = cursor_->first * kPi / 180.0;
            p.agrees = distanceOfPhases(p.phase, reading_.applied) <= 1e-9;
        } else {
            p.time = cursor_->first;
            p.agrees = p.time == reading_.time;
            // The graph and the field show the same instant: the value under the cursor is the field's at the point, at the scene's time.
            if (const auto d = ws.registry().field(graph_->dataset); d && p.agrees && d->metadata.time.kind == vis::TimeKind::Series) {
                const vis::Probe probed = vis::probe({d.get()}, graph_->point, ws.time());
                if (!probed.readings.empty() && probed.readings[0].valid) {
                    const double field = probed.readings[0].values[static_cast<size_t>(graph_->component)].real();
                    if (std::abs(field - p.value) > 1e-12 * std::max(1.0, std::abs(field))) {
                        p.agrees = false;
                        p.problem = "the graph reads " + std::to_string(p.value) + ", the field at its point " + std::to_string(field);
                    }
                }
            }
        }
        if (!p.agrees && p.problem.empty())
            p.problem = "the cursor is not at the clock";
        sample_.participants.push_back(p);
    }
    if (!sample_.ok() && problem_.isEmpty())
        for (const ParticipantReading& p : sample_.participants)
            if (!p.agrees) {
                problem_ = qs(p.id + ": " + p.problem);
                break;
            }
    // Every sample up to a bound, then every tenth, and always the last.
    json& samples = record_["samples"];
    const bool last = reading_.playback >= plan_.playbackSeconds();
    if (samples.size() < kSampleBound || samplesSeen_ % 10 == 0 || last)
        samples.push_back(sample_.toJson());
    ++samplesSeen_;
    record_["sampled"] = samplesSeen_;
}

void SimulationAnimator::paint(QPainter& p) const
{
    // Over the viewport: the clock's headline, its statement and what the data are, top left; the graph bottom right.
    ViewportWidget& viewport = window_.viewport();
    if (!viewport.isVisible())
        return;
    const QRectF area(QRectF(viewport.mapTo(&window_, QPoint(0, 0)), QSizeF(viewport.size())));
    const presentation::Look l = presentation::lookFor(window_.font(), viewport.size());
    QString clock;
    if (plan_.kind == AnimationKind::Transient)
        clock = QStringLiteral("t = %1  (simulated)").arg(presentation::si(reading_.time, QStringLiteral("s"), 4));
    else
        clock = QStringLiteral("ωt = %1°   f = %2").arg(reading_.phase * 180.0 / kPi, 0, 'f', 1).arg(presentation::si(reading_.frequencyHz, QStringLiteral("Hz"), 5));
    const TemporalNature nature = plan_.kind == AnimationKind::Transient  ? TemporalNature::Transient
                                  : plan_.kind == AnimationKind::Harmonic ? TemporalNature::Harmonic
                                                                          : TemporalNature::Modal;
    QString scale;
    if (plan_.kind != AnimationKind::Transient && plan_.amplitudeScale != 1.0)
        scale = QStringLiteral("Amplitude drawn x%1 of the computed one").arg(plan_.amplitudeScale, 0, 'g', 4);
    if (structure_ >= 0)
        scale += (scale.isEmpty() ? QString() : QStringLiteral("; ")) + QStringLiteral("deformation magnified x%1 (the undeformed shape outlined)")
                                                                          .arg(window_.mechanics().scaleFactor(), 0, 'g', 4);
    const double width = std::min(area.width() * 0.46, static_cast<double>(l.px(560)));
    QFontMetricsF small(l.small);
    const QString statement = QString::fromUtf8(natureStatement(nature).c_str());
    const QRectF wrapped = small.boundingRect(QRectF(0, 0, width - 2 * l.px(12), 1e6), Qt::TextWordWrap, statement);
    const QRectF wrappedScale = scale.isEmpty() ? QRectF() : small.boundingRect(QRectF(0, 0, width - 2 * l.px(12), 1e6), Qt::TextWordWrap, scale);
    const double height = l.px(12) * 2 + QFontMetricsF(l.normal).height() * 2.2 + wrapped.height() + wrappedScale.height() + l.px(6);
    const QRectF box(area.left() + l.px(16), area.top() + l.px(16), width, height);
    presentation::panelBox(p, l, box);
    double y = box.top() + l.px(12);
    p.setFont(l.normal);
    p.setPen(l.accent);
    p.drawText(QRectF(box.left() + l.px(12), y, width - 2 * l.px(12), QFontMetricsF(l.normal).height()), Qt::AlignLeft, qs(reading_.headline));
    y += QFontMetricsF(l.normal).height() * 1.1;
    p.setPen(l.ink);
    p.drawText(QRectF(box.left() + l.px(12), y, width - 2 * l.px(12), QFontMetricsF(l.normal).height()), Qt::AlignLeft, clock);
    y += QFontMetricsF(l.normal).height() * 1.1;
    p.setFont(l.small);
    p.setPen(l.dim);
    p.drawText(QRectF(box.left() + l.px(12), y, width - 2 * l.px(12), wrapped.height()), Qt::TextWordWrap, statement);
    y += wrapped.height() + l.px(6);
    if (!scale.isEmpty())
        p.drawText(QRectF(box.left() + l.px(12), y, width - 2 * l.px(12), wrappedScale.height()), Qt::TextWordWrap, scale);

    if (!graph_ || graph_->x.empty())
        return;
    const QRectF plotBox(area.right() - l.px(16) - width, area.bottom() - l.px(16) - area.height() * 0.34, width, area.height() * 0.34);
    double lo = *std::min_element(graph_->y.begin(), graph_->y.end()), hi = *std::max_element(graph_->y.begin(), graph_->y.end());
    if (!(hi > lo)) {
        lo -= 1.0;
        hi += 1.0;
    }
    presentation::Series s;
    s.color = l.cool;
    s.name = qs(graph_->quantity);
    for (std::size_t k = 0; k < graph_->x.size(); ++k)
        s.points.emplace_back(graph_->x[k], graph_->y[k]);
    std::optional<double> cursor;
    if (cursor_)
        cursor = cursor_->first;
    presentation::plot(p, l, plotBox, qs(graph_->quantity + " at the point"), graph_->phaseAxis ? QStringLiteral("deg") : QStringLiteral("s"),
                       qs(graph_->unit), graph_->x.front(), graph_->x.back(), lo, hi, {s}, {}, cursor);
}
