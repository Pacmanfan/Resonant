// The application side of the Electric Bell (REQ-CHAT-20261128-069, RES-BELL-031): the Electric
// Bell panel's access to ElectricBellService through the GUI's own session. No physics here:
// every number the panel shows comes from an evaluation of the service.
#pragma once

#include "foundation/Result.h"

#include <QObject>
#include <QString>

#include <nlohmann/json.hpp>

class DocumentController;

class ElectricBellController : public QObject {
    Q_OBJECT
public:
    explicit ElectricBellController(DocumentController* document, QObject* parent = nullptr);

    nlohmann::json catalog() const;
    nlohmann::json systems() const;  // the project's bell systems (definitions)
    nlohmann::json revisions() const;
    // One evaluation by name (see coupling/ElectricBellOperations.h); changes nothing.
    resonant::Result<nlohmann::json> evaluate(const nlohmann::json& request) const;
    // Undoable changes of the project.
    resonant::Status setSystem(const nlohmann::json& definition);
    resonant::Status addReference();  // the reference configuration, under its own id
    resonant::Status keepRevision(const nlohmann::json& request);

signals:
    void modelChanged();
    void failed(const QString& message);

private:
    DocumentController* document_;
};
