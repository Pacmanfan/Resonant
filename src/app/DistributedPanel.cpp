#include "DistributedPanel.h"

#include "DistributedController.h"
#include "JsonTree.h"
#include "NetworkView.h"
#include "PlotWidget.h"
#include "ui_DistributedPanel.h"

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

std::string idOf(const json& item) { return item.value("identity", json::object()).value("id", std::string()); }

void fillCombo(QComboBox* combo, const QStringList& items, const QString& keep = QString())
{
    const QString current = keep.isEmpty() ? combo->currentText() : keep;
    combo->blockSignals(true);
    combo->clear();
    combo->addItems(items);
    const int i = combo->findText(current);
    if (i >= 0)
        combo->setCurrentIndex(i);
    combo->blockSignals(false);
}

QStringList strings(const json& list, const char* key = nullptr)
{
    QStringList out;
    for (const auto& v : list)
        out << (key ? q(v.value(key, std::string())) : q(v.get<std::string>()));
    return out;
}

}  // namespace

DistributedPanel::DistributedPanel(QWidget* parent) : QWidget(parent), ui_(std::make_unique<Ui::DistributedPanel>())
{
    ui_->setupUi(this);
    timer_ = new QTimer(this);
    timer_->setInterval(60);
    connect(timer_, &QTimer::timeout, this, &DistributedPanel::tick);
    ui_->channelNote->setText(tr("digital, 250 kHz, every message kind"));
    ui_->driveCombo->addItems({"focused", "maximum", "none"});
    ui_->strategiesText->setPlainText(QStringLiteral(
        "[{\"name\": \"as described\"},\n {\"name\": \"without the supervisor\", \"edits\": [{\"operation\": \"setMode\", \"node\": \"C\", \"mode\": \"off\"}]},\n"
        " {\"name\": \"slower pilot\", \"options\": {\"pilotPeriod\": 6.0}}]"));
    connect(ui_->systemCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (!filling_)
            showSystem();
    });
    connect(ui_->networkView, &NetworkView::nodeSelected, this, &DistributedPanel::selectNode);
    connect(ui_->networkView, &NetworkView::nodeMoved, this, &DistributedPanel::moveNode);
    connect(ui_->nodesTable, &QTableWidget::itemSelectionChanged, this, [this] {
        if (filling_)
            return;
        const auto rows = ui_->nodesTable->selectionModel()->selectedRows();
        if (!rows.isEmpty())
            selectNode(ui_->nodesTable->item(rows.front().row(), 0)->text());
    });
    for (QCheckBox* c : {ui_->physicalCheck, ui_->informationCheck, ui_->aroundCheck})
        connect(c, &QCheckBox::toggled, this, &DistributedPanel::applyFilter);
    connect(ui_->labelsCheck, &QCheckBox::toggled, ui_->networkView, &NetworkView::setLabels);
    connect(ui_->kindFilterCombo, &QComboBox::currentIndexChanged, this, &DistributedPanel::applyFilter);
    connect(ui_->depthSpin, &QSpinBox::valueChanged, this, &DistributedPanel::applyFilter);
    connect(ui_->newButton, &QPushButton::clicked, this, &DistributedPanel::newSystem);
    connect(ui_->deleteButton, &QPushButton::clicked, this, &DistributedPanel::deleteSystem);
    connect(ui_->addNodeButton, &QPushButton::clicked, this, &DistributedPanel::addNode);
    connect(ui_->moveButton, &QPushButton::clicked, this, &DistributedPanel::moveSelected);
    connect(ui_->setModeButton, &QPushButton::clicked, this, &DistributedPanel::setMode);
    connect(ui_->connectButton, &QPushButton::clicked, this, &DistributedPanel::connectNodes);
    connect(ui_->channelButton, &QPushButton::clicked, this, &DistributedPanel::addChannel);
    connect(ui_->mediumButton, &QPushButton::clicked, this, &DistributedPanel::setMedium);
    connect(ui_->coordinationButton, &QPushButton::clicked, this, &DistributedPanel::setCoordination);
    connect(ui_->clockButton, &QPushButton::clicked, this, &DistributedPanel::setClock);
    connect(ui_->editOperationCombo, &QComboBox::currentIndexChanged, this, &DistributedPanel::fillEditTemplate);
    connect(ui_->applyEditButton, &QPushButton::clicked, this, &DistributedPanel::applyEdit);
    connect(ui_->initializeButton, &QPushButton::clicked, this, &DistributedPanel::initialize);
    connect(ui_->startButton, &QPushButton::clicked, this, [this] {
        operate({{"action", "start"}}, tr("Running"));
        if (status_.value("state", std::string()) == "running")
            timer_->start();
    });
    connect(ui_->pauseButton, &QPushButton::clicked, this, [this] {
        timer_->stop();
        operate({{"action", "pause"}}, tr("Paused"));
    });
    connect(ui_->stepButton, &QPushButton::clicked, this, [this] { operate({{"action", "step"}, {"epochs", 1}}, tr("One epoch computed")); });
    connect(ui_->resumeButton, &QPushButton::clicked, this, [this] {
        operate({{"action", "resume"}}, tr("Running"));
        if (status_.value("state", std::string()) == "running")
            timer_->start();
    });
    connect(ui_->stopButton, &QPushButton::clicked, this, [this] {
        timer_->stop();
        operate({{"action", "stop"}}, tr("Stopped"));
    });
    connect(ui_->resetButton, &QPushButton::clicked, this, [this] {
        timer_->stop();
        operate({{"action", "reset"}}, tr("Reset to 0 s"));
    });
    connect(ui_->faultKindCombo, &QComboBox::currentIndexChanged, this, [this] { showSystem(); });
    connect(ui_->faultButton, &QPushButton::clicked, this, &DistributedPanel::injectFault);
    connect(ui_->environmentButton, &QPushButton::clicked, this, &DistributedPanel::changeMedium);
    connect(ui_->liveModeButton, &QPushButton::clicked, this, &DistributedPanel::reconfigure);
    connect(ui_->compareButton, &QPushButton::clicked, this, &DistributedPanel::compareStrategies);
    connect(ui_->analyzeButton, &QPushButton::clicked, this, &DistributedPanel::analyze);
    connect(ui_->can1Button, &QPushButton::clicked, this, &DistributedPanel::can1Study);
    connect(ui_->sceneButton, &QPushButton::clicked, this, &DistributedPanel::computeScene);
    connect(ui_->viewportButton, &QPushButton::clicked, this, &DistributedPanel::showInViewport);
    connect(ui_->plotSeriesButton, &QPushButton::clicked, this, &DistributedPanel::plotSeries);
}

