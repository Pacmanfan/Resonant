// The Electric Bell's presentation (REQ-CHAT-20261128-070, -071; RES-BELLDEMO-001..006;
// ADR-000251): the bell of the open project calculated once as a background job
// (coupling::computeBellDemonstration), then shown in the viewport scene by scene -
// the prescribed source's pressure field as a volume, the resonator deformed and
// coloured, the transducer's strain and field, the electrical output, the energy
// ledger, the operating conditions compared and the conclusion - with camera moves,
// a playback clock and an overlay of numbers, plots and limits.
//
// No physics is implemented here and no number is invented: every field, shape,
// curve and value is read from the calculation's record (or, for the field, from
// coupling::BellPressureField, the same model of the source the chain uses). Where
// something is drawn larger than it is (the deflection), the overlay says by how much.
//
// Three clocks are kept apart: the simulated time of the transient field (seconds
// after the source is switched on), the phase of the steady harmonic state, and the
// time along the response from rest; the overlay states how much simulated time a
// second of playback shows.
#pragma once

#include "acoustics/FieldGrid.h"
#include "coupling/BellDemonstration.h"
#include "simulation/Job.h"
#include "render/CameraPath.h"
#include "render/Layers.h"

#include <QElapsedTimer>
#include <QObject>
#include <QSize>
#include <QString>
#include <QTimer>

#include <memory>
#include <optional>
#include <vector>

class DocumentController;
class QPainter;
class ViewportWidget;
class BellDemonstrationJob;

class BellPresentationController : public QObject {
    Q_OBJECT
public:
    // The scenes of the demonstration, in its order.
    enum class Scene { Overview, Excitation, Mechanics, Transducer, Electrical, Energy, Exploration, Conclusion };
    // What the playback clock runs through.
    enum class Clock {
        Field,      // the transient field after the source is switched on (s)
        Cycle,      // the steady harmonic state (s; its phase is 2 pi f t)
        Run,        // the response from rest (s along the transient)
    };

    struct Segment {
        double seconds = 1.0;                       // of playback
        Clock clock = Clock::Cycle;
        double from = 0.0, to = 0.0;                // s, simulated
        std::optional<resonant::render::CameraPose> camera;
        std::optional<double> fieldTo;              // the field's opacity at the end (eased from where it is)
    };

    BellPresentationController(DocumentController* document, ViewportWidget* viewport, QObject* parent = nullptr);
    ~BellPresentationController() override;

    // --- the system and its calculation --------------------------------------------------
    // The project's Electric Bell system (its extension "electricBell"), or why there is none.
    bool hasSystem() const { return system_.has_value(); }
    const resonant::coupling::ElectricBellSystem* system() const { return system_ ? &*system_ : nullptr; }
    QString systemProblem() const { return problem_; }
    // Starts the calculation as a background job; true when it runs or the result is current. Opening a
    // project that holds a system starts it (it takes well under a second).
    bool prepare();
    void cancel();
    bool isPreparing() const { return pending_ != nullptr; }
    bool hasResult() const { return data_ != nullptr; }
    // The result was calculated from the project's system as it is now.
    bool isCurrent() const;
    const resonant::coupling::BellDemonstration* result() const { return data_.get(); }
    QString statusText() const { return status_; }

    // --- presentation ------------------------------------------------------------------------
    bool isActive() const { return active_; }
    void setActive(bool active);
    Scene scene() const { return scene_; }
    void setScene(Scene scene);
    static const char* sceneName(Scene scene);
    static std::optional<Scene> sceneOf(const std::string& name);
    // How many times the deflection is drawn larger than calculated (the overlay states it).
    double exaggeration() const { return exaggeration_; }
    double fieldOpacity() const { return fieldOpacity_; }
    void setFieldOpacity(double opacity);
    // The sub-view of a scene ("modes", "coupling", "time", "load" ...): what the overlay adds.
    QString focus() const { return focus_; }

