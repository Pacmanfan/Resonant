#include "HybridWorkspace.h"

#include "ui_HybridWorkspace.h"

#include "BackgroundTask.h"
#include "CollapsibleSection.h"
#include "DemoViewWidget.h"
#include "LumaProjectController.h"
#include "LumaTheme.h"

#include "optics/OpticalMaterialData.h"

#include <QElapsedTimer>
#include <QHeaderView>
#include <QSignalBlocker>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace lumaforge {

using nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kDegree = kPi / 180.0;

QString esc(const std::string& text)
{
    return QString::fromStdString(text).toHtmlEscaped();
}

void clearGrid(QGridLayout* grid)
{
    while (QLayoutItem* it = grid->takeAt(0)) {
        delete it->widget();
        delete it;
    }
}

}  // namespace

HybridWorkspace::HybridWorkspace(LumaProjectController* controller, QWidget* parent)
    : QWidget(parent), controller_(controller), ui_(std::make_unique<Ui::HybridWorkspace>()), task_(new BackgroundTask(this))
{
    ui_->setupUi(this);
    setObjectName(QStringLiteral("hybridWorkspace"));
    setLumaRole(ui_->titleLabel, "title");
    setLumaRole(ui_->introLabel, "subtitle");
    setLumaRole(ui_->homeButton, "link");
    setLumaRole(ui_->componentHeading, "section");
    setLumaRole(ui_->routeLabel, "explain");
    setLumaRole(ui_->errorLabel, "error");
    setLumaRole(ui_->statusLabel, "caption");
    setLumaRole(ui_->spotsHeading, "section");
    setLumaRole(ui_->componentsHeading, "section");
    model_ = new CollapsibleSection(ui_->modelToggle, ui_->modelLabel, tr("The couplings and their limits"), false, this);
    ui_->progressBar->setVisible(false);
    ui_->errorLabel->setVisible(false);
    ui_->splitter->setStretchFactor(0, 0);
    ui_->splitter->setStretchFactor(1, 1);
    ui_->splitter->setSizes({480, 880});
    populate();

    connect(ui_->homeButton, &QPushButton::clicked, this, &HybridWorkspace::homeRequested);
    connect(ui_->saveButton, &QPushButton::clicked, this, &HybridWorkspace::saveRequested);
    connect(ui_->simulateButton, &QPushButton::clicked, this, [this] { simulate(); });
    connect(ui_->addLensButton, &QPushButton::clicked, this, [this] { addLens(); });
    connect(ui_->removeButton, &QPushButton::clicked, this, [this] { removeSelected(); });
    connect(ui_->componentTable, &QTableWidget::currentCellChanged, this, [this](int row, int, int, int) {
        if (!loading_ && row >= 0)
            selectComponent(row);
    });
    for (QDoubleSpinBox* s : {ui_->wavelengthSpin, ui_->powerSpin, ui_->waistSpin, ui_->diameterSpin, ui_->angleSpin, ui_->positionSpin,
                              ui_->componentDiameterSpin, ui_->periodSpin, ui_->orientationSpin, ui_->phaseDepthSpin,
                              ui_->designWavelengthSpin, ui_->tiltSpin, ui_->focalSpin, ui_->thicknessSpin, ui_->screenDistanceSpin,
                              ui_->screenSizeSpin})
        connect(s, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this] { readControls(); });
    for (QSpinBox* s : {ui_->levelsSpin, ui_->screenCellsSpin})
        connect(s, qOverload<int>(&QSpinBox::valueChanged), this, [this] { readControls(); });
    for (QComboBox* c : {ui_->lightKindCombo, ui_->materialCombo, ui_->profileCombo, ui_->modelCombo})
        connect(c, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { readControls(); });
    connect(ui_->nameEdit, &QLineEdit::editingFinished, this, [this] { readControls(); });
    connect(task_, &BackgroundTask::finished, this, [this](bool ok, const QString& message) {
        ui_->progressBar->setVisible(false);
        ui_->simulateButton->setEnabled(true);
        if (ok && pending_ && *pending_ && **pending_) {
            result_ = (*pending_)->value();
            lastError_.clear();
            ui_->statusLabel->setText(tr("Simulated in %1 s.").arg(result_->seconds, 0, 'f', 2));
            showResult();
            return;
        }
        result_.reset();
        lastError_ = ok ? tr("the simulation gave no result") : message;
        ui_->statusLabel->setText(tr("Not simulated: %1").arg(lastError_));
    });
    assembly_ = defaultHybridAssembly();
    showAssembly();
}

