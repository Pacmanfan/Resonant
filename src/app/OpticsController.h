// The application side of the optical engine (REQ-CHAT-20261206-007, RES-COPT-033): the Optical Engineering
// workspace's access to OpticsService through the GUI's own session - the same scenes, edits, evaluations,
// jobs, results and views as the automation interface - and the views shown in the application's viewport.
// No optics here: the service computes, coupling/OpticsVisualization arranges what it computed for drawing.
#pragma once

#include "foundation/Result.h"

#include <QObject>
#include <QString>
#include <QStringList>

#include <nlohmann/json.hpp>

#include <memory>
#include <string>
#include <vector>

class DocumentController;
class VisualizationWorkspace;

namespace resonant::coupling {
struct OpticsView;
}

class OpticsController : public QObject {
    Q_OBJECT
public:
    explicit OpticsController(DocumentController* document, QObject* parent = nullptr);
    ~OpticsController() override;

    nlohmann::json catalog() const;
    nlohmann::json scenes() const;  // {"scenes": [{"name", "kind", "origin", ...}]}
    resonant::Result<nlohmann::json> scene(const QString& name) const;  // {"name", "document", "baseDirectory", "origin"}

    // Each change is one undoable step of the project, validated by the engine first.
    resonant::Status keepExample(const QString& name, const QString& example, const QString& selected = {});  // also restores
    resonant::Status setScene(const QString& name, const nlohmann::json& source);
    resonant::Status setScenePart(const QString& name, const QString& part, const nlohmann::json& value);
    resonant::Status deleteScene(const QString& name);
    // The design editor's parameters of a kept design (coupling::opticsDesignParameters), and a change to them.
    resonant::Result<nlohmann::json> parameters(const QString& name) const;
    resonant::Status setParameters(const QString& name, const nlohmann::json& parameters);

    resonant::Result<nlohmann::json> evaluate(const nlohmann::json& request) const;
    resonant::Result<QString> start(const nlohmann::json& request);  // a job's id
    nlohmann::json job(const QString& id) const;                      // {"state", "progress", "phase", "resultIds", "error"}
    resonant::Status cancel(const QString& id);
    resonant::Result<nlohmann::json> result(const QString& resultId, const nlohmann::json& include = nlohmann::json::array()) const;
    resonant::Result<std::shared_ptr<const resonant::coupling::OpticsView>> view(const QString& resultId, const QString& which,
                                                                                 const nlohmann::json& options = nlohmann::json::object()) const;
    resonant::Result<nlohmann::json> exportResult(const QString& resultId, const QString& folder, const QStringList& formats);

    // Shows a view's datasets in the viewport (replacing the previous view's layers) and frames them;
    // the ids of the layers added.
    void setVisualization(VisualizationWorkspace* visualization) { visualization_ = visualization; }
    VisualizationWorkspace* visualization() const { return visualization_; }
    resonant::Result<QStringList> showInViewport(const resonant::coupling::OpticsView& view);
    void clearViewport();
    const std::vector<std::string>& layers() const { return layers_; }

signals:
    void modelChanged();

private:
    DocumentController* document_;
    VisualizationWorkspace* visualization_ = nullptr;
    std::vector<std::string> layers_;
};
