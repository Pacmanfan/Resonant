#include "MatterFabricatorPanel.h"

#include "MatterFabricatorController.h"
#include "TargetPreviewWidget.h"
#include "ui_MatterFabricatorPanel.h"

#include "visualization/Presets.h"

#include <QSignalBlocker>
#include <QTableWidgetItem>

#include <algorithm>
#include <cctype>
#include <cmath>

using nlohmann::json;
using resonant::Result;
using resonant::Status;
using resonant::Vec3;
namespace coupling = resonant::coupling;
using coupling::MatterExperimentKind;

namespace {

constexpr MatterExperimentKind kKinds[] = {MatterExperimentKind::Chladni, MatterExperimentKind::Bowl, MatterExperimentKind::Sculptor,
                                           MatterExperimentKind::Assembly};

QString qs(const std::string& s)
{
    return QString::fromStdString(s);
}

// An id from a name: lower case, words joined by hyphens.
std::string slug(const QString& name, const std::string& fallback)
{
    std::string out;
    for (QChar c : name.trimmed().toLower()) {
        const char a = c.toLatin1();
        if (std::isalnum(static_cast<unsigned char>(a)))
            out += a;
        else if (!out.empty() && out.back() != '-')
            out += '-';
    }
    while (!out.empty() && out.back() == '-')
        out.pop_back();
    return out.empty() ? fallback : out;
}

void selectData(QComboBox* combo, const QString& data)
{
    const int i = combo->findData(data);
    if (i >= 0)
        combo->setCurrentIndex(i);
}

QString formatValue(double v, const std::string& unit)
{
    if (!std::isfinite(v))
        return QStringLiteral("-");
    // SI prefixes for the lengths, times, forces and energies the runs report.
    struct Prefix {
        double factor;
        const char* name;
    };
    static const Prefix prefixes[] = {{1e-9, "n"}, {1e-6, "u"}, {1e-3, "m"}, {1.0, ""}};
    if (unit == "m" || unit == "s" || unit == "N" || unit == "J" || unit == "W") {
        const double a = std::abs(v);
        const Prefix* chosen = &prefixes[3];
        if (a > 0.0)
            for (const Prefix& p : prefixes)
                if (a >= p.factor) {
                    chosen = &p;
                }
        if (a > 0.0 && a < 1e-9)
            chosen = &prefixes[0];
        return QStringLiteral("%1 %2%3").arg(v / chosen->factor, 0, 'g', 4).arg(QLatin1String(chosen->name)).arg(qs(unit));
    }
    if (unit == "1")
        return QString::number(v, 'g', 4);
    return QStringLiteral("%1 %2").arg(v, 0, 'g', 5).arg(qs(unit));
}

}  // namespace