HybridWorkspace::~HybridWorkspace() = default;

void HybridWorkspace::populate()
{
    loading_ = true;
    ui_->lightKindCombo->addItem(tr("A laser (coherent)"), QStringLiteral("laser"));
    ui_->lightKindCombo->addItem(tr("Sunlight (collimated, the sun's disc)"), QStringLiteral("sunlight"));
    ui_->lightKindCombo->addItem(tr("A white LED (collimated)"), QStringLiteral("white-led"));
    ui_->lightKindCombo->addItem(tr("A halogen lamp (collimated)"), QStringLiteral("halogen-lamp"));
    for (const auto& m : resonant::optics::referenceOpticalMaterials())
        if (m.category == "glass" || m.category == "polymer" || m.category == "crystal")
            ui_->materialCombo->addItem(QString::fromStdString(m.name), QString::fromStdString(m.id));
    ui_->profileCombo->addItem(tr("Binary"), QStringLiteral("binary"));
    ui_->profileCombo->addItem(tr("Sinusoidal"), QStringLiteral("sinusoidal"));
    ui_->profileCombo->addItem(tr("Blazed (sawtooth)"), QStringLiteral("blazed"));
    ui_->profileCombo->addItem(tr("Multilevel staircase"), QStringLiteral("multilevel"));
    ui_->modelCombo->addItem(tr("Chosen from the light (recommended)"), QStringLiteral("auto"));
    ui_->modelCombo->addItem(tr("Rays: each order a source, traced through the real lenses"), QStringLiteral("rays"));
    ui_->modelCombo->addItem(tr("Wave: the laser's field through the plate and ideal lenses"), QStringLiteral("wave"));
    ui_->componentTable->setColumnCount(4);
    ui_->componentTable->setHorizontalHeaderLabels({tr("Component"), tr("Position"), tr("Size"), tr("What it does")});
    ui_->componentTable->horizontalHeader()->setStretchLastSection(true);
    ui_->componentTable->verticalHeader()->setVisible(false);
    ui_->spotsTable->setColumnCount(5);
    ui_->spotsTable->setHorizontalHeaderLabels({tr("Order"), tr("Wavelength"), tr("Predicted x"), tr("Simulated x"), tr("Difference")});
    ui_->spotsTable->horizontalHeader()->setStretchLastSection(true);
    ui_->spotsTable->verticalHeader()->setVisible(false);
    loading_ = false;
}

void HybridWorkspace::refresh()
{
    if (!controller_->hasProject())
        return;
    const json got = controller_->call("hybrid.get");
    if (got.is_null())
        return;
    auto a = HybridAssembly::fromJson(got.value("assembly", json::object()));
    if (!a) {
        lastError_ = QString::fromStdString(a.message());
        return;
    }
    const bool other = controller_->project().info.id != shownProject_;
    shownProject_ = controller_->project().info.id;
    ui_->titleLabel->setText(controller_->displayName());
    if (!other && a.value().toJson() == assembly_.toJson())
        return;
    assembly_ = a.take();
    if (other)
        selected_ = 0;
    result_.reset();
    clearGrid(ui_->viewsGrid);
    views_.clear();
    ui_->spotsTable->setRowCount(0);
    ui_->componentsLabel->clear();
    ui_->summaryLabel->setText(tr("Simulate the assembly to see where its light goes."));
    showAssembly();
}

