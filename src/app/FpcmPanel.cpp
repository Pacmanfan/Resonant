#include "FpcmPanel.h"

#include "FpcmController.h"
#include "JsonTree.h"
#include "PlotWidget.h"
#include "ui_FpcmPanel.h"

#include "coupling/FpcmLens.h"
#include "visualization/DatasetJson.h"

#include <QPushButton>
#include <QTableWidgetItem>
#include <QTimer>
#include <QTreeWidget>

#include <algorithm>
#include <cmath>

using nlohmann::json;
using resonant::Result;
namespace vis = resonant::visualization;

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }
std::string s(const QString& t) { return t.toStdString(); }
QString number(double v, int precision = 4) { return std::isfinite(v) ? QString::number(v, 'g', precision) : QStringLiteral("-"); }

void fill(QComboBox* combo, const QStringList& items)
{
    const QString current = combo->currentText();
    combo->blockSignals(true);
    combo->clear();
    combo->addItems(items);
    if (const int i = combo->findText(current); i >= 0)
        combo->setCurrentIndex(i);
    combo->blockSignals(false);
}

Result<json> parsed(const QString& text)
{
    try {
        return json::parse(s(text));
    } catch (const std::exception& e) {
        return Result<json>::failure(std::string("not JSON: ") + e.what());
    }
}

}  // namespace

FpcmPanel::FpcmPanel(QWidget* parent) : QWidget(parent), ui_(std::make_unique<Ui::FpcmPanel>())
{
    ui_->setupUi(this);
    poll_ = new QTimer(this);
    poll_->setInterval(100);
    connect(poll_, &QTimer::timeout, this, &FpcmPanel::pollJob);
    ui_->senseCombo->addItems({"maximize", "minimize"});
    ui_->algorithmCombo->addItems({"random", "sweep", "latin-hypercube", "differential-evolution"});
    ui_->objectiveCombo->addItems({"target.upper.energy", "target.lower.energy", "target.upper.suppression", "target.lower.share", "total.energy",
                                   "switchedCells"});
    connect(ui_->regionCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (!filling_)
            showRegion();
    });
    connect(ui_->materialCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (!filling_)
            showMaterial();
    });
    connect(ui_->familyCombo, &QComboBox::currentIndexChanged, this, &FpcmPanel::showMechanisms);
    connect(ui_->respondButton, &QPushButton::clicked, this, &FpcmPanel::respond);
    connect(ui_->propertiesButton, &QPushButton::clicked, this, &FpcmPanel::properties);
    connect(ui_->saveStateButton, &QPushButton::clicked, this, &FpcmPanel::saveState);
    connect(ui_->removeStateButton, &QPushButton::clicked, this, &FpcmPanel::removeState);
    connect(ui_->addElectrodeButton, &QPushButton::clicked, this, &FpcmPanel::addElectrode);
    connect(ui_->removeElectrodeButton, &QPushButton::clicked, this, &FpcmPanel::removeElectrode);
    connect(ui_->segmentButton, &QPushButton::clicked, this, &FpcmPanel::segment);
    connect(ui_->fieldButton, &QPushButton::clicked, this, &FpcmPanel::solveField);
    connect(ui_->sceneButton, &QPushButton::clicked, this, &FpcmPanel::computeScene);
    connect(ui_->viewportButton, &QPushButton::clicked, this, &FpcmPanel::showInViewport);
    connect(ui_->plotButton, &QPushButton::clicked, this, &FpcmPanel::plotSeries);
    connect(ui_->simulateButton, &QPushButton::clicked, this, &FpcmPanel::simulate);
    connect(ui_->compareButton, &QPushButton::clicked, this, &FpcmPanel::compare);
    connect(ui_->sweepButton, &QPushButton::clicked, this, &FpcmPanel::sweep);
    connect(ui_->cancelButton, &QPushButton::clicked, this, &FpcmPanel::cancelJob);
    connect(ui_->lensButton, &QPushButton::clicked, this, &FpcmPanel::lensStudy);
    connect(ui_->designButton, &QPushButton::clicked, this, &FpcmPanel::design);
    connect(ui_->promoteButton, &QPushButton::clicked, this, &FpcmPanel::promote);
    connect(ui_->sensitivityButton, &QPushButton::clicked, this, &FpcmPanel::sensitivity);
    connect(ui_->betweenButton, &QPushButton::clicked, this, &FpcmPanel::between);
    connect(ui_->stepButton, &QPushButton::clicked, this, &FpcmPanel::step);
    connect(ui_->cycleButton, &QPushButton::clicked, this, &FpcmPanel::cycle);
    connect(ui_->validateButton, &QPushButton::clicked, this, &FpcmPanel::validate);
    connect(ui_->uncertaintyButton, &QPushButton::clicked, this, &FpcmPanel::uncertainty);
}

FpcmPanel::~FpcmPanel() = default;

void FpcmPanel::setController(FpcmController* controller)
{
    controller_ = controller;
    connect(controller_, &FpcmController::modelChanged, this, &FpcmPanel::refresh);
    catalog_ = controller_->catalog();
    QStringList families;
    for (const auto& f : catalog_.value("families", json::array()))
        families << q(f.get<std::string>());
    fill(ui_->familyCombo, families);
    refresh();
}

