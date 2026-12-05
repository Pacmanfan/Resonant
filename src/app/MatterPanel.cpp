#include "MatterPanel.h"

#include "MatterController.h"
#include "MatterEditorDialog.h"
#include "PlotWidget.h"
#include "StackView.h"

#include "ui_MatterPanel.h"

#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QImage>
#include <QMessageBox>
#include <QPixmap>
#include <QStandardItemModel>
#include <QPushButton>
#include <QSignalBlocker>

#include <cmath>

using nlohmann::json;

namespace {

QString text(const json& v, const char* key)
{
    return QString::fromStdString(v.is_object() ? v.value(key, std::string()) : std::string());
}

QString number(double v)
{
    return QString::number(v, 'g', 5);
}

QVector<double> column(const json& points, const char* key)
{
    QVector<double> out;
    for (const json& p : points)
        out.push_back(p.is_array() ? p[key[0] == '0' ? 0 : 1].get<double>() : p.value(key, std::nan("")));
    return out;
}

void fill(QTableWidget* t, int row, const QStringList& cells)
{
    for (int c = 0; c < cells.size(); ++c)
        t->setItem(row, c, new QTableWidgetItem(cells[c]));
}

}  // namespace

MatterPanel::MatterPanel(QWidget* parent) : QWidget(parent), ui_(std::make_unique<Ui::MatterPanel>())
{
    ui_->setupUi(this);
    for (const auto& [id, label] : std::vector<std::pair<QString, QString>>{{"laminate", tr("Lamination theory")},
                                                                           {"modes", tr("Bending modes (coated and bare)")},
                                                                           {"harvester", tr("Piezoelectric cantilever")},
                                                                           {"thermal", tr("Through-thickness conduction")},
                                                                           {"electrical", tr("Through-thickness electrical")},
                                                                           {"electromagnetic", tr("Layered plane-wave solver")},
                                                                           {"interfaces", tr("Interface quantities")},
                                                                           {"interface-response", tr("Through-thickness response with the interfaces")},
                                                                           {"layered-solid", tr("Three-dimensional layered solid")},
                                                                           {"layered-solid-thermal", tr("Three-dimensional layered conduction")},
                                                                           {"piezoelectric-solid", tr("Three-dimensional piezoelectric harvester")}})
        ui_->analysisCombo->addItem(label, id);
    for (const char* d : {"mechanical", "electrical", "thermal", "electromagnetic", "acoustic", "magnetic", "optical", "chemical", "fluid"}) {
        ui_->fromCombo->addItem(QString::fromLatin1(d));
        ui_->toCombo->addItem(QString::fromLatin1(d));
    }
    ui_->toCombo->setCurrentIndex(1);
    for (QTableWidget* t : {ui_->regionTable, ui_->interfaceTable, ui_->manufactureTable, ui_->compareTable}) {
        t->horizontalHeader()->setStretchLastSection(true);
        t->verticalHeader()->setVisible(false);
    }
    ui_->regionTable->setColumnCount(7);
    ui_->regionTable->setHorizontalHeaderLabels({tr("Region"), tr("Role"), tr("Object"), tr("Extent"), tr("Made of"), tr("Process"), tr("Anisotropy")});
    ui_->interfaceTable->setColumnCount(3);
    ui_->interfaceTable->setHorizontalHeaderLabels({tr("Interface"), tr("Between"), tr("Models")});
    ui_->manufactureTable->setColumnCount(3);
    ui_->manufactureTable->setHorizontalHeaderLabels({tr("Kind"), tr("Element"), tr("Message")});
    setEnabled(false);
}

MatterPanel::~MatterPanel() = default;

