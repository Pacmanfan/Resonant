#include "VisualizationPanel.h"

#include "ViewportWidget.h"
#include "VisualizationWorkspace.h"
#include "ui_VisualizationPanel.h"

#include "visualization/ColorMap.h"
#include "visualization/Isosurfaces.h"
#include "visualization/Presets.h"
#include "visualization/TransferFunction.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QTableWidget>
#include <QTimer>
#include <QToolBox>

#include <algorithm>
#include <cmath>
#include <functional>
#include <set>

namespace vis = resonant::visualization;
using resonant::Vec3;

namespace {

const std::vector<vis::Technique>& techniques()
{
    static const std::vector<vis::Technique> all = {vis::Technique::ColorMap,     vis::Technique::Contours,  vis::Technique::FilledContours,
                                                    vis::Technique::Volume,       vis::Technique::Isosurface, vis::Technique::Glyphs,
                                                    vis::Technique::Streamlines,  vis::Technique::Lic,        vis::Technique::Particles,
                                                    vis::Technique::TensorGlyphs, vis::Technique::Geometry};
    return all;
}

QString techniqueLabel(vis::Technique t)
{
    switch (t) {
    case vis::Technique::ColorMap: return QStringLiteral("Colour map");
    case vis::Technique::Contours: return QStringLiteral("Contour lines");
    case vis::Technique::FilledContours: return QStringLiteral("Filled contours");
    case vis::Technique::Volume: return QStringLiteral("Volume");
    case vis::Technique::Isosurface: return QStringLiteral("Isosurfaces");
    case vis::Technique::Glyphs: return QStringLiteral("Vector glyphs");
    case vis::Technique::Streamlines: return QStringLiteral("Streamlines");
    case vis::Technique::Lic: return QStringLiteral("LIC");
    case vis::Technique::Particles: return QStringLiteral("Particles");
    case vis::Technique::TensorGlyphs: return QStringLiteral("Tensor glyphs");
    case vis::Technique::Geometry: return QStringLiteral("Geometry");
    }
    return {};
}

const QStringList kDerivations = {QStringLiteral("as-is"),         QStringLiteral("magnitude"), QStringLiteral("real"),     QStringLiteral("imaginary"),
                                  QStringLiteral("phase"),         QStringLiteral("instantaneous"), QStringLiteral("component"), QStringLiteral("von-mises"),
                                  QStringLiteral("principal"),     QStringLiteral("trace"),     QStringLiteral("level")};

// A technique that fits a dataset, for a new layer's default.
vis::Technique defaultTechnique(const vis::FieldDataset& d)
{
    const bool grid = d.geometry->kind == vis::GeometryKind::Grid;
    const int dim = d.geometry->domainDimension();
    if (d.layout.rank == 1)
        return vis::Technique::Glyphs;
    if (d.layout.rank == 2)
        return d.layout.symmetric ? vis::Technique::TensorGlyphs : vis::Technique::ColorMap;
    return grid && dim == 3 ? vis::Technique::Volume : vis::Technique::ColorMap;
}

}  // namespace

VisualizationPanel::VisualizationPanel(QWidget* parent) : QWidget(parent), ui_(std::make_unique<Ui::VisualizationPanel>())
{
    build();
}

VisualizationPanel::~VisualizationPanel() = default;

