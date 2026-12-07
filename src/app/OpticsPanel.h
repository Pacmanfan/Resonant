// The "Optical Engineering" workspace (REQ-CHAT-20261206-007, RES-COPT-033): Sculpting Light's scenes and designs
// in the application, as six tabs over the scene the project keeps -
//   Configuration  the eight Sculpting Light configurations kept in the project by name, and restored
//   Scene          the document's members (sources, element, media and materials, target, settings) as the
//                  engine's own JSON; the optical materials a document can name
//   Target         a target distribution from text, an image, an SVG drawing, a geometric pattern or spots, with
//                  its intensity processing; the named targets, conditions and spatial targets
//   Design         the design's parameters: surface geometry, optical material, source, target distance and
//                  orientation, sampling resolution and iterations
//   Solver         design, forward validation, analysis and sensitivity sweeps as jobs with progress and cancel;
//                  the design's convergence and the latest metrics
//   View           six visualization modes of the latest result in the viewport (engineering, ray paths, surface
//                  geometry, irradiance heat map, volumetric, cinematic presentation), with a heat map or picture
// Every action goes through OpticsService (OpticsController): every change one undoable step validated by the
// engine, every number shown one the service computed. No optics here.
#pragma once

#include "foundation/Result.h"

#include <QHash>
#include <QImage>
#include <QWidget>

#include <nlohmann/json.hpp>

#include <memory>

class OpticsController;
class PlotWidget;
class QPushButton;
class QTimer;
class QTreeWidget;

namespace Ui {
class OpticsPanel;
}

class OpticsPanel : public QWidget {
    Q_OBJECT
public:
    explicit OpticsPanel(QWidget* parent = nullptr);
    ~OpticsPanel() override;

    void setController(OpticsController* controller);

    // For tests and Demo Studio.
    QStringList exampleChoices() const;  // the configurations' ids
    QStringList sceneChoices() const;    // the project's scenes
    QString currentScene() const;
    bool selectScene(const QString& name);
    bool selectExample(const QString& id);
    QStringList viewChoices() const;
    QStringList tabChoices() const;
    bool showTab(const QString& name);
    QPushButton* button(const QString& name) const;
    QTreeWidget* tree(const QString& name) const;
    const PlotWidget& convergence() const;
    QString statusText() const;
    bool jobRunning() const { return !job_.isEmpty(); }
    QString lastResultId() const { return resultId_; }
    QString lastDesignId() const { return designId_; }  // the latest design's result: what analyses read
    const nlohmann::json& lastResult() const { return result_; }
    const nlohmann::json& lastView() const { return view_; }
    QImage picture() const { return picture_; }

    // Demo Studio's optics steps (REQ-CHAT-20261206-007): optics.scene (keep or restore a configuration, set
    // parameters or a member), optics.design, optics.forward, optics.analysis (analysis, sensitivity) and
    // optics.view, each as the panel's own buttons make it. runFinished is emitted when it has ended (at once
    // for those that start no job). Returns whether it started.
    bool runDemoStep(const std::string& what, const nlohmann::json& params, QString* why = nullptr);
    // What a step leaves to check: the scene, the result's metrics, the view's quantities.
    nlohmann::json stepOutcome(const std::string& what) const;

public slots:
    void refresh();

signals:
    void runFinished(bool ok, const QString& message);

private:
    void fillExamples();
    void showExample();
    void keep();
    void restore();
    void removeScene();
    void sceneChanged();
    void fillMembers();
    void showMember();
    void applyMember();
    void removeMember();
    void fillMaterials();
    void fillTarget();
    void targetKindChanged();
    void browse();
    void applyTarget();
    void fillParameters();
    void applyParameters();
    void design();
    void forwardValidation(bool ofDesign = true);
    void analyse();
    void sweep();
    void cancelJob();
    void pollJob();
    bool startJob(const nlohmann::json& request, const QString& what, QString* why);
    void jobEnded(bool ok, const QString& message);
    void showResult();
    void plotConvergence();
    void fillCases(const nlohmann::json& report);  // the conditions or chromatic cases a result shows
    bool showView(const QString& which, QString* why = nullptr);
    void exportResult();
    void status(const QString& text);
    nlohmann::json document() const;  // the current scene's document
    nlohmann::json viewOptions() const;

    std::unique_ptr<Ui::OpticsPanel> ui_;
    OpticsController* controller_ = nullptr;
    QTimer* poll_ = nullptr;
    QString job_, jobWhat_;
    std::string jobOperation_;
    QString jobScene_;  // the scene the running job was started on
    QString resultId_, designId_;
    // The latest design of each kept scene in this session, so that an earlier design can be shown again
    // (optics.view "scene": the flagship's montage, REQ-CHAT-20261206-009).
    QHash<QString, QString> designsByScene_;
    // The scene whose result the viewport and the view's images show: switching to another scene clears them, so a
    // scene is never seen with another scene's result (REQ-CHAT-20261206-009).
    QString shownScene_;
    void clearShown();
    nlohmann::json catalog_ = nlohmann::json::object();
    nlohmann::json scene_ = nlohmann::json::object();   // {"name", "document", "baseDirectory", "origin"}
    nlohmann::json result_ = nlohmann::json::object();  // the latest result's summary
    nlohmann::json view_ = nlohmann::json::object();    // the latest view's summary
    nlohmann::json parameters_ = nlohmann::json::object();
    QImage picture_;
    bool filling_ = false;
};