// --- the workspace ------------------------------------------------------------------------------------

void FpcmPanel::refresh()
{
    if (!controller_)
        return;
    workspace_ = controller_->workspace();
    filling_ = true;
    QStringList regions, materials;
    for (const auto& r : workspace_.value("regions", json::array()))
        regions << q(r.value("id", std::string()));
    for (const auto& m : workspace_.value("materials", json::array()))
        materials << q(m.value("id", std::string()));
    fill(ui_->regionCombo, regions);
    fill(ui_->materialCombo, materials);
    QStringList states;
    ui_->statesList->clear();
    for (const auto& h : workspace_.value("history", json::array())) {
        const QString id = q(h.value("id", std::string()));
        states << id;
        ui_->statesList->addItem(QStringLiteral("%1 (%2, region %3)").arg(id, q(h.value("kind", std::string())), q(h.value("region", std::string()))));
    }
    fill(ui_->fromStateCombo, states);
    fill(ui_->toStateCombo, states);
    filling_ = false;
    showRegion();
    showMaterial();
    showMechanisms();
}

json FpcmPanel::region() const
{
    for (const auto& r : workspace_.value("regions", json::array()))
        if (q(r.value("id", std::string())) == ui_->regionCombo->currentText())
            return r;
    return json::object();
}

void FpcmPanel::showRegion()
{
    const json r = region();
    const json electrodes = r.value("electrodes", json::array());
    ui_->electrodesTable->setRowCount(static_cast<int>(electrodes.size()));
    int row = 0;
    for (const auto& e : electrodes) {
        const QStringList cells{q(e.value("id", std::string())), q(e.value("face", std::string())), number(e.value("x0", 0.0)), number(e.value("y0", 0.0)),
                                number(e.value("x1", 0.0)), number(e.value("y1", 0.0)), q(e.value("channel", std::string()))};
        for (int c = 0; c < cells.size(); ++c)
            ui_->electrodesTable->setItem(row, c, new QTableWidgetItem(cells[c]));
        ++row;
    }
    // The channels this region's electrodes drive, with the voltage the panel applies (editable).
    QStringList driven;
    for (const auto& e : electrodes)
        if (e.value("channel", std::string()) != "ground" && !driven.contains(q(e.value("channel", std::string()))))
            driven << q(e.value("channel", std::string()));
    std::map<QString, QString> kept;
    for (int i = 0; i < ui_->channelsTable->rowCount(); ++i)
        if (ui_->channelsTable->item(i, 0) && ui_->channelsTable->item(i, 4))
            kept[ui_->channelsTable->item(i, 0)->text()] = ui_->channelsTable->item(i, 4)->text();
    ui_->channelsTable->setRowCount(static_cast<int>(driven.size()));
    row = 0;
    for (const QString& id : driven) {
        json ch = json::object();
        for (const auto& c : workspace_.value("channels", json::array()))
            if (q(c.value("id", std::string())) == id)
                ch = c;
        const QStringList cells{id, q(ch.value("input", std::string())), ch.value("minimum", json()).is_number() ? number(ch["minimum"].get<double>()) : QString("-"),
                                ch.value("maximum", json()).is_number() ? number(ch["maximum"].get<double>()) : QString("-"), kept.count(id) ? kept[id] : QString("0")};
        for (int c = 0; c < cells.size(); ++c) {
            auto* item = new QTableWidgetItem(cells[c]);
            if (c != 4)
                item->setFlags(item->flags() & ~Qt::ItemIsEditable);
            ui_->channelsTable->setItem(row, c, item);
        }
        ++row;
    }
    if (ui_->configurationText->toPlainText().trimmed().isEmpty() && !r.empty())
        ui_->configurationText->setPlainText(q(json{{"region", r.value("id", std::string())}, {"frequency", 5000.0}, {"base", {{"shunt", "short"}}},
                                                     {"areas", json::array({{{"x0", 0.0}, {"y0", 0.0}, {"x1", r.value("length", 0.0) / 2},
                                                                              {"y1", r.value("width", 0.0)}, {"command", {{"shunt", "open"}}}}})}}
                                                   .dump(1)));
}

void FpcmPanel::showMechanisms()
{
    ui_->mechanismsTree->clear();
    for (const auto& m : catalog_.value("mechanisms", json::array())) {
        if (q(m.value("family", std::string())) != ui_->familyCombo->currentText())
            continue;
        QStringList changes;
        for (const auto& c : m.value("changes", json::array()))
            changes << q(c.value("property", std::string()) + " (" + c.value("kind", std::string()) + ")");
        auto* item = new QTreeWidgetItem(ui_->mechanismsTree, {q(m.value("id", std::string())), q(m.value("status", std::string())), changes.join(", ")});
        for (const auto& miss : m.value("missing", json::array()))
            new QTreeWidgetItem(item, {tr("missing"), q(miss.get<std::string>())});
    }
}

void FpcmPanel::showMaterial()
{
    if (!controller_ || ui_->materialCombo->currentText().isEmpty())
        return;
    auto r = evaluate({{"operation", "mechanism"}, {"material", s(ui_->materialCombo->currentText())}});
    if (r)
        fillJsonTree(ui_->materialTree, r.value()["result"]);
}