void VisualizationPanel::build()
{
    // The layout is the form (forms/VisualizationPanel.ui); what depends on the engine's catalogs
    // (techniques, quantities, colour maps, transfer functions, presets) is filled here.
    ui_->setupUi(this);
    sections_ = ui_->visualizationSections;

    // Layers
    layers_ = ui_->visualizationLayers;
    newDataset_ = ui_->visualizationNewDataset;
    newTechnique_ = ui_->visualizationNewTechnique;
    newTechnique_->addItem(tr("Automatic"), QString());
    for (vis::Technique t : techniques())
        newTechnique_->addItem(techniqueLabel(t), QString::fromLatin1(vis::toString(t).data(), static_cast<int>(vis::toString(t).size())));
    ui_->newLayerRow->setStretch(0, 2);
    ui_->newLayerRow->setStretch(1, 1);
    add_ = ui_->visualizationAddLayer;
    remove_ = ui_->visualizationRemoveLayer;
    up_ = ui_->layerUpButton;
    down_ = ui_->layerDownButton;
    connect(add_, &QPushButton::clicked, this, [this] { addLayer(); });
    connect(remove_, &QPushButton::clicked, this, [this] { removeLayer(); });
    connect(up_, &QPushButton::clicked, this, [this] { moveLayer(-1); });
    connect(down_, &QPushButton::clicked, this, [this] { moveLayer(+1); });
    connect(layers_, &QListWidget::currentRowChanged, this, [this] { refreshProperties(); });
    connect(layers_, &QListWidget::itemChanged, this, [this](QListWidgetItem* item) {
        if (updating_ || !workspace_)
            return;
        if (resonant::Status s = workspace_->setLayerVisible(item->data(Qt::UserRole).toString().toStdString(), item->checkState() == Qt::Checked); !s)
            layerProblem_->setText(QString::fromStdString(s.message()));
    });

    // Layer properties
    properties_ = ui_->layerPage;
    technique_ = ui_->visualizationTechnique;
    for (vis::Technique t : techniques())
        technique_->addItem(techniqueLabel(t), QString::fromLatin1(vis::toString(t).data(), static_cast<int>(vis::toString(t).size())));
    quantity_ = ui_->visualizationQuantity;
    quantity_->addItems(kDerivations);
    component_ = ui_->visualizationComponent;
    colorMap_ = ui_->visualizationColorMap;
    for (const vis::ColorMap& m : vis::builtInColorMaps()) {
        colorMap_->addItem(QString::fromStdString(m.name), QString::fromStdString(m.id));
        colorMap_->setItemData(colorMap_->count() - 1, QString::fromStdString(m.description), Qt::ToolTipRole);
    }
    scaling_ = ui_->visualizationScaling;
    for (vis::Scaling s : {vis::Scaling::Linear, vis::Scaling::Logarithmic, vis::Scaling::Symmetric})
        scaling_->addItem(QString::fromLatin1(vis::toString(s).data(), static_cast<int>(vis::toString(s).size())));
    automatic_ = ui_->visualizationAutomaticRange;
    minimum_ = ui_->visualizationMinimum;
    maximum_ = ui_->visualizationMaximum;
    bands_ = ui_->visualizationBands;
    below_ = ui_->visualizationHideBelow;
    belowValue_ = ui_->visualizationBelowValue;
    opacity_ = ui_->visualizationOpacity;
    timeSource_ = ui_->visualizationTimeSource;
    quality_ = ui_->visualizationQuality;
    // Volumes only: the transfer function.
    transferBox_ = ui_->visualizationTransferBox;
    transferPreset_ = ui_->visualizationTransferPreset;
    for (const std::string& name : vis::transferPresets())
        transferPreset_->addItem(QString::fromStdString(name));
    // Glyph techniques only: scale and density.
    glyphBox_ = ui_->visualizationGlyphBox;
    glyphScale_ = ui_->visualizationGlyphScale;
    stride_ = ui_->visualizationStride;
    layerProblem_ = ui_->visualizationLayerProblem;
    for (QComboBox* c : {technique_, quantity_, component_, colorMap_, scaling_, transferPreset_, timeSource_, quality_})
        connect(c, &QComboBox::currentIndexChanged, this, [this] { applyProperties(); });
    for (QDoubleSpinBox* s : {minimum_, maximum_, belowValue_, glyphScale_})
        connect(s, &QDoubleSpinBox::valueChanged, this, [this] { applyProperties(); });
    for (QSpinBox* s : {bands_, stride_})
        connect(s, &QSpinBox::valueChanged, this, [this] { applyProperties(); });
    for (QCheckBox* c : {automatic_, below_})
        connect(c, &QCheckBox::toggled, this, [this] { applyProperties(); });
    connect(opacity_, &QSlider::valueChanged, this, [this] { applyProperties(); });

    // Probe
    probe_[0] = ui_->visualizationProbeX;
    probe_[1] = ui_->visualizationProbeY;
    probe_[2] = ui_->visualizationProbeZ;
    readings_ = ui_->visualizationReadings;
    connect(ui_->visualizationProbe, &QPushButton::clicked, this,
            [this] { probeAt(Vec3(probe_[0]->value(), probe_[1]->value(), probe_[2]->value())); });

    // Time
    timeSlider_ = ui_->visualizationTimeSlider;
    timeLabel_ = ui_->visualizationTimeLabel;
    play_ = ui_->visualizationPlay;
    speed_ = ui_->visualizationSpeed;
    loop_ = ui_->visualizationLoop;
    timeline_ = std::make_unique<vis::Timeline>(0.0, 1.0);
    timer_ = new QTimer(this);
    timer_->setInterval(40);
    connect(timer_, &QTimer::timeout, this, [this] { tick(); });
    connect(play_, &QPushButton::toggled, this, [this](bool on) {
        on ? timeline_->play() : timeline_->pause();
        on ? timer_->start() : timer_->stop();
        play_->setText(on ? tr("Pause") : tr("Play"));
    });
    connect(ui_->visualizationStepBack, &QPushButton::clicked, this, [this] { stepTime(-1); });
    connect(ui_->visualizationStep, &QPushButton::clicked, this, [this] { stepTime(+1); });
    connect(speed_, &QDoubleSpinBox::valueChanged, this, [this](double v) { timeline_->setSpeed(v); });
    connect(loop_, &QCheckBox::toggled, this, [this](bool on) { timeline_->setLoop(on); });
    connect(timeSlider_, &QSlider::sliderMoved, this, [this](int v) {
        if (instants_.size() < 2 || !workspace_)
            return;
        const double t = instants_.front() + (instants_.back() - instants_.front()) * v / 1000.0;
        timeline_->scrub(t);
        workspace_->setTime(timeline_->time());
    });

    // Slice
    sliceDataset_ = ui_->visualizationSliceDataset;
    sliceAxis_ = ui_->visualizationSliceAxis;
    slicePosition_ = ui_->visualizationSlicePosition;
    connect(ui_->visualizationAddSlice, &QPushButton::clicked, this, [this] { applySlice(); });

    // Camera
    const std::vector<std::pair<QPushButton*, std::function<void(ViewportWidget&)>>> views = {
        {ui_->visualizationViewTop, [](ViewportWidget& v) { v.viewTop(); }},
        {ui_->visualizationViewFront, [](ViewportWidget& v) { v.viewFront(); }},
        {ui_->visualizationViewRight, [](ViewportWidget& v) { v.viewRight(); }},
        {ui_->visualizationFrameAll, [](ViewportWidget& v) { v.frameAll(); }},
        {ui_->visualizationResetCamera, [](ViewportWidget& v) { v.resetCamera(); }}};
    for (const auto& [button, action] : views)
        connect(button, &QPushButton::clicked, this, [this, f = action] {
            if (workspace_ && workspace_->viewport())
                f(*workspace_->viewport());
        });

    // Compare
    compareA_ = ui_->visualizationCompareA;
    compareB_ = ui_->visualizationCompareB;
    compareResult_ = ui_->visualizationCompareResult;
    connect(ui_->visualizationCompare, &QPushButton::clicked, this, [this] { applyComparison(); });

    // Presets and states
    preset_ = ui_->visualizationPreset;
    for (const vis::PresetInfo& p : vis::builtInPresets()) {
        preset_->addItem(QString::fromStdString(p.name), QString::fromStdString(p.id));
        preset_->setItemData(preset_->count() - 1, QString::fromStdString(p.description), Qt::ToolTipRole);
    }
    presetNotes_ = ui_->visualizationPresetNotes;
    states_ = ui_->visualizationStates;
    // A state to and from a file (resonant.vis-configuration): reproducible views across sessions.
    connect(ui_->visualizationExportState, &QPushButton::clicked, this, [this] {
        if (!workspace_ || states_->currentText().isEmpty())
            return;
        const QString path = QFileDialog::getSaveFileName(this, tr("Export visualization state"), states_->currentText() + QStringLiteral(".json"),
                                                          tr("Visualization configurations (*.json)"));
        if (path.isEmpty())
            return;
        resonant::Status s = workspace_->exportState(states_->currentText().toStdString(), path);
        presetNotes_->setText(s ? tr("Exported to %1.").arg(path) : QString::fromStdString(s.message()));
    });
    connect(ui_->visualizationImportState, &QPushButton::clicked, this, [this] {
        if (!workspace_)
            return;
        const QString path = QFileDialog::getOpenFileName(this, tr("Import visualization state"), QString(), tr("Visualization configurations (*.json)"));
        if (path.isEmpty())
            return;
        auto name = workspace_->importState(path);
        if (!name) {
            presetNotes_->setText(QString::fromStdString(name.message()));
            return;
        }
        refreshStates();
        states_->setCurrentText(QString::fromStdString(name.value()));
        presetNotes_->setText(tr("Imported '%1': Restore state shows it.").arg(QString::fromStdString(name.value())));
    });
    connect(ui_->visualizationApplyPreset, &QPushButton::clicked, this, [this] { applyPreset(); });
    connect(ui_->visualizationSaveState, &QPushButton::clicked, this, [this] {
        if (!workspace_ || states_->currentText().isEmpty())
            return;
        workspace_->saveState(states_->currentText().toStdString());
        refreshStates();
    });
    connect(ui_->visualizationRestoreState, &QPushButton::clicked, this, [this] {
        if (!workspace_)
            return;
        if (resonant::Status s = workspace_->restoreState(states_->currentText().toStdString()); !s) {
            presetNotes_->setText(QString::fromStdString(s.message()));
        } else {
            QStringList notes;
            for (const std::string& n : workspace_->restoreNotes())
                notes << QString::fromStdString(n);
            presetNotes_->setText(notes.join(QStringLiteral("\n")));
        }
    });

    // Diagnostics
    diagnostics_ = ui_->visualizationDiagnostics;
    sections_->setCurrentIndex(0);
}


