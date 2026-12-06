#include "PhysicalComputingPanel.h"

#include "PhysicalComputingController.h"
#include "PlotWidget.h"
#include "ui_PhysicalComputingPanel.h"

#include "computing/ComputingDesign.h"
#include "coupling/ComputingRequests.h"
#include "coupling/ComputingStudio.h"
#include "coupling/ComputingViews.h"

#include <QColor>
#include <QFile>
#include <QFileDialog>
#include <QHeaderView>
#include <QSignalBlocker>
#include <QTableWidgetItem>

#include <algorithm>
#include <fstream>
#include <map>
#include <set>

using nlohmann::json;

namespace {

const QColor kColors[] = {QColor(31, 119, 180), QColor(214, 39, 40), QColor(44, 160, 44), QColor(148, 103, 189),
                          QColor(255, 127, 14), QColor(23, 190, 207), QColor(140, 86, 75), QColor(127, 127, 127)};

QVector<double> toQ(const std::vector<double>& v) { return QVector<double>(v.begin(), v.end()); }

QString axis(const std::string& label, const std::string& unit)
{
    return unit.empty() ? QString::fromStdString(label) : QString::fromStdString(label + " (" + unit + ")");
}

std::string str(const json& j, const char* k) { return j.is_object() && j.contains(k) && j[k].is_string() ? j[k].get<std::string>() : std::string(); }

// The ids of a list section of a design.
std::vector<std::string> idsOf(const json& design, const char* section)
{
    std::vector<std::string> out;
    if (design.is_object() && design.contains(section) && design[section].is_array())
        for (const json& x : design[section])
            out.push_back(str(x, "id"));
    return out;
}

bool has(const std::vector<std::string>& ids, const std::string& id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); }