Result<json> FpcmPanel::evaluate(json request)
{
    if (!controller_)
        return Result<json>::failure("no controller");
    auto r = controller_->evaluate(request);
    if (!r)
        status(tr("Refused: %1").arg(q(r.message())));
    else
        last_ = r.value()["result"];
    return r;
}

bool FpcmPanel::edit(const json& request, const QString& done)
{
    if (!controller_)
        return false;
    auto m = controller_->edit(request);
    if (!m) {
        status(tr("Refused: %1").arg(q(m.message())));
        return false;
    }
    status(done);
    return true;
}

json FpcmPanel::configuration() const
{
    auto c = parsed(ui_->configurationText->toPlainText());
    return c ? c.value() : json::object();
}

json FpcmPanel::wave() const
{
    auto w = parsed(ui_->waveText->toPlainText());
    return w ? w.value() : json::object();
}

std::map<std::string, double> FpcmPanel::voltages() const
{
    std::map<std::string, double> v;
    for (int i = 0; i < ui_->channelsTable->rowCount(); ++i)
        if (ui_->channelsTable->item(i, 0) && ui_->channelsTable->item(i, 4))
            v[s(ui_->channelsTable->item(i, 0)->text())] = ui_->channelsTable->item(i, 4)->text().toDouble();
    return v;
}

// --- A: a cell's response; B: states and properties; C: electrodes -------------------------------------

void FpcmPanel::respond()
{
    auto controls = parsed(ui_->respondControlsEdit->text());
    if (!controls) {
        status(q(controls.message()));
        return;
    }
    json request{{"operation", "respond"}, {"material", s(ui_->materialCombo->currentText())}, {"thickness", ui_->respondThicknessSpin->value() / 1000.0}};
    if (controls.value().contains("shunt")) {
        request["shunt"] = controls.value()["shunt"];
        request["frequency"] = controls.value().value("frequency", 5000.0);
        request["area"] = controls.value().value("area", 1e-4);
    } else {
        request["controls"] = controls.value();
    }
    auto r = evaluate(request);
    if (!r)
        return;
    QStringList lines;
    for (const auto& p : r.value()["result"].value("properties", json::array()))
        lines << q(p.value("property", std::string()) + " (" + p.value("kind", std::string()) + ", " + p.value("unit", std::string()) + "): " + p.value("values", json::array()).dump());
    const json envelope = r.value()["result"].value("envelope", json::object());
    for (const auto& [k, v] : envelope.items())
        lines << tr("%1 is %2").arg(q(k), q(v.get<std::string>()));
    for (const auto& w : r.value()["result"].value("warnings", json::array()))
        lines << tr("warning: %1").arg(q(w.get<std::string>()));
    ui_->responseText->setPlainText(lines.join('\n'));
    status(tr("Cell evaluated (%1)").arg(q(r.value()["result"].value("fidelity", std::string()))));
}

void FpcmPanel::properties()
{
    auto r = evaluate({{"operation", "properties"}, {"configuration", configuration()}});
    if (!r)
        return;
    const json maps = r.value()["result"]["maps"];
    ui_->mapsTable->setRowCount(static_cast<int>(maps.size()));
    int row = 0;
    static const QStringList order{"within the validated operating range", "within a documented but unvalidated range", "outside the known operating limits",
                                   "physically unsupported"};
    for (const auto& m : maps) {
        const json values = m.value("values", json::array());
        double lo = INFINITY, hi = -INFINITY;
        for (const auto& v : values) {
            lo = std::min(lo, v.get<double>());
            hi = std::max(hi, v.get<double>());
        }
        int worst = -1;
        for (const auto& e : m.value("envelope", json::array()))
            worst = std::max(worst, static_cast<int>(order.indexOf(q(e.get<std::string>()))));
        const QStringList cells{q(m.value("property", std::string())) + (m.value("component", 0) ? QStringLiteral("[%1]").arg(m.value("component", 0)) : QString()),
                                q(m.value("kind", std::string())), q(m.value("unit", std::string())), number(lo), number(hi),
                                worst >= 0 ? order[worst] : QStringLiteral("-")};
        for (int c = 0; c < cells.size(); ++c)
            ui_->mapsTable->setItem(row, c, new QTableWidgetItem(cells[c]));
        ++row;
    }
    status(tr("%1 property maps").arg(maps.size()));
}

void FpcmPanel::saveState()
{
    json request{{"operation", "saveState"}, {"id", s(ui_->stateIdEdit->text().trimmed())}, {"configuration", configuration()}};
    json v = json::object();
    for (const auto& [k, x] : voltages())
        v[k] = x;
    if (!v.empty())
        request["voltages"] = v;
    edit(request, tr("Saved the commanded state %1").arg(ui_->stateIdEdit->text().trimmed()));
}

void FpcmPanel::removeState()
{
    const auto* item = ui_->statesList->currentItem();
    if (!item)
        return;
    edit({{"operation", "removeState"}, {"id", s(item->text().section(' ', 0, 0))}}, tr("Removed %1").arg(item->text().section(' ', 0, 0)));
}

