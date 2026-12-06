// The application side of the energy harvester (Prompt 33 stage 6, REQ-CHAT-20261128-119, RES-REH-038): the Energy
// Harvester workspace's access to EnergyHarvesterService and OptimizationService through the GUI's own session. No
// physics here: every number the workspace shows comes from an evaluation of the service.
#pragma once

#include "foundation/Result.h"

#include <QObject>
#include <QString>
#include <QStringList>

#include <nlohmann/json.hpp>

class DocumentController;
class VisualizationWorkspace;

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
    // A scene evaluated with values (operation scene, values: true) into the visualization workspace: every dataset
    // registered as harvester/<id>, and `show` drawn as a layer the way its style encodes it - arrows and the
    // beam's displacement as vectors (the displacement magnified, the factor in the layer's name), the rest as
    // colours; curves and bars are plotted in the panel and values at points read in its table, not drawn
    // (RES-REH-038). The datasets are in the device's frame, the frame the project's scene objects of the device
    // are built in.
    void setVisualization(VisualizationWorkspace* visualization) { visualization_ = visualization; }
    resonant::Result<QStringList> showInViewport(const nlohmann::json& scene, const QString& show);
    // The name of the layer last drawn for a scene dataset (it says how its arrows are magnified), or the id.
    QString shownLayerName(const QString& show) const;

signals:
    void modelChanged();
    void failed(const QString& message);

private:
    DocumentController* document_;
    VisualizationWorkspace* visualization_ = nullptr;
};