bool HybridWorkspace::setAssembly(const HybridAssembly& assembly)
{
    if (const resonant::Status ok = validateHybrid(assembly); !ok) {
        lastError_ = QString::fromStdString(ok.message());
        ui_->errorLabel->setText(tr("Not applied: %1.").arg(lastError_));
        ui_->errorLabel->setVisible(true);
        return false;
    }
    ui_->errorLabel->setVisible(false);
    const bool changed = assembly.toJson() != assembly_.toJson();
    assembly_ = assembly;
    selected_ = std::clamp(selected_, 0, std::max(0, static_cast<int>(assembly_.components.size()) - 1));
    if (changed) {
        store();
        if (result_)
            ui_->statusLabel->setText(tr("The assembly changed: simulate it again."));
    }
    showAssembly();
    return true;
}

void HybridWorkspace::store()
{
    if (controller_->hasProject())
        controller_->call("hybrid.set", {{"assembly", assembly_.toJson()}});
    ui_->titleLabel->setText(controller_->hasProject() ? controller_->displayName() : QString());
}

bool HybridWorkspace::selectComponent(int index)
{
    if (index < 0 || index >= static_cast<int>(assembly_.components.size()))
        return false;
    selected_ = index;
    showComponent();
    return true;
}

bool HybridWorkspace::addLens()
{
    HybridAssembly a = assembly_;
    double last = 0.0;
    for (const HybridComponent& c : a.components)
        last = std::max(last, c.distance);
    HybridComponent lens;
    lens.kind = "lens";
    lens.id = "lens" + std::to_string(a.components.size() + 1);
    lens.name = tr("Lens %1").arg(a.components.size()).toStdString();
    lens.material = "n-bk7";
    lens.diameter = 6e-3;
    lens.focalLength = 0.1;
    lens.distance = last + 0.02;
    if (lens.distance + 0.005 >= a.screen.distance)
        a.screen.distance = lens.distance + lens.focalLength;
    a.components.push_back(lens);
    selected_ = static_cast<int>(a.components.size()) - 1;
    return setAssembly(a);
}

bool HybridWorkspace::removeSelected()
{
    if (selected_ < 0 || selected_ >= static_cast<int>(assembly_.components.size()))
        return false;
    if (assembly_.components[selected_].kind == "plate") {
        lastError_ = tr("the assembly keeps its diffractive plate");
        return false;
    }
    HybridAssembly a = assembly_;
    a.components.erase(a.components.begin() + selected_);
    selected_ = 0;
    return setAssembly(a);
}

void HybridWorkspace::showAssembly()
{
    loading_ = true;
    const HybridLight& l = assembly_.light;
    ui_->lightKindCombo->setCurrentIndex(std::max(0, ui_->lightKindCombo->findData(QString::fromStdString(l.kind))));
    ui_->wavelengthSpin->setValue(l.wavelength * 1e9);
    ui_->powerSpin->setValue(l.power * 1e3);
    ui_->waistSpin->setValue(l.waist * 1e3);
    ui_->diameterSpin->setValue(l.diameter * 1e3);
    ui_->angleSpin->setValue(l.angle / kDegree);
    ui_->screenDistanceSpin->setValue(assembly_.screen.distance * 1e3);
    ui_->screenSizeSpin->setValue(assembly_.screen.size * 1e3);
    ui_->screenCellsSpin->setValue(assembly_.screen.cells);
    ui_->modelCombo->setCurrentIndex(std::max(0, ui_->modelCombo->findData(QString::fromStdString(assembly_.model))));
    const bool laser = l.kind == "laser";
    for (QWidget* w : {static_cast<QWidget*>(ui_->wavelengthLabel), static_cast<QWidget*>(ui_->wavelengthSpin),
                       static_cast<QWidget*>(ui_->waistLabel), static_cast<QWidget*>(ui_->waistSpin)})
        w->setVisible(laser);
    for (QWidget* w : {static_cast<QWidget*>(ui_->diameterLabel), static_cast<QWidget*>(ui_->diameterSpin)})
        w->setVisible(!laser);
    ui_->componentTable->setRowCount(static_cast<int>(assembly_.components.size()));
    for (int row = 0; row < static_cast<int>(assembly_.components.size()); ++row) {
        const HybridComponent& c = assembly_.components[row];
        const QString what = c.kind == "plate"
                                 ? tr("%1 grating, %2 µm, %3π deep").arg(QString::fromStdString(c.profile)).arg(c.period * 1e6, 0, 'g', 4).arg(c.phaseDepth / kPi, 0, 'g', 3)
                                 : tr("lens, f = %1 mm").arg(c.focalLength * 1e3, 0, 'g', 4);
        const QStringList cells = {QString::fromStdString(c.name), tr("%1 mm").arg(c.distance * 1e3, 0, 'g', 5),
                                   tr("Ø %1 mm").arg(c.diameter * 1e3, 0, 'g', 4), what};
        for (int col = 0; col < cells.size(); ++col) {
            auto* item = new QTableWidgetItem(cells[col]);
            item->setToolTip(c.kind == "plate" ? tr("The diffractive plate: a linear grating") : tr("A conventional converging lens"));
            ui_->componentTable->setItem(row, col, item);
        }
    }
    for (int col = 0; col < 3; ++col)
        ui_->componentTable->horizontalHeader()->setSectionResizeMode(col, QHeaderView::ResizeToContents);
    ui_->componentTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    ui_->componentTable->setCurrentCell(selected_, 0);
    loading_ = false;
    showComponent();
    showRoute();
}

