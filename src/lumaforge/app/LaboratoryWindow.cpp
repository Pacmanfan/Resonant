#include "LaboratoryWindow.h"

#include "BackgroundTask.h"
#include "CollapsibleSection.h"
#include "DemoViewWidget.h"
#include "LumaLaboratory.h"
#include "LaboratoryOperations.h"
#include "LumaProjectController.h"
#include "ui_LaboratoryWindow.h"

#include <QBrush>
#include <QColor>
#include <QFileDialog>
#include <QFont>
#include <QHeaderView>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTableWidgetItem>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <limits>

namespace lumaforge {

using nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;

QString q(const std::string& s)
{
    return QString::fromStdString(s);
}

QString q(const json& j, const char* key)
{
    return j.is_object() && j.contains(key) && j[key].is_string() ? q(j[key].get<std::string>()) : QString();
}

QString number(double v)
{
    return QString::number(v, 'g', 5);
}

QString html(const QString& s)
{
    return s.toHtmlEscaped();
}

QTableWidgetItem* cell(const QString& text, bool editable = false)
{
    auto* item = new QTableWidgetItem(text);
    Qt::ItemFlags f = Qt::ItemIsSelectable | Qt::ItemIsEnabled;
    if (editable)
        f |= Qt::ItemIsEditable;
    item->setFlags(f);
    item->setToolTip(text);
    return item;
}

void fit(QTableWidget* t, int stretch)
{
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->horizontalHeader()->setSectionResizeMode(stretch, QHeaderView::Stretch);
    t->verticalHeader()->setVisible(false);
    t->setWordWrap(true);
}

// A shown value in the unit people read: lengths in µm, angles in degrees.
struct Shown {
    QString unit;
    double scale = 1.0;
};

Shown shownUnit(const std::string& unit)
{
    if (unit == "m")
        return {QStringLiteral("µm"), 1e6};
    if (unit == "rad")
        return {QStringLiteral("°"), 180.0 / kPi};
    if (unit == "count")
        return {QObject::tr("passes"), 1.0};
    return {q(unit), 1.0};
}

QString shownValue(const json& v, const std::string& unit)
{
    if (!v.is_number())
        return QStringLiteral("—");
    const Shown s = shownUnit(unit);
    return number(v.get<double>() * s.scale) + (s.unit.isEmpty() ? QString() : QStringLiteral(" ") + s.unit);
}

// Any JSON value as short text.
QString text(const json& v)
{
    if (v.is_null())
        return QStringLiteral("—");
    if (v.is_string())
        return q(v.get<std::string>());
    if (v.is_number_float())
        return number(v.get<double>());
    if (v.is_boolean())
        return v.get<bool>() ? QObject::tr("yes") : QObject::tr("no");
    if (v.is_object() && v.contains("value") && v["value"].is_number()) {
        QString t = number(v["value"].get<double>());
        if (v.contains("unit") && v["unit"].is_string() && !v["unit"].get<std::string>().empty())
            t += QStringLiteral(" ") + q(v["unit"].get<std::string>());
        if (v.contains("standard") && v["standard"].is_number() && v["standard"].get<double>() > 0.0)
            t += QStringLiteral(" ± ") + number(v["standard"].get<double>());
        return t;
    }
    const std::string d = v.dump();
    return q(d.size() > 160 ? d.substr(0, 157) + "..." : d);
}

// "name = value; ..." as an object (numbers kept as numbers), and back.
json parsePairs(const QString& s)
{
    json out = json::object();
    for (const QString& part : s.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        const int eq = part.indexOf(QLatin1Char('='));
        if (eq <= 0)
            continue;
        const QString key = part.left(eq).trimmed(), value = part.mid(eq + 1).trimmed();
        if (key.isEmpty())
            continue;
        bool ok = false;
        const double d = value.toDouble(&ok);
        if (ok)
            out[key.toStdString()] = d;
        else
            out[key.toStdString()] = value.toStdString();
    }
    return out;
}

QString pairs(const json& o)
{
    QStringList parts;
    if (o.is_object())
        for (const auto& [k, v] : o.items())
            parts << QStringLiteral("%1 = %2").arg(q(k), v.is_string() ? q(v.get<std::string>()) : q(v.dump()));
    return parts.join(QStringLiteral("; "));
}

// A table of a JSON array of objects (the columns of the first), or nothing.
QString htmlTable(const json& rows)
{
    if (!rows.is_array() || rows.empty() || !rows.front().is_object())
        return {};
    QStringList columns;
    for (const auto& [k, v] : rows.front().items())
        columns << q(k);
    QString out = QStringLiteral("<table border='1' cellspacing='0' cellpadding='3'><tr>");
    for (const QString& c : columns)
        out += QStringLiteral("<th>%1</th>").arg(html(c));
    out += QStringLiteral("</tr>");
    for (const json& r : rows) {
        out += QStringLiteral("<tr>");
        for (const QString& c : columns)
            out += QStringLiteral("<td>%1</td>").arg(html(text(r.value(c.toStdString(), json()))));
        out += QStringLiteral("</tr>");
    }
    return out + QStringLiteral("</table>");
}

// Rows as a table with the columns given (header, key).
QString htmlTable(const std::vector<std::pair<QString, std::string>>& columns, const json& rows)
{
    QString out = QStringLiteral("<table border='1' cellspacing='0' cellpadding='3'><tr>");
    for (const auto& c : columns)
        out += QStringLiteral("<th>%1</th>").arg(html(c.first));
    out += QStringLiteral("</tr>");
    for (const json& r : rows) {
        out += QStringLiteral("<tr>");
        for (const auto& c : columns)
            out += QStringLiteral("<td>%1</td>").arg(html(text(r.value(c.second, json()))));
        out += QStringLiteral("</tr>");
    }
    return out + QStringLiteral("</table>");
}

// An object's fields, one line each; arrays of objects as tables.
QString htmlFields(const json& o)
{
    if (!o.is_object())
        return {};
    QString list, tables;
    for (const auto& [k, v] : o.items()) {
        if (v.is_array() && !v.empty() && v.front().is_object())
            tables += QStringLiteral("<p><b>%1</b></p>%2").arg(html(q(k)), htmlTable(v));
        else if (v.is_object() && !(v.contains("value") && v["value"].is_number()))
            list += QStringLiteral("<li><b>%1</b>: %2</li>").arg(html(q(k)), html(pairs(v)));
        else
            list += QStringLiteral("<li><b>%1</b>: %2</li>").arg(html(q(k)), html(text(v)));
    }
    return (list.isEmpty() ? QString() : QStringLiteral("<ul>%1</ul>").arg(list)) + tables;
}

DemoView rasterView(const resonant::optics::Raster& r, const QString& title, double metresPerCell, const std::string& kind)
{
    DemoView v;
    v.id = title.toStdString();
    v.title = title.toStdString();
    v.kind = kind;
    v.nx = std::size_t(r.nx);
    v.ny = std::size_t(r.ny);
    const bool metres = metresPerCell > 0.0;
    const double d = metres ? metresPerCell * 1e3 : 1.0;
    v.dx = v.dy = d;
    v.x0 = v.y0 = 0.5 * d;
    v.xLabel = metres ? "x [mm]" : "x [pixels]";
    v.yLabel = metres ? "y [mm]" : "y [pixels]";
    v.values = r.v;
    v.quantity = kind == "difference" ? "measured − predicted" : "intensity";
    v.unit = "relative";
    double lo = 0.0, hi = 0.0;
    for (double x : r.v)
        if (std::isfinite(x)) {
            lo = std::min(lo, x);
            hi = std::max(hi, x);
        }
    if (kind == "difference") {
        const double m = std::max({std::abs(lo), std::abs(hi), 1e-300});
        lo = -m;
        hi = m;
    }
    v.minimum = lo;
    v.maximum = hi > lo ? hi : lo + 1.0;
    if (kind == "intensity" && lo >= 0.0) {
        v.logDecades = 3;  // weak orders and halos stay visible beside the strongest spot
        v.normalization = "logarithmic, 3 decades below the peak";
    }
    return v;
}

const char* kStatuses[][2] = {{"planned", "Planned"},
                              {"fabricated", "Made"},
                              {"measured", "Measured"},
                              {"analyzed", "Analysed"},
                              {"abandoned", "Abandoned"}};

}  // namespace