void FpcmPanel::addElectrode()
{
    auto e = parsed(ui_->electrodeEdit->text());
    if (!e) {
        status(q(e.message()));
        return;
    }
    edit({{"operation", "addElectrode"}, {"region", s(ui_->regionCombo->currentText())}, {"item", e.value()}}, tr("Electrode added"));
}

void FpcmPanel::removeElectrode()
{
    const int row = ui_->electrodesTable->currentRow();
    if (row < 0 || !ui_->electrodesTable->item(row, 0))
        return;
    const QString id = ui_->electrodesTable->item(row, 0)->text();
    edit({{"operation", "removeElectrode"}, {"region", s(ui_->regionCombo->currentText())}, {"id", s(id)}}, tr("Electrode %1 removed").arg(id));
}

void FpcmPanel::segment()
{
    const json r = region();
    std::string input;
    for (const auto& m : workspace_.value("materials", json::array()))
        if (m.value("id", std::string()) == r.value("material", std::string()))
            for (const auto& c : m.value("controls", json::array()))
                if (c.value("kind", std::string()) == "electric-potential")
                    input = c.value("id", std::string());
    if (input.empty()) {
        status(tr("The region's material has no electric-potential control: there is nothing for segmented electrodes to drive"));
        return;
    }
    edit({{"operation", "segmentElectrodes"}, {"region", r.value("id", std::string())}, {"input", input}}, tr("One electrode and channel per cell"));
}

// --- D, E: the field and the datasets --------------------------------------------------------------

void FpcmPanel::solveField()
{
    json v = json::object();
    for (const auto& [k, x] : voltages())
        v[k] = x;
    auto r = evaluate({{"operation", "field"}, {"region", s(ui_->regionCombo->currentText())}, {"voltages", v}});
    if (!r)
        return;
    showField(r.value()["result"]);
}

void FpcmPanel::showField(const json& f)
{
    QStringList envelope;
    const json channelEnvelope = f.value("channelEnvelope", json::object());
    for (const auto& [ch, cls] : channelEnvelope.items())
        envelope << q(ch) + ": " + q(cls.get<std::string>());
    ui_->fieldLabel->setText(tr("Largest field %1 V/m (%2); supplied %3 J, stored %4 J; %5")
                                 .arg(number(f["maxField"].value("value", 0.0)), q(f.value("fieldEnvelope", std::string("not stated"))),
                                      number(f["energy"].value("supplied", 0.0), 6), number(f["energy"].value("stored", 0.0), 6), envelope.join("; ")));
    status(tr("Field solved (%1)").arg(q(f.value("fidelity", std::string()))));
}

void FpcmPanel::computeScene()
{
    json request = wave();
    request["operation"] = "scene";
    request["region"] = s(ui_->regionCombo->currentText());
    request["values"] = true;
    json v = json::object();
    for (const auto& [k, x] : voltages())
        v[k] = x;
    if (!v.empty())
        request["voltages"] = v;
    const json c = configuration();
    if (!c.empty()) {
        request["configuration"] = c;
        if (c.contains("region") && c["region"] != request["region"])
            request.erase("voltages");
    }
    if (auto b = parsed(ui_->baselineText->toPlainText()); b && !b.value().empty())
        request["baseline"] = b.value();
    if (!request.contains("configuration") || !request["configuration"].contains("region") || !request.contains("plate"))
        request.erase("plate");
    auto r = evaluate(request);
    if (!r)
        return;
    scene_ = r.value()["result"];
    fillDatasets();
}

void FpcmPanel::fillDatasets()
{
    ui_->datasetsTree->clear();
    for (const auto& item : scene_.value("items", json::array())) {
        auto* row = new QTreeWidgetItem(ui_->datasetsTree, {q(item.value("domain", std::string())), q(item.value("title", std::string())),
                                                            q(item.value("unit", std::string())), q(item.value("presentation", std::string()))});
        row->setData(0, Qt::UserRole, q(item.value("id", std::string())));
    }
    status(tr("%1 datasets").arg(scene_.value("items", json::array()).size()));
}

void FpcmPanel::selectDataset(const QString& id)
{
    for (int i = 0; i < ui_->datasetsTree->topLevelItemCount(); ++i)
        if (ui_->datasetsTree->topLevelItem(i)->data(0, Qt::UserRole).toString() == id)
            ui_->datasetsTree->setCurrentItem(ui_->datasetsTree->topLevelItem(i));
}

void FpcmPanel::showInViewport()
{
    const auto* item = ui_->datasetsTree->currentItem();
    if (!item || scene_.empty()) {
        status(tr("Compute the datasets and choose one"));
        return;
    }
    auto r = controller_->showInViewport(scene_, item->data(0, Qt::UserRole).toString());
    status(r ? tr("%1 datasets in the viewport's registry; %2 shown as a layer").arg(r.value().size()).arg(item->text(1)) : tr("Not shown: %1").arg(q(r.message())));
}

