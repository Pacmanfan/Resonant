#include "ProgrammablePanel.h"

#include "PlotWidget.h"
#include "ProgrammableController.h"
#include "ui_ProgrammablePanel.h"

#include <QPushButton>
#include <QSlider>
#include <QTableWidgetItem>

#include <algorithm>
#include <cmath>

using nlohmann::json;

namespace {

QString text(const std::string& s) { return QString::fromStdString(s); }

QString number(double x, int digits = 4) { return QString::number(x, 'g', digits); }

const QColor kColors[] = {QColor(31, 119, 180), QColor(214, 39, 40), QColor(44, 160, 44), QColor(148, 103, 189), QColor(255, 127, 14)};

}  // namespace

ProgrammablePanel::ProgrammablePanel(QWidget* parent) : QWidget(parent), ui_(std::make_unique<Ui::ProgrammablePanel>())
{
    ui_->setupUi(this);
    connect(ui_->structureCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (!filling_)
            showStructure();
    });
    connect(ui_->restoreButton, &QPushButton::clicked, this, &ProgrammablePanel::restore);
    connect(ui_->compareButton, &QPushButton::clicked, this, &ProgrammablePanel::compare);
    connect(ui_->simulateButton, &QPushButton::clicked, this, &ProgrammablePanel::simulate);
    connect(ui_->sequenceButton, &QPushButton::clicked, this, &ProgrammablePanel::sequence);
    connect(ui_->performButton, &QPushButton::clicked, this, &ProgrammablePanel::perform);
    connect(ui_->sceneButton, &QPushButton::clicked, this, &ProgrammablePanel::showInScene);
    connect(ui_->playbackSlider, &QSlider::valueChanged, this, &ProgrammablePanel::showPlayback);
    connect(ui_->waveButton, &QPushButton::clicked, this, &ProgrammablePanel::compareWaves);
    connect(ui_->portCombo, &QComboBox::currentIndexChanged, this, &ProgrammablePanel::plotPort);
    connect(ui_->mechanicsButton, &QPushButton::clicked, this, &ProgrammablePanel::compareLoadPaths);
    connect(ui_->energyButton, &QPushButton::clicked, this, &ProgrammablePanel::ledger);
    connect(ui_->manufacturingButton, &QPushButton::clicked, this, &ProgrammablePanel::manufacturing);
    connect(ui_->exportButton, &QPushButton::clicked, this, &ProgrammablePanel::exportStep);
    connect(ui_->editButton, &QPushButton::clicked, this, &ProgrammablePanel::applyEdit);
    connect(ui_->saveButton, &QPushButton::clicked, this, &ProgrammablePanel::saveConfiguration);
    connect(ui_->studyButton, &QPushButton::clicked, this, [this] { runReferenceStudy(); });
    ui_->manufacturingEdit->setPlainText(R"({"minimumClearance": 0.0005, "jointTolerance": 0.0005})");
}

ProgrammablePanel::~ProgrammablePanel() = default;

void ProgrammablePanel::setController(ProgrammableController* controller)
{
    controller_ = controller;
    connect(controller_, &ProgrammableController::modelChanged, this, &ProgrammablePanel::refresh);
    refresh();
}

json ProgrammablePanel::structure() const
{
    const QString id = ui_->structureCombo->currentData().toString();
    for (const json& s : structures_)
        if (QString::fromStdString(s.value("id", std::string())) == id)
            return s;
    return json::object();
}

json ProgrammablePanel::request(const std::string& operation) const
{
    return {{"operation", operation}, {"structure", ui_->structureCombo->currentData().toString().toStdString()}};
}

void ProgrammablePanel::status(const QString& t) { ui_->statusLabel->setText(t); }

void ProgrammablePanel::refresh()
{
    if (!controller_)
        return;
    const QString keep = currentStructure();
    structures_ = controller_->structures();
    filling_ = true;
    ui_->structureCombo->clear();
    for (const json& s : structures_) {
        const QString id = text(s.value("id", std::string()));
        ui_->structureCombo->addItem(text(s.value("name", std::string())).isEmpty() ? id : text(s.value("name", std::string())), id);
    }
    const int at = ui_->structureCombo->findData(keep);
    ui_->structureCombo->setCurrentIndex(at >= 0 ? at : 0);
    filling_ = false;
    showStructure();
}