LaboratoryWindow::LaboratoryWindow(LumaProjectController* controller, QWidget* parent)
    : QWidget(parent), controller_(controller), ui_(std::make_unique<Ui::LaboratoryWindow>()), task_(new BackgroundTask(this))
{
    ui_->setupUi(this);
    setWindowFlag(Qt::Window, true);
    fit(ui_->measurementsTable, 4);
    fit(ui_->compareTable, 2);
    ui_->compareTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    fit(ui_->stepsTable, 3);
    fit(ui_->calibrationHistoryTable, 3);
    ui_->calibrationHistoryTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    ui_->experimentsSplitter->setSizes({300, 980});
    ui_->analysisSplitter->setSizes({330, 300});
    for (const QString& message : {tr("The measured picture appears here."), tr("The predicted picture appears here."),
                                   tr("The difference (measured − predicted, after registration) appears here.")}) {
        auto* v = new DemoViewWidget(this);
        v->clear(message);
        ui_->analysisViewsLayout->addWidget(v);
        views_.push_back(v);
    }
    record_ = new CollapsibleSection(ui_->recordToggle, ui_->recordBody, tr("Record the making"), false, this);
    importMore_ = new CollapsibleSection(ui_->importAdvancedToggle, ui_->importAdvanced, tr("More about the file"), false, this);

    for (const auto& s : kStatuses)
        ui_->statusCombo->addItem(tr(s[1]), QString::fromLatin1(s[0]));
    ui_->reportFormatCombo->addItem(tr("Markdown"), QStringLiteral("markdown"));
    ui_->reportFormatCombo->addItem(tr("HTML"), QStringLiteral("html"));
    ui_->provenanceCombo->addItem(tr("Measured on a made part"), QStringLiteral("measured"));
    ui_->provenanceCombo->addItem(tr("Synthetic (to try an analysis; not evidence)"), QStringLiteral("synthetic"));
    ui_->kindCombo->addItem(tr("From the file's name"), QString());
    ui_->kindCombo->addItem(tr("Camera image"), QStringLiteral("image"));
    ui_->kindCombo->addItem(tr("Grid of values (CSV)"), QStringLiteral("grid"));
    ui_->kindCombo->addItem(tr("Spectrum (CSV)"), QStringLiteral("spectrum"));
    ui_->kindCombo->addItem(tr("Photograph (kept, not analysed)"), QStringLiteral("photograph"));
    ui_->channelCombo->addItem(tr("Luminance"), QStringLiteral("luminance"));
    ui_->channelCombo->addItem(tr("Red"), QStringLiteral("red"));
    ui_->channelCombo->addItem(tr("Green"), QStringLiteral("green"));
    ui_->channelCombo->addItem(tr("Blue"), QStringLiteral("blue"));
    ui_->roleCombo->addItem(tr("A picture"), QString());
    ui_->roleCombo->addItem(tr("A frame of a focus scan"), QStringLiteral("zstack"));
    ui_->roleCombo->addItem(tr("A dark frame (background)"), QStringLiteral("dark"));
    ui_->analysisKindCombo->addItem(tr("Picture: background, contrast, spatial frequency"), QStringLiteral("image"));
    ui_->analysisKindCombo->addItem(tr("Diffraction orders: positions, period, shares"), QStringLiteral("orders"));
    ui_->analysisKindCombo->addItem(tr("Beam profile (ISO 11146 second moments)"), QStringLiteral("beam"));
    ui_->analysisKindCombo->addItem(tr("Focus: the focus-scan frames"), QStringLiteral("focus"));
    ui_->analysisKindCombo->addItem(tr("Reconstruction: the measured picture against the predicted one"), QStringLiteral("reconstruction"));
    ui_->analysisKindCombo->addItem(tr("Spectrum: peak, width, against the predicted one"), QStringLiteral("spectrum"));
    ui_->analysisKindCombo->addItem(tr("A value measured by hand"), QStringLiteral("scalar"));
    ui_->progressBar->setVisible(false);

    connect(controller_, &LumaProjectController::changed, this, [this] {
        if (isVisible())
            refresh();
    });
    connect(controller_, &LumaProjectController::projectReplaced, this, [this] {
        ui_->experimentList->clearSelection();
        refresh();
    });
    connect(ui_->experimentList, &QListWidget::currentRowChanged, this, [this] {
        if (!loading_)
            showExperiment();
    });
    connect(ui_->newExperimentButton, &QPushButton::clicked, this, [this] { createExperiment(); });
    connect(ui_->saveRecordButton, &QPushButton::clicked, this, [this] { saveRecord(); });
    connect(ui_->exportReportButton, &QPushButton::clicked, this, [this] { exportReport(); });
    connect(ui_->importButton, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(this, tr("Import a measurement"), QString(),
                                                          tr("Measurements (*.png *.pgm *.ppm *.pnm *.jpg *.jpeg *.bmp *.tga *.hdr *.csv "
                                                             "*.tsv *.txt);;All files (*)"));
        if (!path.isEmpty())
            importMeasurement(path);
    });
    connect(ui_->analyzeButton, &QPushButton::clicked, this, [this] { analyze(); });
    connect(ui_->analysisKindCombo, &QComboBox::currentIndexChanged, this, [this] { updateEnabled(); });
    connect(ui_->compareButton, &QPushButton::clicked, this, [this] {
        compare(ui_->compareACombo->currentData().toString(), ui_->compareBCombo->currentData().toString());
    });
    connect(ui_->calibrationArtifactCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (!loading_)
            showArtifactSteps();
    });
    connect(ui_->prepareJobButton, &QPushButton::clicked, this, [this] {
        const QString a = ui_->calibrationArtifactCombo->currentData().toString();
        if (!a.isEmpty())
            emit jobRequested(a);
    });
    connect(ui_->calibrationIntro, &QLabel::linkActivated, this, [this](const QString&) { emit fabricationRequested(); });
    connect(ui_->recordRunButton, &QPushButton::clicked, this, [this] { recordRun(); });
    connect(ui_->loadRunButton, &QPushButton::clicked, this, [this] { loadRun(); });
    connect(ui_->newRunButton, &QPushButton::clicked, this, [this] { showArtifactSteps(); });
    connect(ui_->reviseRunButton, &QPushButton::clicked, this, [this] { reviseRun(); });
    connect(ui_->applyButton, &QPushButton::clicked, this, [this] { applyCalibration(); });
    connect(task_, &BackgroundTask::finished, this, [this](bool ok, const QString& message) {
        ui_->progressBar->setVisible(false);
        const auto update = pendingUpdate_;
        const auto out = pendingOut_;
        Done done = std::move(pendingDone_);
        pendingUpdate_.reset();
        pendingOut_.reset();
        pendingDone_ = nullptr;
        if (!ok || !update || !out) {
            fail(message.isEmpty() ? tr("the calculation failed") : message);
            updateEnabled();
            return;
        }
        if (update->changed || update->fabrication.changed || !update->blobs.empty()) {
            if (controller_->recordLaboratory(*update, basedOn_).is_null()) {
                fail(controller_->lastError());
                updateEnabled();
                return;
            }
        }
        lastResult_ = *out;
        refresh();
        if (done)
            done(*out);
        updateEnabled();
    });
    refresh();
}

