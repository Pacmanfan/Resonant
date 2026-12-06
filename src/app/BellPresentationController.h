// The Electric Bell's presentation (REQ-CHAT-20261128-070, -071, -048; RES-BELLDEMO-001..010;
// ADR-000251, ADR-000255): a hand bell struck by its clapper, calculated as background jobs
// (coupling::computeStruckBellPreview - the bell's modes and the strike - and
// coupling::computeStruckBellDemonstration - the ringing, its sound from the bell's own
// surface, the chain it drives and the chain's readings), then shown in the viewport scene by
// scene: the system, the strike, the ringing partials, the sound leaving the bell, the
// resonator, the cantilever, the piezoelectric layer, the electrical output, the ledger from
// the clapper's energy to the load, the comparisons and the conclusion - with camera moves,
// playback clocks and an overlay of numbers, plots and limits.
//
// No physics is implemented here and no number is invented: every shape, field, curve and value
// is read from the calculation's record. Where something is drawn larger than it is (the bell's
// deformation, the clapper's indentation, the beam's deflection), the overlay says by how much;
// where something is schematic (the clapper's rod, the handle, the leads), it says so.
//
// The clocks are kept apart and stated: the strike clock (time from the clapper's first touch,
// negative on its way), the ringing clock (time after the strike, the bell in true motion), the
// run clock (the same time, the bell and the beam drawn at the crest of each cycle), the mode
// clock (cycles of one partial's shape) and the cycle clock (phase of the beam's shapes).
#pragma once

#include "acoustics/FieldGrid.h"
#include "coupling/BellDemonstration.h"
#include "simulation/Job.h"
#include "render/CameraPath.h"
#include "render/Layers.h"

#include <QElapsedTimer>
#include <QObject>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QTimer>

#include <memory>
#include <optional>
#include <vector>

class DocumentController;
class QPainter;
class ViewportWidget;
class StruckBellPreviewJob;
class StruckBellJob;

class BellPresentationController : public QObject {
    Q_OBJECT
public:
    // The scenes of the demonstration, in its order.
    enum class Scene { Overview, Strike, Ringing, Radiation, Resonator, Mechanics, Transducer, Electrical, Energy, Exploration, Conclusion };
    // What the playback clock runs through.
    enum class Clock {
        Strike,     // s from the clapper's first touch of the lip (negative: on its way)
        Ring,       // s after the strike, the bell in its true motion (slow motion)
        Run,        // s after the strike, the bell and the beam drawn at the crest of each cycle
        Mode,       // cycles of one partial's mode shape
        Cycle,      // s of the beam's harmonic shapes at the tuned partial (phase 2 pi f t)
    };
    // The part of the calculation a step waits for.
    enum class Part { Preview, Ringing };

    struct Segment {
        double seconds = 1.0;                       // of playback
        Clock clock = Clock::Cycle;
        double from = 0.0, to = 0.0;                // simulated (s, or cycles on the mode clock)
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
    // The bell that is struck: the illustrative reference hand bell (coupling::HandBell::reference).
    const resonant::coupling::HandBell& bell() const { return bell_; }
    const resonant::coupling::StruckBellOptions& options() const { return options_; }
    // Starts the calculation as background jobs; true when they run or the result is current. Opening a
    // project that holds a system starts them.
    bool prepare();
    void cancel();
    bool isPreparing() const { return previewJob_ != nullptr || ringingJob_ != nullptr; }
    bool hasPreview() const { return preview() != nullptr; }
    bool hasResult() const { return struck_ != nullptr; }
    // The result was calculated from the project's system as it is now.
    bool isCurrent() const;
    const resonant::coupling::StruckBellPreview* preview() const { return struck_ ? &struck_->preview : preview_.get(); }
    const resonant::coupling::StruckBellDemonstration* struck() const { return struck_.get(); }
    // The chain's readings on the cantilever as the bell drove it.
    const resonant::coupling::BellDemonstration* result() const { return struck_ ? &struck_->readings : nullptr; }
    QString statusText() const { return status_; }
    // Where the shown result comes from: "calculated in this run" or "calculated earlier in this
    // session from the same configuration" (the session keeps one result per configuration).
    QString originText() const { return origin_; }