void ProgrammablePanel::showStructure()
{
    const json s = structure();
    const json components = s.value("components", json::array()), joints = s.value("joints", json::array());
    ui_->componentsTable->setRowCount(static_cast<int>(components.size()));
    for (std::size_t i = 0; i < components.size(); ++i) {
        const json& c = components[i];
        QString movedBy = "-";
        for (const json& j : joints)
            if (j.value("child", std::string()) == c.value("id", std::string()))
                movedBy = text(j.value("id", std::string())) + " (" + text(j.value("kind", std::string())) + ")";
        const json material = c.value("material", json::object());
        const QString cells[] = {text(c.value("id", std::string())), text(c.value("kind", std::string())), movedBy,
                                 number(c.value("mass", json::object()).value("mass", 0.0)),
                                 material.value("source", std::string()).empty() ? QString("-") : text(material.value("reference", std::string()))};
        for (int k = 0; k < 5; ++k)
            ui_->componentsTable->setItem(static_cast<int>(i), k, new QTableWidgetItem(cells[k]));
    }
    const json current = s.value("current", json::object());
    const json connections = s.value("connections", json::array());
    ui_->connectionsTable->setRowCount(static_cast<int>(connections.size()));
    for (std::size_t i = 0; i < connections.size(); ++i) {
        const json& c = connections[i];
        const json states = c.value("states", json::array());
        const std::string name = current.value("connections", json::object()).value(c.value("id", std::string()),
                                                                                    states.empty() ? std::string() : states[0].value("name", std::string()));
        std::string engagement;
        for (const json& st : states)
            if (st.value("name", std::string()) == name)
                engagement = st.value("engagement", std::string());
        const QString cells[] = {text(c.value("id", std::string())), text(c.value("a", std::string())) + " - " + text(c.value("b", std::string())),
                                 text(name), text(engagement)};
        for (int k = 0; k < 4; ++k)
            ui_->connectionsTable->setItem(static_cast<int>(i), k, new QTableWidgetItem(cells[k]));
    }
    // Configurations, in every chooser.
    const QString selected = ui_->configurationList->currentItem() ? ui_->configurationList->currentItem()->data(Qt::UserRole).toString() : QString();
    ui_->configurationList->clear();
    // The choices survive a refresh (a change elsewhere re-reads the structure).
    const QString compareWith = ui_->compareCombo->currentData().toString(), from = ui_->fromCombo->currentData().toString(),
                  to = ui_->toCombo->currentData().toString();
    for (QComboBox* box : {ui_->compareCombo, ui_->fromCombo, ui_->toCombo})
        box->clear();
    for (const json& c : s.value("configurations", json::array())) {
        const QString id = text(c.value("id", std::string()));
        const QString label = text(c.value("name", std::string())).isEmpty() ? id : text(c.value("name", std::string()));
        auto* item = new QListWidgetItem(label + (id == text(s.value("currentConfiguration", std::string())) ? "  (current)" : ""));
        item->setData(Qt::UserRole, id);
        ui_->configurationList->addItem(item);
        for (QComboBox* box : {ui_->compareCombo, ui_->fromCombo, ui_->toCombo})
            box->addItem(label, id);
        if (id == selected)
            ui_->configurationList->setCurrentItem(item);
    }
    if (ui_->toCombo->count() > 1)
        ui_->toCombo->setCurrentIndex(1);
    for (const auto& [box, id] : {std::pair{ui_->compareCombo, compareWith}, std::pair{ui_->fromCombo, from}, std::pair{ui_->toCombo, to}})
        if (box->findData(id) >= 0)
            box->setCurrentIndex(box->findData(id));
    if (!controller_ || s.empty()) {
        ui_->designText->setPlainText("No programmable structure in the project.");
        return;
    }
    auto described = controller_->evaluate(request("describe"));
    if (described) {
        const json& d = described.value();
        QString t = "Design revision " + QString::number(s.value("revision", 0)) + ", " + QString::number(components.size()) + " components, "
                    + QString::number(joints.size()) + " joints, " + QString::number(connections.size()) + " connections, "
                    + QString::number(s.value("mechanisms", json::array()).size()) + " mechanisms.\n";
        t += d.value("validation", json::object()).value("valid", false) ? "The design is valid." : "The design is NOT valid.";
        for (const json& x : d.value("stale", json::array()))
            t += "\nStale configuration " + text(x.value("configuration", std::string())) + ": " + text(x.value("reason", std::string()));
        ui_->designText->setPlainText(t);
    }
    auto topology = controller_->evaluate(request("connectivity"));
    if (topology) {
        const json m = topology.value().value("result", json::object()).value("active", json::object());
        QString t = QString::number(m.value("connectedComponents", 0)) + " connected groups, " + QString::number(m.value("independentLoops", 0))
                    + " independent loops; detached from the ground: ";
        QStringList detached;
        for (const json& x : m.value("detachedFromGround", json::array()))
            detached << text(x.get<std::string>());
        t += detached.isEmpty() ? "none" : detached.join(", ");
        t += "\n(graph connectivity: not a stiffness and not a transmission)";
        ui_->topologyText->setPlainText(t);
    }
    // A first wave analysis: a source at the first free channel end, anechoic ends at the others.
    auto ports = controller_->evaluate(request("ports"));
    if (ports && !ports.value().value("result", json::object()).value("ports", json::array()).empty())
        ui_->waveSettingsEdit->setPlainText(text(ports.value()["result"].dump()));
}

QStringList ProgrammablePanel::structureChoices() const
{
    QStringList ids;
    for (int i = 0; i < ui_->structureCombo->count(); ++i)
        ids << ui_->structureCombo->itemData(i).toString();
    return ids;
}

void ProgrammablePanel::selectStructure(const QString& id) { ui_->structureCombo->setCurrentIndex(ui_->structureCombo->findData(id)); }
QString ProgrammablePanel::currentStructure() const { return ui_->structureCombo->currentData().toString(); }

