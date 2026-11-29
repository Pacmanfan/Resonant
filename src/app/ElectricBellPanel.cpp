#include "ElectricBellPanel.h"

#include "ElectricBellController.h"

#include "ui_ElectricBellPanel.h"

#include <QApplication>
#include <QCursor>
#include <QTableWidgetItem>

#include <cmath>

using nlohmann::json;

namespace {

QString number(double v, int digits = 4)
{
    return QString::number(v, 'g', digits);
}

QString str(const json& j, const char* key)
{
    return QString::fromStdString(j.value(key, std::string()));
}

double valueOf(const json& q)
{
    if (q.is_number())
        return q.get<double>();
    if (q.is_object() && q.contains("value") && q["value"].is_number())
        return q["value"].get<double>();
    if (q.is_object() && q.contains("amplitude") && q["amplitude"].is_number())
        return q["amplitude"].get<double>();
    return 0.0;
}

// A quantity {"value"|"amplitude", "unit"} as text.
QString quantity(const json& q, double scale = 1.0, const char* unit = nullptr)
{
    const QString u = unit ? QString::fromUtf8(unit) : (q.is_object() ? str(q, "unit") : QString());
    return number(valueOf(q) * scale) + (u.isEmpty() ? QString() : " " + u);
}

void setCell(QTableWidget* t, int row, int column, const QString& text, const QString& tip = {})
{
    auto* item = new QTableWidgetItem(text);
    if (!tip.isEmpty())
        item->setToolTip(tip);
    t->setItem(row, column, item);
}

}  // namespace

ElectricBellPanel::ElectricBellPanel(QWidget* parent) : QWidget(parent), ui_(std::make_unique<Ui::ElectricBellPanel>())
{
    ui_->setupUi(this);
    ui_->analysisCombo->addItem(tr("Steady state (harmonic)"), "harmonic");
    ui_->analysisCombo->addItem(tr("Transient from switch-on"), "transient");
    ui_->modelCombo->addItem(tr("Reduced-order (one mode)"), "reduced-order");
    ui_->modelCombo->addItem(tr("Modal (several bending modes)"), "modal");
    ui_->mountingCombo->addItem(tr("Flush in a rigid baffle"), "baffle");
    ui_->mountingCombo->addItem(tr("Over a small sealed housing"), "housing");
    ui_->polingCombo->addItem(tr("Along the face normal"), 1);
    ui_->polingCombo->addItem(tr("Against the face normal"), -1);
    connect(ui_->systemCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (!filling_)
            fillSetup();
    });
    connect(ui_->referenceButton, &QPushButton::clicked, this, [this] {
        if (!controller_)
            return;
        if (auto s = controller_->addReference(); !s)
            status(QString::fromStdString(s.message()));
        else
            status(tr("The reference system is in the project."));
    });
    connect(ui_->applyButton, &QPushButton::clicked, this, &ElectricBellPanel::apply);
    connect(ui_->runButton, &QPushButton::clicked, this, &ElectricBellPanel::run);
    connect(ui_->validateButton, &QPushButton::clicked, this, &ElectricBellPanel::validate);
    connect(ui_->sceneButton, &QPushButton::clicked, this, &ElectricBellPanel::computeScene);
    for (QCheckBox* box : {ui_->acousticCheck, ui_->mechanicalCheck, ui_->piezoelectricCheck, ui_->electricalCheck, ui_->energyCheck})
        connect(box, &QCheckBox::toggled, this, &ElectricBellPanel::showScene);
    connect(ui_->analysisCombo, &QComboBox::currentIndexChanged, this,
            [this] { ui_->durationSpin->setEnabled(ui_->analysisCombo->currentData().toString() == "transient"); });
    connect(ui_->modelCombo, &QComboBox::currentIndexChanged, this,
            [this] { ui_->modesSpin->setEnabled(ui_->modelCombo->currentData().toString() == "modal"); });
    ui_->durationSpin->setEnabled(false);
    ui_->modesSpin->setEnabled(false);
}

ElectricBellPanel::~ElectricBellPanel() = default;