void MatterPanel::setController(MatterController* controller)
{
    controller_ = controller;
    setEnabled(controller_ != nullptr);
    connect(controller_, &MatterController::modelChanged, this, &MatterPanel::refresh);
    connect(ui_->architectureCombo, &QComboBox::currentIndexChanged, this, &MatterPanel::showArchitecture);
    connect(ui_->stackCombo, &QComboBox::currentIndexChanged, this, &MatterPanel::showStack);
    connect(ui_->runButton, &QPushButton::clicked, this, [this] {
        json options = json::object();
        if (!ui_->optionsEdit->text().trimmed().isEmpty()) {
            try {
                options = json::parse(ui_->optionsEdit->text().toStdString());
            } catch (const std::exception& e) {
                ui_->resultText->setPlainText(tr("The options are not JSON: %1").arg(QString::fromUtf8(e.what())));
                return;
            }
        }
        const QString analysis = ui_->analysisCombo->currentData().toString();
        if (analysis == QLatin1String("harvester") && !options.contains("sweep"))
            options["sweep"] = {{"points", 201}};
        lastAnalysis_ = json::object();
        auto r = controller_->analyze(currentId(), ui_->stackCombo->currentData().toString(), analysis, options);
        ui_->resultPlot->clear();
        if (!r) {
            ui_->resultText->setPlainText(tr("Not run: %1").arg(QString::fromStdString(r.message())));
            return;
        }
        lastAnalysis_ = r.value();
        const json& res = r.value();
        QStringList lines{tr("%1 - %2").arg(ui_->analysisCombo->currentText(), text(res, "representation"))};
        for (const auto& [k, v] : res["metrics"].items())
            if (v.is_number())
                lines << QStringLiteral("  %1 = %2").arg(QString::fromStdString(k), number(v.get<double>()));
        lines << tr("Assumptions:");
        for (const json& a : res.value("assumptions", json::array()))
            lines << QStringLiteral("  - %1").arg(QString::fromStdString(a.get<std::string>()));
        lines << tr("Warnings:");
        for (const json& w : res.value("warnings", json::array()))
            lines << QStringLiteral("  ! %1").arg(QString::fromStdString(w.get<std::string>()));
        ui_->resultText->setPlainText(lines.join(QLatin1Char('\n')));
        const json& result = res["result"];
        if (analysis == QLatin1String("electromagnetic") && result.contains("points")) {
            ui_->resultPlot->setCurve(column(result["points"], "frequency"), column(result["points"], "absorptance"), tr("Absorptance"), tr("Frequency (Hz)"), tr("A"));
            ui_->resultPlot->addCurve(column(result["points"], "frequency"), column(result["points"], "reflectance"), tr("reflectance"), QColor(40, 110, 200));
        } else if (analysis == QLatin1String("thermal") && !result.value("profile", json::array()).empty()) {
            ui_->resultPlot->setCurve(column(result["profile"], "0"), column(result["profile"], "1"), tr("Temperature through the stack"), tr("Height (m)"), tr("T (K)"));
        } else if (analysis == QLatin1String("harvester") && !result.value("sweep", json::array()).empty()) {
            ui_->resultPlot->setCurve(column(result["sweep"], "frequency"), column(result["sweep"], "power"), tr("Harvested power"), tr("Frequency (Hz)"), tr("P (W)"));
        } else if (analysis == QLatin1String("layered-solid") && result.contains("frequencies")) {
            QVector<double> n, f;
            for (size_t k = 0; k < result["frequencies"].size(); ++k) {
                n.push_back(static_cast<double>(k + 1));
                f.push_back(result["frequencies"][k].get<double>());
            }
            ui_->resultPlot->setCurve(n, f, tr("Modes of the three-dimensional body"), tr("Mode"), tr("f (Hz)"));
        } else if (analysis == QLatin1String("modes") && result.contains("coated")) {
            QVector<double> n, coated, bare;
            for (size_t k = 0; k < result["coated"].size(); ++k) {
                n.push_back(static_cast<double>(k + 1));
                coated.push_back(result["coated"][k].get<double>());
                bare.push_back(result["bare"][k].get<double>());
            }
            ui_->resultPlot->setCurve(n, coated, tr("Coated and bare modes"), tr("Mode"), tr("f (Hz)"));
            ui_->resultPlot->addCurve(n, bare, tr("bare"), QColor(120, 120, 120), true);
        }
    });
    connect(ui_->manufactureButton, &QPushButton::clicked, this, [this] {
        // The internal geometry and the layers together (RES-FAM-049), as the guided workflow and the optimizer
        // read them (REQ-CHAT-20261128-050): a lattice the process cannot make is not feasible because its layers are.
        auto r = controller_->evaluate(currentId(), QStringLiteral("manufacturability"), json::object());
        ui_->manufactureTable->setRowCount(0);
        if (!r) {
            ui_->manufactureStatus->setText(QString::fromStdString(r.message()));
            return;
        }
        const QString status = text(r.value(), "status");
        ui_->manufactureStatus->setText(status == QLatin1String("feasible") ? tr("Feasible within the stated constraints (not a validation)")
                                        : status == QLatin1String("infeasible") ? tr("Infeasible: the stated constraints are violated")
                                                                                 : tr("Not assessed: limits or processes are missing, or the architecture is idealized"));
        // What is violated first, then what is not assessed, then what holds; the layer check's notes last.
        int row = 0;
        const json findings = r.value().value("findings", json::array());
        for (const char* state : {"violated", "not-assessed", "satisfied"})
            for (const json& f : findings)
                if (text(f, "status") == QLatin1String(state)) {
                    ui_->manufactureTable->setRowCount(row + 1);
                    fill(ui_->manufactureTable, row++, {QStringLiteral("%1 (%2)").arg(QString::fromLatin1(state), text(f, "question")), text(f, "element"), text(f, "message")});
                }
        for (const json& n : r.value().value("layers", json::object()).value("notes", json::array())) {
            ui_->manufactureTable->setRowCount(row + 1);
            fill(ui_->manufactureTable, row++, {tr("note"), text(n, "element"), text(n, "message")});
        }
    });
    connect(ui_->exploreButton, &QPushButton::clicked, this, [this] {
        auto r = controller_->explore(currentId());
        if (!r) {
            ui_->exploreText->setPlainText(QString::fromStdString(r.message()));
            return;
        }
        QStringList lines{tr("Findings (from the records and computations):")};
        for (const json& f : r.value()["findings"])
            lines << QStringLiteral("  - %1 [%2]").arg(text(f, "statement"), text(f, "basis"));
        lines << tr("Hypotheses (to test, not results):");
        for (const json& h : r.value()["hypotheses"])
            lines << QStringLiteral("  - %1").arg(text(h, "statement"));
        lines << tr("Missing:");
        for (const json& m : r.value()["missing"])
            lines << QStringLiteral("  - %1").arg(QString::fromStdString(m.get<std::string>()));
        lines << tr("Suggested next steps:");
        for (const json& s : r.value()["suggestions"])
            lines << QStringLiteral("  - %1").arg(QString::fromStdString(s.get<std::string>()));
        lines << text(r.value(), "disclaimer");
        ui_->exploreText->setPlainText(lines.join(QLatin1Char('\n')));
    });
    connect(ui_->mechanismsButton, &QPushButton::clicked, this, [this] {
        auto r = controller_->mechanisms(ui_->fromCombo->currentText(), ui_->toCombo->currentText(), currentId());
        if (!r) {
            ui_->exploreText->setPlainText(QString::fromStdString(r.message()));
            return;
        }
        QStringList lines{tr("From %1 to %2:").arg(ui_->fromCombo->currentText(), ui_->toCombo->currentText())};
        for (const json& m : r.value()["direct"])
            lines << QStringLiteral("  - %1: %2 (%3)").arg(text(m, "title"), text(m, "status"), text(m, "note"));
        lines << tr("Two-stage cascades:");
        for (const json& c : r.value()["cascades"])
            lines << QStringLiteral("  - %1 then %2 (through %3): %4")
                         .arg(text(c["stages"][0], "title"), text(c["stages"][1], "title"), text(c, "through"),
                              c["implemented"].get<bool>() ? tr("modeled") : tr("not modeled"));
        lines << text(r.value(), "note");
        ui_->exploreText->setPlainText(lines.join(QLatin1Char('\n')));
    });
    connect(ui_->duplicateButton, &QPushButton::clicked, this, [this] {
        const QString base = currentId();
        QString id = base + QStringLiteral("-alt");
        for (int k = 2; ui_->architectureCombo->findData(id) >= 0; ++k)
            id = base + QStringLiteral("-alt%1").arg(k);
        auto r = controller_->duplicate(base, id);
        ui_->statusLabel->setText(r ? tr("Created the alternative %1 (undo removes it)").arg(id) : tr("Not duplicated: %1").arg(QString::fromStdString(r.message())));
        if (r)
            selectArchitecture(id);
    });
    connect(ui_->compareButton, &QPushButton::clicked, this, [this] {
        QStringList ids;
        for (int i = 0; i < ui_->architectureCombo->count(); ++i)
            ids << ui_->architectureCombo->itemData(i).toString();
        compareArchitectures(ids, json::array());
    });
    connect(ui_->systemButton, &QPushButton::clicked, this, [this] {
        auto r = controller_->createPhysicalSystem(currentId(), ui_->stackCombo->currentData().toString());
        ui_->statusLabel->setText(r ? tr("Added the physical system %1 to the Coupled Energy-Matter Engine (undo removes it)").arg(text(r.value()["system"], "id"))
                                    : tr("Not created: %1").arg(QString::fromStdString(r.message())));
    });
    // The 3D view: the fields the service offers (a field nothing computes is listed, disabled).
    ui_->viewFieldCombo->clear();
    ui_->viewFieldCombo->addItem(tr("Geometry only"), QString());
    if (auto fields = controller_->viewFields())
        for (const json& f : fields.value()) {
            ui_->viewFieldCombo->addItem(QStringLiteral("%1 (%2)").arg(text(f, "label"), text(f, "unit")), text(f, "key"));
            const int index = ui_->viewFieldCombo->count() - 1;
            ui_->viewFieldCombo->setItemData(index, text(f, "needs"), Qt::ToolTipRole);
            if (!f.value("available", true))
                if (auto* model = qobject_cast<QStandardItemModel*>(ui_->viewFieldCombo->model()))
                    model->item(index)->setEnabled(false);
        }
    connect(ui_->viewShowButton, &QPushButton::clicked, this, &MatterPanel::showView);
    connect(ui_->viewClearButton, &QPushButton::clicked, this, [this] {
        controller_->clearView();
        ui_->viewLegendLabel->clear();
        ui_->viewScaleLabel->clear();
    });
    connect(ui_->visualizeButton, &QPushButton::clicked, this, [this] {
        const QString options = ui_->microstructureEdit->text().trimmed();
        try {
            const json parsed = json::parse(options.isEmpty() ? std::string("{}") : options.toStdString());
            if (!parsed.is_object())
                throw std::runtime_error("an object is expected");
        } catch (const std::exception& e) {
            setVisualizationError(tr("The options are not a JSON object: %1").arg(QString::fromUtf8(e.what())));
            return;
        }
        emit visualizationRequested(currentId(), options.isEmpty() ? QStringLiteral("{}") : options);
    });
    connect(ui_->cadButton, &QPushButton::clicked, this, [this] {
        QString filter;
        const QString path = QFileDialog::getSaveFileName(this, tr("Export CAD"), currentId() + QStringLiteral(".stp"),
                                                          tr("STEP faceted solids (*.stp *.step);;STL solids (*.stl)"), &filter);
        if (path.isEmpty())
            return;
        const QString error = exportCadTo(path, path.endsWith(QStringLiteral(".stl"), Qt::CaseInsensitive) ? QStringLiteral("stl") : QStringLiteral("step"));
        if (!error.isEmpty())
            QMessageBox::warning(this, tr("Export CAD"), error);
    });
    connect(ui_->editButton, &QPushButton::clicked, this, [this] { showEditor(); });
    // The workspace and the history are read when their tab is shown, or refreshed.
    connect(ui_->workspaceRefreshButton, &QPushButton::clicked, this, &MatterPanel::showWorkspace);
    connect(ui_->workspaceGoButton, &QPushButton::clicked, this, &MatterPanel::goToSelectedStep);
    connect(ui_->workspaceTree, &QTreeWidget::itemDoubleClicked, this, [this] { goToSelectedStep(); });
    connect(ui_->tabs, &QTabWidget::currentChanged, this, [this](int index) {
        if (ui_->tabs->widget(index) == ui_->workspaceTab)
            showWorkspace();
        else if (ui_->tabs->widget(index) == ui_->historyTab)
            showHistory();
    });
    ui_->historyTable->setColumnCount(6);
    ui_->historyTable->setHorizontalHeaderLabels({tr("Revision"), tr("From"), tr("Reason"), tr("Date"), tr("Basis"), tr("Changes")});
    ui_->historyTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    refresh();
}

