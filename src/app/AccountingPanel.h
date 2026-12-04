// The "Accounting" panel (REQ-CHAT-20261126-022, RES-ACC-016): a study run as a job, its
// system boundary chosen from the study's systems or ticked member by member (the same
// exchanges are reclassified without running again), the flows with calculated widths, the
// conservation checks with their statuses and missing contributions, the breakdown, the
// forces with their origins, the histories, a record kept in the project and an export.
// The energy ledger (REQ-CHAT-20261128-052, RES-ACC-017, Demonstration M): every junction with what
// one side gives and the other receives (the result's own ledger, and the local checks of the energy
// scene shown in space), the input against the output plus the stored energy over time, and the study's
// energy in space in the viewport ("Show in space").
#pragma once

#include <QWidget>

#include <nlohmann/json.hpp>

#include <memory>

class AccountingController;
class EnergyFlowView;
namespace Ui {
class AccountingPanel;
}
class QPushButton;

class AccountingPanel : public QWidget {
    Q_OBJECT
public:
    explicit AccountingPanel(QWidget* parent = nullptr);
    ~AccountingPanel() override;

    void setController(AccountingController* controller);

    // Demo Studio and tests (RES-ACC-017): the study run as a job (resultReady follows), a tab by
    // name (flows, checks, breakdown, forces, history, junctions), a series by name ("energy:stored",
    // "energy:balance" - the input against the output plus the stored energy).
    bool runStudy(QString* why = nullptr);
    QString currentStudy() const;
    bool showTab(const QString& name);
    QString currentTab() const;
    bool selectSeries(const QString& name);
    const nlohmann::json& result() const { return result_; }
    const nlohmann::json& report() const { return report_; }
    // The local checks of the energy scene shown in space, listed with the junctions.
    void setSceneChecks(const nlohmann::json& checks);
    int junctionRows() const;
    QString junctionCell(int row, int column) const;  // 0 junction, 1 status, 2 given, 3 received, 4 difference, 5 tolerance, 6 unit, 7 mechanism
    int plottedCurves() const;
    QPushButton* spaceButton() const;

    // For tests.
    int studyCount() const;
    void selectStudy(const QString& id);
    QPushButton* runButton() const;
    QPushButton* applyButton() const;
    QPushButton* saveButton() const;
    QStringList systemChoices() const;
    void selectSystem(const QString& id);
    void tickMembers(const QStringList& ids);
    QStringList familyChoices() const;
    void selectFamily(const QString& id);
    QString checkStatus(const QString& model) const;
    const EnergyFlowView& flowView() const;
    int forceRows() const;
    QStringList seriesChoices() const;
    void showSeries(int index);
    int plottedPoints() const;
    QString statusText() const;
    bool exportTo(const QString& path);

public slots:
    void refresh();

signals:
    // "Show in space": the study's energy scene in the viewport.
    void energySceneRequested(const QString& studyId);

private:
    void showResult(const QString& resultId);
    void showReport(const nlohmann::json& report);
    void showFlows();
    void plotSeries();
    void showJunctions();

    std::unique_ptr<Ui::AccountingPanel> ui_;
    AccountingController* controller_ = nullptr;
    QString resultId_;
    nlohmann::json result_ = nlohmann::json::object();
    nlohmann::json report_ = nlohmann::json::object();
    nlohmann::json sceneChecks_ = nlohmann::json::array();
    bool filling_ = false;
};