LaboratoryWindow::~LaboratoryWindow() = default;

void LaboratoryWindow::fail(const QString& message)
{
    lastError_ = message;
    ui_->statusLabel->setText(tr("Not done: %1").arg(message));
}

json LaboratoryWindow::call(const std::string& operation, const json& arguments)
{
    lastError_.clear();
    json r = controller_->call(operation, arguments);
    if (r.is_null())
        fail(controller_->lastError());
    return r;
}

bool LaboratoryWindow::start(const std::string& operation, json arguments, Done done)
{
    if (task_->running()) {
        fail(tr("A calculation is running"));
        return false;
    }
    if (!controller_->hasProject()) {
        fail(tr("No project is open"));
        return false;
    }
    lastError_.clear();
    auto project = std::make_shared<LumaProject>(controller_->project());
    auto update = std::make_shared<LaboratoryUpdate>();
    auto out = std::make_shared<json>();
    const std::filesystem::path user = controller_->service().fabricationLibraryDirectory();
    pendingUpdate_ = update;
    pendingOut_ = out;
    pendingDone_ = std::move(done);
    basedOn_ = controller_->changeCount();
    ui_->progressBar->setVisible(true);
    ui_->statusLabel->setText(tr("Calculating with the optical engine..."));
    for (QPushButton* b : {ui_->newExperimentButton, ui_->analyzeButton, ui_->recordRunButton})
        b->setEnabled(false);
    const bool started = task_->start(q(operation), [project, update, out, user, operation, arguments](resonant::compute::ThreadPool* pool) -> std::string {
        LaboratoryContext ctx;
        ctx.project = project.get();
        ctx.userDirectory = user;
        ctx.pool = pool;
        auto r = laboratoryOperation(operation, arguments, ctx, *update);
        if (!r)
            return "no operation " + operation;
        if (!*r)
            return r->message();
        *out = r->value();
        return {};
    });
    if (!started) {
        ui_->progressBar->setVisible(false);
        pendingUpdate_.reset();
        pendingOut_.reset();
        pendingDone_ = nullptr;
        fail(tr("A calculation is running"));
        updateEnabled();
    }
    return started;
}

bool LaboratoryWindow::running() const
{
    return task_->running();
}

bool LaboratoryWindow::waitForResult(int milliseconds)
{
    return task_->wait(milliseconds) && lastError_.isEmpty();
}

// ---------------------------------------------------------------- experiments

void LaboratoryWindow::refresh()
{
    const QString keep = currentExperiment();
    loading_ = true;
    ui_->experimentList->clear();
    experiments_ = json::array();
    if (!controller_->hasProject()) {
        ui_->projectLabel->setText(tr("<b>No project is open.</b> Experiments and calibration runs are kept in the project of the "
                                      "design that was made: open it (File &gt; Open) or start one from the home screen."));
        ui_->compareACombo->clear();
        ui_->compareBCombo->clear();
        loading_ = false;
        showExperiment();
        showCalibration();
        updateEnabled();
        return;
    }
    const json list = controller_->service().call("experiment.list", json::object());
    if (list.value("ok", false))
        experiments_ = list["result"].value("experiments", json::array());
    int designs = 0, runs = 0;
    for (const json& e : experiments_) {
        const bool calibration = e.value("kind", std::string()) == "calibration";
        (calibration ? runs : designs)++;
        QString status = q(e, "status");
        for (const auto& s : kStatuses)
            if (status == QLatin1String(s[0]))
                status = tr(s[1]);
        auto* item = new QListWidgetItem(QStringLiteral("%1\n%2 · %3 · revision %4")
                                             .arg(q(e, "name"), calibration ? tr("calibration run") : tr("design experiment"), status)
                                             .arg(e.value("revision", 1)),
                                         ui_->experimentList);
        item->setData(Qt::UserRole, q(e, "id"));
        item->setToolTip(tr("%1: %2 measurements, %3 analyses").arg(q(e, "id")).arg(e.value("measurements", 0)).arg(e.value("analyses", 0)));
    }
    const LumaProject& p = controller_->project();
    ui_->projectLabel->setText(tr("<b>%1</b> (%2): %3 design experiments, %4 calibration runs.")
                                   .arg(html(q(p.info.name)), html(q(p.kind)))
                                   .arg(designs)
                                   .arg(runs));
    for (QComboBox* c : {ui_->compareACombo, ui_->compareBCombo}) {
        const QString was = c->currentData().toString();
        const QSignalBlocker b(c);
        c->clear();
        for (const json& e : experiments_)
            c->addItem(QStringLiteral("%1 (%2)").arg(q(e, "name"), q(e, "id")), q(e, "id"));
        const int i = c->findData(was);
        if (i >= 0)
            c->setCurrentIndex(i);
    }
    // Two different experiments by default: the newest two.
    const int count = ui_->compareBCombo->count(), a = ui_->compareACombo->currentIndex();
    if (count > 1 && ui_->compareBCombo->currentIndex() == a)
        ui_->compareBCombo->setCurrentIndex(a == count - 1 ? a - 1 : count - 1);
    int row = -1;
    for (int i = 0; i < ui_->experimentList->count(); ++i)
        if (ui_->experimentList->item(i)->data(Qt::UserRole).toString() == keep)
            row = i;
    if (row < 0 && ui_->experimentList->count() > 0)
        row = ui_->experimentList->count() - 1;
    ui_->experimentList->setCurrentRow(row);
    loading_ = false;
    showExperiment();
    showCalibration();
    updateEnabled();
}

QString LaboratoryWindow::currentExperiment() const
{
    const QListWidgetItem* item = ui_->experimentList->currentItem();
    return item ? item->data(Qt::UserRole).toString() : QString();
}

bool LaboratoryWindow::selectExperiment(const QString& id)
{
    for (int i = 0; i < ui_->experimentList->count(); ++i)
        if (ui_->experimentList->item(i)->data(Qt::UserRole).toString() == id) {
            ui_->experimentList->setCurrentRow(i);
            showExperiment();
            return true;
        }
    return false;
}

json LaboratoryWindow::experiment() const
{
    const QString id = currentExperiment();
    if (id.isEmpty() || !controller_->hasProject())
        return nullptr;
    const json r = controller_->service().call("experiment.get", {{"id", id.toStdString()}});
    return r.value("ok", false) ? r["result"] : json();
}