void VisualizationPanel::setWorkspace(VisualizationWorkspace* workspace)
{
    if (workspace_ == workspace)
        return;
    if (workspace_)
        disconnect(workspace_, nullptr, this, nullptr);
    workspace_ = workspace;
    if (workspace_) {
        connect(workspace_, &VisualizationWorkspace::changed, this, [this] { refresh(); });
        // Built for a frame: why a layer is not drawn and what it leaves out are now known.
        connect(workspace_, &VisualizationWorkspace::layersBuilt, this, [this] {
            if (!updating_)
                updateDiagnostics();
        });
    }
    refresh();
}

QStringList VisualizationPanel::sections() const
{
    QStringList out;
    for (int i = 0; i < sections_->count(); ++i)
        out << sections_->itemText(i);
    return out;
}

void VisualizationPanel::showSection(const QString& title)
{
    for (int i = 0; i < sections_->count(); ++i)
        if (sections_->itemText(i) == title)
            sections_->setCurrentIndex(i);
}

std::string VisualizationPanel::selectedLayer() const
{
    const QListWidgetItem* item = layers_->currentItem();
    return item ? item->data(Qt::UserRole).toString().toStdString() : std::string();
}

void VisualizationPanel::selectLayer(const std::string& id)
{
    for (int i = 0; i < layers_->count(); ++i)
        if (layers_->item(i)->data(Qt::UserRole).toString().toStdString() == id)
            layers_->setCurrentRow(i);
}

