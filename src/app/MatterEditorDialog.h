// The Matter editor (REQ-CHAT-20261128-008, RES-FAM-027): an architecture's regions, layer
// stacks, interface parameters, material fields, function assignments and manufacturing
// processes, edited in tables. Apply makes every pending edit one revision through
// MatterService.SetArchitecture: undoable, in the audit trail, and described by what
// changed. A region refers to a library material; the editor never changes a library
// material. A changed interface value needs a source. What the validation refuses is shown,
// and nothing is applied.
#pragma once

#include <QDialog>

#include <nlohmann/json.hpp>

#include <memory>

class MatterController;
class QTableWidget;
namespace Ui {
class MatterEditorDialog;
}

class MatterEditorDialog : public QDialog {
    Q_OBJECT
public:
    MatterEditorDialog(MatterController& controller, QWidget* parent = nullptr);
    ~MatterEditorDialog() override;

    // Fills the tables from the architecture as it is now.
    void load(const QString& architectureId);
    // Applies the pending edits as one revision; returns an error message, or empty.
    QString apply();
    // Back to the architecture as it is now.
    void revert();
    // The architecture as edited (not yet applied).
    nlohmann::json edited(QString* error = nullptr) const;
    QString lastDescription() const { return lastDescription_; }
    QString message() const;

    // For tests.
    QTableWidget* regionsTable() const;
    QTableWidget* layersTable() const;
    QTableWidget* interfacesTable() const;
    QTableWidget* fieldsTable() const;
    QTableWidget* functionsTable() const;
    QTableWidget* processesTable() const;
    void selectStack(const QString& id);
    void setRegionMaterial(int row, const QString& materialId);
    void setLayerRegion(int row, const QString& regionId);
    void addLayer();
    void removeLayer(int row);
    void moveLayer(int row, int delta);
    void addField();
    void removeField(int row);
    void addProcess();
    void removeProcess(int row);

private:
    void fill();
    void fillLayers();
    void captureLayers();
    nlohmann::json clean() const;  // the architecture without the service's revision and issues
    std::unique_ptr<Ui::MatterEditorDialog> ui_;
    MatterController& controller_;
    QString id_;
    nlohmann::json original_ = nlohmann::json::object();
    nlohmann::json stacks_ = nlohmann::json::array();  // the stacks as edited
    int currentStack_ = -1;
    QString lastDescription_;
};