    // --- playback ----------------------------------------------------------------------------
    Clock clock() const { return clock_; }
    double time() const { return time_; }            // s, simulated, on the current clock
    void setTime(Clock clock, double seconds);
    void playSegment(const Segment& segment);
    bool segmentActive() const { return segment_.has_value(); }
    void advance(double playbackSeconds);
    // Plays segments this many times faster (tests, rehearsals); changes no result and no time shown.
    double segmentTimeScale() const { return segmentTimeScale_; }
    void setSegmentTimeScale(double scale) { segmentTimeScale_ = scale > 0.0 ? scale : 1.0; }

    // --- what is shown -----------------------------------------------------------------------
    // The pressure grid of the field volume and its samples at the current time (for tests).
    const resonant::acoustics::GridFrame& fieldFrame() const { return fieldFrame_; }
    const std::vector<float>& fieldSamples() const { return *fieldSamples_; }
    // The resonator's coordinates and voltage drawn now (calculated, not exaggerated).
    std::vector<double> shownCoordinates() const;
    double shownVoltage() const;
    // A quantity of the record by key ("tip.amplitude", "power.load", ...) in SI units; empty when unknown.
    std::optional<double> quantity(const std::string& key) const;
    static std::vector<std::string> quantityKeys();
    // The record exported by the demonstration: the calculation, the display and its scales.
    nlohmann::json report() const;
    void paintOverlay(QPainter& painter, const QSize& size) const;

    // A Demo Studio `bell` step. `waits` is set when the step ends later (segmentFinished or preparationFinished).
    resonant::Status demoStep(const nlohmann::json& params, const QString& runDirectory, nlohmann::json& result, bool& waits);

signals:
    void changed();
    void frameChanged();
    void preparationFinished(bool ok);
    void segmentFinished();

private:
    void reload();
    void onJobChanged(const resonant::JobInfo& info);
    void tick();
    void buildParts();
    void applyScene();
    void applyFrame();
    void updateField();
    void updateBeam();
    void setStatus(const QString& text);
    resonant::Status checkSays(const nlohmann::json& says, nlohmann::json& checked) const;
    size_t fingerprintOf(const resonant::coupling::ElectricBellSystem& system) const;

    // Overlay pieces.
    void paintHeader(QPainter& p, const QSize& size) const;
    void paintInstruments(QPainter& p, const QSize& size) const;
    void paintLabels(QPainter& p) const;
    void paintColourBar(QPainter& p, const QSize& size) const;
    void paintSceneBody(QPainter& p, const QSize& size) const;
    void paintHeadline(QPainter& p, const QSize& size) const;

    DocumentController* document_;
    ViewportWidget* viewport_;
    std::optional<resonant::coupling::ElectricBellSystem> system_;
    QString problem_;
    std::shared_ptr<const resonant::coupling::BellDemonstration> data_;
    size_t dataFingerprint_ = 0;
    std::shared_ptr<BellDemonstrationJob> pending_;
    resonant::Id pendingId_;
    QString status_;

    bool active_ = false;
    Scene scene_ = Scene::Overview;
    QString focus_;
    double exaggeration_ = 1.0;
    double fieldOpacity_ = 0.0;
    double fieldScale_ = 1.0;                 // Pa at the end of the colour scale
    resonant::acoustics::GridFrame fieldFrame_;
    std::shared_ptr<std::vector<float>> fieldSamples_;
    std::vector<resonant::render::DrawItem> parts_;  // the baffle, the source and the load, built once per result
    Eigen::Vector3f savedBackground_ = Eigen::Vector3f(0.13f, 0.14f, 0.16f);
    bool savedGrid_ = true, savedAxes_ = true;

    Clock clock_ = Clock::Cycle;
    double time_ = 0.0;
    std::optional<Segment> segment_;
    double segmentElapsed_ = 0.0;
    double segmentTimeScale_ = 1.0;
    resonant::render::CameraPose segmentStart_;
    double segmentFieldStart_ = 0.0;
    QTimer timer_;
    QElapsedTimer clockTimer_;
    QElapsedTimer sceneShown_;  // since the scene or its focus last changed: the overlay fades in
};