    // --- presentation ------------------------------------------------------------------------
    bool isActive() const { return active_; }
    void setActive(bool active);
    Scene scene() const { return scene_; }
    void setScene(Scene scene);
    static const char* sceneName(Scene scene);
    static std::optional<Scene> sceneOf(const std::string& name);
    // How many times the beam's deflection is drawn larger than calculated (the overlay states it).
    double exaggeration() const { return exaggeration_; }
    // How many times the bell's deformation and the clapper's indentation are drawn larger (the strike, the true motion).
    double bellExaggeration() const { return bellExaggeration_; }
    // The factor the bell is drawn with now (a partial's shape has its own) and its colour scale (m).
    double shownBellFactor() const;
    double shownBellScale() const;
    double fieldOpacity() const { return fieldOpacity_; }
    void setFieldOpacity(double opacity);
    // The sub-view of a scene ("modes", "decay", "time", "load" ...): what the overlay adds.
    QString focus() const { return focus_; }
    // The partial a mode view shows (index into the ringing's partials).
    int partial() const { return partial_; }

    // --- playback ----------------------------------------------------------------------------
    Clock clock() const { return clock_; }
    double time() const { return time_; }            // simulated, on the current clock
    void setTime(Clock clock, double seconds);
    void playSegment(const Segment& segment);
    bool segmentActive() const { return segment_.has_value(); }
    void advance(double playbackSeconds);
    // While frame-locked (a recording on the frame clock, RES-DEMO-019) the playback does not follow
    // its timer: the recording's frame scheduler moves it with advance(), one frame's playback time at
    // a time, so a segment lasts as many frames as it is written to last.
    void setFrameLocked(bool locked) { frameLocked_ = locked; }
    bool frameLocked() const { return frameLocked_; }
    // Plays segments this many times faster (tests, rehearsals); changes no result and no time shown.
    double segmentTimeScale() const { return segmentTimeScale_; }
    void setSegmentTimeScale(double scale) { segmentTimeScale_ = scale > 0.0 ? scale : 1.0; }

    // --- what is shown -----------------------------------------------------------------------
    // The sound's grid and its samples at the current time (for tests).
    const resonant::acoustics::GridFrame& fieldFrame() const { return fieldFrame_; }
    const std::vector<float>& fieldSamples() const { return *fieldSamples_; }
    // The bell's displacement drawn now (full dofs of its mesh, calculated, not exaggerated).
    Eigen::VectorXd shownBellDisplacement() const;
    // The clapper ball's centre drawn now (world, with the indentation exaggerated), when it is drawn.
    std::optional<resonant::Vec3> shownClapper() const;
    // The resonator's coordinates and voltage drawn now (calculated, not exaggerated).
    std::vector<double> shownCoordinates() const;
    double shownVoltage() const;
    // A quantity of the record by key ("strike.force.peak", "partial.1.frequency", ...) in SI units; empty when unknown.
    std::optional<double> quantity(const std::string& key) const;
    static std::vector<std::string> quantityKeys();
    // The record exported by the demonstration: the calculation, the display and its scales.
    nlohmann::json report() const;
    void paintOverlay(QPainter& painter, const QSize& size) const;
    // Where the last paint put the overlay's text, in the view's pixels: the header (title, chain, the
    // model's fidelity and the status), the instruments' table and the scene's labels. For tests: the
    // header never runs under the table and no label is cut off at the view's edge.
    struct DrawnLayout {
        QSize size;
        QRectF header, instruments;
        std::vector<QRectF> labels;
    };
    const DrawnLayout& drawnLayout() const { return drawn_; }

