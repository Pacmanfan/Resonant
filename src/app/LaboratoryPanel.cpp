#include "LaboratoryPanel.h"

#include "LaboratoryController.h"
#include "PlotWidget.h"

#include "ui_LaboratoryPanel.h"

#include <QCheckBox>
#include <QHeaderView>
#include <QPushButton>
#include <QSignalBlocker>

#include <cmath>

using nlohmann::json;
using resonant::Result;

namespace {

QString text(const json& v, const char* key)
{
    return QString::fromStdString(v.is_object() ? v.value(key, std::string()) : std::string());
}

QString number(double v)
{
    return QString::number(v, 'g', 5);
}

QVector<double> vec(const json& a)
{
    QVector<double> out;
    if (a.is_array())
        for (const json& x : a)
            out.push_back(x.is_number() ? x.get<double>() : std::nan(""));
    return out;
}

// The last segment of a parameter id ("mat-x.thermal.thermalConductivity" -> "thermalConductivity").
QString shortName(const std::string& id)
{
    const auto dot = id.rfind('.');
    return QString::fromStdString(dot == std::string::npos ? id : id.substr(dot + 1));
}

const QColor kBand(150, 150, 150);

}  // namespace

LaboratoryPanel::LaboratoryPanel(QWidget* parent) : QWidget(parent), ui_(std::make_unique<Ui::LaboratoryPanel>())
{
    ui_->setupUi(this);
    ui_->kindCombo->addItem(tr("Frequency response"), QStringLiteral("response"));
    ui_->kindCombo->addItem(tr("Transient"), QStringLiteral("transient"));
    ui_->kindCombo->addItem(tr("Sweep (values over a swept quantity)"), QStringLiteral("sweep"));
    ui_->kindCombo->addItem(tr("Resonance"), QStringLiteral("resonance"));
    ui_->observableCombo->addItem(tr("Magnitude"), QStringLiteral("magnitude"));
    ui_->observableCombo->addItem(tr("Real and imaginary parts"), QStringLiteral("real-imag"));
    ui_->observableCombo->addItem(tr("Values"), QStringLiteral("value"));
    for (QTableWidget* t : {ui_->issuesTable, ui_->parameterTable, ui_->estimateTable}) {
        t->horizontalHeader()->setStretchLastSection(true);
        t->verticalHeader()->setVisible(false);
    }
    ui_->issuesTable->setColumnCount(5);
    ui_->issuesTable->setHorizontalHeaderLabels({tr("Severity"), tr("Code"), tr("Row"), tr("Column"), tr("Message")});
    ui_->parameterTable->setColumnCount(5);
    ui_->parameterTable->setHorizontalHeaderLabels({tr("Estimate"), tr("Parameter"), tr("Initial"), tr("Lower"), tr("Upper")});
    ui_->estimateTable->setColumnCount(6);
    ui_->estimateTable->setHorizontalHeaderLabels(
        {tr("Parameter"), tr("Estimate"), tr("95 % interval"), tr("Unit"), tr("Identifiability"), tr("Relative standard error")});
    setEnabled(false);
}

LaboratoryPanel::~LaboratoryPanel() = default;