void FpcmPanel::plotSeries()
{
    const auto* item = ui_->datasetsTree->currentItem();
    if (!item)
        return;
    for (const auto& x : scene_.value("items", json::array())) {
        if (q(x.value("id", std::string())) != item->data(0, Qt::UserRole).toString() || x.value("presentation", std::string()) != "plot")
            continue;
        auto d = vis::fieldDatasetFromJson(x["dataset"]);
        if (!d)
            return;
        QVector<double> t, v;
        for (std::size_t i = 0; i < d.value().tupleCount(); ++i) {
            t << d.value().geometry->axis.at(i);
            v << d.value().real(0, i);
        }
        ui_->seriesPlot->setCurve(t, v, q(x.value("title", std::string())), q(d.value().geometry->axis.quantity.name), q(x.value("unit", std::string())));
        status(tr("Plotted %1").arg(item->text(1)));
        return;
    }
    status(tr("%1 is not a series: show it in the viewport").arg(item->text(1)));
}

// --- Demo Studio ----------------------------------------------------------------------------------------

namespace {
const QStringList& sectionNames()
{
    static const QStringList names{QStringLiteral("mechanism"), QStringLiteral("states"),     QStringLiteral("electrodes"),  QStringLiteral("field"),
                                   QStringLiteral("simulation"), QStringLiteral("design"), QStringLiteral("transition"), QStringLiteral("validation")};
    return names;
}
}  // namespace

QStringList FpcmPanel::sectionChoices() const { return sectionNames(); }

bool FpcmPanel::showSection(const QString& name)
{
    const int i = sectionNames().indexOf(name);
    if (i < 0 || i >= ui_->sections->count())
        return false;
    ui_->sections->setCurrentIndex(i);
    return true;
}

bool FpcmPanel::runRequest(json request, QString* why)
{
    const auto failed = [&] {
        if (why)
            *why = statusText();
        return false;
    };
    if (!controller_) {
        status(tr("No controller"));
        return failed();
    }
    const std::string op = request.value("operation", std::string());
    const json edits = catalog_.value("edits", json::array());
    if (std::find(edits.begin(), edits.end(), json(op)) != edits.end())
        return edit(request, tr("%1: done as one undoable step").arg(q(op))) || failed();
    if (op == "scene" && !request.contains("values"))
        request["values"] = true;
    auto r = evaluate(request);
    if (!r)
        return failed();
    const json& result = r.value()["result"];
    if (op == "scene") {
        scene_ = result;
        fillDatasets();
    } else if (op == "lensStudy") {
        showLensStudy(tr("of this step"));
        return true;
    } else if (op == "field") {
        showField(result);
        return true;
    } else if (op == "validation") {
        fillJsonTree(ui_->validationTree, result);
    } else if (op == "mechanism") {
        fillJsonTree(ui_->materialTree, result);
    } else {
        fillJsonTree(ui_->simulationTree, result);
    }
    status(tr("%1 evaluated").arg(q(op)));
    return true;
}

bool FpcmPanel::showDataset(const QString& id, QString* why)
{
    selectDataset(id);
    const auto* item = ui_->datasetsTree->currentItem();
    if (!item || item->data(0, Qt::UserRole).toString() != id) {
        status(tr("No dataset %1 in the computed scene").arg(id));
        if (why)
            *why = statusText();
        return false;
    }
    showInViewport();
    if (!statusText().contains(QStringLiteral("shown as a layer"))) {
        if (why)
            *why = statusText();
        return false;
    }
    return true;
}

// --- F, G: the coupled chain, the comparison, a sweep as a job ---------------------------------------

void FpcmPanel::simulate()
{
    json request = wave();
    request["operation"] = "simulate";
    request["region"] = s(ui_->regionCombo->currentText());
    json v = json::object();
    for (const auto& [k, x] : voltages())
        if (x != 0.0)
            v[k] = x;
    if (!v.empty())
        request["voltages"] = v;
    request["configuration"] = configuration();
    auto r = evaluate(request);
    if (!r)
        return;
    fillJsonTree(ui_->simulationTree, r.value()["result"]);
    QStringList steps;
    for (const auto& st : r.value()["result"].value("chain", json::array()))
        steps << q(st.value("step", std::string()) + " (" + st.value("coupling", std::string()) + ")");
    ui_->simulationLabel->setText(steps.join(" -> "));
    status(tr("The coupled chain ran: %1 steps").arg(steps.size()));
}

void FpcmPanel::compare()
{
    auto b = parsed(ui_->baselineText->toPlainText());
    if (!b) {
        status(q(b.message()));
        return;
    }
    json request = wave();
    request["operation"] = "compare";
    request["configuration"] = configuration();
    request["baseline"] = b.value();
    auto r = evaluate(request);
    if (!r)
        return;
    fillJsonTree(ui_->simulationTree, r.value()["result"]["comparison"]);
    QStringList lines;
    for (const auto& t : r.value()["result"]["comparison"].value("targets", json::array()))
        lines << tr("%1: %2 of the baseline's energy").arg(q(t.value("id", std::string())), number(t.value("ratio", 0.0), 3));
    ui_->simulationLabel->setText(lines.join("; "));
    status(tr("Compared with the baseline on the same plate and frequency"));
}

void FpcmPanel::sweep()
{
    json frequencies = json::array();
    for (const QString& f : ui_->frequenciesEdit->text().split(',', Qt::SkipEmptyParts))
        frequencies.push_back(f.trimmed().toDouble());
    json request = wave();
    request["operation"] = "sweep";
    request["configuration"] = configuration();
    request["frequencies"] = frequencies;
    auto j = controller_->start(request);
    if (!j) {
        status(tr("Refused: %1").arg(q(j.message())));
        return;
    }
    job_ = j.value();
    poll_->start();
    status(tr("Sweep running as job %1").arg(job_));
}

