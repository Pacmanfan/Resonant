#include "SceneWindow.h"

#include "ui_SceneWindow.h"

#include "LumaMark.h"
#include "LumaProjectController.h"
#include "LumaTheme.h"
#include "OpticalSceneView.h"
#include "SimulationRecord.h"

#include "optics/OpticalMaterialData.h"

#include <QHeaderView>
#include <QTreeWidgetItem>

#include <cmath>

namespace lumaforge {

namespace optics = resonant::optics;

namespace {

QString length(double metres)
{
    if (std::abs(metres) >= 1.0)
        return QStringLiteral("%1 m").arg(metres, 0, 'g', 4);
    return QStringLiteral("%1 mm").arg(metres * 1000.0, 0, 'g', 4);
}

QString vec(const Vec3& v)
{
    return QStringLiteral("(%1, %2, %3) mm").arg(v.x() * 1000, 0, 'g', 4).arg(v.y() * 1000, 0, 'g', 4).arg(v.z() * 1000, 0, 'g', 4);
}

QString materialName(const std::string& id)
{
    for (const auto& m : optics::referenceOpticalMaterials())
        if (m.id == id)
            return QString::fromStdString(m.name);
    return QString::fromStdString(id);
}

QTreeWidgetItem* addItem(QTreeWidgetItem* parent, const QString& name, const QString& value)
{
    auto* item = new QTreeWidgetItem(parent, {name, value});
    item->setToolTip(1, value);
    return item;
}

}  // namespace

SceneWindow::SceneWindow(LumaProjectController* controller, QWidget* parent)
    : QWidget(parent, Qt::Window), ui_(std::make_unique<Ui::SceneWindow>()), controller_(controller)
{
    ui_->setupUi(this);
    setObjectName(QStringLiteral("sceneWindow"));
    setWindowIcon(LumaMark::icon());
    setLumaRole(ui_->sidePanel, "panel");
    setLumaRole(ui_->titleLabel, "section");
    setLumaRole(ui_->statusLabel, "explain");
    setLumaRole(ui_->raysLabel, "caption");
    setLumaRole(ui_->hintLabel, "caption");
    setLumaRole(ui_->errorLabel, "warning");
    ui_->errorLabel->hide();
    ui_->detailsTree->header()->setStretchLastSection(true);
    ui_->detailsTree->setColumnWidth(0, 175);
    connect(ui_->resetViewButton, &QPushButton::clicked, ui_->sceneView, &OpticalSceneView::resetView);
    connect(ui_->closeButton, &QPushButton::clicked, this, &QWidget::close);
    connect(ui_->showRaysCheck, &QCheckBox::toggled, this, [this] { refresh(false); });
    connect(ui_->sceneView, &OpticalSceneView::graphicsFailed, this, [this](const QString& error) {
        ui_->errorLabel->setText(QStringLiteral("The 3D view needs OpenGL 4.5, which is not available here (%1). The parts are listed on "
                                                "the right.")
                                     .arg(error));
        ui_->errorLabel->show();
    });
    connect(controller_, &LumaProjectController::changed, this, [this] {
        if (isVisible())
            refresh(false);
    });
    refresh(true);
}

SceneWindow::~SceneWindow() = default;

OpticalSceneView* SceneWindow::view() const
{
    return ui_->sceneView;
}

void SceneWindow::refresh(bool frame)
{
    ui_->detailsTree->clear();
    if (!controller_->hasProject()) {
        ui_->statusLabel->setText(QStringLiteral("No design is open."));
        ui_->sceneView->setDrawing({}, false);
        return;
    }
    const LumaProject& project = controller_->project();
    setWindowTitle(QStringLiteral("Optical setup — %1 — LumaForge").arg(QString::fromStdString(project.info.name)));
    auto prepared = prepareSimulation(project);
    if (!prepared) {
        ui_->statusLabel->setText(QStringLiteral("This setup cannot be built yet: %1").arg(QString::fromStdString(prepared.message())));
        ui_->sceneView->setDrawing({}, false);
        ui_->raysLabel->clear();
        return;
    }
    const PreparedSimulation& p = prepared.value();

    std::vector<RaySegment> rays;
    const nlohmann::json* run = latestSimulation(project);
    const bool current = run && simulationCurrent(project, *run);
    if (run && current && ui_->showRaysCheck->isChecked())
        if (auto r = simulationPaths(project, *run))
            rays = r.take();
    if (!run)
        ui_->raysLabel->setText(QStringLiteral("Simulate the light to see its paths."));
    else if (!current)
        ui_->raysLabel->setText(QStringLiteral("The newest simulation was made with an earlier setup; simulate again to see the paths."));
    else
        ui_->raysLabel->setText(QStringLiteral("%1 path segments of the rays recorded by the newest simulation (%2 rays traced).")
                                    .arg(rays.size())
                                    .arg(QString::number(run->value("rays", 0))));

    const bool refit = frame || shownProject_ != project.info.id;
    shownProject_ = project.info.id;
    ui_->sceneView->setDrawing(sceneDrawing(p, rays), refit);
    ui_->statusLabel->setText(isBlank(p.built.assembly)
                                  ? QStringLiteral("No design yet: the optic is unshaped. Light travels from left to right.")
                                  : QStringLiteral("The designed optic. Light travels from left to right."));

    auto* light = new QTreeWidgetItem(ui_->detailsTree, {QStringLiteral("Light"), QString::fromStdString(project.light.preset)});
    const optics::OpticalSource& src = p.compiled.sources.front();
    addItem(light, QStringLiteral("Model"), QString::fromStdString(src.model()));
    addItem(light, QStringLiteral("Power"), QStringLiteral("%1 W").arg(src.power, 0, 'g', 4));
    addItem(light, QStringLiteral("Position"), vec(src.position));

    for (const optics::AssemblyComponent& c : p.built.assembly.components) {
        auto* item = new QTreeWidgetItem(ui_->detailsTree, {QString::fromStdString(c.name.empty() ? c.id : c.name), QString::fromStdString(c.kind)});
        addItem(item, QStringLiteral("Material"), materialName(c.material));
        if (c.kind == "lens")
            addItem(item, QStringLiteral("Diameter"), length(c.diameter));
        else
            addItem(item, QStringLiteral("Size"), QStringLiteral("%1 × %2").arg(length(c.width), length(c.height)));
        if (c.kind == "plate" || c.kind == "lens")
            addItem(item, QStringLiteral("Thickness"), length(c.thickness));
        addItem(item, QStringLiteral("Faces"),
                c.front.isFlat() && c.back.isFlat() ? QStringLiteral("flat") : QStringLiteral("freeform"));
        addItem(item, QStringLiteral("Position"), vec(c.position));
    }

    const ScreenFrame& s = p.built.screen;
    auto* screen = new QTreeWidgetItem(ui_->detailsTree, {QStringLiteral("Projection surface"), QString::fromStdString(s.shape == "sphere" ? "curved" : "flat")});
    addItem(screen, QStringLiteral("Distance"), length(project.projection.distance));
    addItem(screen, QStringLiteral("Image"), QStringLiteral("%1 × %2").arg(length(s.imageWidth), length(s.imageHeight)));
    addItem(screen, QStringLiteral("Recorded area"), QStringLiteral("%1 × %2").arg(length(s.width), length(s.height)));
    if (s.shape == "sphere")
        addItem(screen, QStringLiteral("Radius"), length(s.radius));
    ui_->detailsTree->expandAll();
}

}  // namespace lumaforge