QStringList ProgrammablePanel::configurationChoices() const
{
    QStringList ids;
    for (int i = 0; i < ui_->configurationList->count(); ++i)
        ids << ui_->configurationList->item(i)->data(Qt::UserRole).toString();
    return ids;
}

void ProgrammablePanel::selectConfiguration(const QString& id)
{
    for (int i = 0; i < ui_->configurationList->count(); ++i)
        if (ui_->configurationList->item(i)->data(Qt::UserRole).toString() == id)
            ui_->configurationList->setCurrentRow(i);
}

void ProgrammablePanel::selectComparison(const QString& id) { ui_->compareCombo->setCurrentIndex(ui_->compareCombo->findData(id)); }

void ProgrammablePanel::selectTransition(const QString& from, const QString& to)
{
    ui_->fromCombo->setCurrentIndex(ui_->fromCombo->findData(from));
    ui_->toCombo->setCurrentIndex(ui_->toCombo->findData(to));
}

QPushButton* ProgrammablePanel::restoreButton() const { return ui_->restoreButton; }
QPushButton* ProgrammablePanel::compareButton() const { return ui_->compareButton; }
QPushButton* ProgrammablePanel::simulateButton() const { return ui_->simulateButton; }
QPushButton* ProgrammablePanel::sequenceButton() const { return ui_->sequenceButton; }
QPushButton* ProgrammablePanel::performButton() const { return ui_->performButton; }
QPushButton* ProgrammablePanel::sceneButton() const { return ui_->sceneButton; }
QPushButton* ProgrammablePanel::waveButton() const { return ui_->waveButton; }
QPushButton* ProgrammablePanel::mechanicsButton() const { return ui_->mechanicsButton; }
QPushButton* ProgrammablePanel::energyButton() const { return ui_->energyButton; }
QPushButton* ProgrammablePanel::manufacturingButton() const { return ui_->manufacturingButton; }
QPushButton* ProgrammablePanel::exportButton() const { return ui_->exportButton; }
QPushButton* ProgrammablePanel::editButton() const { return ui_->editButton; }
QPushButton* ProgrammablePanel::saveButton() const { return ui_->saveButton; }
void ProgrammablePanel::setEditText(const QString& t) { ui_->editEdit->setPlainText(t); }
void ProgrammablePanel::setSaveId(const QString& id, const QString& intent)
{
    ui_->saveIdEdit->setText(id);
    ui_->saveIntentEdit->setText(intent);
}
QSlider* ProgrammablePanel::playbackSlider() const { return ui_->playbackSlider; }
int ProgrammablePanel::componentRows() const { return ui_->componentsTable->rowCount(); }
int ProgrammablePanel::connectionRows() const { return ui_->connectionsTable->rowCount(); }
QString ProgrammablePanel::compareText() const { return ui_->compareText->toPlainText(); }
QString ProgrammablePanel::transitionText() const { return ui_->transitionText->toPlainText(); }
QString ProgrammablePanel::playbackText() const { return ui_->playbackLabel->text(); }
QString ProgrammablePanel::waveText() const { return ui_->waveText->toPlainText(); }
QString ProgrammablePanel::mechanicsText() const { return ui_->mechanicsText->toPlainText(); }
QString ProgrammablePanel::energyText() const { return ui_->energyText->toPlainText(); }
QString ProgrammablePanel::manufacturingText() const { return ui_->manufacturingText->toPlainText(); }
QString ProgrammablePanel::statusText() const { return ui_->statusLabel->text(); }
void ProgrammablePanel::setLoadText(const QString& t) { ui_->loadEdit->setPlainText(t); }
void ProgrammablePanel::setManufacturingText(const QString& t) { ui_->manufacturingEdit->setPlainText(t); }
const PlotWidget& ProgrammablePanel::plot() const { return *ui_->plot; }
QPushButton* ProgrammablePanel::studyButton() const { return ui_->studyButton; }
QString ProgrammablePanel::studyText() const { return ui_->studyText->toPlainText(); }

void ProgrammablePanel::restore()
{
    if (!controller_ || !ui_->configurationList->currentItem())
        return status("Select a configuration to restore.");
    const QString id = ui_->configurationList->currentItem()->data(Qt::UserRole).toString();
    json r = request("restore");
    r["id"] = id.toStdString();
    auto done = controller_->configure(r);
    status(done ? "Restored " + id + " as the designer (an idealized change, recorded so)." : "Not restored: " + text(done.message()));
}