void ElectricBellPanel::setController(ElectricBellController* controller)
{
    controller_ = controller;
    catalog_ = controller_ ? controller_->catalog() : json::object();
    filling_ = true;
    ui_->materialCombo->clear();
    ui_->materialCombo->addItem(tr("As defined (the system's own constants)"), QString());
    for (const json& m : catalog_.value("materials", json::array()))
        ui_->materialCombo->addItem(QString::fromStdString(m.is_string() ? m.get<std::string>() : m.value("name", std::string())),
                                    QString::fromStdString(m.is_string() ? m.get<std::string>() : m.value("name", std::string())));
    ui_->circuitCombo->clear();
    for (const json& c : catalog_.value("circuits", json::array())) {
        const std::string id = c.is_string() ? c.get<std::string>() : c.value("id", std::string());
        ui_->circuitCombo->addItem(QString::fromStdString(c.is_string() ? id : c.value("title", id)), QString::fromStdString(id));
    }
    filling_ = false;
    if (controller_)
        connect(controller_, &ElectricBellController::modelChanged, this, &ElectricBellPanel::refresh);
    refresh();
}

void ElectricBellPanel::refresh()
{
    if (!controller_)
        return;
    const QString current = currentSystem();
    systems_ = controller_->systems();
    filling_ = true;
    ui_->systemCombo->clear();
    for (const json& s : systems_) {
        const QString id = str(s, "id"), name = str(s, "name");
        ui_->systemCombo->addItem(name.isEmpty() ? id : name + " (" + id + ")", id);
    }
    const int at = ui_->systemCombo->findData(current);
    ui_->systemCombo->setCurrentIndex(at >= 0 ? at : 0);
    filling_ = false;
    const bool any = !systems_.empty();
    for (QWidget* w : {static_cast<QWidget*>(ui_->applyButton), static_cast<QWidget*>(ui_->runButton), static_cast<QWidget*>(ui_->validateButton),
                       static_cast<QWidget*>(ui_->sceneButton)})
        w->setEnabled(any);
    if (!any)
        status(tr("The project holds no electric-bell system: add the reference system to start."));
    fillSetup();
}

json ElectricBellPanel::system() const
{
    const QString id = currentSystem();
    for (const json& s : systems_)
        if (str(s, "id") == id)
            return s;
    return json::object();
}

void ElectricBellPanel::fillSetup()
{
    const json s = system();
    if (s.empty())
        return;
    filling_ = true;
    const json source = s.value("source", json::object()), resonator = s.value("resonator", json::object()), circuit = s.value("circuit", json::object());
    const json medium = s.value("medium", json::object());
    const json layers = resonator.value("layers", json::array());
    const json transducers = s.value("transducers", json::array());
    const int piezo = transducers.empty() ? 0 : transducers[0].value("layer", 0);
    ui_->frequencySpin->setValue(source.value("frequency", 0.0));
    ui_->amplitudeSpin->setValue(source.value("amplitude", 0.0));
    const json position = source.value("position", json::array({0.0, 0.0, 0.0}));
    ui_->distanceSpin->setValue(position.size() == 3 ? position[2].get<double>() : 0.0);
    const json normal = resonator.value("normal", json::array({0.0, 0.0, 1.0}));
    const bool upright = normal.size() == 3 && std::abs(normal[2].get<double>() - 1.0) < 1e-9;
    ui_->distanceSpin->setEnabled(upright);
    ui_->distanceSpin->setToolTip(upright ? tr("The source's z coordinate; the face lies in z = 0") : tr("The face is not horizontal: edit the source's position in the definition"));
    ui_->lengthSpin->setValue(resonator.value("length", 0.0) * 1e3);
    ui_->widthSpin->setValue(resonator.value("width", 0.0) * 1e3);
    ui_->substrateSpin->setValue(layers.size() > 0 ? layers[0].value("thickness", 0.0) * 1e3 : 0.0);
    ui_->piezoSpin->setValue(size_t(piezo) < layers.size() ? layers[size_t(piezo)].value("thickness", 0.0) * 1e3 : 0.0);
    ui_->materialCombo->setCurrentIndex(0);
    ui_->electrodeSpin->setValue(transducers.empty() ? 100.0 : 100.0 * (transducers[0].value("electrodeEnd", 1.0) - transducers[0].value("electrodeStart", 0.0)));
    ui_->circuitCombo->setCurrentIndex(std::max(0, ui_->circuitCombo->findData(str(circuit, "kind"))));
    ui_->resistanceSpin->setValue(circuit.value("resistance", 0.0) * 1e-3);
    const std::string kind = circuit.value("kind", std::string());
    ui_->capacitanceSpin->setValue((kind == "rectifier-storage" ? circuit.value("storageCapacitance", 0.0) : circuit.value("capacitance", 0.0)) * 1e9);
    ui_->mountingCombo->setCurrentIndex(std::max(0, ui_->mountingCombo->findData(str(resonator, "mounting"))));
    ui_->dampingSpin->setValue(resonator.value("dampingRatio", -1.0));
    ui_->densitySpin->setValue(medium.value("density", 1.204));
    ui_->soundSpeedSpin->setValue(medium.value("soundSpeed", 343.2));
    ui_->polingCombo->setCurrentIndex(transducers.empty() || transducers[0].value("poling", 1) >= 0 ? 0 : 1);
    filling_ = false;
}