    // A Demo Studio `bell` step. `waits` is set when the step ends later (segmentFinished or preparationFinished).
    resonant::Status demoStep(const nlohmann::json& params, const QString& runDirectory, nlohmann::json& result, bool& waits);

signals:
    void changed();
    void frameChanged();
    // The part a step awaits is ready (or failed); emitted once per await.
    void preparationFinished(bool ok);
    void segmentFinished();

private:
    void reload();
    void onJobChanged(const resonant::JobInfo& info);
    void adoptPreview(std::shared_ptr<const resonant::coupling::StruckBellPreview> preview);
    void adoptResult(std::shared_ptr<const resonant::coupling::StruckBellDemonstration> result, bool cached);
    void tick();
    void buildParts();
    void applyScene();
    void applyFrame();
    void updateField();
    void updateMeshes();
    void setStatus(const QString& text);
    bool partReady(Part part) const;
    resonant::Status checkSays(const nlohmann::json& says, nlohmann::json& checked) const;
    size_t fingerprintOf(const resonant::coupling::ElectricBellSystem& system) const;
    const resonant::coupling::BellTransientResult* chainRun() const;
    resonant::Vec3 resistorPosition() const;

    // Overlay pieces.
    double paintHeader(QPainter& p, const QSize& size) const;  // returns the header's bottom
    void paintInstruments(QPainter& p, const QSize& size, double top) const;
    QStringList instrumentRows() const;
    bool instrumentsBeside(QPainter& p, const QSize& size) const;  // the table at the top right, else under the header
    double headerRight(QPainter& p, const QSize& size) const;  // where the header text must end
    void paintLabels(QPainter& p) const;
    void paintColourBar(QPainter& p, const QSize& size) const;
    void paintBellBody(QPainter& p, const QSize& size) const;
    void paintChainBody(QPainter& p, const QSize& size) const;
    void paintHeadline(QPainter& p, const QSize& size) const;

    DocumentController* document_;
    ViewportWidget* viewport_;
    std::optional<resonant::coupling::ElectricBellSystem> system_;
    resonant::coupling::HandBell bell_;
    resonant::coupling::StruckBellOptions options_;
    QString problem_;
    std::shared_ptr<const resonant::coupling::StruckBellPreview> preview_;
    std::shared_ptr<const resonant::coupling::StruckBellDemonstration> struck_;
    size_t dataFingerprint_ = 0;
    std::shared_ptr<StruckBellPreviewJob> previewJob_;
    std::shared_ptr<StruckBellJob> ringingJob_;
    resonant::Id previewJobId_, ringingJobId_;
    std::optional<Part> awaiting_;
    QString status_, origin_;

    bool active_ = false;
    Scene scene_ = Scene::Overview;
    QString focus_;
    int partial_ = 0;
    double exaggeration_ = 1.0;
    double bellExaggeration_ = 1.0;
    double fieldOpacity_ = 0.0;
    double fieldScale_ = 1.0;                 // Pa at the end of the colour scale
    resonant::acoustics::GridFrame fieldFrame_;
    std::shared_ptr<std::vector<float>> fieldSamples_;
    std::vector<resonant::render::DrawItem> parts_;  // the wall, the handle, the load: built once per result
    std::vector<resonant::render::LineItem> partLines_;  // the resonator's outline along the cut
    Eigen::Vector3f savedBackground_ = Eigen::Vector3f(0.13f, 0.14f, 0.16f);
    bool savedGrid_ = true, savedAxes_ = true;

    Clock clock_ = Clock::Strike;
    double time_ = 0.0;
    std::optional<Segment> segment_;
    double segmentElapsed_ = 0.0;
    double segmentTimeScale_ = 1.0;
    resonant::render::CameraPose segmentStart_;
    double segmentFieldStart_ = 0.0;
    QTimer timer_;
    bool frameLocked_ = false;
    QElapsedTimer clockTimer_;
    mutable DrawnLayout drawn_;
    QElapsedTimer sceneShown_;  // since the scene or its focus last changed: the overlay fades in
};
