#include "PhysicalComputingPanel.h"

#include "PhysicalComputingController.h"
#include "PlotWidget.h"
#include "ui_PhysicalComputingPanel.h"

#include "coupling/ComputingRequests.h"
#include "coupling/ComputingViews.h"

#include <QColor>
#include <QSignalBlocker>

#include <algorithm>

using nlohmann::json;

namespace {

const QColor kColors[] = {QColor(31, 119, 180), QColor(214, 39, 40), QColor(44, 160, 44), QColor(148, 103, 189),
                          QColor(255, 127, 14), QColor(23, 190, 207), QColor(140, 86, 75), QColor(127, 127, 127)};

QVector<double> toQ(const std::vector<double>& v) { return QVector<double>(v.begin(), v.end()); }

QString axis(const std::string& label, const std::string& unit)
{
    return unit.empty() ? QString::fromStdString(label) : QString::fromStdString(label + " (" + unit + ")");
}

// A small request of each kind for the catalog's example design.
json requestTemplate(const QString& kind)
{
    const std::string k = kind.toStdString();
    if (k == "operation")
        return {{"kind", "operation"}, {"operation", "select"}, {"configuration", "coupled"}, {"output", "out1"}};
    if (k == "benchmark")
        return {{"kind", "benchmark"}, {"benchmark", "filter-bench"}};
    if (k == "compare")
        return {{"kind", "compare"}, {"operation", "select"}, {"configurations", {"coupled", "detuned"}}, {"output", "out1"}};
    if (k == "topology")
        return {{"kind", "topology"}, {"configuration", "coupled"}};
    if (k == "transition")
        return {{"kind", "transition"}, {"from", "coupled"}, {"to", "uncoupled"}, {"rateLimit", 20.0}};
    if (k == "characterize")
        return {{"kind", "characterize"}, {"configuration", ""}};
    if (k == "integrity")
        return {{"kind", "integrity"}, {"configuration", "coupled"}, {"frequency", 110.0}};
    return {{"kind", k}};
}

}  // namespace

PhysicalComputingPanel::PhysicalComputingPanel(QWidget* parent) : QWidget(parent), ui_(std::make_unique<Ui::PhysicalComputingPanel>())
{
    ui_->setupUi(this);
    setProperty("helpTopic", "concepts.physical-computing");
    // Every request kind the service runs, from its catalog (named: a member of a temporary would dangle).
    const json catalog = resonant::coupling::computingRequestCatalog();
    for (const json& k : catalog["requests"])
        ui_->kindCombo->addItem(QString::fromStdString(k.value("kind", std::string())));
    connect(ui_->exampleButton, &QPushButton::clicked, this, &PhysicalComputingPanel::loadExample);
    connect(ui_->validateButton, &QPushButton::clicked, this, [this] { validateDesign(); });
    connect(ui_->saveButton, &QPushButton::clicked, this, [this] { saveDesign(); });
    connect(ui_->deleteButton, &QPushButton::clicked, this, [this] {
        if (!controller_ || ui_->designCombo->currentIndex() < 0)
            return;
        auto r = controller_->remove(ui_->designCombo->currentData().toString());
        ui_->statusLabel->setText(r ? tr("Deleted %1").arg(r.value()) : QString::fromStdString(r.message()));
    });
    connect(ui_->designCombo, qOverload<int>(&QComboBox::activated), this, [this](int) { selectStored(ui_->designCombo->currentData().toString()); });
    connect(ui_->kindCombo, &QComboBox::currentTextChanged, this, &PhysicalComputingPanel::fillRequestTemplate);
    connect(ui_->runButton, &QPushButton::clicked, this, [this] { runRequest(); });
    connect(ui_->viewCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, &PhysicalComputingPanel::showView);
    fillRequestTemplate("operation");
}

PhysicalComputingPanel::~PhysicalComputingPanel() = default;

void PhysicalComputingPanel::setController(PhysicalComputingController* controller)
{
    if (controller) {
        connect(controller, &PhysicalComputingController::frameChanged, this, &PhysicalComputingPanel::markTime);
        // The field controls follow the controller and drive it.
        connect(controller, &PhysicalComputingController::frameChanged, this, [this] {
            const QSignalBlocker block(ui_->fieldFrameSlider);
            ui_->fieldFrameSlider->setValue(controller_->frame());
        });
        connect(ui_->fieldFrameSlider, &QSlider::valueChanged, controller, &PhysicalComputingController::showFrame);
        connect(ui_->fieldPlaneCombo, &QComboBox::currentTextChanged, this, [this](const QString& id) {
            if (!id.isEmpty())
                controller_->selectPlane(id);
        });
        connect(ui_->fieldPlayButton, &QPushButton::toggled, this, [this](bool on) { controller_->setPlaying(on); });
    }
    controller_ = controller;
    if (controller_)
        connect(controller_, &PhysicalComputingController::modelChanged, this, &PhysicalComputingPanel::refreshStored);
    refreshStored();
}

