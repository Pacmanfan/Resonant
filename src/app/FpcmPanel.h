// The "Field-Programmable Materials" panel (REQ-CHAT-20261128-160, RES-FPCM-027..031): the
// Field-Programmable Materials Studio as eight focused sections over one workspace, each reusing the
// application's own widgets and the visualization workspace -
//   Mechanism    (A) the families and mechanisms (implemented or what they miss); the material's
//                constitutive model, state variables, envelope and fidelity; a cell's response
//   States       (B) configurations, local and spatially varying; their property maps; commanded states
//   Electrodes   (C) electrodes, segmentation and control channels with the voltages applied
//   Field        (D, E) the solved control field and the datasets of the visualization engine
//   Simulation   (F, G) the coupled chain into the wave field, the comparison with a baseline, a sweep as a job;
//                the reference application EPEWL-1, the electrically programmable lens, as a job (RES-FPCM-036)
//   Inverse design (H) the optimization framework's adapter, the best design saved as a commanded state
//   Transitions  (I) the change between two states, a channel's step, the cost of cycling
//   Validation   (J) calibration, parameters with provenance and uncertainty, limits, status
// Every action goes through FieldProgrammableMaterialService: nothing shown that the service did not
// compute, every change one undoable step, and no limit or fidelity restriction is bypassed.
#pragma once

#include "foundation/Result.h"

#include <QWidget>

#include <nlohmann/json.hpp>

#include <map>
#include <memory>
#include <string>

class FpcmController;
class PlotWidget;
class QPushButton;
class QTimer;
class QTreeWidget;
namespace Ui {
class FpcmPanel;
}

class FpcmPanel : public QWidget {
    Q_OBJECT
public:
    explicit FpcmPanel(QWidget* parent = nullptr);
    ~FpcmPanel() override;

    void setController(FpcmController* controller);

    // For tests and Demo Studio.
    QStringList regionChoices() const;
    QStringList materialChoices() const;
    void selectRegion(const QString& id);
    void selectMaterial(const QString& id);
    void setConfiguration(const QString& json);
    void setWave(const QString& json);
    void setBaseline(const QString& json);
    void setVoltage(const QString& channel, double volts);
    void setRespond(const QString& controls, double thicknessMm);
    void setStateId(const QString& id);
    void setFrequencies(const QString& list);
    void setDesign(const QString& objective, const QString& sense, const QString& algorithm, int budget);
    void setPromoteId(const QString& id);
    void setTransition(const QString& from, const QString& to, double duration);
    void selectDataset(const QString& id);
    QPushButton* button(const QString& name) const;
    QString statusText() const;
    QString text(const QString& label) const;  // a label's text by object name
    QTreeWidget* tree(const QString& name) const;
    int rows(const QString& table) const;
    int states() const;
    const PlotWidget& plot(const QString& name) const;
    const nlohmann::json& lastResult() const { return last_; }
    // Demo Studio (REQ-CHAT-20261128-162, Demo S): a request through the service as the panel's own actions
    // make it (an edit is one undoable step; a scene fills the datasets; a lens study its section), a section
    // shown, a computed dataset shown in the viewport as a layer.
    bool runRequest(nlohmann::json request, QString* why = nullptr);
    QStringList sectionChoices() const;
    bool showSection(const QString& name);
    bool showDataset(const QString& id, QString* why = nullptr);
    const nlohmann::json& lastScene() const { return scene_; }
    bool jobRunning() const;

public slots:
    void refresh();

private:
    nlohmann::json workspace() const { return workspace_; }
    nlohmann::json region() const;
    nlohmann::json configuration() const;
    nlohmann::json wave() const;
    std::map<std::string, double> voltages() const;
    void showRegion();
    void showMechanisms();
    void showMaterial();
    void respond();
    void properties();
    void saveState();
    void removeState();
    void addElectrode();
    void removeElectrode();
    void segment();
    void solveField();
    void computeScene();
    void fillDatasets();
    void showField(const nlohmann::json& field);
    void showInViewport();
    void plotSeries();
    void simulate();
    void compare();
    void sweep();
    void lensStudy();
    void showLensStudy(const QString& job);
    void pollJob();
    void cancelJob();
    void design();
    void promote();
    void sensitivity();
    void between();
    void step();
    void cycle();
    void validate();
    void uncertainty();
    bool edit(const nlohmann::json& request, const QString& done);
    resonant::Result<nlohmann::json> evaluate(nlohmann::json request);
    void status(const QString& text);

    std::unique_ptr<Ui::FpcmPanel> ui_;
    FpcmController* controller_ = nullptr;
    QTimer* poll_ = nullptr;
    QString job_;
    nlohmann::json catalog_ = nlohmann::json::object();
    nlohmann::json workspace_ = nlohmann::json::object();
    nlohmann::json last_ = nlohmann::json::object();
    nlohmann::json scene_ = nlohmann::json::object();
    nlohmann::json design_ = nlohmann::json::object();
    bool filling_ = false;
};
