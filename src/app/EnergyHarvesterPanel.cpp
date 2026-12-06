#include "EnergyHarvesterPanel.h"

#include "EnergyHarvesterController.h"

#include "ui_EnergyHarvesterPanel.h"

#include <QApplication>
#include <QCursor>
#include <QListWidgetItem>
#include <QTableWidgetItem>

#include <cmath>
#include <map>

using nlohmann::json;

namespace {

QString number(double v, int digits = 4)
{
    return QString::number(v, 'g', digits);
}

QString str(const json& j, const char* key)
{
    if (!j.is_object() || !j.contains(key))
        return {};
    const json& v = j[key];
    if (v.is_string())
        return QString::fromStdString(v.get<std::string>());
    if (v.is_number_integer())
        return QString::number(v.get<long long>());
    return QString();
}

bool isQuantity(const json& q)
{
    return q.is_number() || (q.is_object() && (q.contains("value") || q.contains("amplitude")) && (q.contains("unit") || q.contains("amplitude")));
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

// A quantity {"value"|"amplitude", "unit"} or a number as text.
QString quantity(const json& q, const char* unit = nullptr)
{
    const QString u = unit ? QString::fromUtf8(unit) : (q.is_object() ? str(q, "unit") : QString());
    return number(valueOf(q)) + (u.isEmpty() ? QString() : " " + u);
}

void setCell(QTableWidget* t, int row, int column, const QString& text, const QString& tip = {}, bool editable = false)
{
    auto* item = new QTableWidgetItem(text);
    if (!tip.isEmpty())
        item->setToolTip(tip);
    if (!editable)
        item->setFlags(item->flags() & ~Qt::ItemIsEditable);
    t->setItem(row, column, item);
}

// The section a stage's parameters are edited in.
QString sectionOf(const std::string& stage)
{
    if (stage == "source" || stage == "boundary")
        return "environment";
    if (stage == "transducer" || stage == "load" || stage == "conditioning")
        return "circuit";
    return "structure";
}

}  // namespace

EnergyHarvesterPanel::EnergyHarvesterPanel(QWidget* parent) : QWidget(parent), ui_(std::make_unique<Ui::EnergyHarvesterPanel>())
{
    ui_->setupUi(this);
    ui_->analysisCombo->addItem(tr("Steady state at one frequency"), "harmonic");
    ui_->analysisCombo->addItem(tr("Frequency response (the power peaks)"), "frequency-response");
    ui_->analysisCombo->addItem(tr("Band of plane-wave noise"), "band");
    ui_->analysisCombo->addItem(tr("In time from rest"), "transient");
    ui_->analysisCombo->addItem(tr("Load sweep at one frequency"), "load-sweep");
    ui_->analysisCombo->addItem(tr("Coupled natural frequencies"), "natural-frequencies");
    ui_->fidelityCombo->addItem(tr("Reduced-order (one mode)"), "reduced-order");
    ui_->fidelityCombo->addItem(tr("Modal (behind a baffle or a housing)"), "modal");
    connect(ui_->deviceCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (!filling_)
            fillSections();
    });
    connect(ui_->referenceButton, &QPushButton::clicked, this, [this] {
        if (!controller_)
            return;
        if (auto s = controller_->addReference(); !s)
            status(QString::fromStdString(s.message()));
        else
            status(tr("REH-1, the reference device, is in the project."));
    });
    connect(ui_->applyButton, &QPushButton::clicked, this, &EnergyHarvesterPanel::apply);
    connect(ui_->runButton, &QPushButton::clicked, this, &EnergyHarvesterPanel::run);
    connect(ui_->sceneButton, &QPushButton::clicked, this, &EnergyHarvesterPanel::computeScene);
    connect(ui_->sceneShowButton, &QPushButton::clicked, this, [this] {
        const int row = ui_->sceneTable->currentRow();
        QTableWidgetItem* item = row >= 0 ? ui_->sceneTable->item(row, 1) : nullptr;
        QString why;
        if (!item)
            status(tr("Select a dataset of the scene to show it."));
        else if (!showDataset(item->data(Qt::UserRole).toString(), &why))
            status(tr("Not shown: %1").arg(why));
    });
    connect(ui_->keepRevisionButton, &QPushButton::clicked, this, &EnergyHarvesterPanel::keepRevision);
    connect(ui_->compareButton, &QPushButton::clicked, this, &EnergyHarvesterPanel::compare);
    connect(ui_->checkButton, &QPushButton::clicked, this, &EnergyHarvesterPanel::check);
    connect(ui_->replaceStageButton, &QPushButton::clicked, this, [this] { replaceStage(); });
    connect(ui_->stageCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (!filling_)
            fillStageForm();
    });
    connect(ui_->templateButton, &QPushButton::clicked, this, [this] { emit optimizationTemplateRequested(QStringLiteral("harvester.load-and-tuning")); });
    connect(ui_->openOptimizationButton, &QPushButton::clicked, this, &EnergyHarvesterPanel::optimizationPanelRequested);
    connect(ui_->openLaboratoryButton, &QPushButton::clicked, this, &EnergyHarvesterPanel::laboratoryPanelRequested);
    for (QCheckBox* box : {ui_->deviceCheck, ui_->acousticCheck, ui_->mechanicalCheck, ui_->piezoelectricCheck, ui_->electricalCheck, ui_->energyCheck})
        connect(box, &QCheckBox::toggled, this, &EnergyHarvesterPanel::showScene);
    connect(ui_->phaseSlider, &QSlider::valueChanged, this, [this](int v) {
        ui_->phaseValue->setText(tr("%1 deg").arg(v));
        showInstant();
    });
    connect(ui_->styleCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (!filling_ && !scene_.empty())
            computeScene();
    });
}