MatterFabricatorPanel::MatterFabricatorPanel(QWidget* parent) : QWidget(parent), ui_(std::make_unique<Ui::MatterFabricatorPanel>())
{
    ui_->setupUi(this);
    for (MatterExperimentKind k : kKinds)
        ui_->kindCombo->addItem(qs(coupling::matterExperimentTitle(k)), qs(std::string(coupling::toString(k))));
    for (const char* o : {"rectangle", "disc", "triangle", "polygon"})
        ui_->outlineCombo->addItem(QLatin1String(o), QLatin1String(o));
    for (const char* e : {"simply supported", "clamped", "free"})
        ui_->edgeCombo->addItem(QLatin1String(e), QLatin1String(e));
    for (const char* p : {"line", "ring"}) {
        ui_->fromCombo->addItem(QLatin1String(p), QLatin1String(p));
        ui_->toCombo->addItem(QLatin1String(p), QLatin1String(p));
    }
    for (const char* m : {"air", "water"})
        ui_->mediumCombo->addItem(QLatin1String(m), QLatin1String(m));
    for (const char* m : {"expanded polystyrene", "polystyrene", "silica"})
        ui_->particleCombo->addItem(QLatin1String(m), QLatin1String(m));
    ui_->planeCombo->addItem(tr("x-z (through the arrays' axis)"), QStringLiteral("xz"));
    ui_->planeCombo->addItem(tr("x-y (horizontal)"), QStringLiteral("xy"));
    ui_->planeCombo->addItem(tr("y-z"), QStringLiteral("yz"));
    for (const char* k : {"line", "ring", "square-lattice", "grid", "object"})
        ui_->designKindCombo->addItem(QLatin1String(k), QLatin1String(k));
    ui_->axisCombo->addItem(QStringLiteral("x"), 0);
    ui_->axisCombo->addItem(QStringLiteral("y"), 1);
    ui_->axisCombo->addItem(QStringLiteral("z"), 2);
    ui_->summaryText->setOpenLinks(false);
    ui_->styleCombo->addItem(tr("Studio (the run's layers)"), QStringLiteral("studio"));
    for (const auto& preset : resonant::visualization::builtInPresets())
        if (preset.id == "engineering" || preset.id == "cinematic" || preset.id == "analytical")
            ui_->styleCombo->addItem(qs(preset.name), qs(preset.id));

    connect(ui_->kindCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (filling_)
            return;
        const auto k = coupling::matterExperimentKindFromString(ui_->kindCombo->currentData().toString().toStdString());
        if (k)
            fill(coupling::defaultMatterExperiment(*k));
    });
    connect(ui_->savedCombo, &QComboBox::activated, this, [this] {
        if (!controller_ || filling_)
            return;
        const auto w = controller_->workspace();
        if (const auto* e = w.experiment(ui_->savedCombo->currentData().toString().toStdString()))
            fill(*e);
    });
    connect(ui_->outlineCombo, &QComboBox::currentIndexChanged, this, [this] { updateKindPage(); });
    connect(ui_->saveButton, &QPushButton::clicked, this, &MatterFabricatorPanel::save);
    connect(ui_->deleteButton, &QPushButton::clicked, this, [this] {
        if (!controller_)
            return;
        if (Status s = controller_->deleteExperiment(current_.id); !s)
            status(qs(s.message()));
        else
            status(tr("Deleted %1").arg(qs(current_.name)));
    });
    connect(ui_->modesButton, &QPushButton::clicked, this, &MatterFabricatorPanel::computeModes);
    connect(ui_->runButton, &QPushButton::clicked, this, &MatterFabricatorPanel::run);
    connect(ui_->cancelButton, &QPushButton::clicked, this, [this] {
        if (controller_)
            controller_->cancel();
    });
    // The target-design view.
    connect(ui_->designCombo, &QComboBox::activated, this, [this] {
        if (!controller_ || filling_)
            return;
        const auto w = controller_->workspace();
        if (const auto* t = w.target(ui_->designCombo->currentData().toString().toStdString()))
            fillDesign(*t);
    });
    for (QComboBox* c : {ui_->designKindCombo, ui_->axisCombo})
        connect(c, &QComboBox::currentIndexChanged, this, [this] { updateDesignForm(); });
    for (QDoubleSpinBox* s : {ui_->centreXSpin, ui_->centreYSpin, ui_->centreZSpin, ui_->designSizeSpin, ui_->toleranceSpin})
        connect(s, &QDoubleSpinBox::valueChanged, this, [this] { updateDesignForm(); });
    for (QSpinBox* s : {ui_->designCountSpin, ui_->columnsSpin, ui_->rowsSpin, ui_->layersSpin})
        connect(s, &QSpinBox::valueChanged, this, [this] { updateDesignForm(); });
    connect(ui_->positionsTable, &QTableWidget::itemChanged, this, [this] {
        if (!filling_)
            updatePreview();
    });
    connect(ui_->addPositionButton, &QPushButton::clicked, this, [this] { addPosition(0.0, 0.0, 0.0); });
    connect(ui_->removePositionButton, &QPushButton::clicked, this, [this] {
        const int row = ui_->positionsTable->currentRow() >= 0 ? ui_->positionsTable->currentRow() : ui_->positionsTable->rowCount() - 1;
        if (row >= 0 && ui_->designKindCombo->currentData().toString() == QLatin1String("object")) {
            ui_->positionsTable->removeRow(row);
            updatePreview();
        }
    });
    connect(ui_->toObjectButton, &QPushButton::clicked, this, [this] {
        auto t = targetDesign();
        if (!t)
            return;
        auto built = t.value().target();
        if (!built)
            return;
        coupling::TargetDesign object = t.value();
        object.kind = "object";
        object.positions = built.value().positions;
        fillDesign(object);
    });
    connect(ui_->designSaveButton, &QPushButton::clicked, this, &MatterFabricatorPanel::saveDesign);
    connect(ui_->designDeleteButton, &QPushButton::clicked, this, [this] {
        if (!controller_)
            return;
        const std::string id = ui_->designCombo->currentData().toString().toStdString();
        if (Status s = controller_->deleteTarget(id); !s)
            ui_->designStatus->setText(qs(s.message()));
    });
    connect(ui_->previewButton, &QPushButton::clicked, this, [this] {
        auto t = targetDesign();
        if (!controller_ || !t)
            return;
        if (Status s = controller_->preview(t.value()); !s)
            ui_->designStatus->setText(qs(s.message()));
        else
            ui_->designStatus->setText(tr("Shown in the viewport: the positions and their tolerances."));
    });
    // Playback.
    connect(ui_->playButton, &QPushButton::toggled, this, [this](bool on) {
        if (!controller_)
            return;
        if (on)
            controller_->play();
        else
            controller_->pause();
    });
    connect(ui_->timeSlider, &QSlider::sliderMoved, this, [this](int v) { seekFraction(v / 1000.0); });
    connect(ui_->playbackSpin, &QDoubleSpinBox::valueChanged, this, [this](double s) {
        if (controller_)
            controller_->setPlaybackLength(s);
    });
    connect(ui_->loopCheck, &QCheckBox::toggled, this, [this](bool on) {
        if (controller_)
            controller_->setLoop(on);
    });
    connect(ui_->styleCombo, &QComboBox::activated, this, [this] { setStyle(ui_->styleCombo->currentData().toString()); });
    connect(ui_->quantityCombo, &QComboBox::activated, this, [this] {
        if (!controller_)
            return;
        if (Status s = controller_->showField(ui_->quantityCombo->currentData().toString().toStdString()); !s)
            status(qs(s.message()));
    });
    fill(coupling::defaultMatterExperiment(MatterExperimentKind::Chladni));
    coupling::TargetDesign cube;
    cube.id = "cube";
    cube.name = "cube";
    cube.kind = "grid";
    cube.spacing = 0.0086;
    fillDesign(cube);
}

MatterFabricatorPanel::~MatterFabricatorPanel() = default;