void LaboratoryWindow::showExperiment()
{
    const json e = experiment();
    if (!e.is_object()) {
        ui_->detailsView->setHtml(controller_->hasProject()
                                      ? tr("<h3>No experiment yet</h3><p>An experiment starts from the design: <b>New experiment from the "
                                           "design</b> keeps the design as it is now with what its forward simulation predicts. Record what "
                                           "was made, import what was measured, and analyse it against the prediction.</p><p>A calibration "
                                           "run starts in the Calibration tab.</p>")
                                      : QString());
        for (QLineEdit* l : {ui_->nameEdit, ui_->fabricationDateEdit, ui_->processSettingsEdit, ui_->conditionsEdit, ui_->summaryEdit})
            l->clear();
        ui_->notesEdit->clear();
        showMeasurements(json::object());
        updateEnabled();
        return;
    }
    const QString note = e.value("designChanged", false) ? QStringLiteral("changed") : QString();
    // The report as markdown, drawn in the window's own colours.
    auto report = experimentReport(e, "markdown");
    if (note.isEmpty())
        ui_->detailsView->setMarkdown(report ? q(report.value()) : q(report.message()));
    else
        ui_->detailsView->setMarkdown(tr("**The design has changed since this experiment was created.** The experiment keeps the design "
                                         "and the prediction as they were.\n\n") +
                                      (report ? q(report.value()) : q(report.message())));
    ui_->nameEdit->setText(q(e, "name"));
    const int si = ui_->statusCombo->findData(q(e, "status"));
    ui_->statusCombo->setCurrentIndex(si >= 0 ? si : 0);
    ui_->fabricationDateEdit->setText(q(e, "fabricationDate"));
    ui_->processSettingsEdit->setText(pairs(e.value("processSettings", json::object())));
    ui_->conditionsEdit->setText(pairs(e.value("conditions", json::object())));
    ui_->notesEdit->setPlainText(q(e, "notes"));
    ui_->summaryEdit->clear();
    showMeasurements(e);
    const json analyses = e.value("analyses", json::array());
    if (!analyses.empty())
        showAnalysis(e, analyses.back());
    if (e.value("kind", std::string()) == "calibration" && e.contains("deviation")) {
        const json dv = e["deviation"];
        const json artifact = e.value("artifact", json::object());
        const std::string stepUnit = artifact.value("stepUnit", std::string("m")), unit = artifact.value("measuredUnit", std::string("m"));
        json rows = json::array();
        for (const json& s : dv.value("steps", json::array()))
            rows.push_back({{"step", s.value("label", std::string())},
                            {"nominal", shownValue(s.value("nominal", json()), stepUnit).toStdString()},
                            {"came", s.value("present", true) ? tr("yes").toStdString() : tr("no").toStdString()},
                            {"measured", shownValue(s.value("measured", json()), unit).toStdString()},
                            {"error", shownValue(s.value("error", json()), unit).toStdString()}});
        QString h = QStringLiteral("<h3>%1</h3>").arg(html(tr("Run %1 of %2, revision %3").arg(q(e, "id"), q(artifact, "label")).arg(e.value("revision", 1)))) +
                    htmlTable({{tr("Step"), "step"}, {tr("Nominal"), "nominal"}, {tr("Came out"), "came"}, {tr("Measured"), "measured"},
                               {tr("Error"), "error"}},
                              rows);
        for (const json& s : dv.value("statements", json::array()))
            h += QStringLiteral("<p>%1</p>").arg(html(q(s.get<std::string>())));
        QStringList values;
        for (const json& m : dv.value("measurements", json::array()))
            values << QStringLiteral("%1 = %2").arg(q(m, "quantity"), shownValue(m.value("value", json()), q(m, "quantity") == QLatin1String("maxSlope") ? "rad" : "m"));
        h += QStringLiteral("<p><b>%1</b> %2</p>")
                 .arg(tr("What it supports for the calibration:"), values.isEmpty() ? tr("nothing (no step gives a value by the artifact's rule)") : html(values.join(QStringLiteral(", "))));
        ui_->deviationView->setHtml(h);
    }
    updateEnabled();
}

void LaboratoryWindow::showMeasurements(const json& e)
{
    ui_->measurementsTable->setRowCount(0);
    const QString keep = ui_->measurementCombo->currentData().toString();
    const QString keepView = ui_->viewCombo->currentData().toString();
    const QSignalBlocker b1(ui_->measurementCombo), b2(ui_->viewCombo);
    ui_->measurementCombo->clear();
    ui_->viewCombo->clear();
    auto add = [&](const json& m) {
        const int row = ui_->measurementsTable->rowCount();
        ui_->measurementsTable->insertRow(row);
        const json s = m.value("summary", json::object());
        QString content;
        if (s.contains("width"))
            content = tr("%1 × %2 values").arg(s.value("width", 0)).arg(s.value("height", 0));
        else if (s.contains("points"))
            content = tr("%1 wavelengths").arg(s.value("points", 0));
        else if (m.contains("width"))
            content = tr("%1 × %2 pixels").arg(m.value("width", 0)).arg(m.value("height", 0));
        if (s.value("bitDepth", 0) > 0)
            content += tr(", %1-bit").arg(s.value("bitDepth", 0));
        if (m.value("pixelPitch", 0.0) > 0.0)
            content += tr(", pixel %1 µm").arg(number(m.value("pixelPitch", 0.0) * 1e6));
        if (m.contains("z") && m["z"].is_number())
            content += tr(", z = %1 mm").arg(number(m["z"].get<double>() * 1e3));
        if (q(m, "role") == QLatin1String("zstack"))
            content += tr(" (a focus-scan frame)");
        else if (q(m, "role") == QLatin1String("dark"))
            content += tr(" (a dark frame)");
        content += QStringLiteral("; SHA-256 %1…").arg(q(m, "sha256").left(12));
        ui_->measurementsTable->setItem(row, 0, cell(q(m, "id")));
        ui_->measurementsTable->setItem(row, 1, cell(q(m, "kind")));
        ui_->measurementsTable->setItem(row, 2, cell(q(m, "originalName")));
        auto* provenance = cell(q(m, "provenance").isEmpty() ? tr("photograph") : q(m, "provenance"));
        if (q(m, "provenance") == QLatin1String("synthetic"))
            provenance->setForeground(QBrush(QColor(QStringLiteral("#b26a00"))));
        ui_->measurementsTable->setItem(row, 3, provenance);
        ui_->measurementsTable->setItem(row, 4, cell(content));
    };
    for (const json& m : e.value("measurements", json::array())) {
        add(m);
        ui_->measurementCombo->addItem(QStringLiteral("%1  %2").arg(q(m, "id"), q(m, "originalName")), q(m, "id"));
    }
    for (const json& p : e.value("photographs", json::array()))
        add(p);
    const int mi = ui_->measurementCombo->findData(keep);
    ui_->measurementCombo->setCurrentIndex(mi >= 0 ? mi : ui_->measurementCombo->count() - 1);
    const std::string figure = e.value("prediction", json::object()).value("simulation", json::object()).value("figure", json::object()).value("name", std::string());
    ui_->quantityEdit->setPlaceholderText(figure.empty() ? tr("the quantity measured by hand")
                                                         : tr("the quantity measured by hand, e.g. %1").arg(q(figure)));
    ui_->viewCombo->addItem(tr("The main one"), QString());
    for (const json& v : e.value("prediction", json::object()).value("views", json::array()))
        ui_->viewCombo->addItem(q(v, "title").isEmpty() ? q(v, "id") : q(v, "title"), q(v, "id"));
    const int vi = ui_->viewCombo->findData(keepView);
    ui_->viewCombo->setCurrentIndex(vi >= 0 ? vi : 0);
    if (!e.is_object() || e.empty()) {
        views_[0]->clear(tr("The measured picture appears here."));
        views_[1]->clear(tr("The predicted picture appears here."));
        views_[2]->clear(tr("The difference (measured − predicted, after registration) appears here."));
        ui_->analysisView->clear();
    }
}