EnergyHarvesterPanel::~EnergyHarvesterPanel() = default;

void EnergyHarvesterPanel::setController(EnergyHarvesterController* controller)
{
    controller_ = controller;
    catalog_ = controller_ ? controller_->catalog() : json::object();
    filling_ = true;
    ui_->styleCombo->clear();
    for (const json& s : catalog_.value("presentationStyles", json::array())) {
        ui_->styleCombo->addItem(str(s, "title"), str(s, "id"));
        ui_->styleCombo->setItemData(ui_->styleCombo->count() - 1, str(s, "purpose"), Qt::ToolTipRole);
    }
    ui_->stageCombo->clear();
    for (const json& s : catalog_.value("stages", json::array()))
        ui_->stageCombo->addItem(QString::fromStdString(s.get<std::string>()), QString::fromStdString(s.get<std::string>()));
    filling_ = false;
    if (controller_)
        connect(controller_, &EnergyHarvesterController::modelChanged, this, &EnergyHarvesterPanel::refresh);
    refresh();
}

void EnergyHarvesterPanel::refresh()
{
    if (!controller_)
        return;
    const QString current = currentDevice();
    devices_ = controller_->devices();
    revisions_ = controller_->revisions();
    filling_ = true;
    ui_->deviceCombo->clear();
    for (const json& d : devices_) {
        const QString id = str(d, "id"), name = str(d, "name");
        ui_->deviceCombo->addItem(name.isEmpty() ? id : name + " (" + id + ")", id);
    }
    const int at = ui_->deviceCombo->findData(current);
    ui_->deviceCombo->setCurrentIndex(at >= 0 ? at : 0);
    filling_ = false;
    const bool any = !devices_.empty();
    for (QPushButton* b : {ui_->applyButton, ui_->runButton, ui_->sceneButton, ui_->keepRevisionButton, ui_->compareButton, ui_->checkButton,
                           ui_->replaceStageButton, ui_->templateButton})
        b->setEnabled(any);
    if (!any)
        status(tr("The project holds no energy harvester: add the reference device to start."));
    fillSections();
}

json EnergyHarvesterPanel::device() const
{
    const QString id = currentDevice();
    for (const json& d : devices_)
        if (str(d, "id") == id)
            return d;
    return json::object();
}

void EnergyHarvesterPanel::fillSections()
{
    fillDesigns();
    fillOptimization();
    fillValidation();
    if (!controller_ || device().empty())
        return;
    // The stages with their models, and what the definition gives.
    auto described = controller_->evaluate({{"operation", "describe"}, {"device", currentDevice().toStdString()}});
    if (!described) {
        status(tr("The device cannot be described: %1").arg(QString::fromStdString(described.message())));
        return;
    }
    const json r = described.value()["result"];
    const json stages = r.value("stages", json::array());
    ui_->stageTable->setRowCount(int(stages.size()));
    for (size_t i = 0; i < stages.size(); ++i) {
        const json& s = stages[i];
        setCell(ui_->stageTable, int(i), 0, str(s, "stage"));
        setCell(ui_->stageTable, int(i), 1, str(s, "kind"));
        setCell(ui_->stageTable, int(i), 2, str(s, "model"));
        setCell(ui_->stageTable, int(i), 3, str(s, "fidelity"));
        setCell(ui_->stageTable, int(i), 4, str(s, "statement"), str(s, "statement"));
    }
    fillParameters(r.value("parameters", json::array()));
    const json incident = r.value("incident", json::object()), aperture = r.value("aperture", json::object());
    QStringList lines;
    lines << tr("Incident: %1 at %2, %3 (%4)")
                 .arg(quantity(incident.value("pressureRms", json())), quantity(incident.value("frequency", json())),
                      quantity(incident.value("soundPressureLevel", json())), incident.value("planeWave", false) ? tr("a plane wave") : tr("not a plane wave"));
    lines << tr("Active intensity into the aperture: %1; wavelength %2").arg(quantity(incident.value("intensity", json())), quantity(incident.value("wavelength", json())));
    lines << tr("Aperture: %1, %2; power on its area %3").arg(str(aperture, "kind"), quantity(aperture.value("area", json())), quantity(aperture.value("incidentPower", json())));
    lines << (aperture.value("availableKnown", false)
                  ? tr("Available power (a compact aperture's): %1, effective area at most %2")
                        .arg(quantity(aperture.value("availablePower", json())), quantity(aperture.value("maximumEffectiveArea", json())))
                  : tr("Available power: not known for this aperture"));
    lines << tr("Model: %1").arg(str(r, "fidelityStatement"));
    ui_->environmentText->setPlainText(lines.join('\n'));
    auto forms = controller_->evaluate({{"operation", "stages"}, {"device", currentDevice().toStdString()}});
    stages_ = forms ? forms.value()["result"] : json::object();
    fillStageForm();
    // The revisions of this device.
    ui_->revisionTable->setRowCount(0);
    for (const json& rev : revisions_) {
        if (str(rev.value("device", json::object()), "id") != currentDevice())
            continue;
        const int row = ui_->revisionTable->rowCount();
        ui_->revisionTable->insertRow(row);
        setCell(ui_->revisionTable, row, 0, str(rev, "id"));
        setCell(ui_->revisionTable, row, 1, str(rev, "label"));
        setCell(ui_->revisionTable, row, 2, str(rev, "parent"));
        setCell(ui_->revisionTable, row, 3, str(rev, "provenance"));
    }
}