void MatterFabricatorPanel::setController(MatterFabricatorController* controller)
{
    controller_ = controller;
    if (!controller_)
        return;
    connect(controller_, &MatterFabricatorController::modelChanged, this, &MatterFabricatorPanel::refresh);
    connect(controller_, &MatterFabricatorController::runStarted, this, [this](const QString& name) {
        ui_->runButton->setEnabled(false);
        ui_->cancelButton->setEnabled(true);
        ui_->progressBar->setValue(0);
        status(tr("Calculating %1 ...").arg(name));
    });
    connect(controller_, &MatterFabricatorController::progress, this, [this](double fraction, const QString& message) {
        ui_->progressBar->setValue(static_cast<int>(std::lround(100.0 * fraction)));
        if (!message.isEmpty())
            status(message);
    });
    connect(controller_, &MatterFabricatorController::runFinished, this, &MatterFabricatorPanel::onRunFinished);
    connect(controller_, &MatterFabricatorController::timeChanged, this, &MatterFabricatorPanel::onTime);
    connect(controller_, &MatterFabricatorController::playingChanged, this, [this](bool on) {
        const QSignalBlocker block(ui_->playButton);
        ui_->playButton->setChecked(on);
        ui_->playButton->setText(on ? tr("Pause") : tr("Play"));
    });
    connect(controller_, &MatterFabricatorController::failed, this, [this](const QString& m) { status(m); });
    controller_->setPlaybackLength(ui_->playbackSpin->value());
    controller_->setLoop(ui_->loopCheck->isChecked());
    refresh();
}

void MatterFabricatorPanel::fillCombos()
{
    const json catalog = controller_ ? controller_->catalog() : json::object();
    const QString plate = ui_->plateMaterialCombo->currentData().toString(), bowl = ui_->bowlMaterialCombo->currentData().toString();
    const QSignalBlocker b1(ui_->plateMaterialCombo), b2(ui_->bowlMaterialCombo);
    ui_->plateMaterialCombo->clear();
    ui_->bowlMaterialCombo->clear();
    const json materials = catalog.value("materials", json::array({"Steel", "Aluminum", "bell bronze"}));
    for (const json& m : materials) {
        ui_->plateMaterialCombo->addItem(qs(m.get<std::string>()), qs(m.get<std::string>()));
        ui_->bowlMaterialCombo->addItem(qs(m.get<std::string>()), qs(m.get<std::string>()));
    }
    selectData(ui_->plateMaterialCombo, plate);
    selectData(ui_->bowlMaterialCombo, bowl);
}

void MatterFabricatorPanel::refresh()
{
    if (!controller_)
        return;
    filling_ = true;
    fillCombos();
    const auto w = controller_->workspace();
    {
        const QSignalBlocker block(ui_->savedCombo);
        ui_->savedCombo->clear();
        for (const auto& e : w.experiments)
            ui_->savedCombo->addItem(QStringLiteral("%1 (%2)").arg(qs(e.name), qs(coupling::matterExperimentTitle(e.kind))), qs(e.id));
        selectData(ui_->savedCombo, qs(current_.id));
    }
    {
        const QSignalBlocker block(ui_->designCombo);
        const QString designId = qs(design_.id);
        ui_->designCombo->clear();
        for (const auto& t : w.targets)
            ui_->designCombo->addItem(qs(t.name.empty() ? t.id : t.name), qs(t.id));
        selectData(ui_->designCombo, designId);
    }
    {
        const QSignalBlocker block(ui_->targetCombo);
        const std::string chosen = current_.effectiveParameters().value("target", std::string());
        ui_->targetCombo->clear();
        for (const auto& t : w.targets) {
            auto built = t.target();
            ui_->targetCombo->addItem(QStringLiteral("%1 (%2 positions)").arg(qs(t.name.empty() ? t.id : t.name)).arg(built ? built.value().positions.size() : 0),
                                      qs(t.id));
        }
        selectData(ui_->targetCombo, qs(chosen));
    }
    filling_ = false;
    ui_->deleteButton->setEnabled(w.experiment(current_.id) != nullptr);
    ui_->designDeleteButton->setEnabled(ui_->designCombo->count() > 0);
    ui_->runButton->setEnabled(!controller_->running());
}