void LaboratoryWindow::showAnalysis(const json& e, const json& a)
{
    const LumaProject& p = controller_->project();
    const BlobLookup blobs = [&p](const std::string& path) -> const std::string* {
        const auto it = p.blobs.find(path);
        return it == p.blobs.end() ? nullptr : &it->second;
    };
    const std::string kind = a.value("kind", std::string());
    // The measured picture: the analysis's first input when it is a picture.
    bool measuredShown = false;
    const json inputs = a.value("inputs", json::array());
    if (!inputs.empty() && inputs.front().is_string())
        for (const json& m : e.value("measurements", json::array()))
            if (m.value("id", std::string()) == inputs.front().get<std::string>() && m.value("kind", std::string()) != "spectrum") {
                double pitch = 0.0;
                auto r = measurementRaster(m, blobs, &pitch);
                if (r) {
                    views_[0]->setView(rasterView(r.value(), tr("Measured: %1").arg(q(m, "originalName")), pitch, "intensity"));
                    measuredShown = true;
                }
            }
    if (!measuredShown)
        views_[0]->clear(kind == "scalar" ? tr("A value entered by hand has no picture.") : tr("No measured picture for this analysis."));
    // The predicted picture it is compared with.
    std::string view = a.value("settings", json::object()).value("view", std::string());
    if (view.empty() && kind == "beam")
        view = "focal-plane";
    double mpc = 0.0;
    std::string chosen;
    auto pr = predictedRaster(e, view, blobs, &mpc, &chosen);
    if (!pr && !view.empty())
        pr = predictedRaster(e, "", blobs, &mpc, &chosen);
    if (pr)
        views_[1]->setView(rasterView(pr.value(), tr("Predicted: %1").arg(q(chosen)), mpc, "intensity"));
    else
        views_[1]->clear(tr("No predicted picture: %1").arg(q(pr.message())));
    // The error map of a reconstruction.
    const json err = a.value("files", json::object()).value("error", json());
    const std::string* bytes = err.is_object() ? blobs(err.value("file", std::string())) : nullptr;
    const int nx = err.is_object() ? err.value("nx", 0) : 0, ny = err.is_object() ? err.value("ny", 0) : 0;
    if (bytes && nx > 0 && ny > 0 && bytes->size() == std::size_t(nx) * std::size_t(ny) * sizeof(double)) {
        resonant::optics::Raster r(nx, ny);
        std::memcpy(r.v.data(), bytes->data(), bytes->size());
        views_[2]->setView(rasterView(r, tr("Measured − predicted"), 0.0, "difference"));
    } else {
        views_[2]->clear(kind == "reconstruction" ? tr("No error map.") : tr("The difference map belongs to a reconstruction analysis."));
    }
    QString h = QStringLiteral("<h3>%1</h3>").arg(html(tr("Analysis %1: %2 (%3)").arg(q(a, "id"), q(a, "kind"), q(a, "createdUtc"))));
    for (const json& s : a.value("statements", json::array()))
        h += QStringLiteral("<p>%1</p>").arg(html(q(s.get<std::string>())));
    if (a.contains("comparison") && !a["comparison"].is_null())
        h += QStringLiteral("<h4>%1</h4>").arg(tr("Against the prediction")) + htmlFields(a["comparison"]);
    if (a.contains("result"))
        h += QStringLiteral("<h4>%1</h4>").arg(tr("Measured")) + htmlFields(a["result"]);
    ui_->analysisView->setHtml(h);
}

bool LaboratoryWindow::createExperiment(const QString& name)
{
    json args = json::object();
    if (!name.trimmed().isEmpty())
        args["name"] = name.trimmed().toStdString();
    return start("experiment.create", args, [this](const json& e) {
        selectExperiment(q(e, "id"));
        ui_->statusLabel->setText(tr("Experiment %1 created with the design's prediction.").arg(q(e, "id")));
    });
}

bool LaboratoryWindow::saveRecord()
{
    const json e = experiment();
    if (!e.is_object()) {
        fail(tr("Choose an experiment first"));
        return false;
    }
    json changes = json::object();
    auto change = [&](const char* key, const json& value) {
        if (e.value(key, json()) != value)
            changes[key] = value;
    };
    change("name", ui_->nameEdit->text().trimmed().toStdString());
    change("status", ui_->statusCombo->currentData().toString().toStdString());
    change("fabricationDate", ui_->fabricationDateEdit->text().trimmed().toStdString());
    change("processSettings", parsePairs(ui_->processSettingsEdit->text()));
    change("conditions", parsePairs(ui_->conditionsEdit->text()));
    change("notes", ui_->notesEdit->toPlainText().toStdString());
    if (changes.empty()) {
        fail(tr("Nothing was changed"));
        return false;
    }
    json args = {{"id", q(e, "id").toStdString()}, {"changes", changes}};
    if (!ui_->summaryEdit->text().trimmed().isEmpty())
        args["summary"] = ui_->summaryEdit->text().trimmed().toStdString();
    const json r = call("experiment.update", args);
    if (r.is_null())
        return false;
    lastResult_ = r;
    ui_->statusLabel->setText(tr("Saved as revision %1; the earlier one is in the history.").arg(r.value("revision", 1)));
    refresh();
    return true;
}

bool LaboratoryWindow::importMeasurement(const QString& path)
{
    const QString id = currentExperiment();
    if (id.isEmpty()) {
        fail(tr("Choose or create an experiment first"));
        return false;
    }
    json args = {{"experiment", id.toStdString()},
                 {"path", path.toStdString()},
                 {"provenance", ui_->provenanceCombo->currentData().toString().toStdString()},
                 {"channel", ui_->channelCombo->currentData().toString().toStdString()},
                 {"decodeSrgb", ui_->srgbCheck->isChecked()}};
    if (!ui_->kindCombo->currentData().toString().isEmpty())
        args["kind"] = ui_->kindCombo->currentData().toString().toStdString();
    if (ui_->pixelPitchSpin->value() > 0.0)
        args["pixelPitch"] = ui_->pixelPitchSpin->value() * 1e-6;
    const QString role = ui_->roleCombo->currentData().toString();
    if (!role.isEmpty()) {
        args["role"] = role.toStdString();
        if (role == QLatin1String("zstack"))
            args["z"] = ui_->zSpin->value() * 1e-3;
    }
    const json r = call("measurement.import", args);
    if (r.is_null())
        return false;
    lastResult_ = r;
    const json m = r.value("measurement", json::object());
    refresh();
    const int mi = ui_->measurementCombo->findData(q(m, "id"));
    if (mi >= 0)
        ui_->measurementCombo->setCurrentIndex(mi);
    ui_->statusLabel->setText(tr("Imported %1 as %2 (%3).").arg(q(m, "originalName"), q(m, "id"), q(m, "provenance")));
    return true;
}