// A small request of each kind: the catalog's example ids where the design has them, else the
// design's own first ones, so that a template fits the design shown.
json requestTemplate(const QString& kind, const json& design)
{
    const std::string k = kind.toStdString();
    const auto configurations = idsOf(design, "configurations");
    std::vector<std::string> operations;
    if (design.is_object() && design.contains("task") && design["task"].is_object())
        for (const json& o : design["task"].value("operations", json::array()))
            operations.push_back(str(o, "id"));
    auto configuration = [&](const std::string& preferred) {
        return configurations.empty() || has(configurations, preferred) ? preferred : configurations.front();
    };
    auto operation = [&](const std::string& preferred) { return operations.empty() || has(operations, preferred) ? preferred : operations.front(); };
    // The first configuration with a material state (the material programming's subject).
    std::string programmed;
    if (design.is_object())
        for (const json& c : design.value("configurations", json::array()))
            if (programmed.empty() && !c.value("materialStates", json::array()).empty())
                programmed = str(c, "id");
    std::string encoding, materialEncoding, excitation;
    if (design.is_object()) {
        for (const json& e : design.value("encodings", json::array())) {
            if (str(e, "kind") == "material-state") {
                if (materialEncoding.empty())
                    materialEncoding = str(e, "id");
            } else if (encoding.empty()) {
                encoding = str(e, "id");
            }
        }
        for (const json& e : design.value("excitations", json::array()))
            if (excitation.empty())
                excitation = str(e, "id");
    }
    if (k == "operation")
        return {{"kind", "operation"}, {"operation", operation("select")}, {"configuration", configuration("coupled")}, {"output", "out1"}};
    if (k == "benchmark") {
        const auto benchmarks = idsOf(design, "benchmarks");
        return {{"kind", "benchmark"}, {"benchmark", benchmarks.empty() || has(benchmarks, "filter-bench") ? std::string("filter-bench") : benchmarks.front()}};
    }
    if (k == "compare") {
        std::vector<std::string> two = {configuration("coupled"), configuration("detuned")};
        if (!has(configurations, "coupled") && configurations.size() >= 2)
            two = {configurations[0], configurations[1]};
        return {{"kind", "compare"}, {"operation", operation("select")}, {"configurations", two}, {"output", "out1"}};
    }
    if (k == "topology")
        return {{"kind", "topology"}, {"configuration", configuration("coupled")}};
    if (k == "transition") {
        if (!has(configurations, "coupled") && configurations.size() >= 2)
            return {{"kind", "transition"}, {"from", configurations[0]}, {"to", configurations[1]}, {"rateLimit", 20.0}};
        return {{"kind", "transition"}, {"from", "coupled"}, {"to", "uncoupled"}, {"rateLimit", 20.0}};
    }
    if (k == "characterize")
        return {{"kind", "characterize"}, {"configuration", ""}};
    if (k == "nonlinear-response")
        return {{"kind", "nonlinear-response"}, {"configuration", ""}, {"points", 41}, {"noiseRms", 0.0}};
    if (k == "integrity")
        return {{"kind", "integrity"}, {"configuration", configuration("coupled")}, {"frequency", 110.0}};
    if (k == "program")
        return {{"kind", "program"}, {"configuration", programmed.empty() ? configuration("coupled") : programmed}};
    if (k == "transfer")
        return {{"kind", "transfer"}, {"configuration", programmed.empty() ? configuration("coupled") : programmed}, {"from", 10.0}, {"to", 10000.0}, {"points", 300}};
    if (k == "encode")
        return excitation.empty() || !encoding.empty() ? json{{"kind", "encode"}, {"encoding", encoding}, {"values", {0.5}}, {"sampleRate", 8000.0}}
                                                       : json{{"kind", "encode"}, {"excitation", excitation}, {"sampleRate", 8000.0}, {"duration", 0.1}};
    if (k == "material-encoding")
        return {{"kind", "material-encoding"}, {"encoding", materialEncoding}, {"values", {0.0, 0.25, 0.5, 0.75, 1.0}}, {"samples", 200}};
    if (k == "reference") {
        json inputs = json::object();
        if (design.is_object() && design.contains("task") && design["task"].is_object())
            for (const json& o : design["task"].value("operations", json::array()))
                if (str(o, "id") == operation("select"))
                    for (const json& in : o.value("inputs", json::array()))
                        inputs[in.get<std::string>()] = {1.0};
        return {{"kind", "reference"}, {"operation", operation("select")}, {"inputs", inputs}};
    }
    if (k == "decode")
        return {{"kind", "decode"}, {"encoding", encoding}, {"label", "synthetic"}, {"measured", {{"sampleRate", 8000.0}, {"channels", json::object()}}}};
    // Field-programmable networks and adaptation (REQ-CHAT-20261128-166): the first programmed device and its configurations.
    std::string programmedDevice, firstDevice;
    if (design.is_object())
        for (const json& d : design.value("devices", json::array())) {
            if (firstDevice.empty())
                firstDevice = str(d, "id");
            if (programmedDevice.empty() && !d.value("programmableElements", json::array()).empty())
                programmedDevice = str(d, "id");
        }
    const std::string device = programmedDevice.empty() ? firstDevice : programmedDevice;
    std::vector<std::string> ofDevice;
    if (design.is_object())
        for (const json& c : design.value("configurations", json::array()))
            if (str(c, "device") == device)
                ofDevice.push_back(str(c, "id"));
    if (k == "programmability")
        return {{"kind", "programmability"}, {"device", device}};
    if (k == "operation-profile")
        return {{"kind", "operation-profile"}, {"operation", operation("select")}, {"device", device}};
    if (k == "switching") {
        std::vector<std::string> sequence = ofDevice;
        if (sequence.size() > 2)
            sequence.resize(2);
        if (!sequence.empty())
            sequence.push_back(sequence.front());
        return {{"kind", "switching"}, {"sequence", sequence}, {"switchEnergyPerCell", 1e-6}};
    }
    if (k == "adaptive")
        return {{"kind", "adaptive"},
                {"configurations", ofDevice},
                {"schedule", {{0.0, 1000.0}, {0.3, 1000.0}, {0.3001, 1080.0}}},
                {"duration", 0.6},
                {"controller", "nearest"},
                {"sensing", "input"},
                {"noiseRms", 0.01},
                {"switchEnergyPerCell", 1e-6}};
    return {{"kind", k}};
}

QString moduleLabel(const resonant::coupling::StudioModule& m) { return QString::fromStdString(m.letter + "  " + m.title); }

