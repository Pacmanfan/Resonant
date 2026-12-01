// The application side of the energy harvester (Prompt 33 stage 6, REQ-CHAT-20261128-119, RES-REH-038): the Energy
// Harvester workspace's access to EnergyHarvesterService and OptimizationService through the GUI's own session. No
// physics here: every number the workspace shows comes from an evaluation of the service.
#pragma once

#include "foundation/Result.h"

#include <QObject>
#include <QString>

#include <nlohmann/json.hpp>

class DocumentController;

class EnergyHarvesterController : public QObject {
    Q_OBJECT
public:
    explicit EnergyHarvesterController(DocumentController* document, QObject* parent = nullptr);

    nlohmann::json catalog() const;
    nlohmann::json devices() const;    // the project's devices (definitions)
    nlohmann::json revisions() const;  // the revisions kept, each with its device
    // One evaluation by name (see coupling/HarvesterOperations.h); changes nothing.
    resonant::Result<nlohmann::json> evaluate(const nlohmann::json& request) const;
    // Undoable changes of the project.
    resonant::Status setDevice(const nlohmann::json& definition);
    resonant::Status addReference();  // REH-1, under its own id
    resonant::Status keepRevision(const nlohmann::json& request);
    // The optimization problems that use the harvester's adapter and their runs (the optimization history).
    nlohmann::json optimizationProblems() const;
    nlohmann::json optimizationRuns() const;
    // The device's status against experiment from the laboratory's records (coupling/HarvesterLaboratory).
    nlohmann::json validationStatus(const std::string& deviceId) const;

signals:
    void modelChanged();
    void failed(const QString& message);

private:
    DocumentController* document_;
};