double VisualizationPanel::timelineTime() const
{
    return timeline_->time();
}

bool VisualizationPanel::playing() const
{
    return timeline_->playing();
}

void VisualizationPanel::refresh()
{
    if (updating_)
        return;
    refreshDatasets();
    refreshLayers();
    refreshProperties();
    refreshStates();
    updateDiagnostics();
}

void VisualizationPanel::refreshDatasets()
{
    const QSignalBlocker b1(newDataset_), b2(sliceDataset_), b3(compareA_), b4(compareB_);
    const QString keep[4] = {newDataset_->currentText(), sliceDataset_->currentText(), compareA_->currentText(), compareB_->currentText()};
    QComboBox* boxes[4] = {newDataset_, sliceDataset_, compareA_, compareB_};
    for (QComboBox* c : boxes)
        c->clear();
    instants_.clear();
    if (!workspace_)
        return;
    std::set<double> times;
    for (const std::string& id : workspace_->registry().ids()) {
        const QString name = QString::fromStdString(id);
        newDataset_->addItem(name);
        if (const auto f = workspace_->registry().field(id)) {
            compareA_->addItem(name);
            compareB_->addItem(name);
            if (f->geometry->kind == vis::GeometryKind::Grid && f->geometry->grid.dimension() == 3)
                sliceDataset_->addItem(name);
            if (f->metadata.time.kind == vis::TimeKind::Series)
                for (const vis::FieldFrame& fr : f->frames)
                    times.insert(fr.time);
        } else if (const auto p = workspace_->registry().particles(id)) {
            for (const vis::ParticleFrame& fr : p->frames)
                times.insert(fr.time);
        }
    }
    for (int i = 0; i < 4; ++i)
        if (const int k = boxes[i]->findText(keep[i]); k >= 0)
            boxes[i]->setCurrentIndex(k);
    instants_.assign(times.begin(), times.end());
    if (instants_.size() >= 2) {
        const double t = timeline_->time();
        timeline_ = std::make_unique<vis::Timeline>(instants_.front(), instants_.back());
        timeline_->scrub(std::clamp(t, instants_.front(), instants_.back()));
        timeline_->setSpeed(speed_->value());
        timeline_->setLoop(loop_->isChecked());
        if (play_->isChecked())
            timeline_->play();
    }
    timeSlider_->setEnabled(instants_.size() >= 2);
    const double t = workspace_->time();
    timeLabel_->setText(instants_.size() >= 2 ? tr("t = %1 s (%2 recorded instants from %3 to %4 s)")
                                                    .arg(t, 0, 'g', 6)
                                                    .arg(instants_.size())
                                                    .arg(instants_.front(), 0, 'g', 6)
                                                    .arg(instants_.back(), 0, 'g', 6)
                                              : tr("No dataset shown changes in time."));
    if (instants_.size() >= 2) {
        const QSignalBlocker b(timeSlider_);
        timeSlider_->setValue(static_cast<int>(std::lround(1000.0 * (t - instants_.front()) / (instants_.back() - instants_.front()))));
    }
}