void ProgrammablePanel::compare()
{
    if (!controller_ || !ui_->configurationList->currentItem())
        return status("Select two configurations to compare.");
    json r = request("compare");
    r["a"] = ui_->configurationList->currentItem()->data(Qt::UserRole).toString().toStdString();
    r["b"] = ui_->compareCombo->currentData().toString().toStdString();
    auto c = controller_->evaluate(r);
    if (!c) {
        ui_->compareText->setPlainText("Not compared: " + text(c.message()));
        return;
    }
    const json res = c.value().value("result", json::object());
    QString t;
    for (const json& d : res.value("differences", json::array())) {
        QStringList mechanisms;
        for (const json& m : d.value("mechanisms", json::array()))
            mechanisms << text(m.get<std::string>());
        t += text(d.value("category", std::string())) + " " + text(d.value("item", std::string())) + ": " + text(d.value("from", std::string())) + " -> "
             + text(d.value("to", std::string()));
        if (d.value("magnitude", 0.0) != 0.0)
            t += " (" + number(d.value("magnitude", 0.0)) + " " + text(d.value("unit", std::string())) + ")";
        t += mechanisms.isEmpty() ? "  [no mechanism]" : "  by " + mechanisms.join(", ");
        t += "\n";
    }
    if (t.isEmpty())
        t = "The two states are the same physical arrangement.\n";
    const json unexplained = res.value("unexplained", json::array());
    if (!unexplained.empty())
        t += "Unexplained (no mechanism of the design causes them): " + text(unexplained.dump());
    ui_->compareText->setPlainText(t);
}

void ProgrammablePanel::simulate()
{
    if (!controller_)
        return;
    json r = request("transition");
    r["from"] = ui_->fromCombo->currentData().toString().toStdString();
    r["to"] = ui_->toCombo->currentData().toString().toStdString();
    r["states"] = true;
    auto t = controller_->evaluate(r);
    if (!t) {
        transition_ = json::object();
        ui_->transitionText->setPlainText("Not simulated: " + text(t.message()));
        ui_->playbackSlider->setEnabled(false);
        return;
    }
    transition_ = t.value().value("result", json::object());
    const json& x = transition_;
    const json e = x.value("energy", json::object());
    QString s = (x.value("feasible", false) ? QString("Feasible") : QString("NOT feasible")) + " - " + text(x.value("fidelity", std::string())) + "\n";
    s += "Planned duration " + number(x.value("plan", json::object()).value("duration", 0.0)) + " s";
    if (x.contains("completionTime") && x.at("completionTime").is_number())
        s += ", settled at " + number(x.at("completionTime").get<double>()) + " s";
    s += "\nActuator work " + number(e.value("actuatorWork", 0.0)) + " J, electrical input " + number(e.value("electricalInput", 0.0)) + " J, recovered "
         + number(e.value("recovered", 0.0)) + " J, switching " + number(e.value("switchingEnergy", 0.0)) + " J, residual " + number(e.value("residual", 0.0), 2)
         + " J\n";
    for (const json& a : x.value("actuators", json::array()))
        s += text(a.value("mechanism", std::string())) + ": peak " + number(a.value("peakForce", 0.0)) + " " + text(a.value("forceUnit", std::string())) + ", "
             + number(a.value("peakSpeed", 0.0)) + " " + text(a.value("motionUnit", std::string())) + "/s\n";
    for (const json& reason : x.value("reasons", json::array()))
        s += "Why not: " + text(reason.get<std::string>()) + "\n";
    for (const json& l : x.value("limitations", json::array()))
        s += "Limitation: " + text(l.get<std::string>()) + "\n";
    ui_->transitionText->setPlainText(s);
    const int samples = static_cast<int>(x.value("states", json::array()).size());
    ui_->playbackSlider->setEnabled(samples > 0);
    ui_->playbackSlider->setRange(0, std::max(0, samples - 1));
    ui_->playbackSlider->setValue(0);
    showPlayback();
}

void ProgrammablePanel::showPlayback()
{
    const json states = transition_.value("states", json::array());
    const int k = ui_->playbackSlider->value();
    if (states.empty() || k < 0 || k >= static_cast<int>(states.size())) {
        ui_->playbackLabel->setText("-");
        return;
    }
    const json& s = states[static_cast<std::size_t>(k)];
    QStringList joints;
    const json coordinates = s.at("state").value("joints", json::object());
    for (const auto& [id, q] : coordinates.items())
        joints << text(id) + " " + number(q.get<double>());
    ui_->playbackLabel->setText("simulated t = " + number(s.value("time", 0.0)) + " s: " + joints.join(", "));
}

void ProgrammablePanel::sequence()
{
    if (!controller_)
        return;
    json r = request("sequence");
    r["from"] = ui_->fromCombo->currentData().toString().toStdString();
    r["to"] = ui_->toCombo->currentData().toString().toStdString();
    auto p = controller_->evaluate(r);
    if (!p)
        return ui_->transitionText->setPlainText("No sequence: " + text(p.message()));
    const json x = p.value().value("result", json::object());
    QStringList path;
    for (const json& c : x.value("path", json::array()))
        path << text(c.get<std::string>());
    ui_->transitionText->setPlainText((x.value("feasible", false) ? "Sequence: " + path.join(" -> ") + "\nEnergy " + number(x.value("energy", 0.0)) + " J, time "
                                                                         + number(x.value("duration", 0.0)) + " s"
                                                                   : QString("No feasible sequence."))
                                      + "\nDirect: " + text(x.value("direct", std::string())));
}