json ElectricBellPanel::changes() const
{
    const json s = system();
    json out = json::object();
    if (s.empty())
        return out;
    const json source = s.value("source", json::object()), resonator = s.value("resonator", json::object()), circuit = s.value("circuit", json::object());
    const json medium = s.value("medium", json::object());
    const json layers = resonator.value("layers", json::array());
    const json transducers = s.value("transducers", json::array());
    const int piezo = transducers.empty() ? 0 : transducers[0].value("layer", 0);
    auto differs = [](double a, double b) { return std::abs(a - b) > 1e-9 * std::max(std::abs(a), std::abs(b)) + 1e-15; };
    auto number = [&](const char* path, double now, double was) {
        if (differs(now, was))
            out[path] = now;
    };
    number("source.frequency", ui_->frequencySpin->value(), source.value("frequency", 0.0));
    number("source.amplitude", ui_->amplitudeSpin->value(), source.value("amplitude", 0.0));
    const json position = source.value("position", json::array({0.0, 0.0, 0.0}));
    if (ui_->distanceSpin->isEnabled() && position.size() == 3)
        number("source.position.2", ui_->distanceSpin->value(), position[2].get<double>());
    number("resonator.length", ui_->lengthSpin->value() * 1e-3, resonator.value("length", 0.0));
    number("resonator.width", ui_->widthSpin->value() * 1e-3, resonator.value("width", 0.0));
    if (!layers.empty())
        number("resonator.layers.0.thickness", ui_->substrateSpin->value() * 1e-3, layers[0].value("thickness", 0.0));
    if (size_t(piezo) < layers.size() && differs(ui_->piezoSpin->value() * 1e-3, layers[size_t(piezo)].value("thickness", 0.0)))
        out["resonator.layers." + std::to_string(piezo) + ".thickness"] = ui_->piezoSpin->value() * 1e-3;
    if (!ui_->materialCombo->currentData().toString().isEmpty())
        out["material"] = ui_->materialCombo->currentData().toString().toStdString();
    if (!transducers.empty()) {
        const double start = transducers[0].value("electrodeStart", 0.0);
        number("transducers.0.electrodeEnd", std::min(1.0, start + ui_->electrodeSpin->value() / 100.0), transducers[0].value("electrodeEnd", 1.0));
    }
    const std::string kind = ui_->circuitCombo->currentData().toString().toStdString();
    if (kind != circuit.value("kind", std::string()))
        out["circuit.kind"] = kind;
    if (kind == "resistive" || kind == "resistive-capacitive" || kind == "rectifier-storage")
        number("circuit.resistance", ui_->resistanceSpin->value() * 1e3, circuit.value("resistance", 0.0));
    if (kind == "capacitive" || kind == "resistive-capacitive")
        number("circuit.capacitance", ui_->capacitanceSpin->value() * 1e-9, circuit.value("capacitance", 0.0));
    if (kind == "rectifier-storage")
        number("circuit.storageCapacitance", ui_->capacitanceSpin->value() * 1e-9, circuit.value("storageCapacitance", 0.0));
    if (ui_->advancedGroup->isChecked()) {
        const std::string mounting = ui_->mountingCombo->currentData().toString().toStdString();
        if (mounting != resonator.value("mounting", std::string()))
            out["resonator.mounting"] = mounting;
        number("resonator.dampingRatio", ui_->dampingSpin->value(), resonator.value("dampingRatio", -1.0));
        number("medium.density", ui_->densitySpin->value(), medium.value("density", 0.0));
        number("medium.soundSpeed", ui_->soundSpeedSpin->value(), medium.value("soundSpeed", 0.0));
        if (!transducers.empty())
            number("transducers.0.poling", ui_->polingCombo->currentData().toInt(), transducers[0].value("poling", 1));
    }
    return out;
}