void MatterFabricatorPanel::fill(const coupling::MatterExperiment& e)
{
    filling_ = true;
    current_ = e;
    const json p = e.effectiveParameters();
    selectData(ui_->kindCombo, qs(std::string(coupling::toString(e.kind))));
    ui_->nameEdit->setText(qs(e.name));
    const json plate = p.value("plate", json::object()), drive = p.value("drive", json::object()), grains = p.value("grains", json::object()),
               playback = p.value("playback", json::object());
    switch (e.kind) {
    case MatterExperimentKind::Chladni: {
        selectData(ui_->outlineCombo, qs(plate.value("outline", std::string("rectangle"))));
        ui_->plateWidthSpin->setValue(1e3 * plate.value("width", 0.3));
        ui_->plateHeightSpin->setValue(1e3 * plate.value("height", 0.2));
        ui_->plateRadiusSpin->setValue(1e3 * plate.value("radius", 0.15));
        ui_->plateSideSpin->setValue(1e3 * plate.value("side", 0.3));
        ui_->sidesSpin->setValue(plate.value("sides", 6));
        ui_->thicknessSpin->setValue(1e3 * plate.value("thickness", 1e-3));
        selectData(ui_->edgeCombo, qs(plate.value("edge", std::string("simply supported"))));
        ui_->centreClampCheck->setChecked(plate.value("centreClamp", false));
        selectData(ui_->plateMaterialCombo, qs(p.value("material", std::string("Steel"))));
        ui_->modeSpin->setValue(drive.value("mode", 0));
        ui_->plateFrequencySpin->setValue(drive.value("frequency", 0.0));
        const json point = drive.value("point", json::array({0.075, 0.03}));
        ui_->driveXSpin->setValue(1e3 * point[0].get<double>());
        ui_->driveYSpin->setValue(1e3 * point[1].get<double>());
        ui_->gammaSpin->setValue(drive.value("peakAcceleration", 60.0));
        ui_->grainCountSpin->setValue(grains.value("count", 3000));
        ui_->grainDiameterSpin->setValue(1e3 * grains.value("diameter", 3e-4));
        ui_->rimCheck->setChecked(grains.value("rim", true));
        ui_->durationSpin->setValue(playback.value("duration", 20.0));
        ui_->modesList->setText(tr("not computed"));
        break;
    }
    case MatterExperimentKind::Bowl: {
        const json b = p.value("bowl", json::object()), water = p.value("water", json::object());
        ui_->rimRadiusSpin->setValue(1e3 * b.value("rimRadius", 0.09));
        ui_->bowlHeightSpin->setValue(1e3 * b.value("height", 0.075));
        ui_->baseRadiusSpin->setValue(1e3 * b.value("baseRadius", 0.025));
        ui_->bottomThicknessSpin->setValue(1e3 * b.value("bottomThickness", 0.0035));
        ui_->rimThicknessSpin->setValue(1e3 * b.value("rimThickness", 0.0045));
        selectData(ui_->bowlMaterialCombo, qs(p.value("material", std::string("bell bronze"))));
        ui_->fillSpin->setValue(1e3 * water.value("fillDepth", 0.04));
        ui_->harmonicSpin->setValue(drive.value("harmonic", 2));
        ui_->rimAmplitudeSpin->setValue(1e6 * drive.value("rimAmplitude", 0.0));
        ui_->onsetSpin->setValue(drive.value("onsetFraction", 0.8));
        ui_->periodsSpin->setValue(playback.value("periods", 3.0));
        break;
    }
    case MatterExperimentKind::Sculptor:
    case MatterExperimentKind::Assembly: {
        const json arrays = p.value("arrays", json::object()), particle = p.value("particle", json::object()), program = p.value("program", json::object()),
                   field = p.value("field", json::object());
        ui_->arrayFrequencySpin->setValue(1e-3 * arrays.value("frequency", 40e3));
        ui_->elementsSpin->setValue(arrays.value("elementsPerSide", 6));
        ui_->separationSpin->setValue(1e3 * arrays.value("separation", 0.06));
        ui_->amplitudeSpin->setValue(arrays.value("amplitude", 3.0));
        selectData(ui_->mediumCombo, qs(p.value("medium", std::string("air"))));
        selectData(ui_->particleCombo, qs(particle.value("material", std::string("expanded polystyrene"))));
        ui_->particleRadiusSpin->setValue(1e3 * particle.value("radius", 0.5e-3));
        ui_->moveTimeSpin->setValue(1e3 * program.value("moveTime", 0.3));
        selectData(ui_->planeCombo, qs(field.value("plane", std::string("xz"))));
        if (e.kind == MatterExperimentKind::Sculptor) {
            const json from = p.value("from", json::object()), to = p.value("to", json::object());
            selectData(ui_->fromCombo, qs(from.value("kind", std::string("line"))));
            selectData(ui_->toCombo, qs(to.value("kind", std::string("ring"))));
            ui_->patternCountSpin->setValue(from.value("count", 3));
            ui_->patternSizeSpin->setValue(1e3 * (from.value("kind", std::string("line")) == "ring" ? from.value("radius", 0.004) : from.value("length", 0.012)));
        } else {
            selectData(ui_->targetCombo, qs(p.value("target", std::string())));
            ui_->turnSpin->setValue(p.value("reconfigure", json::object()).value("angle", 0.0));
        }
        break;
    }
    }
    filling_ = false;
    updateKindPage();
    if (controller_)
        ui_->deleteButton->setEnabled(controller_->workspace().experiment(current_.id) != nullptr);
}

void MatterFabricatorPanel::updateKindPage()
{
    const MatterExperimentKind k = kind();
    ui_->kindStack->setCurrentIndex(static_cast<int>(k));
    ui_->acousticGroup->setVisible(k == MatterExperimentKind::Sculptor || k == MatterExperimentKind::Assembly);
    const QString outline = ui_->outlineCombo->currentData().toString();
    const auto show = [](QWidget* label, QWidget* field, bool on) {
        label->setVisible(on);
        field->setVisible(on);
    };
    show(ui_->plateWidthLabel, ui_->plateWidthSpin, outline == QLatin1String("rectangle"));
    show(ui_->plateHeightLabel, ui_->plateHeightSpin, outline == QLatin1String("rectangle"));
    show(ui_->plateRadiusLabel, ui_->plateRadiusSpin, outline == QLatin1String("disc") || outline == QLatin1String("polygon"));
    show(ui_->plateSideLabel, ui_->plateSideSpin, outline == QLatin1String("triangle"));
    show(ui_->sidesLabel, ui_->sidesSpin, outline == QLatin1String("polygon"));
}

coupling::MatterExperimentKind MatterFabricatorPanel::kind() const
{
    return coupling::matterExperimentKindFromString(ui_->kindCombo->currentData().toString().toStdString()).value_or(MatterExperimentKind::Chladni);
}