void LaboratoryPanel::setController(LaboratoryController* controller)
{
    controller_ = controller;
    setEnabled(controller_ != nullptr);
    connect(controller_, &LaboratoryController::modelChanged, this, &LaboratoryPanel::refresh);
    connect(ui_->studyCombo, &QComboBox::currentIndexChanged, this, [this] {
        showStudy();
        fillParameters();
    });
    connect(ui_->datasetList, &QListWidget::currentRowChanged, this, &LaboratoryPanel::showDataset);
    connect(ui_->importStudyButton, &QPushButton::clicked, this, [this] {
        const json st = currentStudy();
        QStringList done;
        json lastReport;
        for (const json& f : st.value("conditions", json::object()).value("files", json::array())) {
            auto r = controller_->importFile(text(f, "path"), text(st, "id"), text(f, "role"));
            if (!r) {
                ui_->statusLabel->setText(tr("Not imported: %1").arg(QString::fromStdString(r.message())));
                return;
            }
            lastReport = r.value();
            done << tr("%1 (%2)").arg(text(f, "path"), r.value().value("accepted", false) ? tr("accepted") : tr("not accepted: see the report"));
        }
        ui_->statusLabel->setText(done.isEmpty() ? tr("The study lists no files.") : tr("Imported: %1").arg(done.join(QStringLiteral(", "))));
        showImportReport(lastReport);
    });
    connect(ui_->compareButton, &QPushButton::clicked, this, [this] {
        std::vector<std::string> measured = datasetsWithRole("calibration");
        if (measured.empty())
            measured = datasetsWithRole("raw");
        if (measured.empty()) {
            ui_->verdictLabel->setText(tr("Import the study's data first."));
            return;
        }
        const QString kind = ui_->kindCombo->currentData().toString();
        const json st = currentStudy();
        json predicted = kind == QLatin1String("resonance") ? st.value("conditions", json::object()).value("predicted", json::object())
                                                            : json{{"model", ui_->modelCombo->currentData().toString().toStdString()},
                                                                   {"configuration", modelSpec().value("configuration", json::object())}};
        compareWith({{"study", st.value("id", std::string())}, {"kind", kind.toStdString()}, {"measured", measured.front()}, {"predicted", predicted}});
    });
    connect(ui_->calibrateButton, &QPushButton::clicked, this, [this] { startCalibration(nullptr); });
    connect(controller_, &LaboratoryController::calibrationReady, this, [this](const QString& resultId, const json& r) {
        resultId_ = resultId;
        lastCalibration_ = r;
        ui_->calibrateButton->setEnabled(true);
        ui_->keepButton->setEnabled(true);
        showEstimates(r.value("result", json::object()).value("parameters", json::array()));
        ui_->calibrationText->setPlainText(describeCalibration(r).join(QLatin1Char('\n')));
    });
    connect(controller_, &LaboratoryController::calibrationFailed, this, [this](const QString& message) {
        ui_->calibrateButton->setEnabled(true);
        ui_->calibrationText->setPlainText(tr("The calibration failed: %1").arg(message));
    });
    connect(ui_->keepButton, &QPushButton::clicked, this, [this] { keepCalibration(); });
    connect(ui_->validateButton, &QPushButton::clicked, this, [this] { validateKept(); });
    connect(ui_->applyButton, &QPushButton::clicked, this, [this] { applyKept(); });
    connect(ui_->reportButton, &QPushButton::clicked, this, [this] { generateReport(); });
    connect(ui_->checkRecordButton, &QPushButton::clicked, this, [this] { checkOriginalRecord(); });
    connect(ui_->explainButton, &QPushButton::clicked, this, [this] {
        if (lastRecord_.isEmpty()) {
            ui_->reportView->setPlainText(tr("Compare or calibrate first: the explanation is of a record."));
            return;
        }
        auto r = controller_->explain(lastRecord_);
        if (!r) {
            ui_->reportView->setPlainText(QString::fromStdString(r.message()));
            return;
        }
        QStringList lines{tr("Findings (from the records):")};
        for (const json& f : r.value()["findings"])
            lines << QStringLiteral("  • %1").arg(text(f, "statement"));
        lines << tr("Hypotheses (not findings):");
        for (const json& h : r.value()["hypotheses"])
            lines << QStringLiteral("  • %1 — %2").arg(text(h, "statement"), text(h, "basis"));
        lines << tr("Missing information:");
        for (const json& m : r.value()["missing"])
            lines << QStringLiteral("  • %1").arg(QString::fromStdString(m.get<std::string>()));
        lines << tr("Suggested measurements:");
        for (const json& s : r.value()["suggestions"])
            lines << QStringLiteral("  • %1").arg(QString::fromStdString(s.get<std::string>()));
        lines << text(r.value(), "disclaimer");
        ui_->reportView->setPlainText(lines.join(QLatin1Char('\n')));
    });
    {
        const QSignalBlocker b(ui_->modelCombo);
        for (const json& m : controller_->models())
            ui_->modelCombo->addItem(text(m, "title"), text(m, "id"));
    }
    refresh();
}

json LaboratoryPanel::currentStudy() const
{
    const QString id = ui_->studyCombo->currentData().toString();
    for (const json& s : controller_->studies())
        if (QString::fromStdString(s.value("id", std::string())) == id)
            return s;
    return json::object();
}

json LaboratoryPanel::modelSpec() const
{
    return currentStudy().value("conditions", json::object()).value("model", json::object());
}

void LaboratoryPanel::showEstimates(const json& params)
{
    ui_->estimateTable->setRowCount(static_cast<int>(params.size()));
    for (size_t i = 0; i < params.size(); ++i) {
        const json& p = params[i];
        const QStringList cells{shortName(p.value("id", std::string())),
                                number(p.value("estimate", 0.0)),
                                QStringLiteral("[%1, %2]").arg(number(p.value("lower", 0.0)), number(p.value("upper", 0.0))),
                                text(p, "unit"),
                                text(p, "identifiability"),
                                QStringLiteral("%1 %").arg(number(100.0 * p.value("relativeError", 0.0)))};
        for (int c = 0; c < cells.size(); ++c)
            ui_->estimateTable->setItem(static_cast<int>(i), c, new QTableWidgetItem(cells[c]));
        // The parameter's full id behind its short name.
        ui_->estimateTable->item(static_cast<int>(i), 0)->setData(Qt::UserRole, text(p, "id"));
        ui_->estimateTable->item(static_cast<int>(i), 0)->setToolTip(text(p, "id"));
    }
    ui_->estimateTable->resizeColumnsToContents();
}

QStringList LaboratoryPanel::describeCalibration(const json& r) const
{
    // Identifiability in numbers (RES-LAB-009): what the data determine, and what they do not.
    const json result = r.value("result", json::object());
    const json params = result.value("parameters", json::array());
    QStringList lines{tr("Calibration %1 - status: %2 (%3)").arg(text(r, "id"), text(r, "status"), text(r, "method")),
                      tr("Reduced chi-square %1 with %2 degrees of freedom; condition number %3")
                          .arg(number(result.value("reducedChiSquare", 0.0)), QString::number(result.value("degreesOfFreedom", 0)),
                               number(result.value("conditionNumber", 0.0))),
                      tr("Identifiability:")};
    for (const json& p : params)
        lines << tr("  • %1: %2 ± %3 %4 (relative standard error %5 %) — %6")
                     .arg(shortName(p.value("id", std::string())), number(p.value("estimate", 0.0)), number(p.value("standardError", 0.0)), text(p, "unit"),
                          number(100.0 * p.value("relativeError", 0.0)), text(p, "identifiability"));
    QStringList singular;
    for (const json& s : result.value("singularValues", json::array()))
        singular << number(s.get<double>());
    if (!singular.isEmpty())
        lines << tr("Singular values of the scaled sensitivities: %1").arg(singular.join(QStringLiteral(", ")));
    const json correlation = result.value("correlation", json::array());
    QStringList pairs;
    for (size_t a = 0; a < params.size() && a < correlation.size(); ++a)
        for (size_t b = a + 1; b < params.size() && b < correlation[a].size(); ++b)
            if (correlation[a][b].is_number())
                pairs << tr("%1 and %2: %3").arg(shortName(params[a].value("id", std::string())), shortName(params[b].value("id", std::string())),
                                                 number(correlation[a][b].get<double>()));
    if (!pairs.isEmpty())
        lines << tr("Correlations: %1").arg(pairs.join(QStringLiteral("; ")));
    for (const json& n : r.value("notes", json::array()))
        lines << QString::fromStdString(n.get<std::string>());
    return lines;
}