void FpcmPanel::lensStudy()
{
    // EPEWL-1 on the selected region (RES-FPCM-036): the reference design, laid out around the region.
    json request{{"operation", "lensStudy"}, {"design", {{"region", s(ui_->regionCombo->currentText())}}}};
    auto j = controller_->start(request);
    if (!j) {
        status(tr("Refused: %1").arg(q(j.message())));
        return;
    }
    job_ = j.value();
    poll_->start();
    status(tr("Lens study running as job %1").arg(job_));
}

void FpcmPanel::showLensStudy(const QString& job)
{
    fillJsonTree(ui_->simulationTree, json{{"conclusions", last_.value("conclusions", json::array())},
                                           {"between", last_.value("between", json::object())},
                                           {"prestress", last_.value("prestress", json::object())},
                                           {"limitations", last_.value("limitations", json::array())}});
    const json conclusions = last_.value("conclusions", json::array());
    ui_->simulationLabel->setText(conclusions.size() > 3 ? q(conclusions[3].get<std::string>()) : QString());
    // The transverse cut through each configuration's focus, with the baseline's along the same line.
    const json cases = last_.value("cases", json::array());
    bool first = true;
    const QList<QColor> colours{Qt::darkRed, Qt::darkGreen, Qt::darkMagenta};
    for (size_t k = 0; k < cases.size(); ++k) {
        const json cut = cases[k]["focus"].value("transverse", json::object());
        QVector<double> x, y, b;
        for (const auto& v : cut.value("y", json::array()))
            x << 1e3 * v.get<double>();
        for (const auto& v : cut.value("configured", json::array()))
            y << v.get<double>();
        for (const auto& v : cut.value("baseline", json::array()))
            b << v.get<double>();
        const QString id = q(cases[k]["profile"].value("id", std::string()));
        if (first) {
            ui_->sweepPlot->setCurve(x, b, tr("Energy density across the focus (baseline: every patch short)"), tr("y on the plate (mm)"),
                                     tr("energy density (J/m^2)"));
            first = false;
        }
        ui_->sweepPlot->addCurve(x, y, id, colours[int(k % colours.size())]);
    }
    status(tr("Lens study finished (job %1): %2 configurations").arg(job).arg(cases.size()));
}

void FpcmPanel::pollJob()
{
    if (job_.isEmpty()) {
        poll_->stop();
        return;
    }
    const json j = controller_->job(job_);
    const std::string state = j.value("state", std::string());
    ui_->simulationLabel->setText(tr("Job %1: %2 (%3 %)").arg(job_, q(state)).arg(number(100.0 * j.value("progress", 0.0), 3)));
    if (state == "running" || state == "queued" || state == "created" || state == "cancelling")
        return;
    poll_->stop();
    const QString finished = job_;
    job_.clear();
    if (state != "completed" || j.value("resultIds", json::array()).empty()) {
        status(tr("Job %1 %2%3").arg(finished, q(state), j.contains("error") ? ": " + q(j["error"].get<std::string>()) : QString()));
        return;
    }
    auto r = controller_->result(q(j["resultIds"].back().get<std::string>()));
    if (!r) {
        status(q(r.message()));
        return;
    }
    last_ = r.value()["result"];
    if (last_.value("format", std::string()) == resonant::coupling::kFpcmLensStudyFormat) {
        showLensStudy(finished);
        return;
    }
    const json fs = last_.value("frequencies", json::array());
    const json targetEnergy = last_.value("targetEnergy", json::object());
    bool first = true;
    for (const auto& [target, energies] : targetEnergy.items()) {
        QVector<double> x, y;
        for (size_t i = 0; i < fs.size() && i < energies.size(); ++i) {
            x << fs[i].get<double>();
            y << energies[i].get<double>();
        }
        if (first)
            ui_->sweepPlot->setCurve(x, y, tr("Target energy over frequency (%1)").arg(q(target)), tr("frequency (Hz)"), tr("energy (J)"));
        else
            ui_->sweepPlot->addCurve(x, y, q(target), Qt::darkRed);
        first = false;
    }
    status(tr("Sweep finished (job %1)").arg(finished));
}

void FpcmPanel::cancelJob()
{
    if (job_.isEmpty())
        return;
    auto c = controller_->cancel(job_);
    status(c ? tr("Cancelling job %1").arg(job_) : q(c.message()));
}

bool FpcmPanel::jobRunning() const { return !job_.isEmpty(); }

// --- H: inverse design ---------------------------------------------------------------------------------

void FpcmPanel::design()
{
    json request = wave();
    request["operation"] = "inverseDesign";
    request["region"] = s(ui_->regionCombo->currentText());
    request["objective"] = s(ui_->objectiveCombo->currentText());
    request["sense"] = s(ui_->senseCombo->currentText());
    request["algorithm"] = s(ui_->algorithmCombo->currentText());
    request["budget"] = ui_->budgetSpin->value();
    request["choices"] = json::array({"short", "open", "resistance"});
    auto r = evaluate(request);
    if (!r)
        return;
    design_ = r.value()["result"];
    fillJsonTree(ui_->designTree, design_);
    ui_->designLabel->setText(tr("Best %1 = %2 after %3 evaluations (%4)")
                                  .arg(q(design_.value("objective", std::string())), design_["best"].is_number() ? number(design_["best"].get<double>()) : QString("-"))
                                  .arg(design_.value("evaluations", 0))
                                  .arg(q(design_.value("algorithm", std::string()))));
    status(tr("Inverse design: a prediction of the model, not a validated device"));
}