coupling::MatterExperiment MatterFabricatorPanel::experiment() const
{
    coupling::MatterExperiment e = current_;
    e.kind = kind();
    if (current_.kind != e.kind)
        e = coupling::defaultMatterExperiment(e.kind);
    const QString name = ui_->nameEdit->text().trimmed();
    e.name = name.isEmpty() ? coupling::matterExperimentTitle(e.kind) : name.toStdString();
    json p = e.effectiveParameters();
    switch (e.kind) {
    case MatterExperimentKind::Chladni:
        p["plate"]["outline"] = ui_->outlineCombo->currentData().toString().toStdString();
        p["plate"]["width"] = 1e-3 * ui_->plateWidthSpin->value();
        p["plate"]["height"] = 1e-3 * ui_->plateHeightSpin->value();
        p["plate"]["radius"] = 1e-3 * ui_->plateRadiusSpin->value();
        p["plate"]["side"] = 1e-3 * ui_->plateSideSpin->value();
        p["plate"]["sides"] = ui_->sidesSpin->value();
        p["plate"]["thickness"] = 1e-3 * ui_->thicknessSpin->value();
        p["plate"]["edge"] = ui_->edgeCombo->currentData().toString().toStdString();
        p["plate"]["centreClamp"] = ui_->centreClampCheck->isChecked();
        p["material"] = ui_->plateMaterialCombo->currentData().toString().toStdString();
        p["drive"]["mode"] = ui_->modeSpin->value();
        p["drive"]["frequency"] = ui_->plateFrequencySpin->value();
        p["drive"]["point"] = {1e-3 * ui_->driveXSpin->value(), 1e-3 * ui_->driveYSpin->value()};
        p["drive"]["peakAcceleration"] = ui_->gammaSpin->value();
        p["grains"]["count"] = ui_->grainCountSpin->value();
        p["grains"]["diameter"] = 1e-3 * ui_->grainDiameterSpin->value();
        p["grains"]["rim"] = ui_->rimCheck->isChecked();
        p["playback"]["duration"] = ui_->durationSpin->value();
        break;
    case MatterExperimentKind::Bowl:
        p["bowl"]["rimRadius"] = 1e-3 * ui_->rimRadiusSpin->value();
        p["bowl"]["height"] = 1e-3 * ui_->bowlHeightSpin->value();
        p["bowl"]["baseRadius"] = 1e-3 * ui_->baseRadiusSpin->value();
        p["bowl"]["bottomThickness"] = 1e-3 * ui_->bottomThicknessSpin->value();
        p["bowl"]["rimThickness"] = 1e-3 * ui_->rimThicknessSpin->value();
        p["material"] = ui_->bowlMaterialCombo->currentData().toString().toStdString();
        p["water"]["fillDepth"] = 1e-3 * ui_->fillSpin->value();
        p["drive"]["harmonic"] = ui_->harmonicSpin->value();
        p["drive"]["rimAmplitude"] = 1e-6 * ui_->rimAmplitudeSpin->value();
        p["drive"]["onsetFraction"] = ui_->onsetSpin->value();
        p["playback"]["periods"] = ui_->periodsSpin->value();
        break;
    case MatterExperimentKind::Sculptor:
    case MatterExperimentKind::Assembly:
        p["arrays"]["frequency"] = 1e3 * ui_->arrayFrequencySpin->value();
        p["arrays"]["elementsPerSide"] = ui_->elementsSpin->value();
        p["arrays"]["separation"] = 1e-3 * ui_->separationSpin->value();
        p["arrays"]["amplitude"] = ui_->amplitudeSpin->value();
        p["medium"] = ui_->mediumCombo->currentData().toString().toStdString();
        p["particle"]["material"] = ui_->particleCombo->currentData().toString().toStdString();
        p["particle"]["radius"] = 1e-3 * ui_->particleRadiusSpin->value();
        p["program"]["moveTime"] = 1e-3 * ui_->moveTimeSpin->value();
        p["field"]["plane"] = ui_->planeCombo->currentData().toString().toStdString();
        if (e.kind == MatterExperimentKind::Sculptor) {
            const auto pattern = [&](json& d, const QString& kind) {
                d["kind"] = kind.toStdString();
                d["id"] = kind.toStdString();
                d["name"] = kind.toStdString();
                d["count"] = ui_->patternCountSpin->value();
                if (kind == QLatin1String("ring"))
                    d["radius"] = 1e-3 * ui_->patternSizeSpin->value();
                else
                    d["length"] = 1e-3 * ui_->patternSizeSpin->value();
            };
            pattern(p["from"], ui_->fromCombo->currentData().toString());
            pattern(p["to"], ui_->toCombo->currentData().toString());
        } else {
            p["target"] = ui_->targetCombo->currentData().toString().toStdString();
            p["reconfigure"]["angle"] = ui_->turnSpin->value();
        }
        break;
    }
    e.parameters = p;
    if (e.id.empty())
        e.id = std::string(coupling::toString(e.kind));
    return e;
}

void MatterFabricatorPanel::save()
{
    if (!controller_)
        return;
    coupling::MatterExperiment e = experiment();
    // A new name keeps a new experiment; the same name replaces the one loaded.
    if (e.name != current_.name || current_.id.empty() || !controller_->workspace().experiment(current_.id))
        e.id = slug(qs(e.name), std::string(coupling::toString(e.kind)));
    if (Status s = controller_->setExperiment(e); !s) {
        status(qs(s.message()));
        return;
    }
    current_ = e;
    refresh();
    status(tr("Saved %1 in the project").arg(qs(e.name)));
}

void MatterFabricatorPanel::computeModes()
{
    if (!controller_)
        return;
    auto modes = controller_->plateModes(experiment(), 8);
    if (!modes) {
        ui_->modesList->setText(qs(modes.message()));
        return;
    }
    QStringList list;
    for (size_t i = 0; i < modes.value().size(); ++i)
        list << QStringLiteral("%1: %2 Hz").arg(i + 1).arg(modes.value()[i], 0, 'f', 1);
    ui_->modesList->setText(list.join(QStringLiteral(", ")));
}

void MatterFabricatorPanel::run()
{
    if (!controller_)
        return;
    controller_->run(experiment());
}

