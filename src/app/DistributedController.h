// The application side of distributed physical systems (REQ-CHAT-20261128-178, RES-DPS-032..036): the
// Distributed Systems panel's access to DistributedSystemService through the GUI's own session - the
// same edits, evaluations, checks and undoable changes as the automation interface, and the same
// network operations. No physics here.
#pragma once

#include "foundation/Result.h"

#include <QObject>
#include <QString>

#include <nlohmann/json.hpp>

class DocumentController;
class VisualizationWorkspace;

class DistributedController : public QObject {
    Q_OBJECT
public:
    explicit DistributedController(DocumentController* document, QObject* parent = nullptr);

    nlohmann::json catalog() const;
    // The systems stored in the project (documents).
    nlohmann::json systems() const;
    // One evaluation by name (coupling/DistributedOperations.h); nothing changes.
    resonant::Result<nlohmann::json> evaluate(const nlohmann::json& request) const;
    // A new or replaced system: one undoable step.
    resonant::Result<QString> setSystem(const nlohmann::json& document);
    resonant::Result<QString> deleteSystem(const QString& id);
    // An edit: one undoable step.
    resonant::Result<QString> edit(const nlohmann::json& request);
    // A network operation action ({"system", "action", ...}): {"action", "status", "result"}.
    resonant::Result<nlohmann::json> operate(const nlohmann::json& request);

    // The visualization workspace the datasets are shown in (the main window's).
    void setVisualization(VisualizationWorkspace* visualization) { visualization_ = visualization; }
    // Registers the datasets of a scene (evaluate "scene" with values, or the operation's) under
    // "distributed/<system>/<dataset id>" and shows the chosen one as a layer. Returns the ids registered.
    resonant::Result<QStringList> showInViewport(const QString& system, const nlohmann::json& scene, const QString& show);

signals:
    void modelChanged();
    void operationChanged();

private:
    DocumentController* document_;
    VisualizationWorkspace* visualization_ = nullptr;
};