DistributedPanel::~DistributedPanel() = default;

void DistributedPanel::setController(DistributedController* controller)
{
    controller_ = controller;
    connect(controller_, &DistributedController::modelChanged, this, &DistributedPanel::refresh);
    catalog_ = controller_->catalog();
    fillCombo(ui_->nodeKindCombo, strings(catalog_.value("nodeKinds", json::array())), QStringLiteral("actuator-station"));
    fillCombo(ui_->kindFilterCombo, QStringList{tr("All kinds")} + strings(catalog_.value("nodeKinds", json::array())));
    fillCombo(ui_->modeCombo, strings(catalog_.value("modes", json::array())));
    fillCombo(ui_->liveModeCombo, strings(catalog_.value("modes", json::array())), QStringLiteral("off"));
    QStringList models;
    for (const auto& m : catalog_.value("couplingModels", json::array()))
        if (m.value("status", std::string()) == "available")
            models << q(m.value("id", std::string()));
    fillCombo(ui_->couplingModelCombo, models, QStringLiteral("acoustic.freefield.point"));
    fillCombo(ui_->architectureCombo, strings(catalog_.value("architectures", json::array())));
    fillCombo(ui_->faultKindCombo, strings(catalog_.value("faults", json::array()), "kind"));
    fillCombo(ui_->editOperationCombo, strings(catalog_.value("edits", json::array())), QStringLiteral("setPolicy"));
    refresh();
}

// --- the system --------------------------------------------------------------------------------------

void DistributedPanel::refresh()
{
    if (!controller_)
        return;
    systems_ = controller_->systems();
    filling_ = true;
    QStringList ids;
    for (const auto& x : systems_)
        ids << q(idOf(x));
    fillCombo(ui_->systemCombo, ids);
    filling_ = false;
    showSystem();
}

json DistributedPanel::system() const
{
    const std::string id = s(ui_->systemCombo->currentText());
    for (const auto& x : systems_)
        if (idOf(x) == id)
            return x;
    return json::object();
}

void DistributedPanel::showSystem()
{
    const json sys = system();
    filling_ = true;
    const json nodes = sys.value("nodes", json::array());
    ui_->nodesTable->setRowCount(static_cast<int>(nodes.size()));
    QStringList ids, channels, couplings, ports;
    int r = 0;
    for (const auto& n : nodes) {
        const json pos = n.value("position", json::array({0.0, 0.0, 0.0}));
        const json control = n.value("control", json::object());
        const json policy = control.value("policy", json());
        const QString id = q(idOf(n));
        ids << id;
        const QStringList cells{id,
                                q(n.value("kind", std::string())),
                                q(control.value("mode", std::string())),
                                number(pos[0].get<double>()),
                                number(pos[1].get<double>()),
                                number(pos[2].get<double>()),
                                policy.is_object() ? q(policy.value("controlLaw", std::string())) : QString()};
        for (int c = 0; c < cells.size(); ++c)
            ui_->nodesTable->setItem(r, c, new QTableWidgetItem(cells[c]));
        for (const auto& i : n.value("interfaces", json::array()))
            if (i.contains("port") && !i["port"].value("material", std::string()).empty())
                ports << id + "." + q(i.value("id", std::string()));
        ++r;
    }
    for (const auto& c : sys.value("channels", json::array()))
        channels << q(idOf(c));
    for (const auto& c : sys.value("couplings", json::array()))
        couplings << q(idOf(c));
    for (QComboBox* c : {ui_->fromCombo, ui_->toCombo, ui_->liveModeNodeCombo})
        fillCombo(c, ids);
    fillCombo(ui_->centralCombo, QStringList{QString()} + ids, sys.contains("coordination") ? q(sys["coordination"].value("central", std::string())) : QString());
    fillCombo(ui_->targetCombo, QStringList{QString()} + ids, sys.contains("coordination") ? q(sys["coordination"].value("target", std::string())) : QString());
    if (sys.contains("coordination"))
        fillCombo(ui_->architectureCombo, strings(catalog_.value("architectures", json::array())), q(sys["coordination"].value("architecture", std::string())));
    const QString kind = ui_->faultKindCombo->currentText();
    if (kind == "communication-loss" || kind == "delayed-information" || kind == "stale-measurements")
        fillCombo(ui_->faultTargetCombo, channels);
    else if (kind == "coupling-degradation")
        fillCombo(ui_->faultTargetCombo, couplings);
    else if (kind == "material-failure")
        fillCombo(ui_->faultTargetCombo, ports);
    else
        fillCombo(ui_->faultTargetCombo, ids);
    const json props = sys.value("environment", json::object()).value("properties", json::object());
    if (props.contains("density"))
        ui_->densitySpin->setValue(props["density"].value("value", 1.204));
    if (props.contains("sound-speed"))
        ui_->soundSpeedSpin->setValue(props["sound-speed"].value("value", 343.0));
    filling_ = false;
    applyFilter();
}