void EnergyHarvesterPanel::fillParameters(const json& parameters)
{
    filling_ = true;
    std::map<QString, QTableWidget*> tables = {{"environment", ui_->environmentTable}, {"structure", ui_->structureTable}, {"circuit", ui_->circuitTable}};
    for (auto& [name, t] : tables)
        t->setRowCount(0);
    for (const json& p : parameters) {
        QTableWidget* t = tables[sectionOf(p.value("stage", std::string()))];
        const int row = t->rowCount();
        t->insertRow(row);
        const QString path = str(p, "path");
        setCell(t, row, 0, str(p, "label"), path);
        const double value = p.value("value", 0.0);
        auto* v = new QTableWidgetItem(QString::number(value, 'g', 10));
        v->setData(Qt::UserRole, value);
        v->setData(Qt::UserRole + 1, path);
        v->setToolTip(tr("Edit and apply; the definition's value is %1").arg(QString::number(value, 'g', 10)));
        t->setItem(row, 1, v);
        setCell(t, row, 2, str(p, "unit"));
        setCell(t, row, 3, str(p, "basis"), str(p, "source"));
    }
    filling_ = false;
}

void EnergyHarvesterPanel::fillStageForm()
{
    const std::string stage = ui_->stageCombo->currentData().toString().toStdString();
    ui_->stageEdit->setPlainText(stages_.contains(stage) ? QString::fromStdString(stages_[stage].dump(2)) : QString());
}

void EnergyHarvesterPanel::fillDesigns()
{
    ui_->designList->clear();
    for (const json& d : devices_) {
        if (str(d, "id") == currentDevice())
            continue;
        auto* item = new QListWidgetItem(tr("Device %1").arg(str(d, "name").isEmpty() ? str(d, "id") : str(d, "name")));
        item->setData(Qt::UserRole, QString::fromStdString(json{{"device", d.value("id", std::string())}, {"id", d.value("id", std::string())}}.dump()));
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Unchecked);
        ui_->designList->addItem(item);
    }
    for (const json& r : revisions_) {
        auto* item = new QListWidgetItem(tr("Revision %1: %2").arg(str(r, "id"), str(r, "label")));
        item->setData(Qt::UserRole, QString::fromStdString(json{{"revision", r.value("id", std::string())}, {"id", r.value("id", std::string())}}.dump()));
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Unchecked);
        ui_->designList->addItem(item);
    }
}

void EnergyHarvesterPanel::fillOptimization()
{
    if (!controller_)
        return;
    const json problems = controller_->optimizationProblems(), runs = controller_->optimizationRuns();
    ui_->runTable->setRowCount(0);
    for (const json& p : problems) {
        bool any = false;
        for (const json& r : runs) {
            if (str(r, "problem") != str(p, "id"))
                continue;
            any = true;
            const int row = ui_->runTable->rowCount();
            ui_->runTable->insertRow(row);
            setCell(ui_->runTable, row, 0, str(p, "name"), str(p, "id"));
            setCell(ui_->runTable, row, 1, str(r, "id"), str(r, "termination"));
            setCell(ui_->runTable, row, 2, QString::number(r.value("candidates", 0)));
            QStringList best;
            for (const json& v : r.value("bestValues", json::array()))
                best << number(v.get<double>());
            setCell(ui_->runTable, row, 3, str(r, "best") + (best.isEmpty() ? QString() : " (" + best.join(", ") + ")"));
            QStringList history;
            for (const json& c : r.value("history", json::array())) {
                const json o = c.value("objectives", json::array());
                history << (o.empty() ? QStringLiteral("-") : number(o[0].get<double>(), 3)) + (c.value("feasible", false) ? QString() : QStringLiteral("x"));
            }
            setCell(ui_->runTable, row, 4, history.join(' '), tr("The first objective of each candidate in the order evaluated; x: infeasible"));
        }
        if (!any) {
            const int row = ui_->runTable->rowCount();
            ui_->runTable->insertRow(row);
            setCell(ui_->runTable, row, 0, str(p, "name"), str(p, "id"));
            setCell(ui_->runTable, row, 1, tr("not run yet"));
        }
    }
}