void FpcmPanel::promote()
{
    if (design_.empty()) {
        status(tr("Optimize first"));
        return;
    }
    // The bindings fpcm/cell/<ix>,<iy> -> the choice's index among short, open, resistance.
    const json r = region();
    const int nx = r.value("cellsX", 1), ny = r.value("cellsY", 1);
    json cells = json::array();
    const json bindings = design_.value("bindings", json::object());
    for (int iy = 0; iy < ny; ++iy)
        for (int ix = 0; ix < nx; ++ix) {
            const std::string key = std::to_string(ix) + "," + std::to_string(iy);
            int choice = 0;
            for (const auto& [k, v] : bindings.items())
                if (k == key || k == "fpcm/cell/" + key)
                    choice = static_cast<int>(std::lround(v.get<double>()));
            cells.push_back({{"shunt", choice == 1 ? "open" : choice == 2 ? "resistance" : "short"}});
        }
    json config{{"region", r.value("id", std::string())}, {"frequency", wave().value("frequency", 0.0)}, {"cells", cells}, {"source", "inverse design"}};
    edit({{"operation", "saveState"}, {"id", s(ui_->promoteIdEdit->text().trimmed())}, {"configuration", config}, {"modelConfiguration", "fpcm.plate-wave"}},
         tr("The best design saved as the commanded state %1").arg(ui_->promoteIdEdit->text().trimmed()));
}

void FpcmPanel::sensitivity()
{
    json request = wave();
    request["operation"] = "sensitivity";
    request["configuration"] = configuration();
    const json targets = request.value("targets", json::array());
    if (targets.empty()) {
        status(tr("The wave settings name no target"));
        return;
    }
    request["target"] = targets.front();
    auto r = evaluate(request);
    if (r)
        fillJsonTree(ui_->designTree, r.value()["result"]);
}

// --- I: transitions; J: validation ----------------------------------------------------------------

void FpcmPanel::between()
{
    auto r = evaluate({{"operation", "transition"}, {"region", s(ui_->regionCombo->currentText())}, {"fromState", s(ui_->fromStateCombo->currentText())},
                       {"toState", s(ui_->toStateCombo->currentText())}, {"duration", ui_->durationSpin->value()}, {"frequency", wave().value("frequency", 0.0)}});
    if (!r)
        return;
    const json& t = r.value()["result"];
    ui_->transitionLabel->setText(tr("%1 change: settles in %2 s; supplied %3 J, dissipated %4 J%5")
                                      .arg(q(t.value("kind", std::string())), number(t.value("settlingTime", 0.0)), number(t.value("supplied", 0.0)),
                                           number(t.value("dissipated", 0.0)),
                                           t.contains("changedCells") ? tr("; %1 cells switched").arg(t.value("changedCells", 0)) : QString()));
    status(tr("Transition evaluated"));
}

void FpcmPanel::step()
{
    auto r = evaluate({{"operation", "transition"}, {"material", s(ui_->materialCombo->currentText())}, {"drive", {{"capacitance", ui_->capacitanceSpin->value() * 1e-9}}},
                       {"from", ui_->stepFromSpin->value()}, {"to", ui_->stepToSpin->value()}, {"duration", ui_->durationSpin->value()}});
    if (!r)
        return;
    QVector<double> t, commanded, actual;
    const json series = r.value()["result"].value("series", json::object());
    const json times = series.value("time", json::array()), c = series.value("commanded", json::array()), a = series.value("actual", json::array());
    for (size_t i = 0; i < times.size() && i < c.size() && i < a.size(); ++i) {
        t << times[i].get<double>();
        commanded << c[i].get<double>();
        actual << a[i].get<double>();
    }
    ui_->transitionPlot->setCurve(t, commanded, tr("A channel's step"), tr("time (s)"), tr("voltage (V)"));
    ui_->transitionPlot->addCurve(t, actual, tr("actual"), Qt::darkRed);
    const json result = r.value()["result"];
    ui_->transitionLabel->setText(tr("Settles in %1 s (%2); supplied %3 J, dissipated %4 J")
                                      .arg(number(result["settlingTime"].value("value", 0.0)), q(result.value("law", std::string())),
                                           number(result["energy"].value("supplied", 0.0)), number(result["energy"].value("dissipated", 0.0))));
    status(tr("Step simulated"));
}