void ProgrammablePanel::perform()
{
    if (!controller_)
        return;
    json r{{"structure", currentStructure().toStdString()},
           {"from", ui_->fromCombo->currentData().toString().toStdString()},
           {"to", ui_->toCombo->currentData().toString().toStdString()}};
    auto done = controller_->perform(r);
    status(done ? "Moved to " + ui_->toCombo->currentData().toString() + " by the simulated transition (one undoable step)."
                : "Not performed: " + text(done.message()));
}

void ProgrammablePanel::showInScene()
{
    if (!controller_)
        return;
    json r = request("showInScene");
    const json states = transition_.value("states", json::array());
    if (ui_->playbackSlider->isEnabled() && !states.empty())
        r["state"] = states[static_cast<std::size_t>(ui_->playbackSlider->value())].at("state");
    auto done = controller_->configure(r);
    status(done ? QString("The scene shows the state (one undoable step).") : "Not shown: " + text(done.message()));
}

void ProgrammablePanel::compareWaves()
{
    if (!controller_)
        return;
    json settings = json::parse(ui_->waveSettingsEdit->toPlainText().toStdString(), nullptr, false);
    if (settings.is_discarded() || !settings.is_object()) {
        ui_->waveText->setPlainText("The analysis is not valid JSON.");
        return;
    }
    json r = request("waveCompare");
    for (const auto& [k, v] : settings.items())
        r[k] = v;
    if (!r.contains("configurations")) {
        r["configurations"] = json::array();
        for (const json& c : structure().value("configurations", json::array()))
            r["configurations"].push_back(c.value("id", std::string()));
    }
    auto w = controller_->evaluate(r);
    if (!w) {
        waves_ = json::object();
        ui_->waveText->setPlainText("Not computed: " + text(w.message()));
        return;
    }
    waves_ = w.value().value("result", json::object());
    filling_ = true;
    ui_->portCombo->clear();
    QString t;
    for (const json& c : waves_.value("configurations", json::array())) {
        t += text(c.value("configuration", std::string())) + ": ";
        const json band = c.value("bandTransmission", json::object());
        for (const auto& [port, value] : band.items()) {
            t += text(port) + " " + number(value.get<double>(), 3) + "  ";
            if (ui_->portCombo->findText(text(port)) < 0)
                ui_->portCombo->addItem(text(port));
        }
        t += "reflected " + number(c.value("bandReflection", 0.0), 3);
        const std::string dominant = c.value("dominantPort", std::string());
        t += dominant.empty() ? "  (no port receives most)\n" : "  -> most to " + text(dominant) + "\n";
    }
    filling_ = false;
    t += "Band means of the plane-wave network; " + text(waves_.value("configurations", json::array()).empty()
                                                         ? std::string()
                                                         : waves_["configurations"][0].value("response", json::object()).value("fidelity", std::string()));
    ui_->waveText->setPlainText(t);
    plotPort();
}

void ProgrammablePanel::plotPort()
{
    if (filling_)
        return;
    ui_->plot->clear();
    const std::string port = ui_->portCombo->currentText().toStdString();
    int i = 0;
    for (const json& c : waves_.value("configurations", json::array())) {
        const json r = c.value("response", json::object());
        const std::vector<double> f = r.value("frequenciesHz", std::vector<double>{});
        const std::vector<double> t = r.value("transmission", json::object()).value(port, std::vector<double>{});
        if (f.empty() || t.size() != f.size())
            continue;
        const QVector<double> x(f.begin(), f.end()), y(t.begin(), t.end());
        if (i == 0)
            ui_->plot->setCurve(x, y, "Transmission to " + text(port), "frequency (Hz)", "transmitted / incident power");
        ui_->plot->addCurve(x, y, text(c.value("configuration", std::string())), kColors[i % 5]);
        ++i;
    }
}

void ProgrammablePanel::compareLoadPaths()
{
    if (!controller_)
        return;
    json settings = json::parse(ui_->loadEdit->toPlainText().toStdString(), nullptr, false);
    if (settings.is_discarded() || !settings.is_object())
        return ui_->mechanicsText->setPlainText("The load case is not valid JSON.");
    json r = request("loadPaths");
    for (const auto& [k, v] : settings.items())
        r[k] = v;
    if (!r.contains("configurations")) {
        r["configurations"] = json::array();
        for (const json& c : structure().value("configurations", json::array()))
            r["configurations"].push_back(c.value("id", std::string()));
    }
    auto m = controller_->evaluate(r);
    if (!m)
        return ui_->mechanicsText->setPlainText("Not computed: " + text(m.message()));
    const json x = m.value().value("result", json::object());
    QString t = "Best by " + text(x.value("criterion", std::string())) + ": " + text(x.value("best", std::string("none"))) + "\n";
    for (const json& e : x.value("explanation", json::array()))
        t += text(e.get<std::string>()) + "\n";
    ui_->mechanicsText->setPlainText(t);
}