const std::map<std::string, std::string>& editorTitles()
{
    static const std::map<std::string, std::string> t = {{"geometry", "Geometry (Scene and Properties)"},
                                                         {"materials", "Material library"},
                                                         {"material-state", "Material State"},
                                                         {"resonators", "Resonators (Acoustics)"},
                                                         {"metamaterials", "Metamaterial unit cells (Mechanics)"},
                                                         {"programmable-structures", "Programmable Structures"},
                                                         {"laboratory", "Laboratory"}};
    return t;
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
    // The modules A..K.
    for (const auto& m : resonant::coupling::computingStudioModules()) {
        auto* item = new QListWidgetItem(moduleLabel(m), ui_->moduleList);
        item->setData(Qt::UserRole, QString::fromStdString(m.id));
        item->setToolTip(QString::fromStdString(m.purpose));
    }
    ui_->studioSplitter->setStretchFactor(1, 1);
    ui_->moduleTable->horizontalHeader()->setStretchLastSection(true);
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
    connect(ui_->stageCombo, &QComboBox::textActivated, this, [this](const QString& stage) { selectStage(stage); });
    connect(ui_->moduleList, &QListWidget::currentRowChanged, this, [this](int) { refreshModule(); });
    connect(ui_->designText, &QPlainTextEdit::textChanged, this, [this] {
        // The module's table and sections follow the design (the section being edited is kept).
        if (ui_->tabs->currentWidget() != ui_->moduleTab)
            refreshModule();
    });
    connect(ui_->tabs, &QTabWidget::currentChanged, this, [this](int) {
        if (ui_->tabs->currentWidget() == ui_->moduleTab)
            refreshModule();
    });
    connect(ui_->applySectionButton, &QPushButton::clicked, this, [this] { applySection(); });
    connect(ui_->moduleRunButton, &QPushButton::clicked, this, [this] { prepareRequest(ui_->moduleKindCombo->currentText()); });
    connect(ui_->openEditorButton, &QPushButton::clicked, this, [this] { openEditor(ui_->editorCombo->currentData().toString()); });
    connect(ui_->actionCombo, &QComboBox::currentTextChanged, this, &PhysicalComputingPanel::fillActionTemplate);
    connect(ui_->actionButton, &QPushButton::clicked, this, [this] { runAction(); });
    connect(ui_->historyList, &QListWidget::currentRowChanged, this, &PhysicalComputingPanel::showProvenance);
    auto exportTo = [this](const QString& format) {
        const QString text = exportResult(format);
        if (text.isEmpty())
            return;
        const QString path = QFileDialog::getSaveFileName(this, tr("Export the result"), QString(), format == QLatin1String("csv") ? tr("CSV (*.csv)") : tr("JSON (*.json)"));
        if (path.isEmpty())
            return;
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            ui_->statusLabel->setText(tr("The file cannot be written"));
            return;
        }
        f.write(text.toUtf8());
        ui_->statusLabel->setText(tr("Exported the result as %1").arg(format.toUpper()));
    };
    connect(ui_->exportJsonButton, &QPushButton::clicked, this, [exportTo] { exportTo(QStringLiteral("json")); });
    connect(ui_->exportCsvButton, &QPushButton::clicked, this, [exportTo] { exportTo(QStringLiteral("csv")); });
    fillRequestTemplate("operation");
    ui_->moduleList->setCurrentRow(0);
    ui_->tabs->setCurrentWidget(ui_->designTab);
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
void PhysicalComputingPanel::setDesignText(const QString& text)
{
    ui_->designText->setPlainText(text);
    refreshModule();
}

json PhysicalComputingPanel::currentDesign() const { return json::parse(designText().toStdString(), nullptr, false); }

bool PhysicalComputingPanel::validateDesign()
{
    ui_->issuesList->clear();
    if (!controller_)
        return false;
    const json design = currentDesign();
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
    // Stale material references and values outside the validated range are reported, not refused (RES-PHC-055).
    for (const char* k : {"stale", "warnings"})
        for (const auto& i : r.value().value(k, json::array()))
            ui_->issuesList->addItem(QString::fromStdString(std::string(k) + ": " + i.value("path", std::string()) + ": " + i.value("message", std::string())));
    const bool valid = r.value().value("valid", false);
    ui_->statusLabel->setText(valid ? tr("Valid; design key %1").arg(QString::fromStdString(r.value()["keys"].value("design", std::string())))
                                    : tr("%1 issue(s)").arg(r.value()["issues"].size()));
    return valid;
}