void PhysicalComputingPanel::refreshStored()
{
    ui_->designCombo->clear();
    if (!controller_)
        return;
    for (const auto& d : controller_->designs()) {
        const std::string id = d.value("id", std::string());
        ui_->designCombo->addItem(QString::fromStdString(d.value("name", id).empty() ? id : d.value("name", id)), QString::fromStdString(id));
    }
}

void PhysicalComputingPanel::loadExample()
{
    if (!controller_)
        return;
    setDesignText(QString::fromStdString(controller_->catalog()["example"].dump(2)));
    ui_->statusLabel->setText(tr("The catalog's example: illustrative parameters, labelled as such"));
}

QString PhysicalComputingPanel::designText() const { return ui_->designText->toPlainText(); }
void PhysicalComputingPanel::setDesignText(const QString& text) { ui_->designText->setPlainText(text); }

bool PhysicalComputingPanel::validateDesign()
{
    ui_->issuesList->clear();
    if (!controller_)
        return false;
    const json design = json::parse(designText().toStdString(), nullptr, false);
    if (design.is_discarded()) {
        ui_->statusLabel->setText(tr("The design is not JSON"));
        return false;
    }
    auto r = controller_->validate(design);
    if (!r) {
        ui_->statusLabel->setText(QString::fromStdString(r.message()));
        return false;
    }
    for (const auto& i : r.value()["issues"])
        ui_->issuesList->addItem(QString::fromStdString(i.value("path", std::string()) + ": " + i.value("message", std::string())));
    const bool valid = r.value().value("valid", false);
    ui_->statusLabel->setText(valid ? tr("Valid; design key %1").arg(QString::fromStdString(r.value()["keys"].value("design", std::string())))
                                    : tr("%1 issue(s)").arg(ui_->issuesList->count()));
    return valid;
}

int PhysicalComputingPanel::issueCount() const { return ui_->issuesList->count(); }

bool PhysicalComputingPanel::saveDesign()
{
    if (!controller_)
        return false;
    const json design = json::parse(designText().toStdString(), nullptr, false);
    if (design.is_discarded()) {
        ui_->statusLabel->setText(tr("The design is not JSON"));
        return false;
    }
    auto r = controller_->save(design);
    ui_->statusLabel->setText(r ? tr("Kept %1 in the project").arg(r.value()) : QString::fromStdString(r.message()));
    return r.ok();
}

int PhysicalComputingPanel::storedCount() const { return ui_->designCombo->count(); }

void PhysicalComputingPanel::selectStored(const QString& id)
{
    if (!controller_)
        return;
    for (const auto& d : controller_->designs())
        if (d.value("id", std::string()) == id.toStdString()) {
            setDesignText(QString::fromStdString(d.dump(2)));
            const int i = ui_->designCombo->findData(id);
            if (i >= 0)
                ui_->designCombo->setCurrentIndex(i);
        }
}

QStringList PhysicalComputingPanel::kindChoices() const
{
    QStringList out;
    for (int i = 0; i < ui_->kindCombo->count(); ++i)
        out << ui_->kindCombo->itemText(i);
    return out;
}

void PhysicalComputingPanel::selectKind(const QString& kind) { ui_->kindCombo->setCurrentText(kind); }
void PhysicalComputingPanel::fillRequestTemplate(const QString& kind) { ui_->requestText->setPlainText(QString::fromStdString(requestTemplate(kind).dump(2))); }
QString PhysicalComputingPanel::requestText() const { return ui_->requestText->toPlainText(); }
void PhysicalComputingPanel::setRequestText(const QString& text) { ui_->requestText->setPlainText(text); }