void ProgrammablePanel::ledger()
{
    if (!controller_)
        return;
    json r = request("ledger");
    r["from"] = ui_->fromCombo->currentData().toString().toStdString();
    r["to"] = ui_->toCombo->currentData().toString().toStdString();
    auto l = controller_->evaluate(r);
    if (!l)
        return ui_->energyText->setPlainText("No ledger: " + text(l.message()));
    const json x = l.value().value("result", json::object());
    QString t = "Boundary: " + text(x.value("boundary", std::string())) + "\n";
    for (const json& e : x.value("ledger", json::object()).value("exchanges", json::array()))
        t += text(e.value("from", std::string())) + " -> " + text(e.value("to", std::string())) + "  " + text(e.value("mechanism", std::string())) + ": "
             + number(e.value("amount", 0.0)) + " J\n";
    const json check = x.value("check", json::object());
    t += "First law: " + text(check.value("status", std::string())) + ", residual " + number(check.value("residual", 0.0), 2) + " J\n";
    for (const char* which : {"from", "to"}) {
        json h = request("holding");
        h["configuration"] = r.value(which, std::string());
        auto cost = controller_->evaluate(h);
        if (cost)
            t += "Keeping " + text(r.value(which, std::string())) + ": " + number(cost.value()["result"].value("total", 0.0)) + " W\n";
    }
    ui_->energyText->setPlainText(t);
}

void ProgrammablePanel::manufacturing()
{
    if (!controller_)
        return;
    json spec = json::parse(ui_->manufacturingEdit->toPlainText().toStdString(), nullptr, false);
    if (spec.is_discarded() || !spec.is_object())
        return ui_->manufacturingText->setPlainText("The constraints are not valid JSON.");
    json r = request("manufacturing");
    for (const auto& [k, v] : spec.items())
        r[k] = v;
    auto m = controller_->evaluate(r);
    if (!m)
        return ui_->manufacturingText->setPlainText("Not checked: " + text(m.message()));
    const json x = m.value().value("result", json::object());
    QString t = "Geometrically valid: " + QString(x.value("geometricallyValid", false) ? "yes" : "no") + "; manufacturable: "
                + text(x.value("manufacturable", std::string())) + "\n";
    for (const json& v : x.value("violations", json::array()))
        t += "Violation (" + text(v.value("check", std::string())) + ") " + text(v.value("item", std::string())) + ": " + text(v.value("message", std::string())) + "\n";
    for (const json& v : x.value("notAssessed", json::array()))
        t += "Not assessed: " + text(v.value("check", std::string())) + " - " + text(v.value("message", std::string())) + "\n";
    t += text(x.value("note", std::string()));
    ui_->manufacturingText->setPlainText(t);
}

void ProgrammablePanel::applyEdit()
{
    if (!controller_)
        return;
    json edit = json::parse(ui_->editEdit->toPlainText().toStdString(), nullptr, false);
    if (edit.is_discarded() || !edit.is_object())
        return status("The edit is not valid JSON.");
    edit["structure"] = currentStructure().toStdString();
    auto done = controller_->edit(edit);
    status(done ? "Edited the design (one undoable step): " + done.value() : "Not edited: " + text(done.message()));
}

void ProgrammablePanel::saveConfiguration()
{
    if (!controller_)
        return;
    const QString id = ui_->saveIdEdit->text().trimmed();
    if (id.isEmpty())
        return status("Name the new configuration.");
    json r = request("save");
    r["id"] = id.toStdString();
    r["name"] = id.toStdString();
    r["intent"] = ui_->saveIntentEdit->text().toStdString();
    auto done = controller_->configure(r);
    status(done ? "Saved the current state as " + id + " (one undoable step)." : "Not saved: " + text(done.message()));
}

void ProgrammablePanel::exportStep()
{
    if (!controller_ || !ui_->configurationList->currentItem())
        return status("Select the configuration to export.");
    json r = request("export");
    r["configuration"] = ui_->configurationList->currentItem()->data(Qt::UserRole).toString().toStdString();
    auto e = controller_->evaluate(r);
    if (!e)
        return status("Not exported: " + text(e.message()));
    export_ = e.value().value("result", json::object());
    QString t = "STEP of " + text(r.value("configuration", std::string())) + ": " + QString::number(export_.value("cad", std::string()).size()) + " characters, "
                + QString::number(export_.value("assembly", json::object()).value("solids", json::array()).size()) + " solids.\nLost in the CAD file:\n";
    for (const json& l : export_.value("lost", json::array()))
        t += "- " + text(l.get<std::string>()) + "\n";
    ui_->manufacturingText->setPlainText(t);
}

bool ProgrammablePanel::runReferenceStudy(QString* error)
{
    if (!controller_)
        return false;
    auto r = controller_->evaluate(request("referenceStudy"));
    if (!r) {
        study_ = json::object();
        ui_->studyText->setPlainText("Not computed: " + text(r.message()));
        if (error)
            *error = text(r.message());
        return false;
    }
    study_ = r.value().value("result", json::object());
    showStudy();
    status("The reference study was computed now (a simulation; nothing measured).");
    return true;
}