json LaboratoryPanel::keptRecord() const
{
    if (calibrationId_.isEmpty())
        return json::object();
    for (const json& r : controller_->records(QStringLiteral("calibrations")))
        if (text(r, "id") == calibrationId_)
            return r;
    return json::object();
}

std::vector<std::string> LaboratoryPanel::datasetsWithRole(const std::string& role) const
{
    std::vector<std::string> out;
    const std::string column = currentStudy().value("conditions", json::object()).value("valueColumn", std::string());
    for (const json& d : currentStudy().value("datasets", json::array()))
        if (d.value("role", std::string()) == role) {
            const std::string id = d.value("measurement", std::string());
            if (column.empty() || id.find("-" + column + "-") != std::string::npos)
                out.push_back(id);
        }
    return out;
}

void LaboratoryPanel::refresh()
{
    if (!controller_)
        return;
    {
        const QSignalBlocker b(ui_->studyCombo);
        const QString current = ui_->studyCombo->currentData().toString();
        ui_->studyCombo->clear();
        for (const json& s : controller_->studies())
            ui_->studyCombo->addItem(text(s, "name").isEmpty() ? text(s, "id") : text(s, "name"), text(s, "id"));
        if (const int i = ui_->studyCombo->findData(current); i >= 0)
            ui_->studyCombo->setCurrentIndex(i);
    }
    {
        const QSignalBlocker b(ui_->datasetList);
        const int row = ui_->datasetList->currentRow();
        ui_->datasetList->clear();
        for (const json& d : controller_->datasets()) {
            auto* item = new QListWidgetItem(QStringLiteral("%1 — %2, %3 (%4)").arg(text(d, "id"), text(d, "quantity"), text(d, "category"), text(d, "provenance")),
                                             ui_->datasetList);
            item->setData(Qt::UserRole, text(d, "id"));
        }
        if (row >= 0 && row < ui_->datasetList->count())
            ui_->datasetList->setCurrentRow(row);
    }
    showStudy();
    fillParameters();
}

void LaboratoryPanel::showStudy()
{
    const json s = currentStudy();
    if (s.empty()) {
        ui_->studyText->setPlainText(tr("The project has no laboratory study."));
        return;
    }
    QStringList lines{tr("%1 — status: %2").arg(text(s, "name"), text(s, "status")), tr("Objective: %1").arg(text(s, "objective")),
                      tr("Hypothesis: %1").arg(text(s, "hypothesis")), tr("Specimen: %1").arg(text(s, "specimen")), tr("Models:")};
    for (const json& m : s.value("models", json::array()))
        lines << QStringLiteral("  • %1 %2 (revision %3)").arg(text(m, "kind"), text(m, "id"), text(m, "revision").isEmpty() ? tr("not recorded") : text(m, "revision"));
    for (const json& x : s.value("stale", json::array()))
        lines << tr("  ! stale: %1").arg(QString::fromStdString(x.get<std::string>()));
    lines << tr("Measured deviations from the nominal:");
    for (const json& d : s.value("deviations", json::array()))
        lines << QStringLiteral("  • %1: %2 against %3 %4 (± %5, %6)")
                     .arg(text(d, "parameter"), number(d.value("measured", 0.0)), number(d.value("nominal", 0.0)), text(d, "unit"), number(d.value("uncertainty", 0.0)),
                          text(d, "method"));
    lines << tr("Datasets:");
    for (const json& d : s.value("datasets", json::array()))
        lines << QStringLiteral("  • %1 (%2)").arg(text(d, "measurement"), text(d, "role"));
    ui_->studyText->setPlainText(lines.join(QLatin1Char('\n')));
}

void LaboratoryPanel::fillParameters()
{
    const json model = modelSpec();
    ui_->parameterTable->setRowCount(0);
    if (model.empty())
        return;
    if (const int i = ui_->modelCombo->findData(text(model, "id")); i >= 0)
        ui_->modelCombo->setCurrentIndex(i);
    const json params = controller_->modelParameters(QString::fromStdString(model.value("id", std::string())), model.value("configuration", json::object()));
    ui_->parameterTable->setRowCount(static_cast<int>(params.size()));
    for (size_t r = 0; r < params.size(); ++r) {
        const json& p = params[r];
        auto* box = new QCheckBox(ui_->parameterTable);
        ui_->parameterTable->setCellWidget(static_cast<int>(r), 0, box);
        auto* name = new QTableWidgetItem(QStringLiteral("%1 [%2]").arg(text(p, "label"), text(p, "unit")));
        name->setData(Qt::UserRole, text(p, "id"));
        name->setToolTip(text(p, "meaning"));
        ui_->parameterTable->setItem(static_cast<int>(r), 1, name);
        ui_->parameterTable->setItem(static_cast<int>(r), 2, new QTableWidgetItem(number(p.value("value", 0.0))));
        ui_->parameterTable->setItem(static_cast<int>(r), 3, new QTableWidgetItem(number(p.value("lower", 0.0))));
        ui_->parameterTable->setItem(static_cast<int>(r), 4, new QTableWidgetItem(number(p.value("upper", 0.0))));
    }
    ui_->parameterTable->resizeColumnsToContents();
}