void DistributedPanel::applyFilter()
{
    if (!controller_ || filling_)
        return;
    const json sys = system();
    if (sys.empty()) {
        ui_->networkView->setSystem(json::object());
        return;
    }
    json filter{{"physical", ui_->physicalCheck->isChecked()}, {"information", ui_->informationCheck->isChecked()}};
    if (ui_->kindFilterCombo->currentIndex() > 0)
        filter["nodeKinds"] = json::array({s(ui_->kindFilterCombo->currentText())});
    if (ui_->aroundCheck->isChecked() && !selected_.isEmpty()) {
        filter["around"] = s(selected_);
        filter["depth"] = ui_->depthSpin->value();
    }
    auto view = controller_->evaluate({{"operation", "view"}, {"system", idOf(sys)}, {"filter", filter}});
    ui_->networkView->setSystem(sys, view ? view.value()["result"] : json());
    if (!selected_.isEmpty())
        ui_->networkView->select(selected_);
}

bool DistributedPanel::edit(const json& request, const QString& done)
{
    if (!controller_)
        return false;
    json r = request;
    if (!r.contains("system"))
        r["system"] = s(currentSystem());
    auto m = controller_->edit(r);
    if (!m) {
        status(tr("Refused: %1").arg(q(m.message())));
        return false;
    }
    status(done);
    return true;
}

void DistributedPanel::newSystem()
{
    int n = 1;
    QString id;
    do {
        id = QStringLiteral("system-%1").arg(n++);
    } while (systemChoices().contains(id));
    const json doc{{"identity", {{"id", s(id)}, {"revision", 1}}},
                   {"name", s(id)},
                   {"environment", {{"properties", {{"density", {{"value", 1.204}, {"unit", "kg/m^3"}}}, {"sound-speed", {{"value", 343.0}, {"unit", "m/s"}}}}},
                                    {"note", "air at 20 degC"}}}};
    auto r = controller_->setSystem(doc);
    if (!r) {
        status(tr("Refused: %1").arg(q(r.message())));
        return;
    }
    selectSystem(id);
    status(tr("New system %1").arg(id));
}

void DistributedPanel::deleteSystem()
{
    const QString id = currentSystem();
    if (id.isEmpty())
        return;
    timer_->stop();
    auto r = controller_->deleteSystem(id);
    status(r ? tr("Deleted %1").arg(id) : tr("Refused: %1").arg(q(r.message())));
}

void DistributedPanel::addNode()
{
    const QString id = ui_->nodeIdEdit->text().trimmed();
    if (id.isEmpty()) {
        status(tr("Give the node an id"));
        return;
    }
    json interfaces = json::array();
    const bool aperture = ui_->apertureCheck->isChecked();
    if (aperture)
        interfaces.push_back({{"id", "mouth"}, {"name", "aperture"}, {"domain", "acoustic"}, {"kind", "aperture"}, {"position", {0, 0, 0}}, {"normal", {0, 0, 1}}});
    if (ui_->portCheck->isChecked())
        interfaces.push_back({{"id", "radio"}, {"name", "message port"}, {"domain", "information"}, {"kind", "port"}, {"position", {0, 0, 0}}, {"normal", {0, 0, 1}}});
    json control{{"sensors", json::array()}, {"actuators", json::array()}, {"mode", "standby"}};
    if (aperture && ui_->sensorCheck->isChecked())
        control["sensors"].push_back({{"id", "mic"}, {"quantity", "pressure"}, {"unit", "Pa"}, {"interface", "mouth"}, {"note", "an ideal instrument (no characteristics stated)"}});
    if (aperture && ui_->actuatorSpin->value() > 0.0)
        control["actuators"].push_back({{"id", "driver"}, {"quantity", "volume-velocity"}, {"unit", "m^3/s"}, {"interface", "mouth"}, {"maximum", ui_->actuatorSpin->value()}});
    const json node{{"id", s(id)},
                    {"name", s(id)},
                    {"kind", s(ui_->nodeKindCombo->currentText())},
                    {"position", {ui_->nodeXSpin->value(), ui_->nodeYSpin->value(), ui_->nodeZSpin->value()}},
                    {"interfaces", interfaces},
                    {"fidelity", aperture ? "analytical" : "descriptive"},
                    {"control", control}};
    if (edit({{"operation", "addNode"}, {"item", node}}, tr("Added node %1").arg(id)))
        selectNode(id);
}

void DistributedPanel::moveSelected()
{
    if (selected_.isEmpty()) {
        status(tr("Select a node first"));
        return;
    }
    edit({{"operation", "positionNode"}, {"node", s(selected_)}, {"position", {ui_->nodeXSpin->value(), ui_->nodeYSpin->value(), ui_->nodeZSpin->value()}}},
         tr("Moved %1").arg(selected_));
}

void DistributedPanel::moveNode(const QString& node, double x, double y)
{
    double z = 0.0;
    for (const auto& n : system().value("nodes", json::array()))
        if (q(idOf(n)) == node)
            z = n.value("position", json::array({0.0, 0.0, 0.0}))[2].get<double>();
    edit({{"operation", "positionNode"}, {"node", s(node)}, {"position", {x, y, z}}}, tr("Moved %1 on the map").arg(node));
}

void DistributedPanel::setMode()
{
    if (selected_.isEmpty()) {
        status(tr("Select a node first"));
        return;
    }
    edit({{"operation", "setMode"}, {"node", s(selected_)}, {"mode", s(ui_->modeCombo->currentText())}},
         tr("%1 is %2").arg(selected_, ui_->modeCombo->currentText()));
}

