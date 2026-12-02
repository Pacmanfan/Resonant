#pragma once

// The visualization dock (REQ-CHAT-20261128-031, RES-VIS-087..089, ADR-000274): one contextual
// panel over the application's visualization workspace, so nothing needs a separate program.
// Expandable sections keep the workspace uncluttered; only what applies to the selected layer is
// shown:
//
//   Layers        the stack (visibility check boxes, order), add / remove / up / down; a new
//                 layer: dataset, technique, quantity, with useful defaults
//   Layer         technique and quantity of the selected layer; its colour map, scaling, range,
//                 bands, thresholds and opacity (colour-map editor); a transfer function for
//                 volumes; glyph scale and density for glyph techniques
//   Probe         a position read in every dataset shown (units, components, source)
//   Time          the scene's time: play, pause, step, scrub, speed, loop
//   Slice         a plane through a volume as a new colour-mapped layer
//   Camera        standard views and framing
//   Compare       the difference of two datasets as a new dataset and layer
//   Presets       personalities applied to the chosen datasets; presentation states saved and
//                 restored
//   Diagnostics   frame rate, times, memory, layers (RES-VIS-079)
//
// The layout is a Qt Designer form (forms/VisualizationPanel.ui); the catalogs of the engine
// (techniques, quantities, colour maps, transfer functions, presets) fill its lists in code.
//
// The panel holds no state of its own: everything it shows is the workspace's, and every edit
// goes through the workspace (the same calls the Demo Studio makes).

#include "visualization/Exploration.h"

#include <QWidget>

#include <memory>
#include <optional>
#include <string>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QListWidget;
class QPushButton;
class QSlider;
class QSpinBox;
class QTableWidget;
class QTimer;
class QToolBox;
class VisualizationWorkspace;

namespace Ui {
class VisualizationPanel;
}

class VisualizationPanel : public QWidget {
    Q_OBJECT
public:
    explicit VisualizationPanel(QWidget* parent = nullptr);
    ~VisualizationPanel() override;

    void setWorkspace(VisualizationWorkspace* workspace);
    VisualizationWorkspace* workspace() const { return workspace_; }

    // The selected layer's id (empty: none).
    std::string selectedLayer() const;
    void selectLayer(const std::string& id);
    // The section titles, in order (for help and tests).
    QStringList sections() const;
    void showSection(const QString& title);
    // Reads the probe position fields into a probe of the workspace and shows the readings.
    void probeAt(const resonant::Vec3& position);
    // The timeline's state (for tests).
    double timelineTime() const;
    bool playing() const;

public slots:
    void refresh();

private:
    void build();
    void refreshLayers();
    void refreshProperties();
    void refreshDatasets();
    void refreshStates();
    void addLayer();
    void removeLayer();
    void moveLayer(int delta);
    void applyProperties();
    void applySlice();
    void applyComparison();
    void applyPreset();
    void stepTime(int direction);
    void tick();
    void updateDiagnostics();

    std::unique_ptr<Ui::VisualizationPanel> ui_;  // forms/VisualizationPanel.ui
    VisualizationWorkspace* workspace_ = nullptr;
    bool updating_ = false;
    QToolBox* sections_ = nullptr;
    // Layers
    QListWidget* layers_ = nullptr;
    QComboBox* newDataset_ = nullptr;
    QComboBox* newTechnique_ = nullptr;
    QPushButton* add_ = nullptr;
    QPushButton* remove_ = nullptr;
    QPushButton* up_ = nullptr;
    QPushButton* down_ = nullptr;
    // Layer properties
    QWidget* properties_ = nullptr;
    QComboBox* technique_ = nullptr;
    QComboBox* quantity_ = nullptr;
    QComboBox* component_ = nullptr;
    QComboBox* colorMap_ = nullptr;
    QComboBox* scaling_ = nullptr;
    QCheckBox* automatic_ = nullptr;
    QDoubleSpinBox* minimum_ = nullptr;
    QDoubleSpinBox* maximum_ = nullptr;
    QSpinBox* bands_ = nullptr;
    QCheckBox* below_ = nullptr;
    QDoubleSpinBox* belowValue_ = nullptr;
    QSlider* opacity_ = nullptr;
    QWidget* transferBox_ = nullptr;
    QComboBox* transferPreset_ = nullptr;
    QWidget* glyphBox_ = nullptr;
    QDoubleSpinBox* glyphScale_ = nullptr;
    QSpinBox* stride_ = nullptr;
    QComboBox* timeSource_ = nullptr;
    QComboBox* quality_ = nullptr;
    QLabel* layerProblem_ = nullptr;
    // Probe
    QDoubleSpinBox* probe_[3] = {nullptr, nullptr, nullptr};
    QTableWidget* readings_ = nullptr;
    // Time
    std::unique_ptr<resonant::visualization::Timeline> timeline_;
    QSlider* timeSlider_ = nullptr;
    QLabel* timeLabel_ = nullptr;
    QPushButton* play_ = nullptr;
    QDoubleSpinBox* speed_ = nullptr;
    QCheckBox* loop_ = nullptr;
    QTimer* timer_ = nullptr;
    std::vector<double> instants_;
    // Slice
    QComboBox* sliceDataset_ = nullptr;
    QComboBox* sliceAxis_ = nullptr;
    QDoubleSpinBox* slicePosition_ = nullptr;
    // Compare
    QComboBox* compareA_ = nullptr;
    QComboBox* compareB_ = nullptr;
    QLabel* compareResult_ = nullptr;
    // Presets and states
    QComboBox* preset_ = nullptr;
    QLabel* presetNotes_ = nullptr;
    QComboBox* states_ = nullptr;
    // Diagnostics
    QLabel* diagnostics_ = nullptr;
};