void VisualizationPanel::refreshLayers()
{
    updating_ = true;
    const std::string keep = selectedLayer();
    layers_->clear();
    if (workspace_) {
        const auto problems = workspace_->problems();
        for (const vis::Layer& l : workspace_->stack().layers()) {
            auto* item = new QListWidgetItem(QString::fromStdString(l.name) + QStringLiteral(" - ") + techniqueLabel(l.technique), layers_);
            item->setData(Qt::UserRole, QString::fromStdString(l.id));
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(l.visible ? Qt::Checked : Qt::Unchecked);
            if (const auto it = problems.find(l.id); it != problems.end())
                item->setToolTip(tr("Not drawn: %1").arg(QString::fromStdString(it->second)));
        }
    }
    updating_ = false;
    if (!keep.empty())
        selectLayer(keep);
    if (layers_->currentRow() < 0 && layers_->count() > 0)
        layers_->setCurrentRow(layers_->count() - 1);
    remove_->setEnabled(layers_->currentRow() >= 0);
}

void VisualizationPanel::refreshProperties()
{
    const vis::Layer* l = workspace_ ? workspace_->stack().find(selectedLayer()) : nullptr;
    properties_->setEnabled(l != nullptr);
    if (!l)
        return;
    updating_ = true;
    const QSignalBlocker blockers[] = {QSignalBlocker(technique_), QSignalBlocker(quantity_),   QSignalBlocker(component_), QSignalBlocker(colorMap_),
                                       QSignalBlocker(scaling_),   QSignalBlocker(automatic_),  QSignalBlocker(minimum_),   QSignalBlocker(maximum_),
                                       QSignalBlocker(bands_),     QSignalBlocker(below_),      QSignalBlocker(belowValue_), QSignalBlocker(opacity_),
                                       QSignalBlocker(glyphScale_), QSignalBlocker(stride_),    QSignalBlocker(timeSource_), QSignalBlocker(quality_)};
    technique_->setCurrentIndex(technique_->findData(QString::fromLatin1(vis::toString(l->technique).data(), static_cast<int>(vis::toString(l->technique).size()))));
    quantity_->setCurrentText(QString::fromStdString(l->quantity.derivation));
    component_->clear();
    if (const auto f = workspace_->registry().field(l->dataset))
        for (const std::string& label : f->layout.labels)
            component_->addItem(QString::fromStdString(label));
    component_->setCurrentText(QString::fromStdString(l->quantity.component));
    component_->setEnabled(l->quantity.derivation == "component");
    colorMap_->setCurrentIndex(std::max(0, colorMap_->findData(QString::fromStdString(l->scale.colorMap))));
    scaling_->setCurrentText(QString::fromLatin1(vis::toString(l->scale.scaling).data(), static_cast<int>(vis::toString(l->scale.scaling).size())));
    automatic_->setChecked(l->scale.automaticRange);
    minimum_->setValue(l->scale.minimum);
    maximum_->setValue(l->scale.maximum);
    minimum_->setEnabled(!l->scale.automaticRange);
    maximum_->setEnabled(!l->scale.automaticRange);
    bands_->setValue(l->scale.bands);
    below_->setChecked(l->scale.below.has_value());
    belowValue_->setValue(l->scale.below.value_or(0.0));
    opacity_->setValue(static_cast<int>(std::lround(l->opacity * 100.0)));
    glyphScale_->setValue(l->glyphScale);
    stride_->setValue(l->stride);
    timeSource_->setCurrentText(QString::fromStdString(l->timeSource));
    quality_->setCurrentText(QString::fromStdString(l->quality));
    // Contextual: only what applies to this technique.
    transferBox_->setVisible(l->technique == vis::Technique::Volume);
    glyphBox_->setVisible(l->technique == vis::Technique::Glyphs || l->technique == vis::Technique::TensorGlyphs ||
                          l->technique == vis::Technique::Streamlines);
    const auto problems = workspace_->problems();
    const auto it = problems.find(l->id);
    layerProblem_->setText(it == problems.end() ? QString() : tr("Not drawn: %1").arg(QString::fromStdString(it->second)));
    updating_ = false;
}