bool LaboratoryWindow::setAnalysis(const QString& kind, const QString& measurement)
{
    const int k = ui_->analysisKindCombo->findData(kind);
    if (k < 0)
        return false;
    ui_->analysisKindCombo->setCurrentIndex(k);
    if (!measurement.isEmpty()) {
        const int m = ui_->measurementCombo->findData(measurement);
        if (m < 0)
            return false;
        ui_->measurementCombo->setCurrentIndex(m);
    }
    return true;
}

bool LaboratoryWindow::analyze()
{
    const QString id = currentExperiment();
    if (id.isEmpty()) {
        fail(tr("Choose an experiment first"));
        return false;
    }
    const std::string kind = ui_->analysisKindCombo->currentData().toString().toStdString();
    json args = {{"experiment", id.toStdString()}, {"kind", kind}};
    json settings = json::object();
    if (kind != "scalar" && kind != "focus") {
        const QString m = ui_->measurementCombo->currentData().toString();
        if (m.isEmpty()) {
            fail(tr("Import a measurement first"));
            return false;
        }
        args["measurement"] = m.toStdString();
    }
    if (kind == "orders" && ui_->distanceSpin->value() > 0.0)
        settings["distance"] = ui_->distanceSpin->value() * 1e-3;
    if ((kind == "reconstruction" || kind == "spectrum") && !ui_->viewCombo->currentData().toString().isEmpty())
        settings["view"] = ui_->viewCombo->currentData().toString().toStdString();
    if (kind == "focus" && ui_->pixelPitchSpin->value() > 0.0)
        settings["pixelPitch"] = ui_->pixelPitchSpin->value() * 1e-6;
    if (kind == "scalar") {
        if (ui_->quantityEdit->text().trimmed().isEmpty()) {
            fail(tr("Name the quantity measured"));
            return false;
        }
        settings["quantity"] = ui_->quantityEdit->text().trimmed().toStdString();
        settings["value"] = ui_->valueSpin->value();
        if (ui_->standardSpin->value() > 0.0)
            settings["standard"] = ui_->standardSpin->value();
        settings["provenance"] = ui_->provenanceCombo->currentData().toString().toStdString();
    }
    args["settings"] = settings;
    return start("measurement.analyze", args, [this, id](const json& r) {
        selectExperiment(id);
        const json e = experiment();
        if (e.is_object())
            showAnalysis(e, r.value("analysis", json::object()));
        ui_->tabs->setCurrentWidget(ui_->measurementsTab);
        ui_->statusLabel->setText(tr("Analysis %1 kept in the experiment (revision %2).")
                                      .arg(q(r.value("analysis", json::object()), "id"))
                                      .arg(r.value("revision", 0)));
    });
}

bool LaboratoryWindow::exportReport(const QString& directory)
{
    const QString id = currentExperiment();
    if (id.isEmpty()) {
        fail(tr("Choose an experiment first"));
        return false;
    }
    QString dir = directory;
    if (dir.isEmpty())
        dir = QFileDialog::getExistingDirectory(this, tr("Write the report into"));
    if (dir.isEmpty())
        return false;
    const json r = call("experiment.report", {{"id", id.toStdString()},
                                              {"format", ui_->reportFormatCombo->currentData().toString().toStdString()},
                                              {"directory", dir.toStdString()}});
    if (r.is_null())
        return false;
    lastResult_ = r;
    QStringList files;
    for (const json& f : r.value("files", json::array()))
        files << q(f.get<std::string>());
    ui_->statusLabel->setText(tr("Written: %1").arg(files.join(QStringLiteral(", "))));
    return true;
}

bool LaboratoryWindow::compare(const QString& a, const QString& b)
{
    if (a.isEmpty() || b.isEmpty()) {
        fail(tr("Choose two experiments"));
        return false;
    }
    const json r = call("experiment.compare", {{"a", a.toStdString()}, {"b", b.toStdString()}});
    if (r.is_null())
        return false;
    lastResult_ = r;
    ui_->tabs->setCurrentWidget(ui_->compareTab);
    ui_->compareTable->setRowCount(0);
    QFont bold = ui_->compareTable->font();
    bold.setBold(true);
    for (const json& row : r.value("rows", json::array())) {
        const int i = ui_->compareTable->rowCount();
        ui_->compareTable->insertRow(i);
        const bool same = row.value("same", true);
        QTableWidgetItem* items[] = {cell(q(row, "field")), cell(text(row.value("a", json()))), cell(text(row.value("b", json())))};
        for (int c = 0; c < 3; ++c) {
            if (!same) {
                items[c]->setFont(bold);
                items[c]->setBackground(QBrush(QColor(255, 236, 179)));
            }
            ui_->compareTable->setItem(i, c, items[c]);
        }
    }
    ui_->compareSummary->setText(tr("%1 of %2 fields differ (marked).").arg(r.value("differences", 0)).arg(r.value("rows", json::array()).size()));
    return true;
}

// ---------------------------------------------------------------- calibration

void LaboratoryWindow::showCalibration()
{
    const QString keep = ui_->calibrationArtifactCombo->currentData().toString();
    artifacts_ = json::array();
    resolved_ = json::object();
    const bool wasLoading = loading_;
    loading_ = true;
    ui_->calibrationArtifactCombo->clear();
    QString intro;
    if (!controller_->hasProject()) {
        intro = tr("A calibration run is kept in the project: open one first.");
    } else {
        const json sel = controller_->service().call("fabrication.selection", json::object());
        const json selection = sel.value("ok", false) ? sel["result"].value("selection", json::object()) : json::object();
        if (selection.value("process", std::string()).empty()) {
            intro = tr("Choose the process, the device and the material in <a href='fabrication'>Fabrication Engineering</a> first: a "
                       "calibration is of one machine on one material.");
        } else {
            const json a = controller_->service().call("calibration.artifacts", json::object());
            if (a.value("ok", false)) {
                artifacts_ = a["result"].value("artifacts", json::array());
                resolved_ = a["result"].value("resolved", json::object());
            }
            const QString device = q(resolved_, "device"), material = q(resolved_, "material");
            intro = tr("Calibrating <b>%1</b> on <b>%2</b>, material <b>%3</b>: %4. Change them in <a href='fabrication'>Fabrication "
                       "Engineering</a>. Only what is measured on this machine and material becomes demonstrated.")
                        .arg(html(q(resolved_, "processName").isEmpty() ? q(resolved_, "process") : q(resolved_, "processName")),
                             device.isEmpty() ? tr("no device (choose one)") : html(device),
                             material.isEmpty() ? tr("none (choose one)") : html(material), html(q(resolved_, "calibrationStatus")));
        }
    }
    ui_->calibrationIntro->setText(intro);
    for (const json& a : artifacts_)
        ui_->calibrationArtifactCombo->addItem(q(a, "label"), q(a, "id"));
    const QString shown = stepsRun_.isEmpty() ? keep : q(stepsArtifact_, "id");
    const int i = ui_->calibrationArtifactCombo->findData(shown);
    ui_->calibrationArtifactCombo->setCurrentIndex(i >= 0 ? i : 0);
    loading_ = wasLoading;
    // The table keeps what was entered while it shows the same artifact (or a loaded run that still exists).
    bool keepTable = false;
    if (!stepsRun_.isEmpty()) {
        keepTable = false;
        for (const json& e : experiments_)
            keepTable = keepTable || q(e, "id") == stepsRun_;
    } else if (i >= 0 && i < int(artifacts_.size()) && stepsArtifact_.is_object()) {
        const json& a = artifacts_[std::size_t(i)];
        keepTable = a.value("id", std::string()) == stepsArtifact_.value("id", std::string()) && a.value("steps", json()) == stepsArtifact_.value("steps", json());
    }
    if (!keepTable)
        showArtifactSteps();
    showCalibrationHistory();
}