void HybridWorkspace::showComponent()
{
    if (selected_ < 0 || selected_ >= static_cast<int>(assembly_.components.size()))
        return;
    loading_ = true;
    const HybridComponent& c = assembly_.components[selected_];
    const bool plate = c.kind == "plate";
    ui_->componentHeading->setText(plate ? tr("The diffractive plate") : tr("The lens"));
    ui_->nameEdit->setText(QString::fromStdString(c.name));
    ui_->positionSpin->setValue(c.distance * 1e3);
    ui_->componentDiameterSpin->setValue(c.diameter * 1e3);
    ui_->materialCombo->setCurrentIndex(std::max(0, ui_->materialCombo->findData(QString::fromStdString(c.material))));
    ui_->periodSpin->setValue(c.period * 1e6);
    ui_->orientationSpin->setValue(c.orientation / kDegree);
    ui_->profileCombo->setCurrentIndex(std::max(0, ui_->profileCombo->findData(QString::fromStdString(c.profile))));
    ui_->phaseDepthSpin->setValue(c.phaseDepth / kPi);
    ui_->levelsSpin->setValue(c.levels);
    ui_->designWavelengthSpin->setValue(c.designWavelength * 1e9);
    ui_->tiltSpin->setValue(c.tilt / kDegree);
    ui_->focalSpin->setValue(c.focalLength * 1e3);
    ui_->thicknessSpin->setValue(c.thickness * 1e3);
    const std::vector<std::pair<QWidget*, bool>> shown = {
        {ui_->periodLabel, plate},       {ui_->periodSpin, plate},       {ui_->orientationLabel, plate},     {ui_->orientationSpin, plate},
        {ui_->profileLabel, plate},      {ui_->profileCombo, plate},     {ui_->phaseDepthLabel, plate},      {ui_->phaseDepthSpin, plate},
        {ui_->levelsLabel, plate && c.profile == "multilevel"},          {ui_->levelsSpin, plate && c.profile == "multilevel"},
        {ui_->designWavelengthLabel, plate},                             {ui_->designWavelengthSpin, plate},
        {ui_->tiltLabel, plate},         {ui_->tiltSpin, plate},         {ui_->focalLabel, !plate},          {ui_->focalSpin, !plate},
        {ui_->thicknessLabel, !plate},   {ui_->thicknessSpin, !plate}};
    for (const auto& [w, on] : shown)
        w->setVisible(on);
    ui_->removeButton->setEnabled(!plate);
    loading_ = false;
}