void MatterFabricatorPanel::onRunFinished(bool ok, const QString& message)
{
    ui_->runButton->setEnabled(true);
    ui_->cancelButton->setEnabled(false);
    ui_->progressBar->setValue(ok ? 100 : 0);
    if (!ok) {
        status(tr("The run did not complete: %1").arg(message));
        return;
    }
    const auto run = controller_->lastRun();
    status(tr("Calculated (%1); shown in the viewport.").arg(message));
    ui_->playButton->setEnabled(run && run->endTime > run->startTime);
    ui_->timeSlider->setEnabled(run && run->endTime > run->startTime);
    {
        const QSignalBlocker block(ui_->quantityCombo);
        ui_->quantityCombo->clear();
        if (run) {
            std::string shown;
            for (const auto& l : run->layers)
                if (l.technique == resonant::visualization::Technique::ColorMap)
                    shown = l.dataset;
            for (const auto& [id, d] : run->fields)
                if (d->layout.rank == 0 && d->geometry->kind == resonant::visualization::GeometryKind::Grid)
                    ui_->quantityCombo->addItem(QStringLiteral("%1 (%2)").arg(qs(d->name), qs(d->metadata.quantity.unit)), qs(id));
            selectData(ui_->quantityCombo, qs(shown));
        }
    }
    if (run)
        showSummary(run->summary);
    {
        const QSignalBlocker block(ui_->styleCombo);
        selectData(ui_->styleCombo, QStringLiteral("studio"));
    }
    ui_->tabs->setCurrentWidget(ui_->resultsTab);
}

void MatterFabricatorPanel::showSummary(const json& s)
{
    QString html;
    html += QStringLiteral("<h3>%1</h3>").arg(qs(s.value("title", std::string())).toHtmlEscaped());
    html += QStringLiteral("<p><b>Model:</b> %1<br><b>Fidelity:</b> %2</p>")
                .arg(qs(s.value("model", std::string())).toHtmlEscaped(), qs(s.value("fidelity", std::string())).toHtmlEscaped());
    const json labels = s.value("labels", json::array());
    QStringList l;
    for (const json& x : labels)
        l << qs(x.get<std::string>()).toHtmlEscaped();
    if (!l.isEmpty())
        html += QStringLiteral("<p><b>Labels:</b> %1</p>").arg(l.join(QStringLiteral("; ")));
    html += QStringLiteral("<table cellspacing=\"4\"><tr><th align=\"left\">Quantity</th><th align=\"left\">Value</th><th align=\"left\">Note</th></tr>");
    const json quantities = s.value("quantities", json::array());
    for (const json& q : quantities)
        html += QStringLiteral("<tr><td>%1</td><td>%2</td><td>%3</td></tr>")
                    .arg(qs(q.value("name", std::string())).toHtmlEscaped(),
                         formatValue(q.value("value", 0.0), q.value("unit", std::string("1"))).toHtmlEscaped(),
                         qs(q.value("note", std::string())).toHtmlEscaped());
    html += QStringLiteral("</table>");
    const auto list = [&](const char* key, const QString& title) {
        const json items = s.value(key, json::array());
        if (items.empty())
            return;
        html += QStringLiteral("<p><b>%1</b></p><ul>").arg(title);
        for (const json& x : items)
            html += QStringLiteral("<li>%1</li>").arg(qs(x.is_string() ? x.get<std::string>() : x.dump()).toHtmlEscaped());
        html += QStringLiteral("</ul>");
    };
    if (!s.value("withinValidity", true))
        html += QStringLiteral("<p><b>Outside the model's validity</b> (see below).</p>");
    list("validity", tr("Validity"));
    list("notCalculated", tr("Not calculated"));
    list("assumptions", tr("Assumptions"));
    html += QStringLiteral("<p>Calculated in %1 s.</p>").arg(s.value("seconds", 0.0), 0, 'f', 1);
    ui_->summaryText->setHtml(html);
}

void MatterFabricatorPanel::onTime(double time)
{
    const auto run = controller_ ? controller_->lastRun() : nullptr;
    if (!run)
        return;
    const double span = run->endTime - run->startTime;
    if (span > 0.0 && !ui_->timeSlider->isSliderDown()) {
        const QSignalBlocker block(ui_->timeSlider);
        ui_->timeSlider->setValue(static_cast<int>(std::lround(1000.0 * (time - run->startTime) / span)));
    }
    QString phase;
    for (const auto& [name, at] : run->marks)
        if (time + 1e-12 >= at)
            phase = qs(name);
    const QString t = span < 0.1 ? QStringLiteral("%1 ms").arg(1e3 * time, 0, 'f', 2) : QStringLiteral("%1 s").arg(time, 0, 'f', 3);
    ui_->timeLabel->setText(phase.isEmpty() ? t : QStringLiteral("%1 (%2)").arg(t, phase));
}

void MatterFabricatorPanel::status(const QString& text)
{
    ui_->statusLabel->setText(text);
}

// --- the target-design view --------------------------------------------------------------------------------

void MatterFabricatorPanel::fillDesign(const coupling::TargetDesign& t)
{
    filling_ = true;
    design_ = t;
    ui_->designNameEdit->setText(qs(t.name.empty() ? t.id : t.name));
    selectData(ui_->designKindCombo, qs(t.kind));
    ui_->centreXSpin->setValue(1e3 * t.centre.x());
    ui_->centreYSpin->setValue(1e3 * t.centre.y());
    ui_->centreZSpin->setValue(1e3 * t.centre.z());
    ui_->designCountSpin->setValue(t.count);
    ui_->designSizeSpin->setValue(1e3 * (t.kind == "ring" ? t.radius : t.kind == "line" ? t.length : t.spacing));
    ui_->columnsSpin->setValue(t.columns);
    ui_->rowsSpin->setValue(t.rows);
    ui_->layersSpin->setValue(t.layers);
    const Vec3 axis = t.kind == "line" ? t.direction : t.normal;
    int a = 2;
    axis.cwiseAbs().maxCoeff(&a);
    ui_->axisCombo->setCurrentIndex(a);
    ui_->toleranceSpin->setValue(1e3 * t.tolerance);
    ui_->positionsTable->setRowCount(0);
    for (const Vec3& x : t.positions) {
        const int row = ui_->positionsTable->rowCount();
        ui_->positionsTable->insertRow(row);
        for (int c = 0; c < 3; ++c)
            ui_->positionsTable->setItem(row, c, new QTableWidgetItem(QString::number(1e3 * x[c], 'g', 6)));
    }
    filling_ = false;
    updateDesignForm();
}