void ProgrammablePanel::showStudy()
{
    if (study_.empty()) {
        ui_->studyText->setPlainText("Run the reference study first.");
        return;
    }
    const json resonance = study_.value("resonance", json::object());
    QString t = "Side resonators: lumped resonance " + number(resonance.value("frequencyHz", 0.0)) + " Hz, Q " + number(resonance.value("quality", 0.0), 3) + "\n\n";
    t += "Configuration   through   side   reflected   absorbed   through at f0   gate plate deflection / stress / 1st bending   holding\n";
    for (const json& c : study_.value("configurations", json::array())) {
        const json w = c.value("wave", json::object());
        const json band = w.value("bandTransmission", json::object());
        const json res = w.value("transmissionAtResonance", json::object());
        QString plate = "-";
        for (const json& p : c.value("structure", json::object()).value("closedGatePlates", json::array()))
            plate = text(p.value("gate", std::string())) + " " + number(p.value("deflection", 0.0), 3) + " m / " + number(p.value("stress", 0.0), 3) + " Pa / "
                    + number(p.value("firstBendingHz", 0.0), 4) + " Hz";
        t += text(c.value("id", std::string())) + "   " + number(band.value("through", 0.0), 3) + "   " + number(band.value("side", 0.0), 3) + "   "
             + number(w.value("bandReflection", 0.0), 3) + "   " + number(w.value("bandAbsorption", 0.0), 3) + "   " + number(res.value("through", 0.0), 3) + "   "
             + plate + "   " + number(c.value("holdingPower", 0.0), 3) + " W\n";
    }
    t += "(band means over " + number(study_["manifest"]["settings"]["bandHz"][0].get<double>()) + "-" + number(study_["manifest"]["settings"]["bandHz"][1].get<double>())
         + " Hz; transmitted, reflected and absorbed shares of the incident power)\n\nTransitions\n";
    for (const json& x : study_.value("transitions", json::array())) {
        t += text(x.value("from", std::string())) + " -> " + text(x.value("to", std::string())) + ": "
             + (x.value("feasible", false) ? QString("feasible") : QString("NOT feasible")) + ", " + number(x.value("duration", 0.0), 3) + " s, "
             + number(x.value("energy", 0.0), 3) + " J (actuator work " + number(x.value("actuatorWork", 0.0), 3) + " J, switching "
             + number(x.value("switchingEnergy", 0.0), 3) + " J), frame on its mounts: peak "
             + number(x.value("mount", json::object()).value("peakDisplacement", 0.0), 3) + " m\n";
        for (const json& r : x.value("reasons", json::array()))
            t += "   why not: " + text(r.get<std::string>()) + "\n";
    }
    t += "\nEvery configuration reachable under the modelled constraints: " + QString(study_.value("reachable", false) ? "yes" : "no") + "\n";
    t += "Models: ";
    QStringList models;
    for (const json& m : study_["manifest"].value("models", json::array()))
        models << text(m.get<std::string>());
    t += models.join("; ") + ".\n" + text(study_["manifest"].value("provenance", std::string()));
    ui_->studyText->setPlainText(t);
}

void ProgrammablePanel::showCell(const json& params)
{
    if (!controller_)
        return;
    json r = request("cell");
    for (const auto& [k, v] : params.items())
        r[k] = v;
    if (!r.contains("ports"))
        r["ports"] = json::parse(ui_->waveSettingsEdit->toPlainText().toStdString(), nullptr, false).value("ports", json::array());
    auto c = controller_->evaluate(r);
    if (!c) {
        ui_->waveText->setPlainText("No cell: " + text(c.message()));
        return;
    }
    const json x = c.value().value("result", json::object());
    QString t = "One cell, " + number(x.value("spacing", 0.0)) + " m long, with " + text(r.value("resonator", std::string())) + ": ";
    const json gaps = x.value("gaps", json::array());
    if (gaps.empty())
        t += "no stop band below the search limit.";
    for (const json& g : gaps)
        t += "stop band " + number(g.value("lowerHz", 0.0)) + "-" + number(g.value("upperHz", 0.0)) + " Hz  ";
    t += "\n" + text(x.value("approximation", std::string()));
    ui_->waveText->setPlainText(t);
    // The attenuation per metre over frequency (Im of the Bloch wavenumber).
    std::vector<double> f = x.value("frequenciesHz", std::vector<double>{});
    QVector<double> fx, att;
    const json q = x.value("blochWavenumber", json::array());
    for (std::size_t i = 0; i < f.size() && i < q.size(); ++i) {
        fx << f[i];
        att << std::abs(q[i][1].get<double>());
    }
    ui_->plot->clear();
    if (!fx.isEmpty()) {
        ui_->plot->setCurve(fx, att, "The periodic cell's attenuation", "frequency (Hz)", "attenuation per metre (1/m)");
        ui_->plot->addCurve(fx, att, "Im q", kColors[0]);
    }
}