void VisualizationPanel::refreshStates()
{
    const QSignalBlocker b(states_);
    const QString keep = states_->currentText();
    states_->clear();
    if (workspace_)
        for (const std::string& s : workspace_->states())
            states_->addItem(QString::fromStdString(s));
    states_->setCurrentText(keep);
}

void VisualizationPanel::addLayer()
{
    if (!workspace_ || newDataset_->currentText().isEmpty())
        return;
    vis::Layer l;
    l.dataset = newDataset_->currentText().toStdString();
    const QString chosen = newTechnique_->currentData().toString();
    if (const auto f = workspace_->registry().field(l.dataset)) {
        l.technique = chosen.isEmpty() ? defaultTechnique(*f) : *vis::techniqueFromString(chosen.toStdString());
        // Useful defaults: phasors show their magnitude; a colour map of a vector its magnitude too.
        if (f->complex || (f->layout.rank == 1 && l.technique != vis::Technique::Glyphs && l.technique != vis::Technique::Streamlines &&
                           l.technique != vis::Technique::Lic))
            l.quantity.derivation = f->layout.rank == 2 ? "von-mises" : "magnitude";
        if (f->layout.rank == 2 && (l.technique == vis::Technique::ColorMap || l.technique == vis::Technique::Contours))
            l.quantity.derivation = f->layout.symmetric ? "von-mises" : "trace";
        l.scale.colorMap = vis::defaultColorMap(*f).id;
    } else {
        l.technique = vis::Technique::Particles;
    }
    l.name = l.dataset;
    if (auto id = workspace_->addLayer(l); id)
        selectLayer(id.value());
}

void VisualizationPanel::removeLayer()
{
    if (!workspace_ || selectedLayer().empty())
        return;
    if (resonant::Status s = workspace_->removeLayer(selectedLayer()); !s)
        layerProblem_->setText(QString::fromStdString(s.message()));
}

void VisualizationPanel::moveLayer(int delta)
{
    if (!workspace_ || selectedLayer().empty())
        return;
    const std::string id = selectedLayer();
    const auto& layers = workspace_->stack().layers();
    const auto it = std::find_if(layers.begin(), layers.end(), [&](const vis::Layer& l) { return l.id == id; });
    if (it == layers.end())
        return;
    const int index = static_cast<int>(it - layers.begin()) + delta;
    if (index >= 0 && index < static_cast<int>(layers.size()))
        if (resonant::Status s = workspace_->moveLayer(id, index); !s)
            layerProblem_->setText(QString::fromStdString(s.message()));
    selectLayer(id);
}