void DistributedPanel::connectNodes()
{
    const QString from = ui_->fromCombo->currentText(), to = ui_->toCombo->currentText(), model = ui_->couplingModelCombo->currentText();
    json spec;
    for (const auto& m : catalog_.value("couplingModels", json::array()))
        if (q(m.value("id", std::string())) == model)
            spec = m;
    if (spec.is_null() || from.isEmpty() || to.isEmpty() || from == to) {
        status(tr("Choose two different nodes and a coupling model"));
        return;
    }
    const std::string domain = spec.value("domain", std::string());
    auto interfaceOf = [&](const QString& node) {
        for (const auto& n : system().value("nodes", json::array()))
            if (q(idOf(n)) == node)
                for (const auto& i : n.value("interfaces", json::array()))
                    if (i.value("domain", std::string()) == domain)
                        return i.value("id", std::string());
        return std::string();
    };
    QString id = from + "-" + to;
    QStringList existing;
    for (const auto& c : system().value("couplings", json::array()))
        existing << q(idOf(c));
    for (int k = 2; existing.contains(id); ++k)
        id = QStringLiteral("%1-%2-%3").arg(from, to).arg(k);
    const json item{{"id", s(id)},
                    {"name", s(id)},
                    {"mechanism", spec.value("mechanism", std::string())},
                    {"from", {{"node", s(from)}, {"interface", interfaceOf(from)}}},
                    {"to", {{"node", s(to)}, {"interface", interfaceOf(to)}}},
                    {"model", s(model)},
                    {"bidirectional", true}};
    edit({{"operation", "addCoupling"}, {"item", item}}, tr("Coupled %1 and %2 by %3").arg(from, to, model));
}

void DistributedPanel::addChannel()
{
    const QString from = ui_->fromCombo->currentText(), to = ui_->toCombo->currentText();
    if (from.isEmpty() || to.isEmpty() || from == to) {
        status(tr("Choose two different nodes"));
        return;
    }
    QString id = "ch-" + from + "-" + to;
    QStringList existing;
    for (const auto& c : system().value("channels", json::array()))
        existing << q(idOf(c));
    for (int k = 2; existing.contains(id); ++k)
        id = QStringLiteral("ch-%1-%2-%3").arg(from, to).arg(k);
    const json item{{"id", s(id)},
                    {"name", s(id)},
                    {"from", s(from)},
                    {"to", json::array({s(to)})},
                    {"carries", catalog_.value("messageKinds", json::array())},
                    {"transport", "digital"},
                    {"latency", {{"value", ui_->latencySpin->value() / 1000.0}, {"unit", "s"}}},
                    {"bandwidth", {{"value", 250e3}, {"unit", "Hz"}}}};
    edit({{"operation", "addChannel"}, {"item", item}}, tr("Channel %1 from %2 to %3").arg(id, from, to));
}

void DistributedPanel::setMedium()
{
    edit({{"operation", "setEnvironment"},
          {"properties", {{"density", {{"value", ui_->densitySpin->value()}, {"unit", "kg/m^3"}}}, {"sound-speed", {{"value", ui_->soundSpeedSpin->value()}, {"unit", "m/s"}}}}}},
         tr("Medium set"));
}

void DistributedPanel::setCoordination()
{
    edit({{"operation", "setCoordination"},
          {"coordination", {{"architecture", s(ui_->architectureCombo->currentText())}, {"central", s(ui_->centralCombo->currentText())},
                            {"target", s(ui_->targetCombo->currentText())}, {"groups", json::array()}}}},
         tr("Coordination: %1").arg(ui_->architectureCombo->currentText()));
}

void DistributedPanel::setClock()
{
    if (selected_.isEmpty()) {
        status(tr("Select a node first"));
        return;
    }
    edit({{"operation", "setClock"}, {"node", s(selected_)}, {"clock", {{"offset", ui_->clockOffsetSpin->value() / 1000.0}, {"driftPpm", ui_->clockDriftSpin->value()}}}},
         tr("Clock of %1 set").arg(selected_));
}

void DistributedPanel::fillEditTemplate()
{
    const std::string op = s(ui_->editOperationCombo->currentText());
    const std::string node = selected_.isEmpty() ? "E1" : s(selected_);
    json t{{"operation", op}};
    if (op == "setPolicy")
        t = {{"operation", op}, {"node", node},
             {"policy", {{"id", "law"}, {"kind", "state-dependent"}, {"controlLaw", "phase-conjugation"}, {"updateRateHz", 20.0},
                         {"sends", {"health-status"}}, {"failureBehaviour", "holds its last command"}, {"status", "implemented"}}}};
    else if (op == "addSensor")
        t = {{"operation", op}, {"node", node},
             {"item", {{"id", "mic2"}, {"quantity", "pressure"}, {"unit", "Pa"}, {"interface", "mouth"}, {"characteristics", {{"sampleRateHz", 48000.0}, {"noiseRms", 1e-4}}}}}};
    else if (op == "addActuator")
        t = {{"operation", op}, {"node", node}, {"item", {{"id", "driver2"}, {"quantity", "volume-velocity"}, {"unit", "m^3/s"}, {"interface", "mouth"}, {"maximum", 1e-3}}}};
    else if (op == "addObjective")
        t = {{"operation", op}, {"item", {{"id", "objective"}, {"name", "focus"}, {"scope", "network"}, {"kind", "focus"}, {"metrics", {"target-pressure"}}, {"sense", "maximize"}}}};
    else if (op == "addRegion")
        t = {{"operation", op}, {"item", {{"id", "region"}, {"name", "region"}, {"min", {-0.1, -0.1, -0.1}}, {"max", {0.1, 0.1, 0.1}}}}};
    else if (op == "setPort")
        t = {{"operation", op}, {"node", node}, {"interface", "mouth"},
             {"port", {{"model", "acoustic.helmholtz"},
                       {"parameters", {{"cavity-radius", {{"value", 0.015}, {"unit", "m"}}}, {"cavity-length", {{"value", 0.018}, {"unit", "m"}}},
                                       {"neck-radius", {{"value", 0.005}, {"unit", "m"}}}, {"neck-length", {{"value", 0.01}, {"unit", "m"}}}}}}}};
    else if (op == "setKind")
        t = {{"operation", op}, {"node", node}, {"kind", "sensor-station"}};
    else if (op == "removeNode" || op == "removeCoupling" || op == "removeChannel" || op == "removeRegion" || op == "removeObjective")
        t = {{"operation", op}, {"id", op == "removeNode" ? node : std::string()}};
    else if (op == "setSystem")
        t = {{"operation", op}, {"name", s(currentSystem())}, {"description", ""}};
    ui_->editText->setPlainText(q(t.dump(1)));
}