void LaboratoryWindow::showArtifactSteps()
{
    stepsRun_.clear();
    const int i = ui_->calibrationArtifactCombo->currentIndex();
    fillSteps(i >= 0 && i < int(artifacts_.size()) ? artifacts_[std::size_t(i)] : json(), json());
}

void LaboratoryWindow::fillSteps(const json& a, const json& measured)
{
    ui_->stepsTable->setRowCount(0);
    stepsArtifact_ = a;
    if (!a.is_object()) {
        ui_->artifactDescription->clear();
        ui_->stepsHint->clear();
        updateEnabled();
        return;
    }
    ui_->artifactDescription->setText(q(a, "description"));
    const Shown unit = shownUnit(a.value("measuredUnit", std::string("m")));
    // The API states the SI unit; the table takes the unit shown.
    QString measure = q(a, "measure");
    measure.replace(QStringLiteral(" [m]"), QString()).replace(QStringLiteral(" [rad]"), QString());
    while (measure.endsWith(QLatin1Char('.')))
        measure.chop(1);
    QString hint = tr("What to measure: %1. Enter each step's value in %2; leave it empty when it was not measured, and untick 'Came "
                      "out' for a step that did not come out.")
                       .arg(measure, unit.unit.isEmpty() ? tr("its unit") : unit.unit);
    if (!stepsRun_.isEmpty())
        hint = tr("The measurements of run %1 (its own artifact, as it was generated). Correct or complete them and save them as the "
                  "run's next revision. ")
                   .arg(stepsRun_) +
               hint;
    ui_->stepsHint->setText(hint);
    const std::vector<double> steps = a.value("steps", std::vector<double>());
    const std::vector<std::string> labels = a.value("stepLabels", std::vector<std::string>());
    const std::string stepUnit = a.value("stepUnit", std::string("m"));
    for (std::size_t k = 0; k < steps.size(); ++k) {
        const int row = ui_->stepsTable->rowCount();
        ui_->stepsTable->insertRow(row);
        ui_->stepsTable->setItem(row, 0, cell(k < labels.size() ? q(labels[k]) : shownValue(steps[k], stepUnit)));
        auto* came = new QTableWidgetItem();
        came->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable | Qt::ItemIsSelectable);
        came->setCheckState(Qt::Checked);
        ui_->stepsTable->setItem(row, 1, came);
        ui_->stepsTable->setItem(row, 2, cell(QString(), true));
        ui_->stepsTable->setItem(row, 3, cell(QString(), true));
        // A loaded run's own values.
        if (measured.is_array() && k < measured.size()) {
            const json& m = measured[k];
            if (m.is_object()) {
                came->setCheckState(m.value("present", true) ? Qt::Checked : Qt::Unchecked);
                if (m.contains("measured") && m["measured"].is_number())
                    ui_->stepsTable->item(row, 2)->setText(QString::number(m["measured"].get<double>() * unit.scale, 'g', 10));
                ui_->stepsTable->item(row, 3)->setText(q(m, "note"));
            } else if (m.is_null()) {
                came->setCheckState(Qt::Unchecked);
            } else if (m.is_number()) {
                ui_->stepsTable->item(row, 2)->setText(QString::number(m.get<double>() * unit.scale, 'g', 10));
            }
        }
    }
    updateEnabled();
}

void LaboratoryWindow::showCalibrationHistory()
{
    ui_->calibrationHistoryTable->setRowCount(0);
    ui_->calibrationStatusLabel->clear();
    if (!controller_->hasProject())
        return;
    const std::string device = resolved_.value("device", std::string()), process = resolved_.value("process", std::string()),
                      material = resolved_.value("material", std::string());
    const json* found = nullptr;
    for (const json& c : controller_->project().calibrations)
        if (c.value("device", std::string()) == device && c.value("process", std::string()) == process &&
            c.value("material", std::string()) == material)
            found = &c;
    if (!found) {
        ui_->calibrationStatusLabel->setText(tr("No calibration of this device, process and material in the project yet: the first "
                                                "applied run makes revision 1."));
        return;
    }
    auto addRow = [&](const json& r, bool current) {
        QStringList values;
        for (const json& m : r.value("measurements", json::array()))
            values << QStringLiteral("%1 %2").arg(q(m, "quantity"), shownValue(m.value("value", json()), q(m, "quantity") == QLatin1String("maxSlope") ? "rad" : "m"));
        const int row = ui_->calibrationHistoryTable->rowCount();
        ui_->calibrationHistoryTable->insertRow(row);
        ui_->calibrationHistoryTable->setItem(row, 0, cell(current ? tr("%1 (current)").arg(r.value("revision", 0)) : QString::number(r.value("revision", 0))));
        ui_->calibrationHistoryTable->setItem(row, 1, cell(q(r, "date")));
        ui_->calibrationHistoryTable->setItem(row, 2, cell(values.join(QStringLiteral(", "))));
        ui_->calibrationHistoryTable->setItem(row, 3, cell(q(r, "note")));
    };
    for (const json& h : found->value("history", json::array()))
        addRow(h, false);
    addRow(*found, true);
    ui_->calibrationStatusLabel->setText(tr("Calibration %1 is at revision %2; its earlier revisions are kept below.")
                                             .arg(q(*found, "id"))
                                             .arg(found->value("revision", 0)));
}

bool LaboratoryWindow::chooseArtifact(const QString& id)
{
    const int i = ui_->calibrationArtifactCombo->findData(id);
    if (i < 0)
        return false;
    ui_->calibrationArtifactCombo->setCurrentIndex(i);
    showArtifactSteps();
    return true;
}

bool LaboratoryWindow::setStep(int row, bool cameOut, double shownValue, const QString& note)
{
    if (row < 0 || row >= ui_->stepsTable->rowCount())
        return false;
    ui_->stepsTable->item(row, 1)->setCheckState(cameOut ? Qt::Checked : Qt::Unchecked);
    ui_->stepsTable->item(row, 2)->setText(std::isfinite(shownValue) ? QString::number(shownValue, 'g', 10) : QString());
    ui_->stepsTable->item(row, 3)->setText(note);
    return true;
}