void LaboratoryPanel::showDataset()
{
    auto* item = ui_->datasetList->currentItem();
    if (!item) {
        ui_->dataPlot->clear();
        return;
    }
    const json d = controller_->dataset(item->data(Qt::UserRole).toString(), 2000);
    const json values = d.value("data", json::object());
    QVector<double> x = vec(values.value("axis", json::array())), y;
    if (values.contains("complexReal")) {
        const auto re = vec(values["complexReal"]), im = vec(values["complexImag"]);
        for (int k = 0; k < re.size(); ++k)
            y.push_back(std::hypot(re[k], im[k]));
    } else {
        y = vec(values.value("real", json::array()));
    }
    const json rec = d.value("record", json::object());
    const json acquisition = rec.value("acquisition", json::object());
    QString xLabel = tr("Sample");
    if (x.size() != y.size()) {
        x.clear();
        for (int k = 0; k < y.size(); ++k)
            x.push_back(k);
    } else if (acquisition.contains("axis") && acquisition["axis"].is_object()) {
        xLabel = QStringLiteral("%1 (%2)").arg(text(acquisition["axis"], "quantity"), text(acquisition["axis"], "unit"));
    } else if (text(rec, "kind") == QLatin1String("time-series")) {
        xLabel = tr("Time (s)");
    } else {
        xLabel = tr("Frequency (Hz)");
    }
    const json quantity = rec.value("quantity", json::object());
    const QString yLabel = QStringLiteral("%1 (%2)").arg(text(quantity, "quantity"), text(quantity, "unit"));
    ui_->dataPlot->setLogX(false);
    ui_->dataPlot->setCurve(x, y, text(rec, "id"), xLabel, yLabel);
    // The stated standard uncertainty of each value, as a band of twice it (RES-LAB-021).
    const QVector<double> u = vec(values.value("auxiliary", json::array()));
    const bool band = acquisition.value("auxiliary", std::string()) == "standard-uncertainty" && u.size() == y.size() && !y.isEmpty();
    if (band) {
        QVector<double> upper, lower;
        for (int k = 0; k < y.size(); ++k) {
            upper.push_back(y[k] + 2.0 * u[k]);
            lower.push_back(y[k] - 2.0 * u[k]);
        }
        ui_->dataPlot->addCurve(x, upper, tr("+2 standard uncertainties"), kBand);
        ui_->dataPlot->addCurve(x, lower, tr("-2 standard uncertainties"), kBand);
    }
    const QString provenance = QString::fromStdString(acquisition.value("provenance", std::string("not stated")));
    QStringList lines{tr("Category: %1; provenance: %2").arg(text(rec, "category"), provenance),
                      tr("Instrument: %1; calibration: %2").arg(text(rec, "deviceId").isEmpty() ? tr("not identified") : text(rec, "deviceId"),
                                                                text(rec, "calibrationId").isEmpty() ? tr("not stated") : text(rec, "calibrationId"))};
    if (band)
        lines << tr("Each value with its stated standard uncertainty: the grey lines are twice it either side.");
    for (const json& s : acquisition.value("importSteps", json::array()))
        lines << tr("Import: %1").arg(text(s, "description"));
    if (!text(rec, "note").isEmpty())
        lines << text(rec, "note");
    ui_->datasetText->setPlainText(lines.join(QLatin1Char('\n')));
}

void LaboratoryPanel::showImportReport(const json& report)
{
    const json issues = report.value("issues", json::array());
    ui_->issuesTable->setRowCount(static_cast<int>(issues.size()));
    for (size_t r = 0; r < issues.size(); ++r) {
        const json& i = issues[r];
        const QStringList cells{text(i, "severity"), text(i, "code"), i.contains("row") ? QString::number(i["row"].get<long>()) : QString(), text(i, "column"),
                                text(i, "message")};
        for (int c = 0; c < cells.size(); ++c)
            ui_->issuesTable->setItem(static_cast<int>(r), c, new QTableWidgetItem(cells[c]));
    }
    if (report.empty()) {
        ui_->importReportText->clear();
        return;
    }
    // The whole report: what was read, from which bytes, with which conversions and issues.
    const int errors = report.value("errors", 0), warnings = report.value("warnings", 0);
    QStringList lines{tr("Import report %1: %2").arg(text(report, "id"), report.value("accepted", false) ? tr("accepted") : tr("not accepted")),
                      tr("File %1 (%2, %3 bytes), SHA-256 %4").arg(text(report, "file"), text(report, "format"), QString::number(report.value("bytes", 0)),
                                                                   text(report, "sha256")),
                      tr("Read %1 rows and %2 columns as a %3").arg(QString::number(report.value("rows", 0)), QString::number(report.value("columns", 0)),
                                                                   text(report, "kind")),
                      tr("Provenance: %1").arg(text(report, "provenance").isEmpty() ? tr("not stated") : text(report, "provenance"))};
    if (text(report, "provenance") == QLatin1String("synthetic"))
        lines << tr("Synthetic: generated data, not a physical measurement.");
    const json metadata = report.value("metadata", json::object());
    for (const auto& [key, value] : metadata.items())
        lines << QStringLiteral("  %1: %2").arg(QString::fromStdString(key), QString::fromStdString(value.is_string() ? value.get<std::string>() : value.dump()));
    for (const json& id : report.value("datasets", json::array())) {
        const json d = controller_->dataset(QString::fromStdString(id.get<std::string>()), 1);
        const json steps = d.value("record", json::object()).value("acquisition", json::object()).value("importSteps", json::array());
        for (const json& s : steps) {
            const json p = s.value("parameters", json::object());
            lines << tr("Dataset %1: %2; to SI: x %3 + %4 (%5)")
                         .arg(QString::fromStdString(id.get<std::string>()), text(s, "description"), number(p.value("factor", 1.0)), number(p.value("offset", 0.0)),
                              text(p, "unit"));
        }
    }
    lines << tr("Issues: %1 errors, %2 warnings, %3 notes (listed below with their rows and columns)")
                 .arg(QString::number(errors), QString::number(warnings), QString::number(static_cast<int>(issues.size()) - errors - warnings));
    ui_->importReportText->setPlainText(lines.join(QLatin1Char('\n')));
}