void DistributedPanel::applyEdit()
{
    json request;
    try {
        request = json::parse(s(ui_->editText->toPlainText()));
    } catch (const std::exception& e) {
        status(tr("Not JSON: %1").arg(QString::fromUtf8(e.what())));
        return;
    }
    edit(request, tr("Edit %1 applied").arg(q(request.value("operation", std::string()))));
}

// --- inspection ----------------------------------------------------------------------------------------

void DistributedPanel::inspect()
{
    if (!controller_ || selected_.isEmpty())
        return;
    const bool running = status_.value("epochs", 0L) > 0 && status_.value("system", std::string()) == s(currentSystem());
    Result<json> r = running ? controller_->operate({{"system", s(currentSystem())}, {"action", "inspect"}, {"node", s(selected_)}})
                             : controller_->evaluate({{"operation", "inspect"}, {"system", s(currentSystem())}, {"node", s(selected_)},
                                                      {"frequencyHz", ui_->frequencySpin->value()}, {"drive", s(ui_->driveCombo->currentText())}});
    if (!r) {
        ui_->inspectedLabel->setText(tr("%1: %2").arg(selected_, q(r.message())));
        return;
    }
    inspection_ = r.value()["result"];
    const json& ctx = inspection_["context"];
    ui_->inspectedLabel->setText(tr("%1 (%2) - %3 physical neighbours, hears from %4 nodes, role: %5; %6")
                                     .arg(selected_, q(inspection_.value("kind", std::string())))
                                     .arg(ctx.value("physicalNeighbours", json::array()).size())
                                     .arg(ctx.value("informationSources", json::array()).size())
                                     .arg(q(ctx.value("coordinationRole", std::string())))
                                     .arg(running ? tr("at t = %1 s of the run").arg(number(status_.value("simulatedTime", 0.0)))
                                                  : tr("in the steady state of the %1 drive").arg(ui_->driveCombo->currentText())));
    fillJsonTree(ui_->inspectorTree, inspection_);
}

// --- operation -------------------------------------------------------------------------------------------

void DistributedPanel::initialize()
{
    timer_->stop();
    operate({{"action", "initialize"},
             {"options", {{"frequencyHz", ui_->frequencySpin->value()}, {"epoch", ui_->epochSpin->value()}, {"duration", ui_->durationSpin->value()},
                          {"pilotPeriod", ui_->pilotSpin->value()}}}},
            tr("Initialized at 0 s"));
}

void DistributedPanel::operate(const json& request, const QString& done)
{
    if (!controller_ || currentSystem().isEmpty())
        return;
    json r = request;
    r["system"] = s(currentSystem());
    auto out = controller_->operate(r);
    if (!out) {
        timer_->stop();
        status(tr("Refused: %1").arg(q(out.message())));
        return;
    }
    showStatus(out.value()["status"]);
    status(done);
}

void DistributedPanel::tick()
{
    if (!controller_)
        return;
    auto out = controller_->operate({{"system", s(currentSystem())}, {"action", "step"}, {"epochs", 1}});
    if (!out) {
        timer_->stop();
        status(tr("Stopped: %1").arg(q(out.message())));
        return;
    }
    showStatus(out.value()["status"]);
    if (status_.value("state", std::string()) != "running")
        timer_->stop();
}