void FpcmPanel::cycle()
{
    auto r = evaluate({{"operation", "cycle"}, {"material", s(ui_->materialCombo->currentText())}, {"drive", {{"capacitance", ui_->capacitanceSpin->value() * 1e-9}}},
                       {"amplitude", ui_->stepToSpin->value()}, {"frequency", ui_->cycleFrequencySpin->value()}});
    if (!r)
        return;
    const json& c = r.value()["result"];
    QStringList envelope;
    const json classes = c.value("envelope", json::object());
    for (const auto& [k, v] : classes.items())
        envelope << q(k) + ": " + q(v.get<std::string>());
    ui_->transitionLabel->setText(tr("C V^2 = %1 J per cycle, %2 W at %3 Hz; %4")
                                      .arg(number(c["perCycle"].value("value", 0.0)), number(c["averagePower"].value("value", 0.0)),
                                           number(ui_->cycleFrequencySpin->value()), envelope.join("; ")));
    status(tr("Cost of cycling"));
}

void FpcmPanel::validate()
{
    auto r = evaluate({{"operation", "validation"}, {"material", s(ui_->materialCombo->currentText())}});
    if (r)
        fillJsonTree(ui_->validationTree, r.value()["result"]);
}

void FpcmPanel::uncertainty()
{
    auto controls = parsed(ui_->respondControlsEdit->text().isEmpty() ? QStringLiteral("{}") : ui_->respondControlsEdit->text());
    json input{{"thickness", ui_->respondThicknessSpin->value() / 1000.0}};
    if (controls && !controls.value().contains("shunt"))
        input["controls"] = controls.value();
    auto r = evaluate({{"operation", "uncertainty"}, {"material", s(ui_->materialCombo->currentText())}, {"input", input},
                       {"property", s(ui_->uncertaintyPropertyEdit->text())}, {"samples", ui_->samplesSpin->value()}});
    if (!r)
        return;
    const json& u = r.value()["result"];
    ui_->uncertaintyLabel->setText(tr("%1: mean %2, standard deviation %3, 95 % interval %4 (from %5)")
                                       .arg(q(u.value("property", std::string())), number(u.value("mean", 0.0)), number(u.value("standardDeviation", 0.0)),
                                            q(u.value("interval95", json::array()).dump()), q(u.value("varied", json::array()).dump())));
}

// --- accessors -------------------------------------------------------------------------------------------

QStringList FpcmPanel::regionChoices() const
{
    QStringList out;
    for (int i = 0; i < ui_->regionCombo->count(); ++i)
        out << ui_->regionCombo->itemText(i);
    return out;
}

QStringList FpcmPanel::materialChoices() const
{
    QStringList out;
    for (int i = 0; i < ui_->materialCombo->count(); ++i)
        out << ui_->materialCombo->itemText(i);
    return out;
}

void FpcmPanel::selectRegion(const QString& id) { ui_->regionCombo->setCurrentText(id); }
void FpcmPanel::selectMaterial(const QString& id) { ui_->materialCombo->setCurrentText(id); }
void FpcmPanel::setConfiguration(const QString& text) { ui_->configurationText->setPlainText(text); }
void FpcmPanel::setWave(const QString& text) { ui_->waveText->setPlainText(text); }
void FpcmPanel::setBaseline(const QString& text) { ui_->baselineText->setPlainText(text); }
void FpcmPanel::setStateId(const QString& id) { ui_->stateIdEdit->setText(id); }
void FpcmPanel::setFrequencies(const QString& list) { ui_->frequenciesEdit->setText(list); }
void FpcmPanel::setPromoteId(const QString& id) { ui_->promoteIdEdit->setText(id); }

void FpcmPanel::setVoltage(const QString& channel, double volts)
{
    for (int i = 0; i < ui_->channelsTable->rowCount(); ++i)
        if (ui_->channelsTable->item(i, 0) && ui_->channelsTable->item(i, 0)->text() == channel)
            ui_->channelsTable->item(i, 4)->setText(QString::number(volts));
}

void FpcmPanel::setRespond(const QString& controls, double thicknessMm)
{
    ui_->respondControlsEdit->setText(controls);
    ui_->respondThicknessSpin->setValue(thicknessMm);
}

void FpcmPanel::setDesign(const QString& objective, const QString& sense, const QString& algorithm, int budget)
{
    ui_->objectiveCombo->setCurrentText(objective);
    ui_->senseCombo->setCurrentText(sense);
    ui_->algorithmCombo->setCurrentText(algorithm);
    ui_->budgetSpin->setValue(budget);
}

void FpcmPanel::setTransition(const QString& from, const QString& to, double duration)
{
    ui_->fromStateCombo->setCurrentText(from);
    ui_->toStateCombo->setCurrentText(to);
    ui_->durationSpin->setValue(duration);
}

QPushButton* FpcmPanel::button(const QString& name) const { return findChild<QPushButton*>(name); }
QString FpcmPanel::statusText() const { return ui_->statusLabel->text(); }
QString FpcmPanel::text(const QString& label) const
{
    const auto* l = findChild<QLabel*>(label);
    return l ? l->text() : QString();
}
QTreeWidget* FpcmPanel::tree(const QString& name) const { return findChild<QTreeWidget*>(name); }
int FpcmPanel::rows(const QString& table) const
{
    const auto* t = findChild<QTableWidget*>(table);
    return t ? t->rowCount() : -1;
}
int FpcmPanel::states() const { return ui_->statesList->count(); }
const PlotWidget& FpcmPanel::plot(const QString& name) const { return *findChild<PlotWidget*>(name); }
void FpcmPanel::status(const QString& text) { ui_->statusLabel->setText(text); }