bool MatterPanel::compareArchitectures(const QStringList& ids, const json& analyses)
{
    json list = json::array();
    for (const QString& id : ids)
        list.push_back(id.toStdString());
    auto r = controller_->compare(list, analyses);
    ui_->compareTable->clear();
    ui_->compareTable->setRowCount(0);
    lastComparison_ = json::object();
    if (!r) {
        ui_->statusLabel->setText(tr("Not compared: %1").arg(QString::fromStdString(r.message())));
        return false;
    }
    lastComparison_ = r.value();
    QStringList headers{tr("Metric")};
    headers << ids;
    ui_->compareTable->setColumnCount(static_cast<int>(headers.size()));
    ui_->compareTable->setHorizontalHeaderLabels(headers);
    int row = 0;
    const json metrics = lastComparison_.value("metrics", json::object());  // held: items() of a temporary would dangle
    for (const auto& [metric, values] : metrics.items()) {
        ui_->compareTable->setRowCount(row + 1);
        ui_->compareTable->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(metric)));
        for (int c = 0; c < ids.size(); ++c) {
            const std::string id = ids[c].toStdString();
            if (!values.contains(id))
                continue;
            const json& v = values[id];
            ui_->compareTable->setItem(row, c + 1,
                                       new QTableWidgetItem(v.is_number() ? number(v.get<double>()) : QString::fromStdString(v.is_string() ? v.get<std::string>() : v.dump())));
        }
        ++row;
    }
    // What an analysis refused for an architecture is said, not left as an empty cell.
    QStringList refused;
    const json columns = lastComparison_.value("architectures", json::array());
    for (const json& column : columns) {
        const json refusals = column.value("refusals", json::object());
        for (const auto& [analysis, why] : refusals.items())
            refused << tr("%1 refused %2").arg(QString::fromStdString(analysis), text(column, "architecture"));
    }
    ui_->statusLabel->setText(text(lastComparison_, "note") + (refused.isEmpty() ? QString() : QStringLiteral(" (") + refused.join(QStringLiteral("; ")) + QLatin1Char(')')));
    return true;
}