void DistributedPanel::showStatus(const json& st)
{
    status_ = st;
    const std::string state = st.value("state", std::string("idle"));
    ui_->stateLabel->setText(tr("State: %1 - epoch %2 of %3 (%4 architecture, %5 Hz)")
                                 .arg(q(state))
                                 .arg(st.value("epochs", 0L))
                                 .arg(st.value("epochsPlanned", 0L))
                                 .arg(q(st.value("architecture", std::string())))
                                 .arg(number(st.value("frequency", 0.0))));
    const json factor = st.value("realTimeFactor", json());
    const json objective = st.value("objective", json::object());
    ui_->clocksLabel->setText(tr("Simulated time %1 s (the network's physical time) | wall-clock %2 s computing | %3 | objective: |p| = %4 Pa, "
                                 "efficiency %5 of the coherent optimum")
                                  .arg(number(st.value("simulatedTime", 0.0)))
                                  .arg(number(st.value("wallClockSeconds", 0.0), 3))
                                  .arg(factor.is_number() ? tr("%1 x real time").arg(number(factor.get<double>(), 3)) : tr("no epoch computed yet"))
                                  .arg(objective.value("targetPressure", json()).is_number() ? number(objective["targetPressure"].get<double>()) : QStringLiteral("-"))
                                  .arg(objective.value("efficiency", json()).is_number() ? number(objective["efficiency"].get<double>(), 3) : QStringLiteral("-")));
    QStringList log;
    for (const auto& e : st.value("log", json::array()))
        log << tr("%1 s (wall %2 s): %3 %4")
                   .arg(number(e.value("simulatedTime", 0.0)), number(e.value("wallClock", 0.0), 3), q(e.value("action", std::string())),
                        q(e.value("detail", std::string())));
    for (const auto& f : st.value("faultLog", json::array()))
        log << q(f.get<std::string>());
    ui_->operationLog->setPlainText(log.join('\n'));
    // The run's record: the objective's convergence and the nodes' modes now (not on every timer tick).
    const long epochs = st.value("epochs", 0L);
    if (epochs > 0 && (state != "running" || epochs % 10 == 0)) {
        auto rec = controller_->operate({{"system", s(currentSystem())}, {"action", "record"}});
        if (rec) {
            const json& r = rec.value()["result"];
            QVector<double> t, eff;
            const json time = r.value("time", json::array()), truth = r.value("targetTrue", json::array()), best = r.value("optimum", json::array()),
                       pilot = r.value("pilot", json::array());
            for (size_t i = 0; i < time.size(); ++i) {
                if (pilot[i].get<bool>() || !truth[i].is_number() || !(best[i].get<double>() > 0.0))
                    continue;
                t << time[i].get<double>();
                eff << std::pow(truth[i].get<double>() / best[i].get<double>(), 2);
            }
            ui_->operationPlot->setCurve(t, eff, tr("Objective convergence (pilot epochs left out)"), tr("simulated time (s)"), tr("(|p| / optimum)^2"));
            QMap<QString, QString> modes;
            static const QStringList names{"off", "standby", "autonomous", "coordinated", "fallback", "failed"};
            for (const auto& n : r.value("nodes", json::array())) {
                const json m = n.value("mode", json::array());
                if (!m.empty())
                    modes[q(n.value("node", std::string()))] = names.value(m.back().get<int>());
            }
            ui_->networkView->setModes(modes);
        }
    }
}

void DistributedPanel::injectFault()
{
    const QString kind = ui_->faultKindCombo->currentText();
    std::string key = "node";
    if (kind == "communication-loss" || kind == "delayed-information" || kind == "stale-measurements")
        key = "channel";
    else if (kind == "coupling-degradation")
        key = "coupling";
    else if (kind == "material-failure")
        key = "port";
    json fault{{"kind", s(kind)}, {key, s(ui_->faultTargetCombo->currentText())}, {"value", ui_->faultValueSpin->value()}};
    if (ui_->faultDurationSpin->value() > 0.0)
        fault["duration"] = ui_->faultDurationSpin->value();
    operate({{"action", "fault"}, {"fault", fault}}, tr("Fault %1 of %2 from now").arg(kind, ui_->faultTargetCombo->currentText()));
}

void DistributedPanel::changeMedium()
{
    operate({{"action", "environment"},
             {"properties", {{"density", {{"value", ui_->liveDensitySpin->value()}, {"unit", "kg/m^3"}}},
                             {"sound-speed", {{"value", ui_->liveSoundSpeedSpin->value()}, {"unit", "m/s"}}}}}},
            tr("The medium changes from the next epoch (the nodes are not told)"));
}

void DistributedPanel::reconfigure()
{
    operate({{"action", "mode"}, {"node", s(ui_->liveModeNodeCombo->currentText())}, {"mode", s(ui_->liveModeCombo->currentText())}, {"reason", "the operator"}},
            tr("%1 becomes %2 from the next epoch").arg(ui_->liveModeNodeCombo->currentText(), ui_->liveModeCombo->currentText()));
}

void DistributedPanel::compareStrategies()
{
    json variants;
    try {
        variants = json::parse(s(ui_->strategiesText->toPlainText()));
    } catch (const std::exception& e) {
        status(tr("Not JSON: %1").arg(QString::fromUtf8(e.what())));
        return;
    }
    auto r = controller_->evaluate({{"operation", "compareStrategies"},
                                    {"system", s(currentSystem())},
                                    {"options", {{"frequencyHz", ui_->frequencySpin->value()}, {"epoch", ui_->epochSpin->value()},
                                                 {"duration", ui_->durationSpin->value()}, {"pilotPeriod", ui_->pilotSpin->value()}}},
                                    {"variants", variants}});
    if (!r) {
        status(tr("Refused: %1").arg(q(r.message())));
        return;
    }
    const json rows = r.value()["result"]["variants"];
    ui_->strategiesTable->setRowCount(static_cast<int>(rows.size()));
    int i = 0;
    for (const auto& row : rows) {
        const QStringList cells{q(row.value("name", std::string())),
                                number(row.value("meanEfficiency", 0.0), 3),
                                number(row.value("finalEfficiency", 0.0), 3),
                                number(row.value("controlEnergy", 0.0)),
                                number(row.value("communicationEnergy", 0.0)),
                                QString::number(row.value("messagesDelivered", 0L)),
                                QString::number(row.value("detections", 0L))};
        for (int c = 0; c < cells.size(); ++c)
            ui_->strategiesTable->setItem(i, c, new QTableWidgetItem(cells[c]));
        ++i;
    }
    status(tr("%1 strategies compared on the same measures").arg(rows.size()));
}

// --- analysis and visualization ---------------------------------------------------------------------

void DistributedPanel::analyze()
{
    auto r = controller_->evaluate({{"operation", "analyze"},
                                    {"system", s(currentSystem())},
                                    {"frequencyHz", ui_->frequencySpin->value()},
                                    {"drive", s(ui_->driveCombo->currentText())},
                                    {"resilience", ui_->faultImpactCheck->isChecked()}});
    if (!r) {
        status(tr("Refused: %1").arg(q(r.message())));
        return;
    }
    analysis_ = r.value()["result"];
    fillJsonTree(ui_->analysisTree, analysis_);
    status(tr("Analyzed at %1 Hz (%2)").arg(number(ui_->frequencySpin->value()), q(r.value().value("drive", std::string()))));
}

