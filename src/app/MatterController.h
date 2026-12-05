// The application side of functionally architected matter (REQ-CHAT-20261127-001, RES-FAM-019;
// REQ-CHAT-20261128-008, RES-FAM-025..027): the Matter panel's access to MatterService through
// the GUI's own session, the 3D material view turned into what the viewport draws (each layer
// switched on or off on its own), CAD export and the editor's revisions. No physics here.
#pragma once

#include "foundation/Result.h"

#include "geometry/TriangleMesh.h"
#include "render/Layers.h"
#include "render/ScalarMeshLayer.h"
#include "visualization/FieldDataset.h"

#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>
#include <vector>

#include <nlohmann/json.hpp>

class DocumentController;

// The layers of the 3D material view, each on or off on its own.
struct MatterViewLayers {
    bool regions = true;          // region surfaces (with a field: only the boundaries between regions)
    bool layerBoundaries = true;  // lines where layers meet on the outer surface
    bool interfaces = true;       // the declared interfaces' perimeters, coloured by their mechanical model
    bool directions = true;       // material axes and conductivity principal axes
    bool field = true;            // the field on the surface
    float opacity = 1.0f;         // of the region surfaces
};

struct MatterCadFile {
    QString content, extension;
    QStringList notes;
};

class MatterController : public QObject {
    Q_OBJECT
public:
    explicit MatterController(DocumentController* document, QObject* parent = nullptr);

    nlohmann::json architectures() const;
    nlohmann::json architecture(const QString& id) const;
    resonant::Result<nlohmann::json> analyze(const QString& architecture, const QString& stack, const QString& analysis, const nlohmann::json& options) const;
    resonant::Result<nlohmann::json> manufacturability(const QString& architecture) const;
    // An evaluation of the architecture service (MatterService::evaluations(): workspace, history, ...).
    resonant::Result<nlohmann::json> evaluate(const QString& architecture, const QString& operation, const nlohmann::json& options) const;
    resonant::Result<nlohmann::json> explore(const QString& architecture) const;
    resonant::Result<nlohmann::json> mechanisms(const QString& from, const QString& to, const QString& architecture) const;
    // The architectures side by side; `analyses`: the stack analyses with their options (empty: the service's defaults).
    resonant::Result<nlohmann::json> compare(const nlohmann::json& architectures, const nlohmann::json& analyses = nlohmann::json::array()) const;
    resonant::Result<nlohmann::json> duplicate(const QString& architecture, const QString& newId);
    resonant::Result<nlohmann::json> createPhysicalSystem(const QString& architecture, const QString& stack);
    resonant::Result<QString> report(const QString& architecture, const QString& format) const;

    // The library's material ids (the editor references them; it never changes them).
    QStringList materialIds() const;
    // One revision of an architecture (undoable, in the audit trail with this description).
    resonant::Result<nlohmann::json> setArchitecture(const nlohmann::json& architecture, const QString& description);
    resonant::Result<nlohmann::json> viewFields() const;
    // Builds the view and what the viewport draws; returns the view (its field: unit, range,
    // sampling, source). viewChanged() then asks the viewport to redraw.
    resonant::Result<nlohmann::json> showView(const QString& architecture, const QString& stack, const QString& field, const nlohmann::json& options,
                                              const MatterViewLayers& layers);
    void clearView();
    // The datasets of an architecture for the visualization workspace (REQ-CHAT-20261128-110): the service's
    // evaluation "visualization" with the datasets, each by its id; `report` receives its rows, levels,
    // manufacturing and warnings.
    resonant::Result<std::vector<std::pair<std::string, std::shared_ptr<const resonant::visualization::FieldDataset>>>>
    visualizationDatasets(const QString& architecture, const nlohmann::json& options, nlohmann::json& report) const;
    std::shared_ptr<const resonant::render::ScalarMesh> viewMesh() const { return viewMesh_; }
    std::vector<resonant::render::LineItem> viewLines() const { return viewLines_; }
    std::vector<resonant::render::DrawItem> viewItems() const { return viewItems_; }
    resonant::Result<MatterCadFile> exportCad(const QString& architecture, const QString& stack, const QString& format, const nlohmann::json& options) const;
    // Where the view goes: beside the scene's bounds (so it neither hides nor fights the
    // objects), shifted along x; without a provider, at the stack's own origin.
    void setSceneBounds(std::function<resonant::Aabb()> provider) { sceneBounds_ = std::move(provider); }

signals:
    void modelChanged();
    void viewChanged();
    void frameRequested(const resonant::Aabb& box);

private:
    DocumentController* document_;
    std::shared_ptr<const resonant::render::ScalarMesh> viewMesh_;
    std::vector<resonant::render::LineItem> viewLines_;
    std::vector<resonant::render::DrawItem> viewItems_;
    std::function<resonant::Aabb()> sceneBounds_;
};
