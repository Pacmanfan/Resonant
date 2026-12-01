// The application side of programmable structures (REQ-CHAT-20261128-140, RES-PGM-039): the
// Programmable Structures panel's access to ProgrammableStructureService through the GUI's own
// session - the same operations, checks and undoable changes as the automation interface. No
// physics here.
#pragma once

#include "foundation/Result.h"

#include <QObject>
#include <QString>

#include <nlohmann/json.hpp>

class DocumentController;

class ProgrammableController : public QObject {
    Q_OBJECT
public:
    explicit ProgrammableController(DocumentController* document, QObject* parent = nullptr);

    nlohmann::json catalog() const;
    // The structures stored in the project (documents).
    nlohmann::json structures() const;
    // One evaluation by name (see coupling/ProgrammableOperations.h); nothing changes.
    resonant::Result<nlohmann::json> evaluate(const nlohmann::json& request) const;
    // A state change (save, define, remove, restore, setState, showInScene): one undoable step.
    resonant::Result<QString> configure(const nlohmann::json& request);
    // A design edit: one undoable step.
    resonant::Result<QString> edit(const nlohmann::json& request);
    // A planned and simulated transition, applied only when feasible: one undoable step.
    resonant::Result<nlohmann::json> perform(const nlohmann::json& request);

signals:
    void modelChanged();

private:
    DocumentController* document_;
};
