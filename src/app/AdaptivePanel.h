// The "Adaptive Systems" panel (REQ-CHAT-20261128-131, RES-ADS-028, RES-ADS-029): the
// adaptive-systems workspace. A study of any kind (the plant, the excitation, the sensors,
// the tracker, the actuator, the loop) started from the kind's runnable example, kept in the
// project, run, and looked at through the views its result supports: response curves with
// their stable and unstable parts, phase portraits with Poincare sections, energy exchange,
// tracking, control and net-energy histories. Time-based views share one time, read out for
// every signal at once. Nothing is drawn that the result does not contain.
#pragma once

#include "coupling/AdaptiveViews.h"

#include <QWidget>

#include <nlohmann/json.hpp>

#include <memory>
#include <vector>

class AdaptiveController;
class PlotWidget;
class QPushButton;
namespace Ui {
class AdaptivePanel;
}

class AdaptivePanel : public QWidget {
    Q_OBJECT
public:
    explicit AdaptivePanel(QWidget* parent = nullptr);
    ~AdaptivePanel() override;

    void setController(AdaptiveController* controller);

    // For tests.
    QStringList kindChoices() const;
    void selectKind(const QString& id);
    QPushButton* exampleButton() const;
    QPushButton* runButton() const;
    QPushButton* saveButton() const;
    QPushButton* deleteButton() const;
    QString studyText() const;
    void setStudyText(const QString& text);
    int storedCount() const;
    void selectStored(const QString& id);
    QString storedId() const;
    // Runs the study stored under this id (Demo Studio's "adaptive.study"); false with statusText() when it did not run.
    bool runStored(const QString& id);
    QStringList viewChoices() const;
    void selectView(const QString& id);
    const PlotWidget& plot() const;
    void setTime(double seconds);
    double time() const { return time_; }
    int valueRows() const;
    QString valueOf(const QString& signal) const;
    QString statusText() const;
    QString noteText() const;
    QString summary() const;
    const nlohmann::json& result() const { return result_; }

public slots:
    void refresh();

private:
    void fillStored();
    void showKind();
    void runStudy();
    void showResult();
    void showView();
    void showTime();

    std::unique_ptr<Ui::AdaptivePanel> ui_;
    AdaptiveController* controller_ = nullptr;
    nlohmann::json catalog_ = nlohmann::json::object();
    nlohmann::json result_ = nlohmann::json::object();
    std::vector<resonant::coupling::AdaptiveView> views_;
    double time_ = 0.0, timeFrom_ = 0.0, timeTo_ = 0.0;
    bool filling_ = false;
};