void MatterPanel::clearView() { ui_->viewClearButton->click(); }

bool MatterPanel::showTab(const QString& title)
{
    for (int i = 0; i < ui_->tabs->count(); ++i)
        if (ui_->tabs->tabText(i) == title) {
            ui_->tabs->setCurrentIndex(i);
            return true;
        }
    return false;
}

void MatterPanel::showEvaluation(const QString& operation, const json& result)
{
    QStringList lines{tr("%1 of %2:").arg(operation, currentId())};
    for (const json& c : result.value("criteria", json::array())) {
        const QString value = c.contains("value") && c["value"].is_number() ? QStringLiteral(" (%1)").arg(c["value"].get<double>()) : QString();
        lines << QStringLiteral("  - %1: %2%3 - %4").arg(text(c, "title"), text(c, "status"), value, text(c, "message"));
    }
    // A finite-cell study (REQ-CHAT-20261128-112): the resolved blocks of N x N x N cells between their two
    // boundary conditions, beside the periodic (homogenized) value they tend to.
    const auto number = [](const json& j, const char* key) { return j.contains(key) && j[key].is_number() ? j[key].get<double>() : 0.0; };
    if (result.contains("finite") && result["finite"].is_array() && result.contains("periodic")) {
        const QString unit = text(result, "unit");
        lines << tr("  Homogenized (periodic cell): %1 %2").arg(number(result, "periodic"), 0, 'g', 4).arg(unit);
        for (const json& row : result["finite"])
            lines << tr("  %1 x %1 x %1 cells, resolved: between %2 (uniform flux) and %3 %4 (uniform gradient); gap %5 % of the periodic value")
                         .arg(static_cast<int>(number(row, "cells")))
                         .arg(number(row, "uniformFlux"), 0, 'g', 4)
                         .arg(number(row, "uniformGradient"), 0, 'g', 4)
                         .arg(unit)
                         .arg(100.0 * number(row, "relativeGap"), 0, 'f', 0);
        if (result.contains("note"))
            lines << QStringLiteral("  %1").arg(text(result, "note"));
    }
    // An explicit microstructure (the cell resolved voxel by voxel): its resolution and its phases.
    if (result.contains("resolution") && result["resolution"].is_object()) {
        const json resolution = result["resolution"];  // held: a reference into a temporary would dangle
        const json voxels = resolution.value("voxels", json::array());
        const json edges = resolution.value("resolvedDimensions", json::array());
        if (voxels.is_array() && voxels.size() == 3 && edges.is_array() && !edges.empty() && edges[0].is_number())
            lines << tr("  Voxels: %1 x %2 x %3 over a cell of %4 mm")
                         .arg(voxels[0].get<double>())
                         .arg(voxels[1].get<double>())
                         .arg(voxels[2].get<double>())
                         .arg(1e3 * edges[0].get<double>(), 0, 'g', 3);
        if (result.contains("nominalFeature") && result["nominalFeature"].is_object()) {
            const json nominal = result["nominalFeature"];
            lines << tr("  Nominal feature: %1 mm, %2 voxels across (%3)")
                         .arg(1e3 * number(nominal, "size"), 0, 'g', 3)
                         .arg(number(nominal, "voxelsAcross"), 0, 'f', 1)
                         .arg(nominal.value("resolved", false) ? tr("resolved") : tr("not resolved"));
        }
        for (const json& phase : resolution.value("phases", json::array()))
            lines << tr("  Phase %1: volume fraction %2, mean thickness %3 mm (%4 voxels)")
                         .arg(text(phase, "phase"))
                         .arg(number(phase, "fraction"), 0, 'f', 3)
                         .arg(1e3 * number(phase, "thickness"), 0, 'g', 3)
                         .arg(number(phase, "thicknessVoxels"), 0, 'f', 1);
        for (const json& in : resolution.value("interfaces", json::array()))
            if (in.contains("between") && in["between"].is_array() && in["between"].size() == 2)
                lines << tr("  Interface %1 / %2: %3 mm^2 in the cell")
                             .arg(QString::fromStdString(in["between"][0].dump()).remove(QLatin1Char('"')),
                                  QString::fromStdString(in["between"][1].dump()).remove(QLatin1Char('"')))
                             .arg(1e6 * number(in, "area"), 0, 'g', 3);
    }
    for (const json& n : result.value("notes", json::array()))
        if (n.is_string())
            lines << QStringLiteral("  %1").arg(QString::fromStdString(n.get<std::string>()));
    for (const json& n : result.value("limitations", json::array()))
        if (n.is_string())
            lines << tr("  Limitation: %1").arg(QString::fromStdString(n.get<std::string>()));
    if (result.contains("fidelity"))
        lines << tr("Fidelity: %1").arg(text(result, "fidelity"));
    if (result.contains("source"))
        lines << tr("Source: %1").arg(text(result, "source"));
    if (lines.size() == 1)
        lines << QString::fromStdString(result.dump(1));
    ui_->exploreText->setPlainText(lines.join(QLatin1Char('\n')));
}