void ElectricBellPanel::apply()
{
    if (!controller_)
        return;
    const json c = changes();
    if (c.empty()) {
        status(tr("Nothing changed."));
        return;
    }
    json r = {{"operation", "describe"}, {"system", currentSystem().toStdString()}, {"changes", c}};
    auto described = controller_->evaluate(r);
    if (!described) {
        status(tr("Not applied: %1").arg(QString::fromStdString(described.message())));
        return;
    }
    if (auto s = controller_->setSystem(described.value()["definition"]); !s) {
        status(tr("Not applied: %1").arg(QString::fromStdString(s.message())));
        return;
    }
    status(tr("Applied %n change(s); run the model again to see their effect.", nullptr, int(c.size())));
}

json ElectricBellPanel::request(const char* operation) const
{
    json r = {{"operation", operation}, {"system", currentSystem().toStdString()}};
    r["fidelity"] = ui_->modelCombo->currentData().toString().toStdString();
    r["modes"] = ui_->modesSpin->value();
    r["radiation"] = ui_->radiationCheck->isChecked();
    return r;
}

void ElectricBellPanel::run()
{
    if (!controller_ || systems_.empty())
        return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const std::string analysis = ui_->analysisCombo->currentData().toString().toStdString();
    json r = request(analysis == "transient" ? "transient" : "harmonic");
    if (analysis == "transient") {
        r["duration"] = ui_->durationSpin->value() * 1e-3;
        r["samples"] = 400;
    }
    auto solved = controller_->evaluate(r);
    json ledger = request("ledger");
    ledger["analysis"] = analysis;
    if (analysis == "transient")
        ledger["duration"] = ui_->durationSpin->value() * 1e-3;
    auto accounted = solved ? controller_->evaluate(ledger) : resonant::Result<json>::failure(solved.message());
    QApplication::restoreOverrideCursor();
    if (!solved) {
        status(tr("Not solved: %1").arg(QString::fromStdString(solved.message())));
        return;
    }
    result_ = solved.value();
    if (accounted)
        result_["accounting"] = accounted.value()["result"];
    showResult(result_);
}