bool LaboratoryPanel::showTab(const QString& name)
{
    if (auto* tab = ui_->tabs->findChild<QWidget*>(name + QStringLiteral("Tab")); tab && ui_->tabs->indexOf(tab) >= 0) {
        ui_->tabs->setCurrentWidget(tab);
        return true;
    }
    return false;
}

Result<json> LaboratoryPanel::importFile(const QString& path, const QString& role)
{
    const json st = currentStudy();
    if (st.empty())
        return Result<json>::failure("the project has no laboratory study");
    auto r = controller_->importFile(path, text(st, "id"), role);
    if (!r) {
        ui_->statusLabel->setText(tr("Not imported: %1").arg(QString::fromStdString(r.message())));
        return r;
    }
    showImportReport(r.value());
    ui_->statusLabel->setText(tr("Imported %1 as %2 (%3)").arg(text(r.value(), "file"), role,
                                                              r.value().value("accepted", false) ? tr("accepted") : tr("not accepted: see the report")));
    const json datasets = r.value().value("datasets", json::array());
    if (!datasets.empty())
        selectDatasetId(QString::fromStdString(datasets.back().get<std::string>()));
    return r;
}

bool LaboratoryPanel::selectDatasetId(const QString& id)
{
    for (int row = 0; row < ui_->datasetList->count(); ++row)
        if (ui_->datasetList->item(row)->data(Qt::UserRole).toString() == id) {
            ui_->datasetList->setCurrentRow(row);
            showDataset();
            return true;
        }
    return false;
}

QString LaboratoryPanel::datasetWithRole(const QString& role) const
{
    const auto ids = datasetsWithRole(role.toStdString());
    return ids.empty() ? QString() : QString::fromStdString(ids.back());
}

Result<json> LaboratoryPanel::compareStudy(const QString& kind, const QString& measured, bool calibrated, const json& stated)
{
    const json st = currentStudy();
    const json model = modelSpec();
    if (st.empty() || model.empty())
        return Result<json>::failure("the study names no model to compare with");
    if (kind == QLatin1String("resonance"))
        return Result<json>::failure("a resonance is compared with the study's predicted values: use the Compare button");
    selectComparisonKind(kind);
    json spec{{"study", st.value("id", std::string())},
              {"kind", kind.toStdString()},
              {"measured", measured.toStdString()},
              {"predicted", {{"model", model.value("id", std::string())}, {"configuration", model.value("configuration", json::object())}}},
              {"name", "the nominal model"}};
    if (calibrated) {
        const json kept = keptRecord();
        if (kept.empty())
            return Result<json>::failure("keep a calibration first: the calibrated model is the kept calibration's estimates");
        spec["predicted"]["parameters"] = kept.value("estimates", json::object());
        spec["name"] = "the calibrated model (" + calibrationId_.toStdString() + ")";
    } else if (stated.is_object() && !stated.empty()) {
        // The model at stated values, such as those synthetic data were generated with (REQ-CHAT-20261204-007).
        spec["predicted"]["parameters"] = stated;
        std::string values;
        for (const auto& [id, v] : stated.items())
            values += (values.empty() ? "" : ", ") + id + " " + v.dump();
        spec["name"] = "the model at the stated parameters (" + values + ")";
    }
    return compareWith(spec);
}