bool MatterPanel::selectStack(const QString& id)
{
    const int index = ui_->stackCombo->findData(id);
    if (index < 0)
        return false;
    ui_->stackCombo->setCurrentIndex(index);
    return true;
}

QString MatterPanel::manufactureCell(int row, int column) const
{
    const QTableWidgetItem* item = ui_->manufactureTable->item(row, column);
    return item ? item->text() : QString();
}

void MatterPanel::showView()
{
    json options = json::object();
    if (!ui_->viewOptionsEdit->text().trimmed().isEmpty()) {
        try {
            options = json::parse(ui_->viewOptionsEdit->text().toStdString());
        } catch (const std::exception& e) {
            ui_->viewLegendLabel->setText(tr("The options are not JSON: %1").arg(QString::fromUtf8(e.what())));
            return;
        }
    }
    MatterViewLayers layers;
    layers.regions = ui_->viewRegionsCheck->isChecked();
    layers.layerBoundaries = ui_->viewLayersCheck->isChecked();
    layers.interfaces = ui_->viewInterfacesCheck->isChecked();
    layers.directions = ui_->viewDirectionsCheck->isChecked();
    layers.field = ui_->viewFieldCheck->isChecked();
    layers.opacity = static_cast<float>(ui_->viewOpacitySlider->value()) / 100.0f;
    lastView_ = json::object();
    auto r = controller_->showView(currentId(), ui_->stackCombo->currentData().toString(), ui_->viewFieldCombo->currentData().toString(), options, layers);
    ui_->viewScaleLabel->clear();
    if (!r) {
        ui_->viewLegendLabel->setText(tr("Not shown: %1").arg(QString::fromStdString(r.message())));
        return;
    }
    const json& view = r.value();
    // What was drawn, without the geometry: the field's statement and range, the regions, interfaces and directions.
    lastView_ = {{"elements", view.value("elements", 0)}, {"directions", view.value("directions", json::array()).size()},
                 {"notes", view.value("notes", json::array())}, {"regions", json::array()}, {"interfaces", json::array()}};
    for (const json& region : view.value("regions", json::array()))
        lastView_["regions"].push_back(region.value("id", std::string()));
    for (const json& in : view.value("interfaces", json::array()))
        lastView_["interfaces"].push_back({{"id", in.value("id", std::string())}, {"mechanical", in.value("mechanical", std::string())},
                                           {"thermal", in.value("thermal", std::string())}});
    if (view.contains("field") && view["field"].is_object())
        for (const char* key : {"key", "label", "unit", "sampling", "source", "minimum", "maximum"})
            if (view["field"].contains(key))
                lastView_["field"][key] = view["field"][key];
    QStringList lines;
    if (view.contains("field")) {
        const json& f = view["field"];
        lines << tr("%1 [%2], %3: %4 to %5").arg(text(f, "label"), text(f, "unit"), text(f, "sampling"), number(f["minimum"].get<double>()), number(f["maximum"].get<double>()));
        lines << tr("Computed by: %1").arg(text(f, "source"));
        // The colour scale, exactly the colours drawn, minimum on the left.
        QImage scale(256, 1, QImage::Format_RGB32);
        const auto& palette = resonant::render::sequentialPalette();
        for (int x = 0; x < 256; ++x) {
            const double t = x / 255.0 * 10.0;
            const int i = std::min(9, static_cast<int>(t));
            const double w = t - i;
            const auto& a = palette[static_cast<size_t>(i)];
            const auto& b = palette[static_cast<size_t>(i + 1)];
            scale.setPixel(x, 0, qRgb(static_cast<int>(255 * (a[0] + w * (b[0] - a[0]))), static_cast<int>(255 * (a[1] + w * (b[1] - a[1]))),
                                      static_cast<int>(255 * (a[2] + w * (b[2] - a[2])))));
        }
        ui_->viewScaleLabel->setPixmap(QPixmap::fromImage(scale.scaled(256, 16)));
    }
    lines << tr("%n region(s), %1 element(s); %2 interface(s), %3 direction(s)", nullptr, static_cast<int>(view["regions"].size()))
                 .arg(view.value("elements", 0))
                 .arg(view["interfaces"].size())
                 .arg(view["directions"].size());
    for (const json& n : view["notes"])
        lines << QStringLiteral("- %1").arg(QString::fromStdString(n.get<std::string>()));
    ui_->viewLegendLabel->setText(lines.join(QLatin1Char('\n')));
}