void HybridWorkspace::readControls()
{
    if (loading_)
        return;
    HybridAssembly a = assembly_;
    HybridLight& l = a.light;
    l.kind = ui_->lightKindCombo->currentData().toString().toStdString();
    l.wavelength = ui_->wavelengthSpin->value() * 1e-9;
    l.power = ui_->powerSpin->value() * 1e-3;
    l.waist = ui_->waistSpin->value() * 1e-3;
    l.diameter = ui_->diameterSpin->value() * 1e-3;
    l.angle = ui_->angleSpin->value() * kDegree;
    a.screen.distance = ui_->screenDistanceSpin->value() * 1e-3;
    a.screen.size = ui_->screenSizeSpin->value() * 1e-3;
    a.screen.cells = ui_->screenCellsSpin->value();
    a.model = ui_->modelCombo->currentData().toString().toStdString();
    if (selected_ >= 0 && selected_ < static_cast<int>(a.components.size())) {
        HybridComponent& c = a.components[selected_];
        const QString name = ui_->nameEdit->text().trimmed();
        if (!name.isEmpty())
            c.name = name.toStdString();
        c.distance = ui_->positionSpin->value() * 1e-3;
        c.diameter = ui_->componentDiameterSpin->value() * 1e-3;
        c.material = ui_->materialCombo->currentData().toString().toStdString();
        if (c.kind == "plate") {
            c.period = ui_->periodSpin->value() * 1e-6;
            c.orientation = ui_->orientationSpin->value() * kDegree;
            c.profile = ui_->profileCombo->currentData().toString().toStdString();
            c.phaseDepth = ui_->phaseDepthSpin->value() * kPi;
            c.levels = ui_->levelsSpin->value();
            c.designWavelength = ui_->designWavelengthSpin->value() * 1e-9;
            c.tilt = ui_->tiltSpin->value() * kDegree;
        } else {
            c.focalLength = ui_->focalSpin->value() * 1e-3;
            c.thickness = ui_->thicknessSpin->value() * 1e-3;
        }
    }
    // The table lists the components in order along the axis; the selection follows its component.
    const std::string id = selected_ >= 0 && selected_ < static_cast<int>(a.components.size()) ? a.components[selected_].id : std::string();
    std::stable_sort(a.components.begin(), a.components.end(),
                     [](const HybridComponent& x, const HybridComponent& y) { return x.distance < y.distance; });
    for (int k = 0; k < static_cast<int>(a.components.size()); ++k)
        if (a.components[k].id == id)
            selected_ = k;
    setAssembly(a);
}

void HybridWorkspace::showRoute()
{
    auto route = hybridRoute(assembly_);
    if (!route) {
        ui_->routeLabel->setText(tr("<b>Cannot be simulated as it is:</b> %1.").arg(esc(route.message())));
        ui_->simulateButton->setEnabled(false);
        return;
    }
    ui_->simulateButton->setEnabled(!task_->running());
    ui_->routeLabel->setText(route.value() == "rays"
                                 ? tr("<b>Rays.</b> Each order of the plate's grating, at each wavelength of the light, becomes a "
                                      "source of the engine, traced through the real lenses to the screen: power and direction, no "
                                      "phase.")
                                 : tr("<b>Wave.</b> The laser's beam reaches the plate by the ABCD law; its field, times the plate's "
                                      "transmission, is propagated through ideal thin lenses to the screen: phase and interference kept. "
                                      "The ray route is run beside it for comparison."));
}

bool HybridWorkspace::simulate()
{
    if (task_->running())
        return false;
    auto route = hybridRoute(assembly_);
    if (!route) {
        lastError_ = QString::fromStdString(route.message());
        ui_->statusLabel->setText(tr("Not simulated: %1").arg(lastError_));
        return false;
    }
    pending_ = std::make_shared<std::optional<resonant::Result<HybridSimulation>>>();
    auto result = pending_;
    const HybridAssembly assembly = assembly_;
    ui_->progressBar->setVisible(true);
    ui_->simulateButton->setEnabled(false);
    ui_->statusLabel->setText(route.value() == "rays" ? tr("Tracing the orders through the assembly...")
                                                      : tr("Propagating the laser's field through the assembly..."));
    return task_->start(tr("Hybrid simulation"), [result, assembly](resonant::compute::ThreadPool* pool) {
        *result = simulateHybrid(assembly, false, pool);
        return **result ? std::string() : (*result)->message();
    });
}