bool PhysicalComputingPanel::runRequest()
{
    views_.clear();
    ui_->viewCombo->clear();
    ui_->plot->clear();
    if (!controller_)
        return false;
    json request = json::parse(requestText().toStdString(), nullptr, false);
    const json design = json::parse(designText().toStdString(), nullptr, false);
    if (request.is_discarded() || !request.is_object() || design.is_discarded()) {
        ui_->statusLabel->setText(tr("The request and the design must be JSON"));
        return false;
    }
    request["design"] = design;
    auto r = controller_->run(request);
    if (!r) {
        result_ = json::object();
        ui_->statusLabel->setText(QString::fromStdString(r.message()));
        ui_->resultText->clear();
        return false;
    }
    result_ = r.take();
    const json& inner = result_["result"];
    views_ = resonant::coupling::computingViews(inner);
    for (const auto& v : views_)
        ui_->viewCombo->addItem(QString::fromStdString(v.title), QString::fromStdString(v.id));
    json summary = {{"kind", result_.value("kind", std::string())}};
    for (const char* k : {"comparison", "headline", "realizedThreshold", "cost", "ledger", "energy", "suppressionDb"})
        if (inner.contains(k))
            summary[k] = inner[k];
    if (inner.contains("physical") && inner["physical"].contains("record"))
        summary["physicalRecord"] = inner["physical"]["record"];
    if (inner.contains("reference") && inner["reference"].contains("record"))
        summary["referenceRecord"] = inner["reference"]["record"];
    ui_->resultText->setPlainText(QString::fromStdString(summary.dump(2)));
    json provenance = {{"designKey", result_.value("designKey", std::string())}, {"request", result_["request"]}};
    if (inner.contains("configuration"))
        provenance["configuration"] = inner["configuration"];
    ui_->provenanceText->setPlainText(QString::fromStdString(provenance.dump(2)));
    // A full-wave run: its comparison and modes, where it was computed, and its field in the viewport.
    if (inner.value("format", std::string()) == "resonant.physical-computing-full-wave") {
        for (const char* k : {"comparison", "modes", "necks", "computedIn", "label", "statement", "limitations"})
            if (inner.contains(k))
                summary[k] = inner[k];
        summary["grid"] = {{"cellSize", inner["grid"]["cellSize"]}, {"cells", inner["grid"]["cells"]}, {"backend", inner["grid"]["backend"]},
                           {"staircase", inner["grid"]["staircase"]}};
        ui_->resultText->setPlainText(QString::fromStdString(summary.dump(2)));
        controller_->setFullWave(inner);
    } else {
        controller_->clearField();
    }
    {
        const QSignalBlocker a(ui_->fieldPlaneCombo), b(ui_->fieldFrameSlider);
        ui_->fieldPlaneCombo->clear();
        ui_->fieldPlaneCombo->addItems(controller_->fieldPlanes());
        ui_->fieldFrameSlider->setRange(0, std::max(0, controller_->frameCount() - 1));
        ui_->fieldFrameSlider->setValue(controller_->frame());
        const bool field = controller_->frameCount() > 0;
        for (QWidget* w : {static_cast<QWidget*>(ui_->fieldPlaneCombo), static_cast<QWidget*>(ui_->fieldFrameSlider), static_cast<QWidget*>(ui_->fieldPlayButton)})
            w->setEnabled(field);
        ui_->fieldPlayButton->setChecked(false);
    }
    ui_->statusLabel->setText(tr("Ran %1: %2 view(s)").arg(QString::fromStdString(result_.value("kind", std::string()))).arg(views_.size()));
    if (!views_.empty())
        showView(0);
    return true;
}

QStringList PhysicalComputingPanel::viewChoices() const
{
    QStringList out;
    for (const auto& v : views_)
        out << QString::fromStdString(v.id);
    return out;
}

void PhysicalComputingPanel::selectView(const QString& id)
{
    for (size_t i = 0; i < views_.size(); ++i)
        if (QString::fromStdString(views_[i].id) == id) {
            ui_->viewCombo->setCurrentIndex(static_cast<int>(i));
            showView(static_cast<int>(i));
        }
}

void PhysicalComputingPanel::showView(int index)
{
    if (index < 0 || index >= static_cast<int>(views_.size()))
        return;
    const auto& v = views_[static_cast<size_t>(index)];
    ui_->plot->clear();
    ui_->plot->setCurve({}, {}, QString::fromStdString(v.title), axis(v.xLabel, v.xUnit), axis(v.yLabel, v.yUnit));
    int color = 0;
    for (const auto& c : v.curves)
        ui_->plot->addCurve(toQ(c.x), toQ(c.y), QString::fromStdString(c.label), kColors[color++ % 8], c.style != "line");
    ui_->plot->setMarkers(toQ(v.markers));
    ui_->noteLabel->setText(QString::fromStdString(v.note));
}

QStringList PhysicalComputingPanel::fieldPlanes() const { return controller_ ? controller_->fieldPlanes() : QStringList(); }
bool PhysicalComputingPanel::selectFieldPlane(const QString& id)
{
    if (!controller_ || !controller_->selectPlane(id))
        return false;
    const QSignalBlocker block(ui_->fieldPlaneCombo);
    ui_->fieldPlaneCombo->setCurrentText(id);
    return true;
}
int PhysicalComputingPanel::fieldFrameCount() const { return controller_ ? controller_->frameCount() : 0; }
void PhysicalComputingPanel::showFieldFrame(int index)
{
    if (controller_)
        controller_->showFrame(index);
}
void PhysicalComputingPanel::playField(bool playing)
{
    if (controller_)
        controller_->setPlaying(playing);
    const QSignalBlocker block(ui_->fieldPlayButton);
    ui_->fieldPlayButton->setChecked(playing && controller_ && controller_->playing());
}
double PhysicalComputingPanel::fieldTime() const { return controller_ ? controller_->frameTime() : 0.0; }

void PhysicalComputingPanel::markTime(double t)
{
    // The time of the frame in the viewport, on a time view of a full-wave run (its axis is in ms).
    const int index = ui_->viewCombo->currentIndex();
    if (index < 0 || index >= static_cast<int>(views_.size()) || views_[static_cast<size_t>(index)].id.rfind("cavity-", 0) != 0)
        return;
    ui_->plot->setMarkers(QVector<double>{1e3 * t});
}

const PlotWidget& PhysicalComputingPanel::plot() const { return *ui_->plot; }
QString PhysicalComputingPanel::statusText() const { return ui_->statusLabel->text(); }
QString PhysicalComputingPanel::noteText() const { return ui_->noteLabel->text(); }
QString PhysicalComputingPanel::provenance() const { return ui_->provenanceText->toPlainText(); }
