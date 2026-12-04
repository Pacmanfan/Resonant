// The "Distributed Systems" panel (REQ-CHAT-20261128-178, RES-DPS-032..036): the Distributed Physical
// Systems Studio. A map of the network (physical couplings solid, information channels dashed, filtered
// by relation, kind and neighbourhood), the network editor (nodes, positions, operating states, physical
// couplings by catalogued models, information channels, medium, clocks, coordination, and any edit of
// the catalog), the inspector (a node in the context of the network), the operation (initialize, start,
// pause, step, resume, stop, reset; faults, the medium and reconfiguration while it runs; simulated and
// wall-clock time apart; strategies compared), the network analysis and the datasets of the
// visualization engine. Every action goes through DistributedSystemService: nothing is shown that the
// service did not compute, and every change of the system is one undoable step.
#pragma once

#include <QWidget>

#include <nlohmann/json.hpp>

#include <memory>

class DistributedController;
class NetworkView;
class PlotWidget;
class QPushButton;
class QTimer;
class QTreeWidget;
namespace Ui {
class DistributedPanel;
}

class DistributedPanel : public QWidget {
    Q_OBJECT
public:
    explicit DistributedPanel(QWidget* parent = nullptr);
    ~DistributedPanel() override;

    void setController(DistributedController* controller);

    // For tests and Demo Studio.
    QStringList systemChoices() const;
    void selectSystem(const QString& id);
    QString currentSystem() const;
    void selectNode(const QString& id);
    QString selectedNode() const;
    int nodeRows() const;
    NetworkView& networkView() const;
    void setNodeForm(const QString& id, const QString& kind, double x, double y, double z, double actuatorMaximum);
    void setConnection(const QString& from, const QString& to, const QString& model);
    void setEditText(const QString& json);
    void setRun(double frequencyHz, double epoch, double duration, double pilotPeriod);
    void setFault(const QString& kind, const QString& target, double value, double duration);
    void setLiveMode(const QString& node, const QString& mode);
    void setFilter(bool physical, bool information, const QString& kind = QString(), bool around = false, int depth = 1);
    void setStrategies(const QString& json);
    void setDrive(const QString& drive);
    QPushButton* button(const QString& name) const;  // by object name
    QString statusText() const;
    QString stateText() const;
    QString clocksText() const;
    QString inspectedText() const;
    QTreeWidget* inspectorTree() const;
    QTreeWidget* analysisTree() const;
    QTreeWidget* datasetsTree() const;
    int strategyRows() const;
    int pathwayRows() const;
    const PlotWidget& operationPlot() const;
    const nlohmann::json& lastInspection() const { return inspection_; }
    const nlohmann::json& lastAnalysis() const { return analysis_; }
    const nlohmann::json& lastScene() const { return scene_; }
    const nlohmann::json& lastStatus() const { return status_; }
    // CAN-1 and Demo Studio (REQ-CHAT-20261128-179, Demo U): an evaluation run through the service with its result
    // shown in the analysis section; a section shown by name.
    bool runRequest(const nlohmann::json& request, QString* why = nullptr);
    bool showSection(const QString& name);
    QStringList sectionChoices() const;
    bool showDataset(const QString& id, QString* why = nullptr);
    bool running() const;
    void selectDataset(const QString& id);
    // Advances a running operation by one timer tick (what the timer does).
    void tick();

public slots:
    void refresh();

private:
    nlohmann::json system() const;
    void showSystem();
    void applyFilter();
    void addNode();
    void moveSelected();
    void moveNode(const QString& node, double x, double y);
    void setMode();
    void connectNodes();
    void addChannel();
    void setMedium();
    void setCoordination();
    void setClock();
    void fillEditTemplate();
    void applyEdit();
    void newSystem();
    void deleteSystem();
    void inspect();
    void operate(const nlohmann::json& request, const QString& done);
    void initialize();
    void showStatus(const nlohmann::json& status);
    void injectFault();
    void changeMedium();
    void reconfigure();
    void compareStrategies();
    void analyze();
    void can1Study();
    void fillScene();
    void computeScene();
    void showInViewport();
    void plotSeries();
    bool edit(const nlohmann::json& request, const QString& done);
    void status(const QString& text);

    std::unique_ptr<Ui::DistributedPanel> ui_;
    DistributedController* controller_ = nullptr;
    QTimer* timer_ = nullptr;
    nlohmann::json systems_ = nlohmann::json::array();
    nlohmann::json catalog_ = nlohmann::json::object();
    nlohmann::json inspection_ = nlohmann::json::object();
    nlohmann::json analysis_ = nlohmann::json::object();
    nlohmann::json scene_ = nlohmann::json::object();
    nlohmann::json status_ = nlohmann::json::object();
    QString selected_;
    bool filling_ = false;
};