void MatterPanel::showWorkspace()
{
    ui_->workspaceTree->clear();
    workspace_ = json::object();
    if (!controller_ || currentId().isEmpty())
        return;
    auto r = controller_->evaluate(currentId(), QStringLiteral("workspace"), json::object());
    if (!r) {
        ui_->workspaceNextLabel->setText(tr("Not read: %1").arg(QString::fromStdString(r.message())));
        return;
    }
    workspace_ = r.value();
    const auto whereText = [](const json& w) {
        QString place = w.contains("dock") ? QObject::tr("%1 dock").arg(text(w, "dock")) : QObject::tr("Matter panel, %1").arg(text(w, "tab"));
        return place + QStringLiteral(" - ") + text(w, "service");
    };
    const auto add = [&](QTreeWidgetItem* parent, const json& e, const QString& label) {
        auto* item = new QTreeWidgetItem(parent, {label, text(e, "status"), QString::fromStdString(e.value("evidence", json::object()).dump()), whereText(e["where"])});
        item->setData(0, Qt::UserRole, QString::fromStdString(e["where"].dump()));
        item->setToolTip(2, item->text(2));
    };
    auto* steps = new QTreeWidgetItem(ui_->workspaceTree, {tr("Guided workflow")});
    for (const json& s : workspace_.value("steps", json::array()))
        add(steps, s, QStringLiteral("%1. %2").arg(s.value("step", 0)).arg(text(s, "title")));
    auto* items = new QTreeWidgetItem(ui_->workspaceTree, {tr("Workspace")});
    for (const json& i : workspace_.value("items", json::array()))
        add(items, i, text(i, "title"));
    ui_->workspaceTree->expandAll();
    for (int c = 0; c < 4; ++c)
        ui_->workspaceTree->resizeColumnToContents(c);
    const json next = workspace_.value("next", json());
    ui_->workspaceNextLabel->setText(next.is_object() ? tr("Next: step %1, %2 (%3)").arg(next.value("step", 0)).arg(text(next, "title"), text(next, "status"))
                                                      : tr("Every step is done or does not apply."));
}

void MatterPanel::showHistory()
{
    ui_->historyTable->setRowCount(0);
    ui_->historyDerivedLabel->clear();
    if (!controller_ || currentId().isEmpty())
        return;
    auto r = controller_->evaluate(currentId(), QStringLiteral("history"), json::object());
    if (!r) {
        ui_->historyDerivedLabel->setText(tr("Not read: %1").arg(QString::fromStdString(r.message())));
        return;
    }
    for (const json& h : r.value().value("history", json::array())) {
        const int row = ui_->historyTable->rowCount();
        ui_->historyTable->insertRow(row);
        QStringList changes;
        for (const json& c : h.value("changes", json::array()))
            changes << QString::fromStdString(c.get<std::string>());
        const QStringList cells{text(h, "revision"), text(h, "from"), text(h, "reason"), text(h, "date"), text(h, "basis"), changes.join(QStringLiteral("; "))};
        for (int c = 0; c < cells.size(); ++c)
            ui_->historyTable->setItem(row, c, new QTableWidgetItem(cells[c]));
    }
    QStringList derived;
    for (const json& d : r.value().value("derived", json::array()))
        derived << QString::fromStdString(d.get<std::string>());
    const QString parent = text(r.value(), "parent");
    ui_->historyDerivedLabel->setText((parent.isEmpty() ? tr("No parent.") : tr("Alternative of %1.").arg(parent)) + QLatin1Char(' ') +
                                      (derived.isEmpty() ? tr("No revision is derived from it.") : tr("Derived from it: %1.").arg(derived.join(QStringLiteral(", ")))));
}

void MatterPanel::goToSelectedStep()
{
    const QTreeWidgetItem* item = ui_->workspaceTree->currentItem();
    if (!item || item->data(0, Qt::UserRole).toString().isEmpty())
        return;
    const json where = json::parse(item->data(0, Qt::UserRole).toString().toStdString());
    if (where.contains("dock")) {
        emit dockRequested(text(where, "dock"));
        return;
    }
    const QString tab = text(where, "tab");
    for (int i = 0; i < ui_->tabs->count(); ++i)
        if (ui_->tabs->tabText(i) == tab)
            ui_->tabs->setCurrentIndex(i);
}

int MatterPanel::workspaceSteps() const
{
    return ui_->workspaceTree->topLevelItemCount() > 0 ? ui_->workspaceTree->topLevelItem(0)->childCount() : 0;
}

int MatterPanel::workspaceItems() const
{
    return ui_->workspaceTree->topLevelItemCount() > 1 ? ui_->workspaceTree->topLevelItem(1)->childCount() : 0;
}

QString MatterPanel::workspaceStatus(int step) const
{
    if (step < 1 || step > workspaceSteps())
        return {};
    return ui_->workspaceTree->topLevelItem(0)->child(step - 1)->text(1);
}

QString MatterPanel::workspaceNext() const
{
    return ui_->workspaceNextLabel->text();
}

void MatterPanel::selectWorkspaceStep(int step)
{
    if (step >= 1 && step <= workspaceSteps())
        ui_->workspaceTree->setCurrentItem(ui_->workspaceTree->topLevelItem(0)->child(step - 1));
}

QPushButton* MatterPanel::workspaceGoButton() const
{
    return ui_->workspaceGoButton;
}

int MatterPanel::historyRows() const
{
    return ui_->historyTable->rowCount();
}

QString MatterPanel::historyDerived() const
{
    return ui_->historyDerivedLabel->text();
}

QString MatterPanel::currentTabTitle() const
{
    return ui_->tabs->tabText(ui_->tabs->currentIndex());
}

void MatterPanel::selectViewField(const QString& key)
{
    const int index = ui_->viewFieldCombo->findData(key);
    if (index >= 0)
        ui_->viewFieldCombo->setCurrentIndex(index);
}

void MatterPanel::setViewOptions(const QString& options)
{
    ui_->viewOptionsEdit->setText(options);
}

void MatterPanel::setViewLayers(bool regions, bool layerBoundaries, bool interfaces, bool directions, bool field)
{
    ui_->viewRegionsCheck->setChecked(regions);
    ui_->viewLayersCheck->setChecked(layerBoundaries);
    ui_->viewInterfacesCheck->setChecked(interfaces);
    ui_->viewDirectionsCheck->setChecked(directions);
    ui_->viewFieldCheck->setChecked(field);
}