int PhysicalComputingPanel::issueCount() const
{
    int n = 0;
    for (int i = 0; i < ui_->issuesList->count(); ++i)
        if (!ui_->issuesList->item(i)->text().startsWith(QLatin1String("stale: ")) && !ui_->issuesList->item(i)->text().startsWith(QLatin1String("warnings: ")))
            ++n;
    return n;
}

bool PhysicalComputingPanel::saveDesign()
{
    if (!controller_)
        return false;
    const json design = currentDesign();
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
void PhysicalComputingPanel::fillRequestTemplate(const QString& kind)
{
    ui_->requestText->setPlainText(QString::fromStdString(requestTemplate(kind, currentDesign()).dump(2)));
}
QString PhysicalComputingPanel::requestText() const { return ui_->requestText->toPlainText(); }
void PhysicalComputingPanel::setRequestText(const QString& text) { ui_->requestText->setPlainText(text); }

bool PhysicalComputingPanel::runRequest()
{
    views_.clear();
    pipeline_ = json::array();
    ui_->viewCombo->clear();
    ui_->stageCombo->clear();
    ui_->plot->clear();
    if (!controller_)
        return false;
    json request = json::parse(requestText().toStdString(), nullptr, false);
    const json design = currentDesign();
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
    try {
        views_ = resonant::coupling::computingViews(inner);
        // The stages of the computation that have views, in their order (RES-PHC-075).
        pipeline_ = resonant::coupling::computingPipeline(inner, views_);
    } catch (const std::exception& e) {
        // A result whose views cannot be built is still a result: it is shown without them, and said so.
        views_.clear();
        pipeline_ = json::array();
        ui_->noteLabel->setText(tr("The result's views could not be built: %1").arg(QString::fromStdString(e.what())));
    }
    for (const auto& v : views_)
        ui_->viewCombo->addItem(QString::fromStdString(v.title), QString::fromStdString(v.id));
    {
        const QSignalBlocker block(ui_->stageCombo);
        for (const json& s : pipeline_)
            if (!s.value("views", json::array()).empty())
                ui_->stageCombo->addItem(QString::fromStdString(s.value("stage", std::string())));
    }
    json summary = {{"kind", result_.value("kind", std::string())}};
    for (const char* k : {"comparison", "headline", "realizedThreshold", "cost", "ledger", "energy", "suppressionDb", "maximumError", "maximumUncertainty",
                          "resolution", "reference", "values", "standardUncertainty", "label", "electricalControl", "limits", "fixed"})
        if (inner.contains(k))
            summary[k] = inner[k];
    if (inner.contains("physical") && inner["physical"].contains("record"))
        summary["physicalRecord"] = inner["physical"]["record"];
    if (inner.contains("reference") && inner["reference"].is_object() && inner["reference"].contains("record"))
        summary["referenceRecord"] = inner["reference"]["record"];
    if (inner.contains("record"))
        summary["record"] = inner["record"];
    ui_->resultText->setPlainText(QString::fromStdString(summary.dump(2)));
    // The provenance of the run, kept in the session's history (RES-PHC-077).
    const auto d = resonant::computing::designFromJson(design);
    const json provenance = resonant::coupling::computingProvenance(result_, d ? &d.value() : nullptr);
    history_.push_back({{"result", result_}, {"provenance", provenance}, {"design", design}});
    {
        const QSignalBlocker block(ui_->historyList);
        ui_->historyList->addItem(QStringLiteral("%1  %2  %3")
                                      .arg(history_.size())
                                      .arg(QString::fromStdString(result_.value("kind", std::string())))
                                      .arg(QString::fromStdString(result_.value("designKey", std::string()))));
        ui_->historyList->setCurrentRow(static_cast<int>(history_.size()) - 1);
    }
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
    // The result's views are plotted on the Run page: it comes to the front (on the Design page a run showed
    // nothing of what it computed - Demonstrations R and T, REQ-AUTO-20261206-005).
    if (!views_.empty()) {
        ui_->tabs->setCurrentWidget(ui_->runTab);
        showView(0);
    }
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
            ui_->tabs->setCurrentWidget(ui_->runTab);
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
    for (const auto& c : v.curves) {
        // A view's styles as it describes them: a tolerance, a bound or a part alone is dashed (REQ-AUTO-20261206-009).
        const PlotWidget::CurveStyle style = c.style == "line"     ? PlotWidget::CurveStyle::Line
                                             : c.style == "dashed" ? PlotWidget::CurveStyle::Dashed
                                                                   : PlotWidget::CurveStyle::Points;
        ui_->plot->addCurve(toQ(c.x), toQ(c.y), QString::fromStdString(c.label), kColors[color++ % 8], style);
    }
    ui_->plot->setMarkers(toQ(v.markers));
    ui_->noteLabel->setText(QString::fromStdString(v.note));
}

QStringList PhysicalComputingPanel::stageChoices() const
{
    QStringList out;
    for (int i = 0; i < ui_->stageCombo->count(); ++i)
        out << ui_->stageCombo->itemText(i);
    return out;
}

QStringList PhysicalComputingPanel::stageViews(const QString& stage) const
{
    QStringList out;
    for (const json& s : pipeline_)
        if (QString::fromStdString(s.value("stage", std::string())) == stage)
            for (const json& v : s.value("views", json::array()))
                out << QString::fromStdString(v.get<std::string>());
    return out;
}

bool PhysicalComputingPanel::selectStage(const QString& stage)
{
    const QStringList views = stageViews(stage);
    if (views.isEmpty())
        return false;
    {
        const QSignalBlocker block(ui_->stageCombo);
        ui_->stageCombo->setCurrentText(stage);
    }
    selectView(views.front());
    return true;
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
    // The time of the frame in the viewport, on a time view of a full-wave run (its axis is in ms): a
    // cavity's pressure, or a piston's displacement (REQ-CHAT-20261130-008).
    const int index = ui_->viewCombo->currentIndex();
    if (index < 0 || index >= static_cast<int>(views_.size()))
        return;
    const std::string& id = views_[static_cast<size_t>(index)].id;
    if (id.rfind("cavity-", 0) != 0 && id.rfind("piston-", 0) != 0)
        return;
    ui_->plot->setMarkers(QVector<double>{1e3 * t});
}

const PlotWidget& PhysicalComputingPanel::plot() const { return *ui_->plot; }
QString PhysicalComputingPanel::statusText() const { return ui_->statusLabel->text(); }
QString PhysicalComputingPanel::noteText() const { return ui_->noteLabel->text(); }
QString PhysicalComputingPanel::provenance() const { return ui_->provenanceText->toPlainText(); }

// --- the modules (REQ-CHAT-20261128-170, RES-PHC-072) ----------------------------------------------

QStringList PhysicalComputingPanel::moduleIds() const
{
    QStringList out;
    for (const auto& m : resonant::coupling::computingStudioModules())
        out << QString::fromStdString(m.id);
    return out;
}

bool PhysicalComputingPanel::selectModule(const QString& id)
{
    for (int i = 0; i < ui_->moduleList->count(); ++i)
        if (ui_->moduleList->item(i)->data(Qt::UserRole).toString() == id) {
            ui_->moduleList->setCurrentRow(i);
            ui_->tabs->setCurrentWidget(ui_->moduleTab);
            refreshModule();
            return true;
        }
    return false;
}

QString PhysicalComputingPanel::currentModule() const
{
    const QListWidgetItem* item = ui_->moduleList->currentItem();
    return item ? item->data(Qt::UserRole).toString() : QString();
}

void PhysicalComputingPanel::refreshModule()
{
    const resonant::coupling::StudioModule* m = resonant::coupling::computingStudioModule(currentModule().toStdString());
    if (!m)
        return;
    ui_->moduleTitle->setText(QStringLiteral("<b>%1</b>").arg(moduleLabel(*m)));
    ui_->modulePurpose->setText(QString::fromStdString(m->purpose));
    const json design = currentDesign();
    const json table = resonant::coupling::computingModuleTable(design.is_discarded() ? json::object() : design, m->id);
    ui_->moduleTable->clear();
    ui_->moduleTable->setColumnCount(static_cast<int>(table["columns"].size()));
    QStringList headers;
    for (const json& c : table["columns"])
        headers << QString::fromStdString(c.get<std::string>());
    ui_->moduleTable->setHorizontalHeaderLabels(headers);
    ui_->moduleTable->setRowCount(static_cast<int>(table["rows"].size()));
    int r = 0;
    for (const json& row : table["rows"]) {
        int c = 0;
        for (const json& cell : row)
            ui_->moduleTable->setItem(r, c++, new QTableWidgetItem(QString::fromStdString(cell.is_string() ? cell.get<std::string>() : cell.dump())));
        ++r;
    }
    const bool editable = !m->sections.empty();
    ui_->sectionText->setEnabled(editable);
    ui_->applySectionButton->setEnabled(editable);
    ui_->sectionText->setPlainText(editable && !design.is_discarded() ? QString::fromStdString(resonant::coupling::computingModuleSections(design, m->id).dump(2))
                                                                      : QString());
    {
        const QSignalBlocker block(ui_->moduleKindCombo);
        ui_->moduleKindCombo->clear();
        for (const auto& k : m->requests)
            ui_->moduleKindCombo->addItem(QString::fromStdString(k));
    }
    ui_->moduleKindCombo->setEnabled(!m->requests.empty());
    ui_->moduleRunButton->setEnabled(!m->requests.empty());
    ui_->editorCombo->clear();
    for (const auto& e : m->editors)
        ui_->editorCombo->addItem(QString::fromStdString(editorTitles().count(e) ? editorTitles().at(e) : e), QString::fromStdString(e));
    ui_->editorCombo->setEnabled(!m->editors.empty());
    ui_->openEditorButton->setEnabled(!m->editors.empty());
    {
        const QSignalBlocker block(ui_->actionCombo);
        ui_->actionCombo->clear();
        for (const auto& a : m->actions)
            ui_->actionCombo->addItem(QString::fromStdString(a));
    }
    ui_->actionCombo->setEnabled(!m->actions.empty());
    ui_->actionButton->setEnabled(!m->actions.empty());
    ui_->actionText->setEnabled(!m->actions.empty());
    fillActionTemplate(ui_->actionCombo->currentText());
}

int PhysicalComputingPanel::moduleRowCount() const { return ui_->moduleTable->rowCount(); }

QStringList PhysicalComputingPanel::moduleColumns() const
{
    QStringList out;
    for (int c = 0; c < ui_->moduleTable->columnCount(); ++c)
        out << ui_->moduleTable->horizontalHeaderItem(c)->text();
    return out;
}

QString PhysicalComputingPanel::moduleCell(int row, int column) const
{
    const QTableWidgetItem* item = ui_->moduleTable->item(row, column);
    return item ? item->text() : QString();
}

QString PhysicalComputingPanel::sectionText() const { return ui_->sectionText->toPlainText(); }
void PhysicalComputingPanel::setSectionText(const QString& text) { ui_->sectionText->setPlainText(text); }

bool PhysicalComputingPanel::applySection()
{
    const json design = currentDesign();
    const json sections = json::parse(sectionText().toStdString(), nullptr, false);
    if (design.is_discarded() || sections.is_discarded()) {
        ui_->statusLabel->setText(tr("The design and the module's sections must be JSON"));
        return false;
    }
    auto merged = resonant::coupling::withComputingModuleSections(design, currentModule().toStdString(), sections);
    if (!merged) {
        ui_->statusLabel->setText(QString::fromStdString(merged.message()));
        return false;
    }
    ui_->designText->setPlainText(QString::fromStdString(merged.value().dump(2)));
    refreshModule();
    return validateDesign();
}

QStringList PhysicalComputingPanel::moduleKinds() const
{
    QStringList out;
    for (int i = 0; i < ui_->moduleKindCombo->count(); ++i)
        out << ui_->moduleKindCombo->itemText(i);
    return out;
}

bool PhysicalComputingPanel::prepareRequest(const QString& kind)
{
    if (!kindChoices().contains(kind)) {
        ui_->statusLabel->setText(tr("There is no request kind '%1'").arg(kind));
        return false;
    }
    {
        const QSignalBlocker block(ui_->kindCombo);
        ui_->kindCombo->setCurrentText(kind);
    }
    fillRequestTemplate(kind);
    ui_->tabs->setCurrentWidget(ui_->runTab);
    ui_->statusLabel->setText(tr("A %1 request for this design: check its fields, then Run").arg(kind));
    return true;
}

QStringList PhysicalComputingPanel::editorChoices() const
{
    QStringList out;
    for (int i = 0; i < ui_->editorCombo->count(); ++i)
        out << ui_->editorCombo->itemData(i).toString();
    return out;
}

bool PhysicalComputingPanel::openEditor(const QString& id)
{
    if (!editorChoices().contains(id))
        return false;
    emit editorRequested(id);
    ui_->statusLabel->setText(tr("Opened the %1 editor").arg(QString::fromStdString(editorTitles().count(id.toStdString()) ? editorTitles().at(id.toStdString()) : id.toStdString())));
    return true;
}

QStringList PhysicalComputingPanel::actionChoices() const
{
    QStringList out;
    for (int i = 0; i < ui_->actionCombo->count(); ++i)
        out << ui_->actionCombo->itemText(i);
    return out;
}

bool PhysicalComputingPanel::selectAction(const QString& id)
{
    if (!actionChoices().contains(id))
        return false;
    ui_->actionCombo->setCurrentText(id);
    fillActionTemplate(id);
    return true;
}

QString PhysicalComputingPanel::actionText() const { return ui_->actionText->toPlainText(); }
void PhysicalComputingPanel::setActionText(const QString& text) { ui_->actionText->setPlainText(text); }

void PhysicalComputingPanel::fillActionTemplate(const QString& action)
{
    const json design = currentDesign();
    const std::string a = action.toStdString();
    json t = json::object();
    const std::string designId = design.is_object() ? str(design, "id") : std::string();
    std::string configuration, excitation, readout, device;
    if (design.is_object()) {
        const auto configurations = idsOf(design, "configurations"), devices = idsOf(design, "devices");
        device = devices.empty() ? std::string() : devices.front();
        configuration = configurations.empty() ? std::string() : configurations.front();
        for (const json& c : design.value("configurations", json::array()))
            if (str(c, "id") == configuration)
                device = str(c, "device");
        for (const json& e : design.value("excitations", json::array()))
            if (excitation.empty() && str(e, "device") == device)
                excitation = str(e, "id");
        for (const json& r : design.value("readouts", json::array()))
            if (readout.empty() && str(r, "device") == device)
                readout = str(r, "id");
    }
    if (a == "import")
        t = {{"file", ""}, {"design", ""}, {"devices", json::array()}};
    else if (a == "import-configuration") {
        std::string structure, saved;
        if (controller_)
            for (const json& s : controller_->structures())
                if (structure.empty()) {
                    structure = str(s, "id");
                    for (const json& c : s.value("configurations", json::array()))
                        if (saved.empty())
                            saved = str(c, "id");
                }
        t = {{"structure", structure}, {"configuration", saved}, {"device", device}, {"id", "from-" + (structure.empty() ? std::string("structure") : structure)}};
    } else if (a == "experiment")
        t = {{"designId", designId}, {"configuration", configuration}, {"excitation", excitation}, {"readout", readout}};
    else if (a == "acquire")
        t = {{"designId", designId}, {"configuration", configuration}, {"excitation", excitation}, {"readout", readout},
             {"study", "st-" + designId + "-" + configuration}, {"role", "raw"}, {"fileName", designId + "-" + configuration + "-synthetic.csv"}};
    else if (a == "workflow")
        t = {{"study", "st-" + designId + "-" + configuration}};
    else if (a == "export")
        t = {{"format", "json"}};
    ui_->actionText->setPlainText(a.empty() ? QString() : QString::fromStdString(t.dump(2)));
}

bool PhysicalComputingPanel::runAction()
{
    actionResult_ = json::object();
    if (!controller_)
        return false;
    const std::string a = ui_->actionCombo->currentText().toStdString();
    const json spec = json::parse(actionText().toStdString(), nullptr, false);
    if (spec.is_discarded() || !spec.is_object()) {
        ui_->statusLabel->setText(tr("The action's fields must be a JSON object"));
        return false;
    }
    auto fail = [this](const std::string& why) {
        ui_->statusLabel->setText(QString::fromStdString(why));
        return false;
    };
    const json design = currentDesign();
    if (a == "import") {
        // A network from a design file or a project file (its stored designs).
        QString path = QString::fromStdString(spec.value("file", std::string()));
        if (path.isEmpty())
            path = QFileDialog::getOpenFileName(this, tr("Import a physical network"), QString(), tr("Designs and projects (*.json *.resonant)"));
        if (path.isEmpty())
            return false;
        std::ifstream in(path.toStdString());
        const json doc = json::parse(in, nullptr, false);
        if (doc.is_discarded())
            return fail("the file is not JSON");
        auto designs = resonant::coupling::computingDesignsIn(doc);
        if (!designs)
            return fail(designs.message());
        json source = designs.value().front();
        for (const json& d : designs.value())
            if (str(d, "id") == spec.value("design", std::string()))
                source = d;
        auto imported = resonant::coupling::importComputingNetwork(design.is_discarded() ? json::object() : design, source,
                                                                    spec.value("devices", std::vector<std::string>()));
        if (!imported)
            return fail(imported.message());
        actionResult_ = imported.value();
        setDesignText(QString::fromStdString(imported.value()["design"].dump(2)));
        ui_->statusLabel->setText(tr("Imported %1 object(s) from %2").arg(imported.value()["added"].size()).arg(QString::fromStdString(str(source, "id"))));
        return true;
    }
    if (a == "import-configuration") {
        if (design.is_discarded())
            return fail("the design is not JSON");
        auto imported = controller_->importConfiguration(design, spec);
        if (!imported)
            return fail(imported.message());
        actionResult_ = imported.value();
        setDesignText(QString::fromStdString(imported.value()["design"].dump(2)));
        ui_->statusLabel->setText(tr("Added the configuration %1 from the programmable structure").arg(QString::fromStdString(spec.value("id", std::string()))));
        return true;
    }
    if (a == "experiment" || a == "acquire" || a == "workflow") {
        auto r = a == "experiment" ? controller_->createExperiment(spec)
                 : a == "acquire"  ? controller_->acquire(spec)
                                   : controller_->workflow(QString::fromStdString(spec.value("study", std::string())));
        if (!r)
            return fail(r.message());
        actionResult_ = r.value();
        ui_->resultText->setPlainText(QString::fromStdString(r.value().dump(2)));
        ui_->statusLabel->setText(a == "experiment" ? tr("Planned the laboratory study %1: nothing is measured yet")
                                                          .arg(QString::fromStdString(r.value()["study"].value("id", std::string())))
                                  : a == "acquire" ? tr("A synthetic acquisition (labelled synthetic) was imported into the laboratory")
                                                   : tr("The experimental workflow of %1").arg(QString::fromStdString(spec.value("study", std::string()))));
        return true;
    }
    if (a == "export") {
        const QString text = exportResult(QString::fromStdString(spec.value("format", std::string("json"))));
        if (text.isEmpty())
            return false;
        actionResult_ = {{"format", spec.value("format", std::string("json"))}, {"bytes", text.toUtf8().size()}};
        ui_->resultText->setPlainText(text.left(4000));
        return true;
    }
    return fail("the module has no action '" + a + "'");
}

int PhysicalComputingPanel::historyCount() const { return static_cast<int>(history_.size()); }

void PhysicalComputingPanel::selectHistory(int index) { ui_->historyList->setCurrentRow(index); }

void PhysicalComputingPanel::showProvenance(int index)
{
    if (index < 0 || index >= static_cast<int>(history_.size()))
        return;
    ui_->provenanceText->setPlainText(QString::fromStdString(history_[static_cast<size_t>(index)]["provenance"].dump(2)));
}

QString PhysicalComputingPanel::exportResult(const QString& format)
{
    const int index = ui_->historyList->currentRow();
    if (!controller_ || index < 0 || index >= static_cast<int>(history_.size())) {
        ui_->statusLabel->setText(tr("Run a request first: there is no result to export"));
        return {};
    }
    const json& run = history_[static_cast<size_t>(index)];
    auto text = controller_->exportResult(run["result"], format, run["design"]);
    if (!text) {
        ui_->statusLabel->setText(QString::fromStdString(text.message()));
        return {};
    }
    return text.value();
}