json LaboratoryWindow::runSteps() const
{
    json steps = json::array();
    if (!stepsArtifact_.is_object())
        return steps;
    const Shown unit = shownUnit(stepsArtifact_.value("measuredUnit", std::string("m")));
    for (int row = 0; row < ui_->stepsTable->rowCount(); ++row) {
        const bool came = ui_->stepsTable->item(row, 1)->checkState() == Qt::Checked;
        const QString value = ui_->stepsTable->item(row, 2)->text().trimmed();
        const QString note = ui_->stepsTable->item(row, 3)->text().trimmed();
        bool ok = false;
        const double v = value.toDouble(&ok);
        if (!came) {
            steps.push_back(note.isEmpty() ? json(nullptr) : json{{"present", false}, {"note", note.toStdString()}});
            continue;
        }
        json s = {{"present", true}};
        if (ok)
            s["measured"] = v / unit.scale;
        if (!note.isEmpty())
            s["note"] = note.toStdString();
        steps.push_back(s);
    }
    return steps;
}

bool LaboratoryWindow::recordRun()
{
    const QString artifact = q(stepsArtifact_, "id");
    if (artifact.isEmpty()) {
        fail(tr("Choose the process, device and material, then the test structure"));
        return false;
    }
    if (!stepsRun_.isEmpty()) {
        fail(tr("The table shows run %1: save it as its revision, or choose the test structure again for a new run").arg(stepsRun_));
        return false;
    }
    json args = {{"artifact", artifact.toStdString()},
                 {"parameters", parsePairs(ui_->runParametersEdit->text())},
                 {"by", ui_->runByEdit->text().trimmed().toStdString()},
                 {"method", ui_->runMethodEdit->text().trimmed().toStdString()},
                 {"steps", runSteps()}};
    if (!ui_->runDateEdit->text().trimmed().isEmpty())
        args["date"] = ui_->runDateEdit->text().trimmed().toStdString();
    return start("calibration.run", args, [this](const json& e) {
        selectExperiment(q(e, "id"));
        ui_->tabs->setCurrentWidget(ui_->calibrationTab);
        ui_->statusLabel->setText(tr("Run %1 recorded with its deviations; apply it to update the calibration.").arg(q(e, "id")));
    });
}

bool LaboratoryWindow::loadRun()
{
    const json e = experiment();
    if (!e.is_object() || e.value("kind", std::string()) != "calibration") {
        fail(tr("Select the calibration run in the Experiments tab"));
        return false;
    }
    stepsRun_ = q(e, "id");
    {
        const QSignalBlocker b(ui_->calibrationArtifactCombo);
        const int i = ui_->calibrationArtifactCombo->findData(q(e.value("artifact", json::object()), "id"));
        if (i >= 0)
            ui_->calibrationArtifactCombo->setCurrentIndex(i);
    }
    fillSteps(e.value("artifact", json::object()), e.value("run", json::object()).value("steps", json::array()));
    const json run = e.value("run", json::object());
    ui_->runParametersEdit->setText(pairs(run.value("parameters", json::object())));
    ui_->runDateEdit->setText(q(run, "date"));
    ui_->runByEdit->setText(q(run, "by"));
    ui_->runMethodEdit->setText(q(run, "method"));
    ui_->tabs->setCurrentWidget(ui_->calibrationTab);
    return true;
}

bool LaboratoryWindow::reviseRun()
{
    if (stepsRun_.isEmpty()) {
        fail(tr("Load the run first"));
        return false;
    }
    json args = {{"experiment", stepsRun_.toStdString()}, {"steps", runSteps()}};
    if (!ui_->runMethodEdit->text().trimmed().isEmpty())
        args["method"] = ui_->runMethodEdit->text().trimmed().toStdString();
    const json r = call("calibration.analyze", args);
    if (r.is_null())
        return false;
    lastResult_ = r;
    selectExperiment(stepsRun_);
    refresh();
    ui_->statusLabel->setText(tr("Run %1 revised (revision %2); the earlier measurements are in its history.").arg(q(r, "id")).arg(r.value("revision", 1)));
    return true;
}

bool LaboratoryWindow::applyCalibration()
{
    const json e = experiment();
    if (!e.is_object() || e.value("kind", std::string()) != "calibration") {
        fail(tr("Select the calibration run to apply in the Experiments tab"));
        return false;
    }
    const json r = call("calibration.apply", {{"experiment", q(e, "id").toStdString()},
                                              {"scope", ui_->applyUserCheck->isChecked() ? "user" : "project"}});
    if (r.is_null())
        return false;
    lastResult_ = r;
    refresh();
    const json c = r.value("calibration", json::object());
    ui_->statusLabel->setText(r.value("scope", std::string()) == "user"
                                  ? tr("Calibration %1, revision %2, written to your library: %3").arg(q(c, "id")).arg(c.value("revision", 0)).arg(q(r, "file"))
                                  : tr("Calibration %1 is now at revision %2.").arg(q(c, "id")).arg(c.value("revision", 0)));
    return true;
}

void LaboratoryWindow::updateEnabled()
{
    const bool open = controller_->hasProject();
    const bool busy = task_->running();
    const json e = open ? experiment() : json();
    const bool has = e.is_object();
    const bool calibration = has && e.value("kind", std::string()) == "calibration";
    ui_->newExperimentButton->setEnabled(open && !busy);
    for (QWidget* w : {static_cast<QWidget*>(ui_->saveRecordButton), static_cast<QWidget*>(ui_->exportReportButton),
                       static_cast<QWidget*>(ui_->importButton)})
        w->setEnabled(has);
    const std::string kind = ui_->analysisKindCombo->currentData().toString().toStdString();
    ui_->analyzeButton->setEnabled(has && !busy && (kind == "scalar" || kind == "focus" || ui_->measurementCombo->count() > 0));
    // Only the settings the chosen analysis uses are shown.
    for (QWidget* w : {static_cast<QWidget*>(ui_->measurementLabel), static_cast<QWidget*>(ui_->measurementCombo)})
        w->setVisible(kind != "scalar" && kind != "focus");
    for (QWidget* w : {static_cast<QWidget*>(ui_->distanceLabel), static_cast<QWidget*>(ui_->distanceSpin)})
        w->setVisible(kind == "orders");
    for (QWidget* w : {static_cast<QWidget*>(ui_->viewLabel), static_cast<QWidget*>(ui_->viewCombo)})
        w->setVisible(kind == "reconstruction" || kind == "spectrum");
    for (QWidget* w : {static_cast<QWidget*>(ui_->quantityLabel), static_cast<QWidget*>(ui_->quantityEdit), static_cast<QWidget*>(ui_->valueSpin),
                       static_cast<QWidget*>(ui_->standardSpin)})
        w->setVisible(kind == "scalar");
    ui_->compareButton->setEnabled(experiments_.size() >= 2);
    const bool artifact = !ui_->calibrationArtifactCombo->currentData().toString().isEmpty();
    ui_->prepareJobButton->setEnabled(artifact && stepsRun_.isEmpty());
    ui_->recordRunButton->setEnabled(artifact && stepsRun_.isEmpty() && !busy && !q(resolved_, "device").isEmpty() &&
                                     !q(resolved_, "material").isEmpty());
    ui_->loadRunButton->setEnabled(calibration);
    ui_->newRunButton->setEnabled(artifact && !stepsRun_.isEmpty());
    ui_->reviseRunButton->setEnabled(!stepsRun_.isEmpty());
    ui_->applyButton->setEnabled(calibration);
}

}  // namespace lumaforge