Result<coupling::TargetDesign> MatterFabricatorPanel::targetDesign() const
{
    coupling::TargetDesign t = design_;
    const QString name = ui_->designNameEdit->text().trimmed();
    t.name = name.isEmpty() ? std::string("target") : name.toStdString();
    t.kind = ui_->designKindCombo->currentData().toString().toStdString();
    t.centre = Vec3(ui_->centreXSpin->value(), ui_->centreYSpin->value(), ui_->centreZSpin->value()) * 1e-3;
    t.count = ui_->designCountSpin->value();
    const double size = 1e-3 * ui_->designSizeSpin->value();
    if (t.kind == "ring")
        t.radius = size;
    else if (t.kind == "line")
        t.length = size;
    else
        t.spacing = size;
    t.columns = ui_->columnsSpin->value();
    t.rows = ui_->rowsSpin->value();
    t.layers = ui_->layersSpin->value();
    Vec3 axis = Vec3::Zero();
    axis[ui_->axisCombo->currentData().toInt()] = 1.0;
    if (t.kind == "line")
        t.direction = axis;
    else
        t.normal = axis;
    t.tolerance = 1e-3 * ui_->toleranceSpin->value();
    if (t.kind == "object") {
        t.positions.clear();
        for (int r = 0; r < ui_->positionsTable->rowCount(); ++r) {
            Vec3 x;
            for (int c = 0; c < 3; ++c) {
                const QTableWidgetItem* item = ui_->positionsTable->item(r, c);
                bool ok = false;
                x[c] = 1e-3 * (item ? item->text().toDouble(&ok) : 0.0);
                if (!ok)
                    return Result<coupling::TargetDesign>::failure("position " + std::to_string(r + 1) + " is not three numbers");
            }
            t.positions.push_back(x);
        }
    } else
        t.positions.clear();
    if (t.id.empty())
        t.id = slug(qs(t.name), "target");
    if (auto built = t.target(); !built)
        return Result<coupling::TargetDesign>::failure(built.message());
    return t;
}

void MatterFabricatorPanel::updateDesignForm()
{
    if (filling_)
        return;
    const QString kind = ui_->designKindCombo->currentData().toString();
    const bool object = kind == QLatin1String("object");
    ui_->designCountSpin->setEnabled(kind == QLatin1String("line") || kind == QLatin1String("ring"));
    ui_->designSizeSpin->setEnabled(!object);
    ui_->columnsSpin->setEnabled(kind == QLatin1String("square-lattice") || kind == QLatin1String("grid"));
    ui_->rowsSpin->setEnabled(kind == QLatin1String("square-lattice") || kind == QLatin1String("grid"));
    ui_->layersSpin->setEnabled(kind == QLatin1String("grid"));
    ui_->axisCombo->setEnabled(kind == QLatin1String("line") || kind == QLatin1String("ring") || kind == QLatin1String("square-lattice"));
    ui_->addPositionButton->setEnabled(object);
    ui_->removePositionButton->setEnabled(object);
    ui_->toObjectButton->setEnabled(!object);
    ui_->positionsTable->setEditTriggers(object ? QAbstractItemView::AllEditTriggers : QAbstractItemView::NoEditTriggers);
    if (!object) {
        // The generated positions, listed read-only.
        auto t = targetDesign();
        filling_ = true;
        ui_->positionsTable->setRowCount(0);
        if (t)
            if (auto built = t.value().target())
                for (const Vec3& x : built.value().positions) {
                    const int row = ui_->positionsTable->rowCount();
                    ui_->positionsTable->insertRow(row);
                    for (int c = 0; c < 3; ++c)
                        ui_->positionsTable->setItem(row, c, new QTableWidgetItem(QString::number(1e3 * x[c], 'g', 6)));
                }
        filling_ = false;
    }
    updatePreview();
}

void MatterFabricatorPanel::updatePreview()
{
    auto t = targetDesign();
    if (!t) {
        ui_->targetPreview->setMessage(qs(t.message()));
        ui_->designStatus->setText(qs(t.message()));
        return;
    }
    auto built = t.value().target();
    ui_->targetPreview->setPositions(built.value().positions, built.value().tolerance);
    ui_->designStatus->setText(tr("%1 positions, tolerance %2 mm").arg(built.value().positions.size()).arg(1e3 * built.value().tolerance, 0, 'g', 3));
}

void MatterFabricatorPanel::saveDesign()
{
    if (!controller_)
        return;
    auto t = targetDesign();
    if (!t) {
        ui_->designStatus->setText(qs(t.message()));
        return;
    }
    coupling::TargetDesign d = t.value();
    if (d.name != design_.name || design_.id.empty())
        d.id = slug(qs(d.name), "target");
    if (Status s = controller_->setTarget(d); !s) {
        ui_->designStatus->setText(qs(s.message()));
        return;
    }
    design_ = d;
    refresh();
    ui_->designStatus->setText(tr("Saved the target design %1 in the project").arg(qs(d.name)));
}

// --- for tests and demonstrations ------------------------------------------------------------------------------

void MatterFabricatorPanel::setKind(MatterExperimentKind k)
{
    selectData(ui_->kindCombo, qs(std::string(coupling::toString(k))));
}

int MatterFabricatorPanel::savedCount() const
{
    return ui_->savedCombo->count();
}