void VisualizationPanel::applyProperties()
{
    if (updating_ || !workspace_)
        return;
    const vis::Layer* current = workspace_->stack().find(selectedLayer());
    if (!current)
        return;
    vis::Layer l = *current;
    const auto t = vis::techniqueFromString(technique_->currentData().toString().toStdString());
    if (t)
        l.technique = *t;
    l.quantity.derivation = quantity_->currentText().toStdString();
    l.quantity.component = component_->currentText().toStdString();
    l.scale.colorMap = colorMap_->currentData().toString().toStdString();
    l.scale.scaling = vis::scalingFromString(scaling_->currentText().toStdString()).value_or(vis::Scaling::Linear);
    l.scale.automaticRange = automatic_->isChecked();
    if (!l.scale.automaticRange) {
        l.scale.minimum = minimum_->value();
        l.scale.maximum = maximum_->value();
    }
    l.scale.bands = bands_->value();
    l.scale.below = below_->isChecked() ? std::optional<double>(belowValue_->value()) : std::nullopt;
    l.opacity = opacity_->value() / 100.0;
    l.glyphScale = glyphScale_->value();
    l.stride = stride_->value();
    l.timeSource = timeSource_->currentText().toStdString();
    l.quality = quality_->currentText().toStdString();
    if (resonant::Status s = workspace_->stack().check(l, workspace_->registry()); !s) {
        layerProblem_->setText(tr("Not applied: %1").arg(QString::fromStdString(s.message())));
        return;
    }
    if (resonant::Status s = workspace_->updateLayer(l); !s)
        layerProblem_->setText(tr("Not applied: %1").arg(QString::fromStdString(s.message())));
}

void VisualizationPanel::probeAt(const Vec3& position)
{
    for (int i = 0; i < 3; ++i) {
        const QSignalBlocker b(probe_[i]);
        probe_[i]->setValue(position[i]);
    }
    readings_->setRowCount(0);
    if (!workspace_)
        return;
    workspace_->addProbe(position);
    const vis::Probe p = workspace_->probe(position);
    for (const vis::ProbeReading& r : p.readings) {
        const int row = readings_->rowCount();
        readings_->insertRow(row);
        QString value;
        if (!r.valid) {
            value = tr("no value: %1").arg(QString::fromStdString(r.reason));
        } else {
            QStringList parts;
            for (std::size_t i = 0; i < r.values.size(); ++i) {
                const QString label = i < r.labels.size() && r.values.size() > 1 ? QString::fromStdString(r.labels[i]) + QStringLiteral(" ") : QString();
                parts << (r.values[i].imag() == 0.0 ? label + QString::number(r.values[i].real(), 'g', 6)
                                                    : label + tr("|%1| at %2 rad").arg(std::abs(r.values[i]), 0, 'g', 6).arg(std::arg(r.values[i]), 0, 'f', 3));
            }
            value = parts.join(QStringLiteral(", "));
        }
        readings_->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(r.dataset)));
        readings_->setItem(row, 1, new QTableWidgetItem(value));
        readings_->setItem(row, 2, new QTableWidgetItem(QString::fromStdString(r.unit)));
        readings_->setItem(row, 3, new QTableWidgetItem(QString::fromStdString(r.source)));
    }
}

void VisualizationPanel::stepTime(int direction)
{
    if (!workspace_)
        return;
    direction > 0 ? timeline_->stepForward(instants_) : timeline_->stepBackward(instants_);
    workspace_->setTime(timeline_->time());
}

void VisualizationPanel::tick()
{
    if (!workspace_ || !timeline_->playing())
        return;
    const double t = timeline_->advance(timer_->interval() / 1000.0);
    workspace_->setTime(t);
    if (!timeline_->playing()) {
        const QSignalBlocker b(play_);
        play_->setChecked(false);
        play_->setText(tr("Play"));
        timer_->stop();
    }
}