void ElectricBellPanel::showResult(const json& out)
{
    const json r = out.value("result", json::object());
    QStringList lines;
    lines << tr("Model: %1").arg(str(r, "fidelityStatement").isEmpty() ? str(out, "fidelity") : str(r, "fidelityStatement"));
    if (r.contains("powers")) {
        const json powers = r["powers"], mech = r.value("mechanical", json::object()), elec = r.value("electrical", json::object());
        lines << tr("Drive: %1").arg(quantity(r.value("frequency", json())));
        lines << tr("Tip deflection: %1").arg(quantity(mech.value("tipDisplacement", json()), 1e6, "um"));
        lines << tr("Voltage amplitude: %1").arg(quantity(elec.value("voltage", json())));
        lines << tr("Load power (average): %1, peak %2").arg(quantity(elec.value("averagePower", json()), 1e6, "uW"), quantity(elec.value("peakPower", json()), 1e6, "uW"));
        lines << tr("Sound's work on the face: %1").arg(quantity(powers.value("input", json()), 1e6, "uW"));
    } else if (r.contains("energies")) {
        const json e = r["energies"];
        lines << tr("Duration: %1").arg(quantity(r.value("duration", json())));
        lines << tr("Work of the sound: %1").arg(quantity(e.value("work", json()), 1e6, "uJ"));
        lines << tr("Energy in the load: %1").arg(quantity(e.value("useful", json()), 1e6, "uJ"));
        lines << tr("Load power: average %1, peak %2").arg(quantity(r.value("averageLoadPower", json()), 1e6, "uW"), quantity(r.value("peakLoadPower", json()), 1e6, "uW"));
    }
    for (const json& ratio : r.value("ratios", json::array()))
        lines << tr("%1: %2 (%3 over %4)").arg(str(ratio, "name"), number(ratio.value("value", 0.0)), str(ratio, "numerator"), str(ratio, "denominator"));
    lines << (r.value("verified", false) ? tr("Energy accounting: verified") : tr("Energy accounting: NOT verified"));
    for (const json& w : r.value("warnings", json::array()))
        lines << tr("Warning: %1").arg(QString::fromStdString(w.get<std::string>()));
    ui_->resultsText->setPlainText(lines.join('\n'));
    // The pathways and the balance.
    const json pathways = r.value("pathways", json::array());
    ui_->pathwayTable->setRowCount(int(pathways.size()));
    for (size_t i = 0; i < pathways.size(); ++i) {
        const json& p = pathways[i];
        setCell(ui_->pathwayTable, int(i), 0, str(p, "domain"));
        setCell(ui_->pathwayTable, int(i), 1, str(p, "name"));
        setCell(ui_->pathwayTable, int(i), 2, str(p, "role"));
        setCell(ui_->pathwayTable, int(i), 3, p.value("represented", false) && p["value"].is_number() ? number(p["value"].get<double>()) + " " + str(p, "unit") : tr("not computed"));
        setCell(ui_->pathwayTable, int(i), 4, str(p, "note"), str(p, "note"));
    }
    const json d = out.value("accounting", json::object()).value("diagnostics", json::object());
    QStringList balance;
    if (!d.empty()) {
        const QString unit = str(d, "unit");
        balance << tr("E_in %1 = stored %2 + useful %3 + dissipated %4 + outgoing %5 + residual %6 (%7)")
                       .arg(number(d.value("input", 0.0)), number(d.value("stored", 0.0)), number(d.value("useful", 0.0)), number(d.value("dissipated", 0.0)),
                            number(d.value("outgoing", 0.0)), number(d.value("residual", 0.0)), unit);
        balance << tr("Relative residual %1, tolerance %2 (%3): %4")
                       .arg(number(d.value("relativeResidual", 0.0), 3), number(d.value("tolerance", 0.0), 3), str(d, "toleranceBasis"),
                            d.value("withinTolerance", false) ? tr("within tolerance") : tr("FAILED"));
        for (const json& t : d.value("transfers", json::array()))
            balance << tr("Join %1 -> %2: residual %3 %4").arg(str(t, "from"), str(t, "to"), number(t.value("residual", 0.0), 3), unit);
    }
    ui_->balanceText->setPlainText(balance.join('\n'));
    status(tr("Solved: %1").arg(str(out, "fidelity")));
}

void ElectricBellPanel::validate()
{
    if (!controller_ || systems_.empty())
        return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    auto v = controller_->evaluate(request("validate"));
    QApplication::restoreOverrideCursor();
    if (!v) {
        status(tr("Not validated: %1").arg(QString::fromStdString(v.message())));
        return;
    }
    const json report = v.value()["result"];
    const json checks = report.value("checks", json::array());
    ui_->validationTable->setRowCount(int(checks.size()));
    for (size_t i = 0; i < checks.size(); ++i) {
        const json& c = checks[i];
        const bool applies = c.value("applicable", true);
        setCell(ui_->validationTable, int(i), 0, str(c, "title"), str(c, applies ? "reference" : "note"));
        setCell(ui_->validationTable, int(i), 1, str(c, "kind"));
        setCell(ui_->validationTable, int(i), 2, applies ? number(c.value("expected", 0.0), 6) + " " + str(c, "unit") : QString());
        setCell(ui_->validationTable, int(i), 3, applies ? number(c.value("computed", 0.0), 6) + " " + str(c, "unit") : QString());
        setCell(ui_->validationTable, int(i), 4, applies ? number(c.value("error", 0.0), 2) : QString());
        setCell(ui_->validationTable, int(i), 5, !applies ? tr("not applicable") : c.value("passed", false) ? tr("passed") : tr("FAILED"), str(c, "note"));
    }
    ui_->validationSummary->setText(str(report, "summary"));
}

