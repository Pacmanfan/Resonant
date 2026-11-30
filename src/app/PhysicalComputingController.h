// The application side of physical computing (REQ-CHAT-20261128-149, RES-PHC-039): the
// Physical Computing Studio's access to PhysicalComputingService through the GUI's own session.
// No physics here.
#pragma once

#include "foundation/Result.h"

#include <QObject>
#include <QString>

#include <nlohmann/json.hpp>

class DocumentController;

class PhysicalComputingController : public QObject {
    Q_OBJECT
public:
    explicit PhysicalComputingController(DocumentController* document, QObject* parent = nullptr);

    // The catalog (kinds, classes, labels, requests) with its example design.
    nlohmann::json catalog() const;
    // The designs kept in the project.
    nlohmann::json designs() const;
    // The validation of a design: {"valid", "issues", "design", "keys", "layers", "realizability"}.
    resonant::Result<nlohmann::json> validate(const nlohmann::json& design);
    // Runs a request in the calling thread (format resonant.physical-computing-result).
    resonant::Result<nlohmann::json> run(const nlohmann::json& request);
    // {"views", "pipeline"} of a result.
    resonant::Result<nlohmann::json> views(const nlohmann::json& result);
    // Keeps a valid design in the project (one undoable step) / removes it.
    resonant::Result<QString> save(const nlohmann::json& design);
    resonant::Result<QString> remove(const QString& id);

signals:
    void modelChanged();

private:
    DocumentController* document_;
};