QPushButton* MatterPanel::viewShowButton() const
{
    return ui_->viewShowButton;
}

void MatterPanel::setMicrostructureOptions(const QString& options)
{
    ui_->microstructureEdit->setText(options);
}

QPushButton* MatterPanel::visualizeButton() const
{
    return ui_->visualizeButton;
}

QString MatterPanel::visualizationText() const
{
    return ui_->visualizeLabel->text();
}

void MatterPanel::setVisualizationError(const QString& message)
{
    lastRegistered_.clear();
    ui_->visualizeLabel->setText(tr("Not registered: %1").arg(message));
}

void MatterPanel::setVisualizationResult(const json& report, const QStringList& registered)
{
    lastRegistered_ = registered;
    QStringList lines;
    lines << tr("%n dataset(s) in the visualization workspace:", nullptr, static_cast<int>(registered.size()));
    // Level by level, each with whether it is resolved or homogenized.
    // A stack's field has no navigation and no manufacturing maps: the report carries them as null, which
    // value() returns as it is (it falls back only for a missing key).
    const auto object = [&report](const char* key) { return report.contains(key) && report[key].is_object() ? report[key] : json::object(); };
    const json navigation = object("navigation");
    const json levels = navigation.value("levels", json::array());
    for (const json& l : levels) {
        QStringList names;
        for (const json& id : l.value("datasets", json::array()))
            names << QString::fromStdString(id.get<std::string>().substr(id.get<std::string>().rfind('/') + 1));
        lines << tr("- %1 (%2): %3").arg(text(l, "scale"), text(l, "representation"), names.isEmpty() ? text(l, "shows") : names.join(QStringLiteral(", ")));
    }
    if (levels.empty())
        for (const QString& id : registered)
            lines << QStringLiteral("- %1").arg(id);
    const json manufacturing = object("manufacturing");
    for (const char* check : {"thin", "support"})
        if (manufacturing.contains(check))
            lines << tr("Manufacturing, %1: %2").arg(QString::fromLatin1(check), text(manufacturing[check], "status")) +
                         (manufacturing[check].contains("reason") ? QStringLiteral(" (%1)").arg(text(manufacturing[check], "reason")) : QString());
    if (report.contains("warnings") && report["warnings"].is_array())
        for (const json& w : report["warnings"])
            if (w.is_string())
                lines << QStringLiteral("- %1").arg(QString::fromStdString(w.get<std::string>()));
    ui_->visualizeLabel->setText(lines.join(QLatin1Char('\n')));
}

QString MatterPanel::viewLegend() const
{
    return ui_->viewLegendLabel->text();
}

QString MatterPanel::exportCadTo(const QString& path, const QString& format)
{
    json options = json::object();
    if (!ui_->viewOptionsEdit->text().trimmed().isEmpty())
        try {
            options = json::parse(ui_->viewOptionsEdit->text().toStdString());
        } catch (const std::exception&) {
        }
    auto r = controller_->exportCad(currentId(), ui_->stackCombo->currentData().toString(), format, options);
    if (!r)
        return QString::fromStdString(r.message());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(r.value().content.toUtf8()) < 0)
        return tr("The file could not be written.");
    ui_->statusLabel->setText(tr("Exported %1 (%2). Not carried: see the notes.").arg(QFileInfo(path).fileName(), format.toUpper()) + QStringLiteral("\n- ") +
                              r.value().notes.join(QStringLiteral("\n- ")));
    return {};
}

MatterEditorDialog* MatterPanel::showEditor()
{
    if (!editor_)
        editor_ = new MatterEditorDialog(*controller_, this);
    editor_->load(currentId());
    editor_->show();
    editor_->raise();
    return editor_;
}

QString MatterPanel::currentId() const
{
    return ui_->architectureCombo->currentData().toString();
}

void MatterPanel::refresh()
{
    if (!controller_)
        return;
    const QSignalBlocker b(ui_->architectureCombo);
    const QString current = currentId();
    ui_->architectureCombo->clear();
    for (const json& a : controller_->architectures())
        ui_->architectureCombo->addItem(QStringLiteral("%1 (%2)").arg(text(a, "name"), text(a, "representation")), text(a, "id"));
    if (const int i = ui_->architectureCombo->findData(current); i >= 0)
        ui_->architectureCombo->setCurrentIndex(i);
    showArchitecture();
}

void MatterPanel::showArchitecture()
{
    current_ = controller_ ? controller_->architecture(currentId()) : json::object();
    ui_->regionTable->setRowCount(0);
    if (current_.empty()) {
        ui_->statusLabel->setText(tr("The project has no architecture."));
        ui_->stackView->setStack(json::array(), json::array());
        return;
    }
    const QString rep = text(current_, "representation");
    int errors = 0;
    for (const json& i : current_.value("issues", json::array()))
        errors += i.value("severity", std::string()) == "error" ? 1 : 0;
    ui_->statusLabel->setText(tr("%1 - %2 architecture, revision %3%4")
                                  .arg(text(current_, "name"), rep, text(current_, "revision"),
                                       errors > 0 ? tr("; %1 validation errors").arg(errors) : QString()));
    const json regions = current_.value("regions", json::array());
    ui_->regionTable->setRowCount(static_cast<int>(regions.size()));
    for (size_t i = 0; i < regions.size(); ++i) {
        const json& r = regions[i];
        QString made = text(r, "materialId");
        const json comp = r.value("composition", json::object());
        if (!comp.value("constituents", json::array()).empty() && comp.value("constituents", json::array()).size() > 1)
            made = tr("composition (%1)").arg(comp.value("method", std::string()).empty() ? tr("no method") : QString::fromStdString(comp["method"].get<std::string>()));
        QStringList aniso;
        const json sets = r.value("anisotropic", json::object());
        for (const auto& [k, v] : sets.items())
            aniso << QString::fromStdString(k);
        fill(ui_->regionTable, static_cast<int>(i), {text(r, "id"), text(r, "role"), text(r, "object"), text(r, "extent"), made, text(r, "process"), aniso.join(QStringLiteral(", "))});
    }
    {
        const QSignalBlocker sb(ui_->stackCombo);
        ui_->stackCombo->clear();
        for (const json& s : current_.value("stacks", json::array()))
            ui_->stackCombo->addItem(text(s, "name").isEmpty() ? text(s, "id") : text(s, "name"), text(s, "id"));
    }
    showStack();
}