bool HybridWorkspace::simulating() const
{
    return task_->running();
}

bool HybridWorkspace::waitForSimulation(int milliseconds)
{
    QElapsedTimer timer;
    timer.start();
    while (task_->running() && timer.elapsed() < milliseconds)
        task_->wait(std::max<int>(1, milliseconds - static_cast<int>(timer.elapsed())));
    return !task_->running();
}

void HybridWorkspace::showResult()
{
    if (!result_)
        return;
    const HybridSimulation& r = *result_;
    clearGrid(ui_->viewsGrid);
    views_.clear();
    ui_->summaryLabel->setText(QStringLiteral("<b>%1</b>").arg(esc(r.summary)));
    int row = 0, column = 0;
    for (const DemoView& v : r.views) {
        auto* panel = new QWidget;
        auto* layout = new QVBoxLayout(panel);
        layout->setContentsMargins(0, 0, 0, 0);
        auto* view = new DemoViewWidget;
        view->setView(v);
        layout->addWidget(view, 1);
        auto* caption = new QLabel(tr("%1. Scale: %2.").arg(QString::fromStdString(v.method), QString::fromStdString(v.normalization)));
        caption->setWordWrap(true);
        setLumaRole(caption, "caption");
        layout->addWidget(caption);
        const bool wide = v.kind == "plot" || v.kind == "bars" || v.kind == "colour";
        if (wide && column == 1) {
            ++row;
            column = 0;
        }
        ui_->viewsGrid->addWidget(panel, row, column, 1, wide ? 2 : 1);
        views_.push_back(view);
        if (wide || column == 1) {
            ++row;
            column = 0;
        } else {
            column = 1;
        }
    }
    ui_->spotsTable->setRowCount(static_cast<int>(r.spots.size()));
    for (int k = 0; k < static_cast<int>(r.spots.size()); ++k) {
        const HybridSpot& s = r.spots[k];
        const bool found = std::isfinite(s.measured);
        const QStringList cells = {QString::number(s.order), tr("%1 nm").arg(s.wavelength * 1e9, 0, 'f', 0),
                                   tr("%1 mm").arg(s.predicted * 1e3, 0, 'f', 4),
                                   found ? tr("%1 mm").arg(s.measured * 1e3, 0, 'f', 4) : tr("no light found"),
                                   found ? tr("%1 µm").arg((s.measured - s.predicted) * 1e6, 0, 'f', 1) : QString()};
        for (int col = 0; col < cells.size(); ++col)
            ui_->spotsTable->setItem(k, col, new QTableWidgetItem(cells[col]));
    }
    ui_->spotsTable->resizeColumnsToContents();
    QString components;
    for (const json& c : r.components) {
        components += QStringLiteral("<p><b>%1</b> (%2 mm from the light): %3.").arg(esc(c.value("name", std::string())))
                          .arg(c.value("distance", 0.0) * 1e3, 0, 'g', 5)
                          .arg(esc(c.value("model", std::string())));
        if (c.contains("fabrication") && c["fabrication"].is_object())
            components += QStringLiteral("<br>%1").arg(esc(c["fabrication"].value("statement", std::string())));
        components += QStringLiteral("</p>");
    }
    ui_->componentsLabel->setText(components);
    QString model;
    for (const std::string& s : r.statements)
        model += QStringLiteral("<li>%1</li>").arg(esc(s));
    for (const std::string& s : r.limitations)
        model += QStringLiteral("<li><i>%1</i></li>").arg(esc(s));
    ui_->modelLabel->setText(QStringLiteral("<ul style=\"margin-left:-24px\">%1</ul>").arg(model));
    ui_->modelLabel->setVisible(model_->isExpanded());
}

}  // namespace lumaforge