void ElectricBellPanel::computeScene()
{
    if (!controller_ || systems_.empty())
        return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    json r = request("scene");
    auto s = controller_->evaluate(r);
    QApplication::restoreOverrideCursor();
    if (!s) {
        status(tr("No scene: %1").arg(QString::fromStdString(s.message())));
        return;
    }
    scene_ = s.value()["result"];
    showScene();
    status(tr("Scene: %1").arg(str(scene_, "fidelity")));
}

void ElectricBellPanel::showScene()
{
    const QStringList shown = [&] {
        QStringList d;
        if (ui_->acousticCheck->isChecked())
            d << "acoustic";
        if (ui_->mechanicalCheck->isChecked())
            d << "mechanical";
        if (ui_->piezoelectricCheck->isChecked())
            d << "piezoelectric";
        if (ui_->electricalCheck->isChecked())
            d << "electrical";
        if (ui_->energyCheck->isChecked())
            d << "energy";
        return d;
    }();
    const json items = scene_.value("items", json::array());
    ui_->sceneTable->setRowCount(0);
    for (const json& item : items) {
        if (!shown.contains(str(item, "domain")))
            continue;
        const int row = ui_->sceneTable->rowCount();
        ui_->sceneTable->insertRow(row);
        const json q = item.value("quantity", json::object());
        setCell(ui_->sceneTable, row, 0, str(item, "domain"));
        setCell(ui_->sceneTable, row, 1, str(item, "title"), str(item, "source"));
        setCell(ui_->sceneTable, row, 2, str(q, "name") + " [" + str(q, "unit") + "]");
        setCell(ui_->sceneTable, row, 3, str(item, "time"));
        setCell(ui_->sceneTable, row, 4, str(item, "presentation"));
    }
}

void ElectricBellPanel::status(const QString& text)
{
    ui_->statusLabel->setText(text);
}

int ElectricBellPanel::systemCount() const { return ui_->systemCombo->count(); }
QString ElectricBellPanel::currentSystem() const { return ui_->systemCombo->currentData().toString(); }
QPushButton* ElectricBellPanel::referenceButton() const { return ui_->referenceButton; }
QPushButton* ElectricBellPanel::applyButton() const { return ui_->applyButton; }
QPushButton* ElectricBellPanel::runButton() const { return ui_->runButton; }
QPushButton* ElectricBellPanel::validateButton() const { return ui_->validateButton; }
QPushButton* ElectricBellPanel::sceneButton() const { return ui_->sceneButton; }
void ElectricBellPanel::setLoadResistance(double ohm) { ui_->resistanceSpin->setValue(ohm * 1e-3); }
void ElectricBellPanel::setSourceFrequency(double hz) { ui_->frequencySpin->setValue(hz); }
void ElectricBellPanel::setAnalysis(const QString& analysis) { ui_->analysisCombo->setCurrentIndex(std::max(0, ui_->analysisCombo->findData(analysis))); }
QString ElectricBellPanel::resultsText() const { return ui_->resultsText->toPlainText(); }
int ElectricBellPanel::pathwayRows() const { return ui_->pathwayTable->rowCount(); }
QString ElectricBellPanel::pathwayCell(int row, int column) const
{
    auto* item = ui_->pathwayTable->item(row, column);
    return item ? item->text() : QString();
}
int ElectricBellPanel::validationRows() const { return ui_->validationTable->rowCount(); }
QString ElectricBellPanel::validationSummary() const { return ui_->validationSummary->text(); }
int ElectricBellPanel::sceneRows() const { return ui_->sceneTable->rowCount(); }
void ElectricBellPanel::showDomain(const QString& domain, bool shown)
{
    for (QCheckBox* box : {ui_->acousticCheck, ui_->mechanicalCheck, ui_->piezoelectricCheck, ui_->electricalCheck, ui_->energyCheck})
        if (box->text().compare(domain, Qt::CaseInsensitive) == 0)
            box->setChecked(shown);
}
QString ElectricBellPanel::statusText() const { return ui_->statusLabel->text(); }
