// The "Physical Computing Studio" (REQ-CHAT-20261128-149, RES-PHC-039): a design (the task, the
// physical network, encodings, excitations, readouts, references, benchmarks) started from the
// catalog's example, validated against the catalog, kept in the project, run by request kind
// (an operation, a benchmark, a comparison of configurations, the topology, a transition, a
// nonlinear characterization, a wave field), and looked at through the views of its result:
// curves from the result's own numbers in the order of the operation's stages, the computation
// records of the physical and the digital parts, and the provenance (content keys, request).
#pragma once

#include "coupling/AdaptiveViews.h"

#include <QWidget>

#include <nlohmann/json.hpp>

#include <memory>
#include <vector>

class PhysicalComputingController;
class PlotWidget;
class QPushButton;
namespace Ui {
class PhysicalComputingPanel;
}

class PhysicalComputingPanel : public QWidget {
    Q_OBJECT
public:
    explicit PhysicalComputingPanel(QWidget* parent = nullptr);
    ~PhysicalComputingPanel() override;

    void setController(PhysicalComputingController* controller);

    // For tests and Demo Studio.
    void loadExample();
    QString designText() const;
    void setDesignText(const QString& text);
    bool validateDesign();               // true when valid; issues listed
    int issueCount() const;
    bool saveDesign();
    int storedCount() const;
    void selectStored(const QString& id);
    QStringList kindChoices() const;
    void selectKind(const QString& kind);
    QString requestText() const;
    void setRequestText(const QString& text);
    bool runRequest();                   // false with statusText() when it did not run
    QStringList viewChoices() const;
    void selectView(const QString& id);
    const PlotWidget& plot() const;
    QString statusText() const;
    QString noteText() const;
    QString provenance() const;
    const nlohmann::json& result() const { return result_; }
    // A full-wave result's field in the viewport, in step with the plot's time marker (REQ-CHAT-20261128-152).
    QStringList fieldPlanes() const;
    bool selectFieldPlane(const QString& id);
    int fieldFrameCount() const;
    void showFieldFrame(int index);
    void playField(bool playing);
    double fieldTime() const;  // s

private:
    void refreshStored();
    void showView(int index);
    void fillRequestTemplate(const QString& kind);
    void markTime(double simulatedSeconds);

    std::unique_ptr<Ui::PhysicalComputingPanel> ui_;
    PhysicalComputingController* controller_ = nullptr;
    nlohmann::json result_ = nlohmann::json::object();
    std::vector<resonant::coupling::AdaptiveView> views_;
};