Result<json> LaboratoryPanel::compareWith(const json& spec)
{
    auto r = controller_->compare(spec);
    if (!r) {
        ui_->verdictLabel->setText(tr("Not compared: %1").arg(QString::fromStdString(r.message())));
        return r;
    }
    lastRecord_ = text(r.value(), "id");
    const json res = r.value().value("result", json::object());
    QStringList notes;
    for (const json& n : r.value().value("notes", json::array()))
        notes << QString::fromStdString(n.get<std::string>());
    for (const json& n : res.value("notes", json::array()))
        notes << QString::fromStdString(n.get<std::string>());
    QString verdict = text(r.value(), "verdict");
    if (res.contains("rms") && res.contains("maxDeviation"))
        verdict += tr(" — RMS %1 %3, largest deviation %2 %3").arg(number(res.value("rms", 0.0)), number(res.value("maxDeviation", 0.0)), text(res, "unit"));
    ui_->verdictLabel->setText(notes.isEmpty() ? verdict : tr("%1; %2").arg(verdict, notes.join(QStringLiteral("; "))));
    ui_->comparePlot->clear();
    ui_->residualPlot->clear();
    if (res.contains("measuredMagnitude")) {
        ui_->comparePlot->setCurve(vec(res["frequencyHz"]), vec(res["measuredMagnitude"]), tr("Measured and predicted"), tr("Frequency (Hz)"), tr("|response|"));
        ui_->comparePlot->addCurve(vec(res["frequencyHz"]), vec(res["predictedMagnitude"]), tr("predicted"), QColor(200, 80, 40));
        ui_->residualPlot->setCurve(vec(res["frequencyHz"]), vec(res["residual"]), tr("Residual"), tr("Frequency (Hz)"), tr("measured - predicted"));
    } else if (res.contains("times")) {
        // A sweep states its axis (voltage, load, position ...); a transient is over time.
        QString axis = tr("Time (s)");
        if (res.contains("axis")) {
            const json a = res["axis"];
            axis = QStringLiteral("%1 (%2)").arg(text(a, "quantity"), text(a, "unit"));
        }
        const QVector<double> t = vec(res["times"]);
        ui_->comparePlot->setCurve(t, vec(res["measured"]), tr("Measured and predicted"), axis, text(res, "unit"));
        ui_->comparePlot->addCurve(t, vec(res["predicted"]), tr("predicted"), QColor(200, 80, 40));
        ui_->residualPlot->setCurve(t, vec(res["residual"]), tr("Residual"), axis, tr("measured - predicted (%1)").arg(text(res, "unit")));
        // The measurement's stated standard uncertainty, twice it either side of zero (RES-LAB-021).
        const json d = controller_->dataset(QString::fromStdString(spec.value("measured", std::string())), 0);
        const json values = d.value("data", json::object());
        const QVector<double> u = vec(values.value("auxiliary", json::array()));
        const bool stated = d.value("record", json::object()).value("acquisition", json::object()).value("auxiliary", std::string()) == "standard-uncertainty";
        if (stated && u.size() == t.size()) {
            QVector<double> upper, lower;
            for (double s : u) {
                upper.push_back(2.0 * s);
                lower.push_back(-2.0 * s);
            }
            ui_->residualPlot->addCurve(t, upper, tr("+2 standard uncertainties"), kBand);
            ui_->residualPlot->addCurve(t, lower, tr("-2 standard uncertainties"), kBand);
        }
    }
    return r;
}

bool LaboratoryPanel::calibrateParameters(const QStringList& ids, QString* why)
{
    QStringList missing = ids;
    for (int r = 0; r < ui_->parameterTable->rowCount(); ++r) {
        const QString id = ui_->parameterTable->item(r, 1)->data(Qt::UserRole).toString();
        if (auto* box = qobject_cast<QCheckBox*>(ui_->parameterTable->cellWidget(r, 0)))
            box->setChecked(ids.contains(id));
        missing.removeAll(id);
    }
    if (!missing.isEmpty()) {
        if (why)
            *why = tr("the study's model has no parameter %1").arg(missing.join(QStringLiteral(", ")));
        return false;
    }
    return startCalibration(why);
}

bool LaboratoryPanel::startCalibration(QString* why)
{
    const json st = currentStudy();
    const json model = modelSpec();
    json params = json::array();
    for (int r = 0; r < ui_->parameterTable->rowCount(); ++r) {
        auto* box = qobject_cast<QCheckBox*>(ui_->parameterTable->cellWidget(r, 0));
        if (!box || !box->isChecked())
            continue;
        params.push_back({{"id", ui_->parameterTable->item(r, 1)->data(Qt::UserRole).toString().toStdString()},
                          {"initial", ui_->parameterTable->item(r, 2)->text().toDouble()},
                          {"lower", ui_->parameterTable->item(r, 3)->text().toDouble()},
                          {"upper", ui_->parameterTable->item(r, 4)->text().toDouble()}});
    }
    const auto chosen = datasetsWithRole("calibration");
    if (chosen.empty() || params.empty()) {
        const QString message = tr("A calibration needs the study's calibration data (imported) and at least one ticked parameter.");
        ui_->calibrationText->setPlainText(message);
        if (why)
            *why = message;
        return false;
    }
    json spec{{"study", st.value("id", std::string())}, {"model", model.value("id", std::string())}, {"configuration", model.value("configuration", json::object())},
              {"parameters", params}, {"datasets", chosen}, {"observable", ui_->observableCombo->currentData().toString().toStdString()}};
    const json conditions = st.value("conditions", json::object());
    if (conditions.contains("axisColumn")) {
        // Stress against a measured strain path: the axis dataset of the same import.
        const std::string valueColumn = conditions.value("valueColumn", std::string("stress"));
        json axes = json::array();
        for (const std::string& d : chosen) {
            std::string a = d;
            const auto pos = a.rfind("-" + valueColumn + "-");
            if (pos != std::string::npos)
                a.replace(pos + 1, valueColumn.size(), conditions["axisColumn"].get<std::string>());
            axes.push_back(a);
        }
        spec["axisDatasets"] = axes;
    }
    auto job = controller_->calibrate(spec);
    ui_->calibrationText->setPlainText(job ? tr("Calibrating…") : tr("Not started: %1").arg(QString::fromStdString(job.message())));
    ui_->calibrateButton->setEnabled(!job);
    if (!job && why)
        *why = QString::fromStdString(job.message());
    return static_cast<bool>(job);
}

Result<json> LaboratoryPanel::keepCalibration()
{
    auto r = controller_->keep(resultId_);
    if (!r) {
        ui_->statusLabel->setText(tr("Not kept: %1").arg(QString::fromStdString(r.message())));
        return r;
    }
    calibrationId_ = text(r.value(), "id");
    lastRecord_ = calibrationId_;
    ui_->keepButton->setEnabled(false);
    ui_->validateButton->setEnabled(true);
    ui_->applyButton->setEnabled(true);
    ui_->statusLabel->setText(tr("Kept the calibration %1 in the project. Undo removes it.").arg(calibrationId_));
    return r;
}