void MatterPanel::showStack()
{
    const QString sid = ui_->stackCombo->currentData().toString();
    json stack;
    for (const json& s : current_.value("stacks", json::array()))
        if (text(s, "id") == sid)
            stack = s;
    json layers = json::array(), interfaces = json::array();
    ui_->interfaceTable->setRowCount(0);
    if (stack.is_null()) {
        ui_->stackView->setStack(layers, interfaces);
        return;
    }
    auto roleOf = [this](const std::string& region) {
        for (const json& r : current_.value("regions", json::array()))
            if (r.value("id", std::string()) == region)
                return r.value("role", std::string());
        return std::string();
    };
    const json ls = stack.value("layers", json::array());
    for (size_t i = 0; i < ls.size(); ++i) {
        const json& l = ls[i];
        const json pattern = l.value("pattern", json::object());
        layers.push_back({{"id", l.value("id", std::string())},
                          {"region", l.value("region", std::string())},
                          {"role", roleOf(l.value("region", std::string()))},
                          {"thickness", l.value("thickness", 0.0)},
                          {"pattern", pattern.value("kind", std::string("uniform"))},
                          {"coverage", pattern.value("end", 1.0) - pattern.value("start", 0.0)}});
        if (i + 1 >= ls.size() || ls[i + 1].value("region", std::string()) == l.value("region", std::string()))
            continue;
        const std::string a = l.value("region", std::string()), b = ls[i + 1].value("region", std::string());
        json found;
        for (const json& in : current_.value("interfaces", json::array())) {
            const json rr = in.value("regions", json::array());
            if (rr.size() == 2 && ((rr[0] == a && rr[1] == b) || (rr[0] == b && rr[1] == a)))
                found = in;
        }
        QStringList models;
        std::string first;
        if (!found.is_null())
            for (const json& m : found.value("models", json::array())) {
                QString t = QString::fromStdString(m.value("kind", std::string()));
                const json parameters = m.value("parameters", json::object());
                for (const auto& [k, v] : parameters.items())
                    t += QStringLiteral(" %1 = %2 %3").arg(QString::fromStdString(k), number(v.value("value", 0.0)), QString::fromStdString(v.value("unit", std::string())));
                models << t;
                if (first.empty() || m.value("kind", std::string()) != "perfect")
                    first = m.value("kind", std::string());
            }
        interfaces.push_back({{"below", static_cast<int>(i)}, {"model", first}});
        const int row = ui_->interfaceTable->rowCount();
        ui_->interfaceTable->setRowCount(row + 1);
        fill(ui_->interfaceTable, row,
             {found.is_null() ? tr("(none declared)") : QString::fromStdString(found.value("id", std::string())), QString::fromStdString(a + " / " + b),
              models.isEmpty() ? tr("nothing is assumed about it") : models.join(QStringLiteral("; "))});
    }
    ui_->stackView->setStack(layers, interfaces);
}

int MatterPanel::architectureCount() const { return ui_->architectureCombo->count(); }
void MatterPanel::selectArchitecture(const QString& id) { ui_->architectureCombo->setCurrentIndex(ui_->architectureCombo->findData(id)); }
void MatterPanel::selectAnalysis(const QString& id) { ui_->analysisCombo->setCurrentIndex(ui_->analysisCombo->findData(id)); }
void MatterPanel::setOptions(const QString& options) { ui_->optionsEdit->setText(options); }
int MatterPanel::regionRows() const { return ui_->regionTable->rowCount(); }
int MatterPanel::interfaceRows() const { return ui_->interfaceTable->rowCount(); }
StackView* MatterPanel::stackView() const { return ui_->stackView; }
QPushButton* MatterPanel::runButton() const { return ui_->runButton; }
QPushButton* MatterPanel::manufactureButton() const { return ui_->manufactureButton; }
QPushButton* MatterPanel::exploreButton() const { return ui_->exploreButton; }
QPushButton* MatterPanel::mechanismsButton() const { return ui_->mechanismsButton; }
QPushButton* MatterPanel::duplicateButton() const { return ui_->duplicateButton; }
QPushButton* MatterPanel::compareButton() const { return ui_->compareButton; }
QPushButton* MatterPanel::systemButton() const { return ui_->systemButton; }
QString MatterPanel::resultText() const { return ui_->resultText->toPlainText(); }
int MatterPanel::plottedPoints() const { return ui_->resultPlot->pointCount(); }
QString MatterPanel::manufactureStatus() const { return ui_->manufactureStatus->text(); }
int MatterPanel::manufactureRows() const { return ui_->manufactureTable->rowCount(); }
QString MatterPanel::exploreText() const { return ui_->exploreText->toPlainText(); }
int MatterPanel::compareRows() const { return ui_->compareTable->rowCount(); }
int MatterPanel::compareColumns() const { return ui_->compareTable->columnCount(); }
QString MatterPanel::statusText() const { return ui_->statusLabel->text(); }
void MatterPanel::setMechanismDomains(const QString& from, const QString& to)
{
    ui_->fromCombo->setCurrentText(from);
    ui_->toCombo->setCurrentText(to);
}