void DistributedPanel::can1Study()
{
    // CAN-1 on the selected system (RES-DPS-040): every experiment from the distributed models, its table and conclusions.
    QString why;
    if (!runRequest({{"operation", "can1"}, {"system", s(currentSystem())}}, &why))
        return;
    status(tr("CAN-1: %1 experiments calculated").arg(analysis_.value("experiments", json::array()).size()));
}

QStringList DistributedPanel::sectionChoices() const
{
    return {QStringLiteral("network"), QStringLiteral("inspector"), QStringLiteral("operation"), QStringLiteral("analysis"), QStringLiteral("visualization")};
}

bool DistributedPanel::showSection(const QString& name)
{
    const int i = sectionChoices().indexOf(name);
    if (i < 0 || i >= ui_->sections->count())
        return false;
    ui_->sections->setCurrentIndex(i);
    return true;
}

bool DistributedPanel::runRequest(const json& request, QString* why)
{
    json r = request;
    if (!r.contains("system"))
        r["system"] = s(currentSystem());
    auto result = controller_->evaluate(r);
    if (!result) {
        status(tr("Refused: %1").arg(q(result.message())));
        if (why)
            *why = statusText();
        return false;
    }
    if (r.value("operation", std::string()) == "scene") {
        scene_ = result.value()["result"];
        fillScene();
        status(tr("%1 datasets").arg(scene_.value("items", json::array()).size()));
        return true;
    }
    analysis_ = result.value()["result"];
    if (analysis_.value("format", std::string()) == "resonant.distributed-can-1")
        fillJsonTree(ui_->analysisTree, json{{"conclusions", analysis_.value("conclusions", json::array())},
                                             {"table", analysis_.value("table", json::array())},
                                             {"experiments", analysis_.value("experiments", json::array())},
                                             {"limitations", analysis_.value("limitations", json::array())}});
    else
        fillJsonTree(ui_->analysisTree, analysis_);
    status(tr("%1 evaluated").arg(q(r.value("operation", std::string()))));
    return true;
}

bool DistributedPanel::showDataset(const QString& id, QString* why)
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

void DistributedPanel::computeScene()
{
    const bool running = status_.value("epochs", 0L) > 0 && status_.value("system", std::string()) == s(currentSystem());
    Result<json> r = running ? controller_->operate({{"system", s(currentSystem())}, {"action", "scene"}, {"values", true}})
                             : controller_->evaluate({{"operation", "scene"}, {"system", s(currentSystem())}, {"frequencyHz", ui_->frequencySpin->value()},
                                                      {"drive", s(ui_->driveCombo->currentText())}, {"values", true}});
    if (!r) {
        status(tr("Refused: %1").arg(q(r.message())));
        return;
    }
    scene_ = r.value()["result"];
    fillScene();
    status(tr("%1 datasets (%2)").arg(scene_.value("items", json::array()).size()).arg(running ? tr("the run at t = %1 s").arg(number(scene_.value("time", 0.0)))
                                                                                             : tr("the steady state")));
}

void DistributedPanel::fillScene()
{
    ui_->datasetsTree->clear();
    for (const auto& item : scene_.value("items", json::array())) {
        auto* row = new QTreeWidgetItem(ui_->datasetsTree, {q(item.value("domain", std::string())), q(item.value("title", std::string())),
                                                            q(item.value("unit", std::string())), q(item.value("presentation", std::string()))});
        row->setData(0, Qt::UserRole, q(item.value("id", std::string())));
    }
    const json bands = scene_.value("pathway", json::object()).value("bands", json::array());
    ui_->pathwayTable->setRowCount(static_cast<int>(bands.size()));
    int i = 0;
    for (const auto& b : bands) {
        const QStringList cells{q(b.value("from", std::string())), q(b.value("to", std::string())), q(b.value("role", std::string())),
                                number(b.value("amount", 0.0)), number(b.value("width", 0.0), 3)};
        for (int c = 0; c < cells.size(); ++c)
            ui_->pathwayTable->setItem(i, c, new QTableWidgetItem(cells[c]));
        ++i;
    }
}

void DistributedPanel::selectDataset(const QString& id)
{
    for (int i = 0; i < ui_->datasetsTree->topLevelItemCount(); ++i)
        if (ui_->datasetsTree->topLevelItem(i)->data(0, Qt::UserRole).toString() == id)
            ui_->datasetsTree->setCurrentItem(ui_->datasetsTree->topLevelItem(i));
}

void DistributedPanel::showInViewport()
{
    const auto* item = ui_->datasetsTree->currentItem();
    if (!item || scene_.empty()) {
        status(tr("Compute the datasets and choose one"));
        return;
    }
    auto r = controller_->showInViewport(currentSystem(), scene_, item->data(0, Qt::UserRole).toString());
    status(r ? tr("%1 datasets in the viewport's registry; %2 shown as a layer").arg(r.value().size()).arg(item->text(1)) : tr("Not shown: %1").arg(q(r.message())));
}