Result<json> LaboratoryPanel::validateKept()
{
    const json st = currentStudy();
    const auto independent = datasetsWithRole("validation");
    json axes = json::array();
    if (lastCalibration_.contains("axisDatasets") && !lastCalibration_["axisDatasets"].empty())
        for (const std::string& d : independent) {
            const json conditions = st.value("conditions", json::object());
            std::string a = d;
            const std::string valueCol = conditions.value("valueColumn", std::string("stress"));
            const auto pos = a.rfind("-" + valueCol + "-");
            if (pos != std::string::npos)
                a.replace(pos + 1, valueCol.size(), conditions.value("axisColumn", std::string("strain")));
            axes.push_back(a);
        }
    auto r = controller_->validate(calibrationId_, independent, axes);
    ui_->statusLabel->setText(r ? tr("Validation: %1").arg(text(r.value(), "status")) : tr("Not validated: %1").arg(QString::fromStdString(r.message())));
    if (!r)
        return r;
    lastRecord_ = text(r.value(), "id");
    // The validation's numbers beside the kept calibration they test.
    const json kept = keptRecord();
    showEstimates(kept.value("result", json::object()).value("parameters", json::array()));
    QStringList lines{tr("Validation %1 of the kept calibration %2 on independent data: %3").arg(text(r.value(), "id"), calibrationId_, text(r.value(), "status"))};
    const json calibration = r.value().value("calibrationPerformance", json::object());
    if (calibration.contains("reducedChiSquare"))
        lines << tr("  • on its own calibration data: reduced chi-square %1").arg(number(calibration.value("reducedChiSquare", 0.0)));
    for (const json& p : r.value().value("validationPerformance", json::array())) {
        const QString scale = p.value("normalized", false) ? tr("in standard uncertainties") : text(p, "unit");
        lines << tr("  • %1 (%2 points): RMS residual %3 with the calibration, %4 with the original values (%5)")
                     .arg(text(p, "dataset"), QString::number(p.value("points", 0)), number(p.value("calibratedRms", 0.0)), number(p.value("originalRms", 0.0)), scale);
        if (p.value("fractionWithin", -1.0) >= 0.0)
            lines << tr("    %1 % of the points within twice the combined standard uncertainty (at least %2 % needed)")
                         .arg(number(100.0 * p.value("fractionWithin", 0.0)), number(100.0 * p.value("threshold", 0.0)));
    }
    for (const json& n : r.value().value("notes", json::array()))
        lines << QString::fromStdString(n.get<std::string>());
    lines << QString() << describeCalibration(kept);
    ui_->calibrationText->setPlainText(lines.join(QLatin1Char('\n')));
    return r;
}

Result<json> LaboratoryPanel::applyKept()
{
    const json st = currentStudy();
    json options = json::object();
    for (const json& m : st.value("models", json::array()))
        if (m.value("kind", std::string()) == "material-state-study")
            options["study"] = m.value("id", std::string());
    auto r = controller_->apply(calibrationId_, options);
    if (!r) {
        ui_->statusLabel->setText(tr("Not applied: %1").arg(QString::fromStdString(r.message())));
        return r;
    }
    QStringList made;
    for (const char* key : {"materials", "study", "system", "device", "architecture"})
        if (r.value().contains(key))
            made << QString::fromStdString(r.value()[key].is_string() ? r.value()[key].get<std::string>() : r.value()[key].dump());
    ui_->statusLabel->setText(tr("Applied as a new %1 revision: %2 (the original is unchanged; undo removes it)").arg(text(r.value(), "kind"), made.join(QStringLiteral(", "))));
    // A new material: its fitted values beside the original's (RES-LAB-010).
    QStringList lines{tr("Applied %1 as a new %2 revision; the original is unchanged.").arg(calibrationId_, text(r.value(), "kind"))};
    const json kept = keptRecord();
    showEstimates(kept.value("result", json::object()).value("parameters", json::array()));
    const json estimates = kept.value("estimates", json::object());
    for (const json& created : r.value().value("materials", json::array())) {
        const json revision = controller_->material(QString::fromStdString(created.get<std::string>()));
        if (revision.is_null())
            continue;
        lines << tr("New material %1 (%2):").arg(text(revision, "name"), text(revision, "id"));
        for (const auto& [parameter, value] : estimates.items()) {
            const auto a = parameter.find('.'), b = parameter.rfind('.');
            if (a == std::string::npos || b == a)
                continue;
            const std::string materialId = parameter.substr(0, a), domain = parameter.substr(a + 1, b - a - 1), key = parameter.substr(b + 1);
            const json fitted = revision.value("domains", json::object()).value(domain, json::object()).value(key, json::object());
            const json original = controller_->material(QString::fromStdString(materialId));
            const json before = original.is_null() ? json::object() : original.value("domains", json::object()).value(domain, json::object()).value(key, json::object());
            lines << tr("  • %1: %2%3 (%4) — the original %5 keeps %6 (%7)")
                         .arg(QString::fromStdString(key), number(fitted.value("value", 0.0)),
                              fitted.contains("uncertainty") ? tr(" ± %1").arg(number(fitted.value("uncertainty", 0.0))) : QString(), text(fitted, "provenance"),
                              original.is_null() ? QString::fromStdString(materialId) : text(original, "name"), number(before.value("value", 0.0)),
                              text(before, "provenance"));
            lines << tr("    source: %1").arg(text(fitted, "source"));
        }
    }
    ui_->calibrationText->setPlainText(lines.join(QLatin1Char('\n')));
    return r;
}

