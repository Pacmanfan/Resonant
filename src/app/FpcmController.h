// The application side of field-programmable materials (REQ-CHAT-20261128-160, RES-FPCM-027..031): the
// Field-Programmable Materials panel's access to FieldProgrammableMaterialService through the GUI's own
// session - the same edits, evaluations, envelope and fidelity checks, undoable changes and jobs as the
// automation interface. No physics here.
#pragma once

#include "foundation/Result.h"

#include <QObject>
#include <QString>
#include <QStringList>

#include <nlohmann/json.hpp>

class DocumentController;
class VisualizationWorkspace;

class FpcmController : public QObject {
    Q_OBJECT
public:
    explicit FpcmController(DocumentController* document, QObject* parent = nullptr);

    nlohmann::json catalog() const;
    nlohmann::json workspace() const;
    // One evaluation by name (coupling/FpcmOperations.h); nothing changes.
    resonant::Result<nlohmann::json> evaluate(const nlohmann::json& request) const;
    // One edit: one undoable step.
    resonant::Result<QString> edit(const nlohmann::json& request);
    // A long evaluation as a job; its id. `job` reports its state; a finished job's result is read once.
    resonant::Result<QString> start(const nlohmann::json& request);
    nlohmann::json job(const QString& id) const;  // {"state", "progress", "resultIds"}
    resonant::Result<nlohmann::json> result(const QString& resultId) const;
    resonant::Status cancel(const QString& id);

    void setVisualization(VisualizationWorkspace* visualization) { visualization_ = visualization; }
    resonant::Result<QStringList> showInViewport(const nlohmann::json& scene, const QString& show);

signals:
    void modelChanged();

private:
    DocumentController* document_;
    VisualizationWorkspace* visualization_ = nullptr;
};