void DistributedPanel::plotSeries()
{
    const auto* item = ui_->datasetsTree->currentItem();
    if (!item)
        return;
    const QString id = item->data(0, Qt::UserRole).toString();
    for (const auto& x : scene_.value("items", json::array())) {
        if (q(x.value("id", std::string())) != id || x.value("presentation", std::string()) != "plot" || !x.contains("dataset"))
            continue;
        auto d = vis::fieldDatasetFromJson(x["dataset"]);
        if (!d) {
            status(q(d.message()));
            return;
        }
        QVector<double> t, v;
        const auto& g = *d.value().geometry;
        for (std::size_t i = 0; i < d.value().tupleCount(); ++i) {
            if (!d.value().valid(i))
                continue;
            t << g.axis.at(i);
            v << d.value().real(0, i);
        }
        ui_->seriesPlot->setCurve(t, v, q(x.value("title", std::string())), q(g.axis.quantity.name + " (" + g.axis.quantity.unit + ")"),
                                  q(x.value("unit", std::string())));
        status(tr("Plotted %1").arg(item->text(1)));
        return;
    }
    status(tr("%1 is not a series: show it in the viewport").arg(item->text(1)));
}

// --- accessors ---------------------------------------------------------------------------------------------

QStringList DistributedPanel::systemChoices() const
{
    QStringList out;
    for (int i = 0; i < ui_->systemCombo->count(); ++i)
        out << ui_->systemCombo->itemText(i);
    return out;
}

void DistributedPanel::selectSystem(const QString& id)
{
    const int i = ui_->systemCombo->findText(id);
    if (i >= 0)
        ui_->systemCombo->setCurrentIndex(i);
    showSystem();
}

QString DistributedPanel::currentSystem() const { return ui_->systemCombo->currentText(); }

void DistributedPanel::selectNode(const QString& id)
{
    selected_ = id;
    ui_->networkView->select(id);
    for (const auto& n : system().value("nodes", json::array()))
        if (q(idOf(n)) == id) {
            const json pos = n.value("position", json::array({0.0, 0.0, 0.0}));
            ui_->nodeXSpin->setValue(pos[0].get<double>());
            ui_->nodeYSpin->setValue(pos[1].get<double>());
            ui_->nodeZSpin->setValue(pos[2].get<double>());
        }
    if (ui_->aroundCheck->isChecked())
        applyFilter();
    inspect();
}

QString DistributedPanel::selectedNode() const { return selected_; }
int DistributedPanel::nodeRows() const { return ui_->nodesTable->rowCount(); }
NetworkView& DistributedPanel::networkView() const { return *ui_->networkView; }

void DistributedPanel::setNodeForm(const QString& id, const QString& kind, double x, double y, double z, double actuatorMaximum)
{
    ui_->nodeIdEdit->setText(id);
    ui_->nodeKindCombo->setCurrentText(kind);
    ui_->nodeXSpin->setValue(x);
    ui_->nodeYSpin->setValue(y);
    ui_->nodeZSpin->setValue(z);
    ui_->actuatorSpin->setValue(actuatorMaximum);
}

void DistributedPanel::setConnection(const QString& from, const QString& to, const QString& model)
{
    ui_->fromCombo->setCurrentText(from);
    ui_->toCombo->setCurrentText(to);
    if (!model.isEmpty())
        ui_->couplingModelCombo->setCurrentText(model);
}

void DistributedPanel::setEditText(const QString& text) { ui_->editText->setPlainText(text); }

void DistributedPanel::setRun(double f, double epoch, double duration, double pilot)
{
    ui_->frequencySpin->setValue(f);
    ui_->epochSpin->setValue(epoch);
    ui_->durationSpin->setValue(duration);
    ui_->pilotSpin->setValue(pilot);
}

void DistributedPanel::setFault(const QString& kind, const QString& target, double value, double duration)
{
    ui_->faultKindCombo->setCurrentText(kind);
    ui_->faultTargetCombo->setCurrentText(target);
    ui_->faultValueSpin->setValue(value);
    ui_->faultDurationSpin->setValue(duration);
}

void DistributedPanel::setLiveMode(const QString& node, const QString& mode)
{
    ui_->liveModeNodeCombo->setCurrentText(node);
    ui_->liveModeCombo->setCurrentText(mode);
}

void DistributedPanel::setFilter(bool physical, bool information, const QString& kind, bool around, int depth)
{
    filling_ = true;
    ui_->physicalCheck->setChecked(physical);
    ui_->informationCheck->setChecked(information);
    ui_->kindFilterCombo->setCurrentIndex(kind.isEmpty() ? 0 : std::max(0, ui_->kindFilterCombo->findText(kind)));
    ui_->aroundCheck->setChecked(around);
    ui_->depthSpin->setValue(depth);
    filling_ = false;
    applyFilter();
}

void DistributedPanel::setStrategies(const QString& text) { ui_->strategiesText->setPlainText(text); }
void DistributedPanel::setDrive(const QString& drive) { ui_->driveCombo->setCurrentText(drive); }
QPushButton* DistributedPanel::button(const QString& name) const { return findChild<QPushButton*>(name); }
QString DistributedPanel::statusText() const { return ui_->statusLabel->text(); }
QString DistributedPanel::stateText() const { return ui_->stateLabel->text(); }
QString DistributedPanel::clocksText() const { return ui_->clocksLabel->text(); }
QString DistributedPanel::inspectedText() const { return ui_->inspectedLabel->text(); }
QTreeWidget* DistributedPanel::inspectorTree() const { return ui_->inspectorTree; }
QTreeWidget* DistributedPanel::analysisTree() const { return ui_->analysisTree; }
QTreeWidget* DistributedPanel::datasetsTree() const { return ui_->datasetsTree; }
int DistributedPanel::strategyRows() const { return ui_->strategiesTable->rowCount(); }
int DistributedPanel::pathwayRows() const { return ui_->pathwayTable->rowCount(); }
const PlotWidget& DistributedPanel::operationPlot() const { return *ui_->operationPlot; }
bool DistributedPanel::running() const { return timer_->isActive(); }

void DistributedPanel::status(const QString& text) { ui_->statusLabel->setText(text); }