Result<json> LaboratoryPanel::checkOriginalRecord()
{
    auto r = controller_->checkOriginalRecord(QString::fromStdString(currentStudy().value("id", std::string())));
    if (!r) {
        ui_->reportView->setPlainText(tr("The original record could not be checked: %1").arg(QString::fromStdString(r.message())));
        return r;
    }
    const json& v = r.value();
    QStringList lines{v.value("preserved", false) ? tr("The original record is preserved.") : tr("The original record is NOT preserved: see the checks marked ✗."),
                      QString()};
    for (const json& c : v.value("checks", json::array()))
        lines << QStringLiteral("%1 %2 %3 — %4").arg(text(c, "status") == QLatin1String("preserved") ? QStringLiteral("✓") : QStringLiteral("✗"), text(c, "check"),
                                                    text(c, "subject"), text(c, "detail"));
    const json records = v.value("records", json::object());
    lines << QString()
          << tr("The study holds: imports %1 (datasets %2), comparisons %3, kept calibrations %4, validations %5, applications as new revisions %6.")
                 .arg(QString::number(records.value("imports", 0)), QString::number(records.value("datasets", 0)), QString::number(records.value("comparisons", 0)),
                      QString::number(records.value("calibrations", 0)), QString::number(records.value("validations", 0)),
                      QString::number(static_cast<int>(records.value("applied", json::array()).size())))
          << text(v, "note");
    ui_->reportView->setPlainText(lines.join(QLatin1Char('\n')));
    return r;
}

Result<QString> LaboratoryPanel::generateReport()
{
    auto r = controller_->report(QString::fromStdString(currentStudy().value("id", std::string())), QStringLiteral("markdown"));
    if (r)
        ui_->reportView->setMarkdown(r.value());
    else
        ui_->reportView->setPlainText(QString::fromStdString(r.message()));
    return r;
}

int LaboratoryPanel::studyCount() const { return ui_->studyCombo->count(); }
void LaboratoryPanel::selectStudy(const QString& id) { ui_->studyCombo->setCurrentIndex(ui_->studyCombo->findData(id)); }
QPushButton* LaboratoryPanel::importStudyButton() const { return ui_->importStudyButton; }
QPushButton* LaboratoryPanel::compareButton() const { return ui_->compareButton; }
QPushButton* LaboratoryPanel::calibrateButton() const { return ui_->calibrateButton; }
QPushButton* LaboratoryPanel::keepButton() const { return ui_->keepButton; }
QPushButton* LaboratoryPanel::validateButton() const { return ui_->validateButton; }
QPushButton* LaboratoryPanel::reportButton() const { return ui_->reportButton; }
QPushButton* LaboratoryPanel::explainButton() const { return ui_->explainButton; }
QPushButton* LaboratoryPanel::checkRecordButton() const { return ui_->checkRecordButton; }
int LaboratoryPanel::datasetCount() const { return ui_->datasetList->count(); }
void LaboratoryPanel::selectDataset(int row) { ui_->datasetList->setCurrentRow(row); }
int LaboratoryPanel::plottedPoints() const { return ui_->dataPlot->pointCount(); }
int LaboratoryPanel::dataCurves() const { return ui_->dataPlot->curveCount(); }
int LaboratoryPanel::issueRows() const { return ui_->issuesTable->rowCount(); }
QString LaboratoryPanel::importReportText() const { return ui_->importReportText->toPlainText(); }
QString LaboratoryPanel::datasetText() const { return ui_->datasetText->toPlainText(); }
QString LaboratoryPanel::studyText() const { return ui_->studyText->toPlainText(); }
QString LaboratoryPanel::verdictText() const { return ui_->verdictLabel->text(); }
int LaboratoryPanel::comparisonCurves() const { return ui_->comparePlot->curveCount(); }
void LaboratoryPanel::selectComparisonKind(const QString& kind)
{
    if (const int i = ui_->kindCombo->findData(kind); i >= 0)
        ui_->kindCombo->setCurrentIndex(i);
}
QString LaboratoryPanel::comparisonAxis() const { return ui_->comparePlot->xLabel(); }
int LaboratoryPanel::residualPoints() const { return ui_->residualPlot->pointCount(); }
int LaboratoryPanel::residualCurves() const { return ui_->residualPlot->curveCount(); }
void LaboratoryPanel::setParameterEnabled(const QString& id, bool enabled)
{
    for (int r = 0; r < ui_->parameterTable->rowCount(); ++r)
        if (ui_->parameterTable->item(r, 1)->data(Qt::UserRole).toString() == id)
            if (auto* box = qobject_cast<QCheckBox*>(ui_->parameterTable->cellWidget(r, 0)))
                box->setChecked(enabled);
}
int LaboratoryPanel::estimateRows() const { return ui_->estimateTable->rowCount(); }
QString LaboratoryPanel::estimate(const QString& id) const
{
    for (int r = 0; r < ui_->estimateTable->rowCount(); ++r)
        if (ui_->estimateTable->item(r, 0)->text() == id || ui_->estimateTable->item(r, 0)->data(Qt::UserRole).toString() == id)
            return QStringLiteral("%1 %2 %3").arg(ui_->estimateTable->item(r, 1)->text(), ui_->estimateTable->item(r, 2)->text(), ui_->estimateTable->item(r, 4)->text());
    return {};
}
QString LaboratoryPanel::calibrationText() const { return ui_->calibrationText->toPlainText(); }
QString LaboratoryPanel::reportText() const { return ui_->reportView->toPlainText(); }
QString LaboratoryPanel::statusText() const { return ui_->statusLabel->text(); }
QString LaboratoryPanel::currentTab() const { return ui_->tabs->currentWidget() ? ui_->tabs->currentWidget()->objectName() : QString(); }