void EnergyHarvesterPanel::fillValidation()
{
    // What the laboratory's records say about the device against experiment: its calibrations and their validations,
    // each with whether its data were synthetic.
    ui_->labTable->setRowCount(0);
    if (!controller_ || device().empty()) {
        ui_->experimentStatus->setText(tr("No device."));
        return;
    }
    const json s = controller_->validationStatus(currentDevice().toStdString());
    ui_->experimentStatus->setText(tr("Against experiment: %1").arg(str(s, "status")));
    auto row = [&](const QString& kind, const json& r) {
        const int n = ui_->labTable->rowCount();
        ui_->labTable->insertRow(n);
        QStringList datasets;
        for (const json& d : r.value("datasets", json::array()))
            if (d.is_string())
                datasets << QString::fromStdString(d.get<std::string>());
        setCell(ui_->labTable, n, 0, kind);
        setCell(ui_->labTable, n, 1, str(r, "id"));
        setCell(ui_->labTable, n, 2, str(r, "status"));
        setCell(ui_->labTable, n, 3, datasets.join(", "));
        setCell(ui_->labTable, n, 4, r.value("synthetic", false) ? tr("synthetic (not a measurement)") : tr("measured"));
    };
    for (const json& c : s.value("calibrations", json::array()))
        row(tr("calibration"), c);
    for (const json& v : s.value("validations", json::array()))
        row(tr("validation"), v);
}

json EnergyHarvesterPanel::request(const char* operation) const
{
    json r = {{"operation", operation}, {"device", currentDevice().toStdString()}};
    if (ui_->frequencySpin->value() > 0.0)
        r["frequencyHz"] = ui_->frequencySpin->value();
    if (ui_->startSpin->value() > 0.0)
        r["startHz"] = ui_->startSpin->value();
    if (ui_->endSpin->value() > 0.0)
        r["endHz"] = ui_->endSpin->value();
    r["points"] = ui_->pointsSpin->value();
    r["fidelity"] = ui_->fidelityCombo->currentData().toString().toStdString();
    r["resistancesAtFrequency"] = ui_->resistancesCheck->isChecked();
    return r;
}

QString EnergyHarvesterPanel::provenance(const json& out) const
{
    return tr("Device %1, revision %2; %3; settings %4")
        .arg(str(out, "device"), str(out, "revision"), str(out, "fidelity").isEmpty() ? tr("no model fidelity") : str(out, "fidelity"),
             QString::fromStdString(out.value("configuration", json::object()).dump()));
}

void EnergyHarvesterPanel::apply()
{
    if (!controller_ || device().empty())
        return;
    json changes = json::object();
    for (QTableWidget* t : {ui_->environmentTable, ui_->structureTable, ui_->circuitTable})
        for (int row = 0; row < t->rowCount(); ++row) {
            auto* item = t->item(row, 1);
            if (!item)
                continue;
            bool ok = false;
            const double now = item->text().toDouble(&ok), was = item->data(Qt::UserRole).toDouble();
            if (!ok) {
                status(tr("Not applied: '%1' is not a number").arg(item->text()));
                return;
            }
            if (std::abs(now - was) > 1e-12 * std::max(std::abs(now), std::abs(was)) + 1e-300)
                changes[item->data(Qt::UserRole + 1).toString().toStdString()] = now;
        }
    if (changes.empty()) {
        status(tr("Nothing changed."));
        return;
    }
    auto described = controller_->evaluate({{"operation", "describe"}, {"device", currentDevice().toStdString()}, {"changes", changes}});
    if (!described) {
        status(tr("Not applied: %1").arg(QString::fromStdString(described.message())));
        return;
    }
    if (auto s = controller_->setDevice(described.value()["definition"]); !s) {
        status(tr("Not applied: %1").arg(QString::fromStdString(s.message())));
        return;
    }
    status(tr("Applied %n change(s) as one undoable change; run the model again to see their effect.", nullptr, int(changes.size())));
}

bool EnergyHarvesterPanel::replaceStage()
{
    if (!controller_ || device().empty())
        return false;
    const std::string stage = ui_->stageCombo->currentData().toString().toStdString();
    const json form = json::parse(ui_->stageEdit->toPlainText().toStdString(), nullptr, false);
    if (form.is_discarded() || !form.is_object()) {
        status(tr("Not replaced: the stage's form is not a JSON object"));
        return false;
    }
    auto described = controller_->evaluate({{"operation", "describe"}, {"device", currentDevice().toStdString()}, {"stages", {{stage, form}}}});
    if (!described) {
        status(tr("Not replaced: %1").arg(QString::fromStdString(described.message())));
        return false;
    }
    if (auto s = controller_->setDevice(described.value()["definition"]); !s) {
        status(tr("Not replaced: %1").arg(QString::fromStdString(s.message())));
        return false;
    }
    status(tr("The %1 stage is replaced (an undoable change).").arg(QString::fromStdString(stage)));
    return true;
}