bool MatterFabricatorPanel::selectSaved(const QString& id)
{
    const int i = ui_->savedCombo->findData(id);
    if (i < 0 || !controller_)
        return false;
    ui_->savedCombo->setCurrentIndex(i);
    const auto w = controller_->workspace();
    if (const auto* e = w.experiment(id.toStdString())) {
        fill(*e);
        return true;
    }
    return false;
}

void MatterFabricatorPanel::setExperimentName(const QString& name)
{
    ui_->nameEdit->setText(name);
}

void MatterFabricatorPanel::setTargetDesignKind(const QString& kind)
{
    selectData(ui_->designKindCombo, kind);
}

bool MatterFabricatorPanel::selectTargetDesign(const QString& id)
{
    if (!controller_)
        return false;
    const auto w = controller_->workspace();
    const auto* t = w.target(id.toStdString());
    if (!t)
        return false;
    selectData(ui_->designCombo, id);
    fillDesign(*t);
    return true;
}

void MatterFabricatorPanel::setDesignName(const QString& name)
{
    ui_->designNameEdit->setText(name);
}

void MatterFabricatorPanel::setDesignCount(int count)
{
    ui_->designCountSpin->setValue(count);
}

void MatterFabricatorPanel::setDesignSize(double millimetres)
{
    ui_->designSizeSpin->setValue(millimetres);
}

void MatterFabricatorPanel::setDesignGrid(int columns, int rows, int layers)
{
    ui_->columnsSpin->setValue(columns);
    ui_->rowsSpin->setValue(rows);
    ui_->layersSpin->setValue(layers);
}

int MatterFabricatorPanel::positionRows() const
{
    return ui_->positionsTable->rowCount();
}

void MatterFabricatorPanel::addPosition(double xMm, double yMm, double zMm)
{
    if (ui_->designKindCombo->currentData().toString() != QLatin1String("object"))
        return;
    filling_ = true;
    const int row = ui_->positionsTable->rowCount();
    ui_->positionsTable->insertRow(row);
    const double v[3] = {xMm, yMm, zMm};
    for (int c = 0; c < 3; ++c)
        ui_->positionsTable->setItem(row, c, new QTableWidgetItem(QString::number(v[c], 'g', 6)));
    filling_ = false;
    updatePreview();
}

void MatterFabricatorPanel::setAssemblyTarget(const QString& id)
{
    selectData(ui_->targetCombo, id);
}

void MatterFabricatorPanel::setChladniMode(int mode)
{
    ui_->modeSpin->setValue(mode);
}

void MatterFabricatorPanel::setGrainCount(int count)
{
    ui_->grainCountSpin->setValue(count);
}

void MatterFabricatorPanel::setDuration(double seconds)
{
    ui_->durationSpin->setValue(seconds);
}

void MatterFabricatorPanel::setArrayAmplitude(double pascal)
{
    ui_->amplitudeSpin->setValue(pascal);
}

void MatterFabricatorPanel::setMoveTime(double milliseconds)
{
    ui_->moveTimeSpin->setValue(milliseconds);
}

QPushButton* MatterFabricatorPanel::runButton() const
{
    return ui_->runButton;
}

QPushButton* MatterFabricatorPanel::saveButton() const
{
    return ui_->saveButton;
}

QPushButton* MatterFabricatorPanel::designSaveButton() const
{
    return ui_->designSaveButton;
}

QPushButton* MatterFabricatorPanel::playButton() const
{
    return ui_->playButton;
}

QPushButton* MatterFabricatorPanel::modesButton() const
{
    return ui_->modesButton;
}

QString MatterFabricatorPanel::summaryText() const
{
    return ui_->summaryText->toPlainText();
}

QString MatterFabricatorPanel::modesText() const
{
    return ui_->modesList->text();
}

QString MatterFabricatorPanel::statusText() const
{
    return ui_->statusLabel->text();
}

QString MatterFabricatorPanel::designStatusText() const
{
    return ui_->designStatus->text();
}

QStringList MatterFabricatorPanel::shownQuantities() const
{
    QStringList ids;
    for (int i = 0; i < ui_->quantityCombo->count(); ++i)
        ids << ui_->quantityCombo->itemData(i).toString();
    return ids;
}

bool MatterFabricatorPanel::selectQuantity(const QString& datasetId)
{
    const int i = ui_->quantityCombo->findData(datasetId);
    if (i < 0 || !controller_)
        return false;
    ui_->quantityCombo->setCurrentIndex(i);
    return controller_->showField(datasetId.toStdString()).ok();
}

bool MatterFabricatorPanel::setStyle(const QString& style)
{
    if (!controller_)
        return false;
    {
        const QSignalBlocker block(ui_->styleCombo);
        selectData(ui_->styleCombo, style);
    }
    if (Status s = controller_->setStyle(style.toStdString()); !s) {
        status(qs(s.message()));
        return false;
    }
    QStringList notes;
    for (const std::string& n : controller_->styleNotes())
        notes << qs(n);
    status(notes.isEmpty() ? tr("Shown in the %1 style.").arg(ui_->styleCombo->currentText())
                           : tr("Shown in the %1 style; not shown: %2").arg(ui_->styleCombo->currentText(), notes.join(QStringLiteral("; "))));
    return true;
}

const TargetPreviewWidget* MatterFabricatorPanel::preview() const
{
    return ui_->targetPreview;
}

void MatterFabricatorPanel::setPlaybackLength(double seconds)
{
    ui_->playbackSpin->setValue(seconds);
}

void MatterFabricatorPanel::seekFraction(double fraction)
{
    const auto run = controller_ ? controller_->lastRun() : nullptr;
    if (!run)
        return;
    controller_->seek(run->startTime + std::clamp(fraction, 0.0, 1.0) * (run->endTime - run->startTime));
}