void ProgrammablePanel::showStudyMechanics()
{
    if (study_.empty())
        return ui_->mechanicsText->setPlainText("Run the reference study first.");
    QString t;
    for (const json& c : study_.value("configurations", json::array()))
        for (const json& p : c.value("structure", json::object()).value("closedGatePlates", json::array()))
            t += text(c.value("id", std::string())) + ": the closed " + text(p.value("gate", std::string())) + " under a peak pressure difference of "
                 + number(p.value("peakPressureDifference", 0.0), 3) + " Pa (" + number(p.value("atHz", 0.0)) + " Hz): deflection "
                 + number(p.value("deflection", 0.0), 3) + " m, stress " + number(p.value("stress", 0.0), 3) + " Pa, first bending "
                 + number(p.value("firstBendingHz", 0.0), 4) + " Hz - " + text(p.value("note", std::string())) + "\n";
    for (const json& x : study_.value("transitions", json::array())) {
        const json m = x.value("mount", json::object());
        t += text(x.value("from", std::string())) + " -> " + text(x.value("to", std::string())) + ": the frame on its rubber mounts "
             + (m.value("computed", false) ? "moves by up to " + number(m.value("peakDisplacement", 0.0), 3) + " m, " + number(m.value("residualEnergy", 0.0), 3)
                                               + " J left ringing"
                                         : QString("does not move")) + "\n";
    }
    t += "Model: finite-element frame strip of each closed plate; the mount transient driven by the drives' reactions (one-way).";
    ui_->mechanicsText->setPlainText(t);
}

QStringList ProgrammablePanel::viewChoices() const
{
    return {"structure", "connections", "configuration", "waves", "cell", "transition", "energy", "mechanics", "study"};
}

bool ProgrammablePanel::showView(const QString& view, const json& params, QString* error)
{
    auto fail = [&](const QString& why) {
        if (error)
            *error = why;
        return false;
    };
    if (!controller_)
        return fail("the panel has no controller");
    if (params.contains("structure"))
        selectStructure(text(params["structure"].get<std::string>()));
    auto tab = [&](QWidget* w) { ui_->sections->setCurrentWidget(w); };
    if (view == "structure") {
        tab(ui_->structureTab);
        showInScene();
        return true;
    }
    if (view == "connections") {
        tab(ui_->connectionsTab);
        return true;
    }
    if (view == "configuration") {
        const QString id = text(params.value("configuration", std::string()));
        if (!configurationChoices().contains(id))
            return fail("the structure has no configuration '" + id + "'");
        tab(ui_->configurationsTab);
        selectConfiguration(id);
        restore();
        if (!ui_->statusLabel->text().startsWith("Restored"))
            return fail(ui_->statusLabel->text());
        transition_ = json::object();
        ui_->playbackSlider->setEnabled(false);
        showInScene();
        if (params.contains("compareWith")) {
            selectComparison(text(params["compareWith"].get<std::string>()));
            compare();
        }
        return true;
    }
    if (view == "waves") {
        tab(ui_->wavesTab);
        json settings = json::parse(ui_->waveSettingsEdit->toPlainText().toStdString(), nullptr, false);
        if (!settings.is_object())
            settings = json::object();
        if (params.contains("configurations"))
            settings["configurations"] = params["configurations"];
        else
            settings.erase("configurations");
        ui_->waveSettingsEdit->setPlainText(text(settings.dump()));
        compareWaves();
        if (waves_.empty())
            return fail(ui_->waveText->toPlainText());
        if (params.contains("port")) {
            const int i = ui_->portCombo->findText(text(params["port"].get<std::string>()));
            if (i < 0)
                return fail("the analysis has no port " + text(params["port"].get<std::string>()));
            ui_->portCombo->setCurrentIndex(i);
            plotPort();
        }
        return true;
    }
    if (view == "cell") {
        tab(ui_->wavesTab);
        showCell(params);
        return !ui_->waveText->toPlainText().startsWith("No cell");
    }
    if (view == "transition" || view == "energy") {
        const QString from = text(params.value("from", std::string())), to = text(params.value("to", std::string()));
        selectTransition(from, to);
        if (ui_->fromCombo->currentData().toString() != from || ui_->toCombo->currentData().toString() != to)
            return fail("the structure has no transition " + from + " -> " + to);
        if (view == "energy") {
            tab(ui_->energyTab);
            ledger();
            return !ui_->energyText->toPlainText().startsWith("No ledger");
        }
        tab(ui_->transitionsTab);
        simulate();
        if (transition_.empty())
            return fail(ui_->transitionText->toPlainText());
        // A sample of the simulated motion: "at" is the fraction of the samples (1 = the end).
        if (ui_->playbackSlider->isEnabled()) {
            const double at = std::clamp(params.value("at", 1.0), 0.0, 1.0);
            ui_->playbackSlider->setValue(static_cast<int>(std::lround(at * ui_->playbackSlider->maximum())));
        }
        showInScene();
        return true;
    }
    if (view == "mechanics") {
        tab(ui_->mechanicsTab);
        showStudyMechanics();
        return !study_.empty() || fail("run the reference study first");
    }
    if (view == "study") {
        tab(ui_->studyTab);
        showStudy();
        return !study_.empty() || fail("run the reference study first");
    }
    return fail("the Programmable Structures panel has no view '" + view + "'");
}