void EnergyHarvesterPanel::keepRevision()
{
    if (!controller_ || device().empty())
        return;
    // A new id from the device's own and the revisions it has; the parent is its latest.
    const std::string id = currentDevice().toStdString();
    std::string parent;
    int count = 0;
    for (const json& r : revisions_)
        if (str(r.value("device", json::object()), "id") == currentDevice()) {
            ++count;
            parent = r.value("id", std::string());
        }
    std::string revision;
    for (int n = count + 1;; ++n) {
        revision = id + "-r" + std::to_string(n);
        bool taken = false;
        for (const json& r : revisions_)
            taken = taken || r.value("id", std::string()) == revision;
        if (!taken)
            break;
    }
    const QString label = ui_->revisionEdit->text().trimmed();
    json r = {{"id", revision}, {"label", label.isEmpty() ? revision : label.toStdString()}, {"device", id}, {"parent", parent},
              {"provenance", parent.empty() ? "original" : "manual edit"}};
    if (auto s = controller_->keepRevision(r); !s) {
        status(tr("Not kept: %1").arg(QString::fromStdString(s.message())));
        return;
    }
    status(tr("Revision %1 kept with its provenance.").arg(QString::fromStdString(revision)));
}

void EnergyHarvesterPanel::run()
{
    if (!controller_ || device().empty())
        return;
    const std::string analysis = ui_->analysisCombo->currentData().toString().toStdString();
    json r = request(analysis.c_str());
    if (analysis == "transient") {
        r["duration"] = ui_->durationSpin->value() * 1e-3;
        r["samples"] = 400;
        r["series"] = false;
    } else if (analysis == "band") {
        r["pressureRms"] = ui_->bandSpin->value();
    } else if (analysis == "load-sweep") {
        const double R = device().value("system", json::object()).value("circuit", json::object()).value("resistance", 0.0);
        json loads = json::array();
        for (int i = 0; i <= 40; ++i)
            loads.push_back(R * std::pow(10.0, -1.0 + i / 20.0));
        r["resistances"] = loads;
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    auto solved = controller_->evaluate(r);
    QApplication::restoreOverrideCursor();
    if (!solved) {
        status(tr("Not solved: %1").arg(QString::fromStdString(solved.message())));
        return;
    }
    result_ = solved.value();
    showResult(result_);
}

void EnergyHarvesterPanel::showResult(const json& out)
{
    const json r = out.value("result", json::object());
    QStringList lines;
    lines << provenance(out);
    const std::string op = out.value("operation", std::string());
    if (op == "harmonic") {
        const json incident = r.value("incident", json::object()), powers = r.value("powers", json::object());
        lines << tr("Frequency: %1; collector: %2").arg(quantity(r.value("frequency", json())), str(r, "collector"));
        lines << tr("Incident pressure (peak): %1; intensity %2").arg(quantity(incident.value("pressure", json())), quantity(incident.value("intensity", json())));
        lines << tr("Available power: %1").arg(incident.value("availableKnown", false) ? quantity(incident.value("availablePower", json())) : tr("not known"));
        for (const auto& [key, label] : std::vector<std::pair<const char*, QString>>{{"apertureWork", tr("Work of the sound at the aperture")},
                                                                                       {"reradiated", tr("Re-radiated")},
                                                                                       {"absorbed", tr("Absorbed")},
                                                                                       {"viscousLoss", tr("Neck's viscous loss")},
                                                                                       {"structureLoss", tr("Lost in the structure")},
                                                                                       {"mechanicalInput", tr("Into the cantilevers")},
                                                                                       {"structuralLoss", tr("Structural damping")},
                                                                                       {"transferred", tr("Converted to electrical")},
                                                                                       {"loadPower", tr("Load power (time-averaged)")}})
            if (powers.contains(key))
                lines << tr("%1: %2").arg(label, quantity(powers[key]));
        const json resonators = r.value("resonators", json::array());
        if (!resonators.empty()) {
            const json& c = resonators[0];
            lines << tr("Tip deflection: %1; voltage amplitude %2").arg(quantity(c.value("tipDisplacement", json()), "m"), quantity(c.value("voltage", json()), "V"));
        }
        for (const json& ratio : r.value("ratios", json::array()))
            lines << tr("%1: %2 (%3 over %4)").arg(str(ratio, "name"), number(ratio.value("value", 0.0)), str(ratio, "numerator"), str(ratio, "denominator"));
        lines << (r.value("verified", false) ? tr("Energy accounting: every stage and join verified") : tr("Energy accounting: NOT verified"));
    } else {
        // Every scalar the result states, with its unit.
        for (const auto& [key, value] : r.items()) {
            if (isQuantity(value))
                lines << QString::fromStdString(key) + ": " + quantity(value);
            else if (value.is_boolean())
                lines << QString::fromStdString(key) + ": " + (value.get<bool>() ? tr("yes") : tr("no"));
            else if (value.is_string())
                lines << QString::fromStdString(key) + ": " + QString::fromStdString(value.get<std::string>());
            else if (value.is_array() && !value.empty() && value.size() <= 12 && value[0].is_number()) {
                QStringList v;
                for (const json& x : value)
                    v << number(x.get<double>());
                lines << QString::fromStdString(key) + ": " + v.join(", ");
            }
        }
    }
    for (const json& w : r.value("warnings", json::array()))
        if (w.is_string())
            lines << tr("Warning: %1").arg(QString::fromStdString(w.get<std::string>()));
    ui_->resultsText->setPlainText(lines.join('\n'));
    // The chain's stages and joins.
    const json chain = r.value("chain", json::object());
    ui_->chainTable->setRowCount(0);
    for (const json& s : chain.value("stages", json::array())) {
        const int row = ui_->chainTable->rowCount();
        ui_->chainTable->insertRow(row);
        setCell(ui_->chainTable, row, 0, str(s, "stage"));
        setCell(ui_->chainTable, row, 3, str(s, "status") + tr(", residual %1 W").arg(number(s.value("residual", 0.0), 3)));
    }
    for (const json& l : chain.value("links", json::array())) {
        const int row = ui_->chainTable->rowCount();
        ui_->chainTable->insertRow(row);
        setCell(ui_->chainTable, row, 0, str(l, "from") + " -> " + str(l, "to"), str(l, "note"));
        setCell(ui_->chainTable, row, 1, number(l.value("leaving", 0.0)) + " W");
        setCell(ui_->chainTable, row, 2, number(l.value("entering", 0.0)) + " W");
        setCell(ui_->chainTable, row, 3, l.value("joined", false) ? tr("joined") : tr("NOT joined"));
    }
    ui_->sections->setCurrentWidget(ui_->resultsTab);
    status(tr("Solved: %1").arg(str(out, "fidelity")));
}

void EnergyHarvesterPanel::computeScene()
{
    if (!controller_ || device().empty())
        return;
    json r = request("scene");
    r["style"] = ui_->styleCombo->currentData().toString().toStdString();
    r["gridSamples"] = 21;
    r["values"] = true;  // the datasets themselves, for the viewport
    QApplication::setOverrideCursor(Qt::WaitCursor);
    auto s = controller_->evaluate(r);
    QApplication::restoreOverrideCursor();
    if (!s) {
        status(tr("No scene: %1").arg(QString::fromStdString(s.message())));
        return;
    }
    scene_ = s.value()["result"];
    sceneFrequency_ = valueOf(scene_.value("frequency", json()));
    ui_->sceneShowButton->setEnabled(true);
    showScene();
    showInstant();
    status(tr("Scene at %1 Hz: %2").arg(number(sceneFrequency_), str(scene_, "fidelity")));
}

void EnergyHarvesterPanel::showScene()
{
    QStringList shown;
    for (QCheckBox* box : {ui_->deviceCheck, ui_->acousticCheck, ui_->mechanicalCheck, ui_->piezoelectricCheck, ui_->electricalCheck, ui_->energyCheck})
        if (box->isChecked())
            shown << box->text().toLower();
    std::map<std::string, json> encodings;
    for (const json& e : scene_.value("encodings", json::array()))
        encodings[e.value("id", std::string())] = e;
    ui_->sceneTable->setRowCount(0);
    for (const json& item : scene_.value("items", json::array())) {
        if (!shown.contains(str(item, "domain")))
            continue;
        const int row = ui_->sceneTable->rowCount();
        ui_->sceneTable->insertRow(row);
        const json q = item.value("quantity", json::object());
        const json e = encodings[item.value("id", std::string())];
        setCell(ui_->sceneTable, row, 0, str(item, "domain"));
        setCell(ui_->sceneTable, row, 1, str(item, "title"), str(item, "id"));
        ui_->sceneTable->item(row, 1)->setData(Qt::UserRole, str(item, "id"));
        setCell(ui_->sceneTable, row, 2, str(q, "name") + " [" + str(q, "unit") + "]");
        setCell(ui_->sceneTable, row, 3, str(e, "encoding"), str(item, "presentation"));
        setCell(ui_->sceneTable, row, 4, str(e, "meaning"), str(e, "meaning"));
    }
}

bool EnergyHarvesterPanel::showDataset(const QString& id, QString* why)
{
    const auto fail = [&](const QString& text) {
        if (why)
            *why = text;
        return false;
    };
    if (!controller_ || scene_.is_null() || !scene_.contains("items"))
        return fail(tr("compute the scene first"));
    auto shown = controller_->showInViewport(scene_, id);
    if (!shown)
        return fail(QString::fromStdString(shown.message()));
    if (!shown.value().contains(QStringLiteral("harvester/") + id))
        return fail(tr("the scene has no dataset '%1'").arg(id));
    status(tr("%1 shown in the viewport (%2 datasets registered)").arg(controller_->shownLayerName(id)).arg(shown.value().size()));
    return true;
}

void EnergyHarvesterPanel::showInstant()
{
    if (!controller_ || device().empty() || !(sceneFrequency_ > 0.0))
        return;
    json r = request("state");
    r["frequencyHz"] = sceneFrequency_;
    r["phaseDeg"] = ui_->phaseSlider->value();
    auto s = controller_->evaluate(r);
    if (!s) {
        status(tr("No state: %1").arg(QString::fromStdString(s.message())));
        return;
    }
    const json values = s.value()["result"].value("values", json::array());
    ui_->instantTable->setRowCount(int(values.size()));
    for (size_t i = 0; i < values.size(); ++i) {
        const json& v = values[i];
        setCell(ui_->instantTable, int(i), 0, str(v, "domain"));
        setCell(ui_->instantTable, int(i), 1, str(v, "label"), str(v, "id"));
        setCell(ui_->instantTable, int(i), 2, number(v.value("value", 0.0)) + " " + str(v, "unit"));
        setCell(ui_->instantTable, int(i), 3, v.contains("average") ? number(v.value("average", 0.0)) + " " + str(v, "unit") : QString());
    }
}

void EnergyHarvesterPanel::check()
{
    if (!controller_ || device().empty())
        return;
    json r = request("diagnostics");
    QApplication::setOverrideCursor(Qt::WaitCursor);
    auto d = controller_->evaluate(r);
    QApplication::restoreOverrideCursor();
    if (!d) {
        status(tr("Not checked: %1").arg(QString::fromStdString(d.message())));
        return;
    }
    const json x = d.value()["result"];
    const json checks = x.value("checks", json::array());
    ui_->checkTable->setRowCount(int(checks.size()));
    for (size_t i = 0; i < checks.size(); ++i) {
        const json& c = checks[i];
        setCell(ui_->checkTable, int(i), 0, str(c, "name"), str(c, "detail"));
        setCell(ui_->checkTable, int(i), 1, str(c, "status"));
        setCell(ui_->checkTable, int(i), 2, number(c.value("value", 0.0), 3) + " " + str(c, "unit"));
        setCell(ui_->checkTable, int(i), 3, number(c.value("tolerance", 0.0), 3));
        setCell(ui_->checkTable, int(i), 4, str(c, "basis"), str(c, "basis"));
    }
    ui_->validationSummary->setText(str(x, "statement") + " (" + provenance(d.value()) + ")");
}

void EnergyHarvesterPanel::compare()
{
    if (!controller_ || device().empty())
        return;
    json designs = json::array();
    for (int i = 0; i < ui_->designList->count(); ++i) {
        auto* item = ui_->designList->item(i);
        if (item->checkState() == Qt::Checked)
            designs.push_back(json::parse(item->data(Qt::UserRole).toString().toStdString()));
    }
    if (designs.empty()) {
        status(tr("Tick at least one device or revision to compare with."));
        return;
    }
    json r = request("compare");
    r["designs"] = designs;
    r["label"] = device().value("name", currentDevice().toStdString());
    const double f = device().value("system", json::object()).value("source", json::object()).value("frequency", 0.0);
    if (!r.contains("startHz"))
        r["startHz"] = 0.7 * f;
    if (!r.contains("endHz"))
        r["endHz"] = 1.3 * f;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    auto c = controller_->evaluate(r);
    QApplication::restoreOverrideCursor();
    if (!c) {
        status(tr("Not compared: %1").arg(QString::fromStdString(c.message())));
        return;
    }
    const json rows = c.value()["result"].value("designs", json::array());
    ui_->comparisonTable->setRowCount(int(rows.size()));
    for (size_t i = 0; i < rows.size(); ++i) {
        const json& d = rows[i];
        const json g = d.value("gain", json::object());
        setCell(ui_->comparisonTable, int(i), 0, str(d, "label"), str(d, "id"));
        setCell(ui_->comparisonTable, int(i), 1, quantity(d.value("powerResonance", json())));
        setCell(ui_->comparisonTable, int(i), 2, quantity(d.value("loadPower", json())));
        setCell(ui_->comparisonTable, int(i), 3, quantity(d.value("bandwidth", json())), str(d, "bandwidthBasis"));
        setCell(ui_->comparisonTable, int(i), 4, number(d.value("overallEfficiency", 0.0)));
        setCell(ui_->comparisonTable, int(i), 5, quantity(d.value("mass", json())));
        setCell(ui_->comparisonTable, int(i), 6,
                tr("%1 = %2 x %3 x %4 x %5 x %6")
                    .arg(number(g.value("overall", 0.0), 3), number(g.value("availability", 0.0), 3), number(g.value("collection", 0.0), 3),
                         number(g.value("coupling", 0.0), 3), number(g.value("conversion", 0.0), 3), number(g.value("delivery", 0.0), 3)),
                str(d, "attribution"));
    }
    status(tr("Compared %n design(s) with the selected device (%1)", nullptr, int(designs.size())).arg(provenance(c.value())));
}

void EnergyHarvesterPanel::status(const QString& text)
{
    ui_->statusLabel->setText(text);
}

QTableWidget* EnergyHarvesterPanel::table(const QString& name) const
{
    static const std::map<QString, QTableWidget* Ui::EnergyHarvesterPanel::*> tables = {
        {"stage", &Ui::EnergyHarvesterPanel::stageTable},         {"environment", &Ui::EnergyHarvesterPanel::environmentTable},
        {"structure", &Ui::EnergyHarvesterPanel::structureTable}, {"circuit", &Ui::EnergyHarvesterPanel::circuitTable},
        {"chain", &Ui::EnergyHarvesterPanel::chainTable},         {"scene", &Ui::EnergyHarvesterPanel::sceneTable},
        {"instant", &Ui::EnergyHarvesterPanel::instantTable},     {"run", &Ui::EnergyHarvesterPanel::runTable},
        {"check", &Ui::EnergyHarvesterPanel::checkTable},         {"comparison", &Ui::EnergyHarvesterPanel::comparisonTable},
        {"revision", &Ui::EnergyHarvesterPanel::revisionTable},   {"lab", &Ui::EnergyHarvesterPanel::labTable}};
    const auto it = tables.find(name);
    return it == tables.end() ? nullptr : (*ui_).*(it->second);
}

int EnergyHarvesterPanel::deviceCount() const { return ui_->deviceCombo->count(); }
QString EnergyHarvesterPanel::currentDevice() const { return ui_->deviceCombo->currentData().toString(); }
QStringList EnergyHarvesterPanel::sectionTitles() const
{
    QStringList t;
    for (int i = 0; i < ui_->sections->count(); ++i)
        t << ui_->sections->tabText(i);
    return t;
}
void EnergyHarvesterPanel::showSection(int index) { ui_->sections->setCurrentIndex(index); }
bool EnergyHarvesterPanel::showSection(const QString& title)
{
    for (int i = 0; i < ui_->sections->count(); ++i)
        if (ui_->sections->tabText(i).contains(title, Qt::CaseInsensitive)) {
            ui_->sections->setCurrentIndex(i);
            return true;
        }
    return false;
}
bool EnergyHarvesterPanel::selectDevice(const QString& id)
{
    const int at = ui_->deviceCombo->findData(id);
    if (at < 0)
        return false;
    ui_->deviceCombo->setCurrentIndex(at);
    return true;
}
int EnergyHarvesterPanel::designRow(const QString& id) const
{
    for (int i = 0; i < ui_->designList->count(); ++i) {
        const json d = json::parse(ui_->designList->item(i)->data(Qt::UserRole).toString().toStdString(), nullptr, false);
        if (!d.is_discarded() && QString::fromStdString(d.value("id", std::string())) == id)
            return i;
    }
    return -1;
}
QPushButton* EnergyHarvesterPanel::referenceButton() const { return ui_->referenceButton; }
QPushButton* EnergyHarvesterPanel::applyButton() const { return ui_->applyButton; }
QPushButton* EnergyHarvesterPanel::runButton() const { return ui_->runButton; }
QPushButton* EnergyHarvesterPanel::sceneButton() const { return ui_->sceneButton; }
QPushButton* EnergyHarvesterPanel::keepRevisionButton() const { return ui_->keepRevisionButton; }
QPushButton* EnergyHarvesterPanel::compareButton() const { return ui_->compareButton; }
QPushButton* EnergyHarvesterPanel::checkButton() const { return ui_->checkButton; }
QPushButton* EnergyHarvesterPanel::templateButton() const { return ui_->templateButton; }
bool EnergyHarvesterPanel::setParameter(const QString& path, double value)
{
    for (QTableWidget* t : {ui_->environmentTable, ui_->structureTable, ui_->circuitTable})
        for (int row = 0; row < t->rowCount(); ++row)
            if (auto* item = t->item(row, 1); item && item->data(Qt::UserRole + 1).toString() == path) {
                item->setText(QString::number(value, 'g', 12));
                return true;
            }
    return false;
}
void EnergyHarvesterPanel::setAnalysis(const QString& analysis) { ui_->analysisCombo->setCurrentIndex(std::max(0, ui_->analysisCombo->findData(analysis))); }
void EnergyHarvesterPanel::setFrequency(double hz) { ui_->frequencySpin->setValue(hz); }
void EnergyHarvesterPanel::setRange(double startHz, double endHz, int points)
{
    ui_->startSpin->setValue(startHz);
    ui_->endSpin->setValue(endHz);
    ui_->pointsSpin->setValue(points);
}
void EnergyHarvesterPanel::setStyle(const QString& style) { ui_->styleCombo->setCurrentIndex(std::max(0, ui_->styleCombo->findData(style))); }
void EnergyHarvesterPanel::setPhase(int degrees) { ui_->phaseSlider->setValue(degrees); }
void EnergyHarvesterPanel::setRevisionLabel(const QString& label) { ui_->revisionEdit->setText(label); }
void EnergyHarvesterPanel::setStageForm(const QString& stage, const QString& form)
{
    ui_->stageCombo->setCurrentIndex(std::max(0, ui_->stageCombo->findData(stage)));
    ui_->stageEdit->setPlainText(form);
}
void EnergyHarvesterPanel::checkDesign(int row, bool checked)
{
    if (auto* item = ui_->designList->item(row))
        item->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
}
int EnergyHarvesterPanel::designRows() const { return ui_->designList->count(); }
QString EnergyHarvesterPanel::resultsText() const { return ui_->resultsText->toPlainText(); }
int EnergyHarvesterPanel::rows(const QString& name) const
{
    QTableWidget* t = table(name);
    return t ? t->rowCount() : -1;
}
QString EnergyHarvesterPanel::cell(const QString& name, int row, int column) const
{
    QTableWidget* t = table(name);
    auto* item = t ? t->item(row, column) : nullptr;
    return item ? item->text() : QString();
}
QString EnergyHarvesterPanel::statusText() const { return ui_->statusLabel->text(); }
QString EnergyHarvesterPanel::validationSummary() const { return ui_->validationSummary->text(); }
QString EnergyHarvesterPanel::experimentStatus() const { return ui_->experimentStatus->text(); }