void VisualizationPanel::applySlice()
{
    if (!workspace_)
        return;
    const std::string id = sliceDataset_->currentText().toStdString();
    const auto f = workspace_->registry().field(id);
    if (!f)
        return;
    const vis::StructuredGrid& g = f->geometry->grid;
    const int axis = sliceAxis_->currentIndex();
    const Vec3 e[3] = {g.axisU, g.axisV, g.axisW};
    const int n[3] = {g.nu, g.nv, g.nw};
    vis::StructuredGrid plane;
    const int a = (axis + 1) % 3, b = (axis + 2) % 3;
    plane.origin = g.origin + slicePosition_->value() * e[axis];
    plane.axisU = e[a];
    plane.axisV = e[b];
    plane.axisW = Vec3::Zero();
    plane.nu = std::max(n[a], 2);
    plane.nv = std::max(n[b], 2);
    plane.nw = 1;
    auto section = vis::crossSection(*f, 0, plane);
    if (!section) {
        layerProblem_->setText(QString::fromStdString(section.message()));
        return;
    }
    const std::string sliceId = id + "/slice-" + sliceAxis_->currentText().toStdString() + "-" + std::to_string(slicePosition_->value());
    workspace_->registerField(sliceId, std::make_shared<const vis::FieldDataset>(section.take()));
    vis::Layer l;
    l.dataset = sliceId;
    l.name = sliceId;
    l.technique = vis::Technique::ColorMap;
    if (auto added = workspace_->addLayer(l); added)
        selectLayer(added.value());
}

void VisualizationPanel::applyComparison()
{
    if (!workspace_)
        return;
    const auto a = workspace_->registry().field(compareA_->currentText().toStdString());
    const auto b = workspace_->registry().field(compareB_->currentText().toStdString());
    if (!a || !b)
        return;
    auto d = vis::difference(*a, *b);
    if (!d) {
        compareResult_->setText(QString::fromStdString(d.message()));
        return;
    }
    const std::string id = compareA_->currentText().toStdString() + " - " + compareB_->currentText().toStdString();
    workspace_->registerField(id, std::make_shared<const vis::FieldDataset>(d.take()));
    vis::Layer l;
    l.dataset = id;
    l.name = id;
    l.technique = vis::Technique::ColorMap;
    l.scale.colorMap = "blue-white-red";
    l.scale.scaling = vis::Scaling::Symmetric;
    if (auto added = workspace_->addLayer(l); added) {
        selectLayer(added.value());
        compareResult_->setText(tr("Shown as the layer '%1' (diverging, symmetric about zero).").arg(QString::fromStdString(id)));
    } else {
        compareResult_->setText(QString::fromStdString(added.message()));
    }
}

void VisualizationPanel::applyPreset()
{
    if (!workspace_)
        return;
    std::vector<std::string> datasets;
    for (const vis::Layer& l : workspace_->stack().layers())
        if (std::find(datasets.begin(), datasets.end(), l.dataset) == datasets.end())
            datasets.push_back(l.dataset);
    if (datasets.empty())
        datasets = workspace_->registry().ids();
    auto notes = workspace_->applyPreset(preset_->currentData().toString().toStdString(), datasets);
    if (!notes) {
        presetNotes_->setText(QString::fromStdString(notes.message()));
        return;
    }
    QStringList lines;
    for (const std::string& n : notes.value())
        lines << QString::fromStdString(n);
    presetNotes_->setText(lines.isEmpty() ? tr("Applied.") : lines.join(QStringLiteral("\n")));
}

void VisualizationPanel::updateDiagnostics()
{
    if (!workspace_) {
        diagnostics_->setText(tr("No visualization workspace."));
        return;
    }
    QStringList lines;
    lines << tr("%1 datasets, %2 layers (%3 drawn)")
                 .arg(workspace_->registry().ids().size())
                 .arg(workspace_->stack().layers().size())
                 .arg(workspace_->drawnLayers().size());
    if (ViewportWidget* v = workspace_->viewport())
        lines << tr("last frame %1 ms on the GPU (%2 frames drawn)").arg(v->lastFrameMilliseconds(), 0, 'f', 2).arg(v->frameCount());
    for (const auto& [id, problem] : workspace_->problems())
        lines << tr("%1 not drawn: %2").arg(QString::fromStdString(id), QString::fromStdString(problem));
    // What a drawn layer leaves out to keep within the budget (REQ-CHAT-20261203-003).
    for (const auto& [id, notices] : workspace_->notices())
        for (const std::string& notice : notices)
            lines << tr("%1 within the budget: %2").arg(QString::fromStdString(id), QString::fromStdString(notice));
    diagnostics_->setText(lines.join(QStringLiteral("\n")));
}
