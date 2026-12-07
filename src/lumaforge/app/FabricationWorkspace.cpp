#include "FabricationWorkspace.h"

#include "BackgroundTask.h"
#include "DemoViewWidget.h"
#include "FabricationOperations.h"
#include "LumaProjectController.h"
#include "fabrication/FabricationJob.h"
#include "fabrication/ProcessCalibration.h"
#include "foundation/Time.h"
#include "ui_FabricationWorkspace.h"

#include <QColor>
#include <QFileDialog>
#include <QHeaderView>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTableWidgetItem>

#include <algorithm>
#include <cmath>

namespace lumaforge {

using nlohmann::json;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;

QString q(const std::string& s)
{
    return QString::fromStdString(s);
}

QString q(const json& j, const char* key)
{
    return j.contains(key) && j[key].is_string() ? q(j[key].get<std::string>()) : QString();
}

// The unit a device parameter is shown in, and its scale from SI.
struct Shown {
    QString unit;
    double scale = 1.0;
};

Shown shownUnit(const std::string& id, const std::string& unit)
{
    if (unit == "m")
        return id == "wavelength" ? Shown{QStringLiteral("nm"), 1e9} : Shown{QStringLiteral("µm"), 1e6};
    if (unit == "s")
        return {QStringLiteral("ns"), 1e9};
    if (unit == "Hz")
        return {QStringLiteral("kHz"), 1e-3};
    if (unit == "J")
        return {QStringLiteral("µJ"), 1e6};
    if (unit == "m/s")
        return {QStringLiteral("mm/s"), 1e3};
    if (unit == "count")
        return {QString(), 1.0};
    return {q(unit), 1.0};
}

Shown quantityUnit(const std::string& quantity)
{
    if (quantity == "maxSlope")
        return {QStringLiteral("°"), 180.0 / kPi};
    return {QStringLiteral("µm"), 1e6};
}

QString number(double v)
{
    return QString::number(v, 'g', 4);
}

QString micro(double metres)
{
    return QStringLiteral("%1 µm").arg(number(metres * 1e6));
}

QString valueText(const json& v, double scale, const QString& unit)
{
    if (!v.is_object() || v.value("basis", std::string("unknown")) == "unknown" || !v.contains("value"))
        return QStringLiteral("unknown");
    return number(v["value"].get<double>() * scale) + (unit.isEmpty() ? QString() : QStringLiteral(" ") + unit);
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

QString colour(const std::string& result)
{
    if (result == "pass" || result == "feasible" || result == "replicable")
        return QStringLiteral("#2e7d32");
    if (result == "fail" || result == "not-supported" || result == "not-replicable")
        return QStringLiteral("#c62828");
    if (result == "unknown" || result == "insufficient-data")
        return QStringLiteral("#546e7a");
    return QStringLiteral("#b26a00");
}

QString classificationWords(const std::string& c)
{
    if (c == "feasible")
        return QObject::tr("Feasible");
    if (c == "feasible-reduced")
        return QObject::tr("Feasible with reduced performance");
    if (c == "experimental")
        return QObject::tr("Experimental");
    if (c == "not-supported")
        return QObject::tr("Not supported by the selected process");
    if (c == "insufficient-data")
        return QObject::tr("Insufficient characterization data");
    return q(c);
}

DemoView viewFrom(const json& j)
{
    DemoView v;
    if (!j.is_object())
        return v;
    v.id = j.value("id", std::string());
    v.title = j.value("title", std::string());
    v.kind = j.value("kind", std::string("map"));
    v.method = j.value("method", std::string());
    v.quantity = j.value("quantity", std::string());
    v.unit = j.value("unit", std::string());
    v.normalization = j.value("normalization", std::string());
    v.nx = j.value("nx", std::size_t{0});
    v.ny = j.value("ny", std::size_t{0});
    v.x0 = j.value("x0", 0.0);
    v.dx = j.value("dx", 0.0);
    v.y0 = j.value("y0", 0.0);
    v.dy = j.value("dy", 0.0);
    v.xLabel = j.value("xLabel", std::string());
    v.yLabel = j.value("yLabel", std::string());
    v.minimum = j.value("minimum", 0.0);
    v.maximum = j.value("maximum", 0.0);
    v.logDecades = j.value("logDecades", 0);
    v.values = j.value("values", std::vector<double>());
    return v;
}

void fit(QTableWidget* t, int stretch)
{
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->horizontalHeader()->setSectionResizeMode(stretch, QHeaderView::Stretch);
    t->verticalHeader()->setVisible(false);
    t->setWordWrap(true);
}

const char* kLimits[][2] = {{"minFeature", "Smallest feature"},
                            {"minGap", "Smallest gap"},
                            {"maxDepth", "Deepest relief"},
                            {"minDepth", "Shallowest step"},
                            {"depthStep", "Depth step"},
                            {"maxSlope", "Steepest wall"},
                            {"workingArea", "Working area"},
                            {"positioning", "Positioning accuracy"},
                            {"depthRepeatability", "Depth repeatability"},
                            {"roughness", "Roughness Ra"},
                            {"heatAffected", "Heat-affected zone"}};

}  // namespace

FabricationWorkspace::FabricationWorkspace(LumaProjectController* controller, QWidget* parent)
    : QWidget(parent), controller_(controller), ui_(std::make_unique<Ui::FabricationWorkspace>()), task_(new BackgroundTask(this))
{
    ui_->setupUi(this);
    setWindowFlag(Qt::Window, true);
    for (QTableWidget* t : {ui_->parametersTable, ui_->limitsTable, ui_->checksTable, ui_->variantsTable, ui_->stagesTable, ui_->warningsTable,
                            ui_->layersTable, ui_->preflightTable, ui_->artifactsTable, ui_->measurementsTable})
        fit(t, t->columnCount() - 1);
    fit(ui_->variantsTable, 1);
    fit(ui_->parametersTable, 4);
    ui_->parametersTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Interactive);
    ui_->parametersTable->setColumnWidth(1, 140);
    auto addView = [&](QLayout* layout, const QString& message) {
        auto* v = new DemoViewWidget(this);
        v->clear(message);
        layout->addWidget(v);
        views_.push_back(v);
        return v;
    };
    addView(ui_->reliefViewsLayout, tr("The relief as designed appears here."));
    addView(ui_->reliefViewsLayout, tr("The relief as made appears here."));
    addView(ui_->copyViewsLayout, tr("The relief as designed appears here."));
    addView(ui_->copyViewsLayout, tr("The copy appears here."));
    auto* jobView = new DemoViewWidget(this);
    jobView->clear(tr("The relief the job makes appears here."));
    ui_->jobSplitter->addWidget(jobView);
    views_.push_back(jobView);
    // views_[5]: the feasibility overlay, where the process changes the relief (REQ-CHAT-20261206-029).
    addView(ui_->reliefViewsLayout, tr("Where the process changes the relief appears here."));
    ui_->feasibilitySplitter->setSizes({700, 460});
    ui_->replicationSplitter->setSizes({700, 460});
    ui_->jobSplitter->setSizes({800, 460});
    ui_->jobTables->setSizes({140, 360});
    ui_->warningsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    ui_->warningsTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    ui_->stagesTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);

    for (const std::string& f : resonant::fabrication::jobFormats())
        ui_->formatCombo->addItem(q(f), q(f));
    const std::vector<std::pair<const char*, QString>> quantities = {
        {"minFeature", tr("Smallest feature")},     {"minGap", tr("Smallest gap")},
        {"maxDepth", tr("Deepest relief")},         {"minDepth", tr("Shallowest step")},
        {"depthStep", tr("Depth step")},            {"depthPerPass", tr("Depth per pass")},
        {"depthRepeatability", tr("Depth repeatability")}, {"positioning", tr("Positioning accuracy")},
        {"roughness", tr("Roughness Ra")},          {"heatAffected", tr("Heat-affected zone")},
        {"maxSlope", tr("Steepest wall")},          {"spotSize", tr("Spot diameter")}};
    for (const auto& [id, label] : quantities)
        ui_->quantityCombo->addItem(label, QString::fromLatin1(id));
    auto unitOfQuantity = [this] {
        ui_->valueSpin->setSuffix(QStringLiteral(" ") + quantityUnit(ui_->quantityCombo->currentData().toString().toStdString()).unit);
    };
    unitOfQuantity();
    connect(ui_->quantityCombo, &QComboBox::currentIndexChanged, this, unitOfQuantity);

    auto changed = [this] {
        if (loading_)
            return;
        storeChoice();
    };
    connect(ui_->processCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (loading_)
            return;
        // The devices that run the chosen process.
        populateChoices();
        storeChoice();
    });
    connect(ui_->deviceCombo, &QComboBox::currentIndexChanged, this, changed);
    connect(ui_->materialCombo, &QComboBox::currentIndexChanged, this, changed);
    connect(ui_->chainCombo, &QComboBox::currentIndexChanged, this, changed);
    connect(ui_->assessButton, &QPushButton::clicked, this, [this] { assess(); });
    connect(ui_->optimizeButton, &QPushButton::clicked, this, [this] { optimize(); });
    connect(ui_->replicateButton, &QPushButton::clicked, this, [this] { replicate(); });
    connect(ui_->prepareButton, &QPushButton::clicked, this, [this] { prepareJob(); });
    connect(ui_->exportJobButton, &QPushButton::clicked, this, [this] { exportJob(); });
    connect(ui_->saveDeviceButton, &QPushButton::clicked, this, [this] { saveDevice(false); });
    connect(ui_->saveUserDeviceButton, &QPushButton::clicked, this, [this] { saveDevice(true); });
    connect(ui_->addMeasurementButton, &QPushButton::clicked, this, [this] {
        addMeasurement(ui_->quantityCombo->currentData().toString(), ui_->valueSpin->value(), ui_->artifactCombo->currentData().toString());
    });
    connect(ui_->clearMeasurementsButton, &QPushButton::clicked, this, [this] {
        measurements_ = json::array();
        ui_->measurementsTable->setRowCount(0);
    });
    connect(ui_->recordButton, &QPushButton::clicked, this, [this] { recordCalibration(); });
    connect(task_, &BackgroundTask::finished, this, [this](bool ok, const QString& message) {
        for (QPushButton* b : {ui_->assessButton, ui_->optimizeButton, ui_->replicateButton, ui_->prepareButton})
            b->setEnabled(true);
        if (!ok) {
            fail(message);
            return;
        }
        results_[pendingKind_] = *pending_;
        ui_->statusLabel->clear();
        if (pendingKind_ == "feasibility")
            showFeasibility();
        else if (pendingKind_ == "optimize")
            showOptimization();
        else if (pendingKind_ == "replication")
            showReplication();
        else if (pendingKind_ == "job")
            showJob();
    });
    connect(controller_, &LumaProjectController::projectReplaced, this, [this] { refresh(); });
    refresh();
}

FabricationWorkspace::~FabricationWorkspace() = default;

FabricationContext FabricationWorkspace::context() const
{
    FabricationContext c;
    const LumaForgeService& s = controller_->service();
    c.hasProject = s.hasProject();
    c.userDirectory = s.fabricationLibraryDirectory();
    if (c.hasProject) {
        const LumaProject& p = s.project();
        c.section = p.fabricationEngineering;
        c.calibrations = p.calibrations;
        if (p.kind == "diffractive" || p.kind == "hologram")
            c.projectDesign = p.diffractive;
    }
    return c;
}

void FabricationWorkspace::fail(const QString& message)
{
    lastError_ = message;
    ui_->statusLabel->setText(QStringLiteral("<span style=\"color:#c62828\">%1</span>").arg(message.toHtmlEscaped()));
}

void FabricationWorkspace::refresh()
{
    library_ = controller_->call("fabrication.library");
    if (!library_.is_object())
        library_ = json::object();
    json selection = json::object();
    if (controller_->hasProject()) {
        const json reply = controller_->call("fabrication.selection");
        if (reply.is_object())
            selection = reply.value("selection", json::object());
    }
    loading_ = true;
    {
        const QSignalBlocker b1(ui_->processCombo), b2(ui_->materialCombo), b3(ui_->chainCombo);
        ui_->processCombo->clear();
        for (const json& p : library_.value("processes", json::array()))
            ui_->processCombo->addItem(q(p, "name"), q(p, "id"));
        ui_->materialCombo->clear();
        ui_->materialCombo->addItem(tr("Not chosen"), QString());
        for (const json& m : library_.value("materials", json::array()))
            ui_->materialCombo->addItem(q(m, "name"), q(m, "id"));
        ui_->chainCombo->clear();
        for (const json& c : library_.value("chains", json::array()))
            ui_->chainCombo->addItem(q(c, "name"), q(c, "id"));
        std::string process = selection.value("process", std::string());
        if (process.empty() && controller_->hasProject()) {
            const LumaProject& p = controller_->project();
            if ((p.kind == "diffractive" || p.kind == "hologram") && p.diffractive.is_object())
                process = p.diffractive.value("process", std::string());
        }
        if (process.empty())
            process = "fiber-laser";
        const int pi = ui_->processCombo->findData(q(process));
        ui_->processCombo->setCurrentIndex(pi >= 0 ? pi : 0);
        const int mi = ui_->materialCombo->findData(q(selection.value("material", std::string())));
        ui_->materialCombo->setCurrentIndex(mi >= 0 ? mi : 0);
        const int ci = ui_->chainCombo->findData(q(selection.value("chain", std::string())));
        ui_->chainCombo->setCurrentIndex(ci >= 0 ? ci : 0);
    }
    populateChoices();
    {
        const QSignalBlocker b(ui_->deviceCombo);
        const int di = ui_->deviceCombo->findData(q(selection.value("device", std::string())));
        ui_->deviceCombo->setCurrentIndex(di >= 0 ? di : 0);
    }
    const json job = selection.value("job", json::object());
    if (!job.empty()) {
        const int fi = ui_->formatCombo->findData(q(job.value("format", std::string())));
        if (fi >= 0)
            ui_->formatCombo->setCurrentIndex(fi);
        ui_->hatchSpin->setValue(job.value("hatchSpacing", 0.0) * 1e6);
        ui_->depthPassSpin->setValue(job.value("depthPerPass", 0.0) * 1e6);
        ui_->levelsSpin->setValue(job.value("levels", 8));
        ui_->alternateCheck->setChecked(job.value("alternate", true));
    }
    loading_ = false;
    showResolved();
}

void FabricationWorkspace::populateChoices()
{
    const QString process = ui_->processCombo->currentData().toString();
    const QString current = ui_->deviceCombo->currentData().toString();
    const QSignalBlocker b(ui_->deviceCombo);
    ui_->deviceCombo->clear();
    ui_->deviceCombo->addItem(tr("No device: the family's nominal values"), QString());
    for (const json& d : library_.value("devices", json::array())) {
        const QString runs = q(d, "process");
        if (runs.isEmpty() || runs == process)
            ui_->deviceCombo->addItem(q(d, "name") + (q(d, "origin") == QLatin1String("builtin") ? QString() : QStringLiteral(" (") + q(d, "origin") + QStringLiteral(")")),
                                      q(d, "id"));
    }
    const int i = ui_->deviceCombo->findData(current);
    ui_->deviceCombo->setCurrentIndex(i >= 0 ? i : 0);
}

QString FabricationWorkspace::process() const
{
    return ui_->processCombo->currentData().toString();
}

QString FabricationWorkspace::device() const
{
    return ui_->deviceCombo->currentData().toString();
}

QString FabricationWorkspace::material() const
{
    return ui_->materialCombo->currentData().toString();
}

QString FabricationWorkspace::chain() const
{
    return ui_->chainCombo->currentData().toString();
}

json FabricationWorkspace::choiceArguments() const
{
    return {{"process", process().toStdString()}, {"device", device().toStdString()}, {"material", material().toStdString()}};
}

json FabricationWorkspace::jobSettings() const
{
    json s = {{"format", ui_->formatCombo->currentData().toString().toStdString()},
              {"hatchSpacing", ui_->hatchSpin->value() * 1e-6},
              {"depthPerPass", ui_->depthPassSpin->value() * 1e-6},
              {"levels", ui_->levelsSpin->value()},
              {"alternate", ui_->alternateCheck->isChecked()}};
    const QString m = ui_->materialCombo->currentIndex() > 0 ? ui_->materialCombo->currentText() : QString();
    if (!m.isEmpty())
        s["material"] = m.toStdString();
    return s;
}

bool FabricationWorkspace::choose(const QString& processId, const QString& deviceId, const QString& materialId, const QString& chainId)
{
    const int pi = ui_->processCombo->findData(processId);
    if (pi < 0) {
        fail(tr("No process profile '%1'").arg(processId));
        return false;
    }
    loading_ = true;
    ui_->processCombo->setCurrentIndex(pi);
    populateChoices();
    const int di = ui_->deviceCombo->findData(deviceId);
    const int mi = ui_->materialCombo->findData(materialId);
    const int ci = chainId.isEmpty() ? ui_->chainCombo->currentIndex() : ui_->chainCombo->findData(chainId);
    if (di < 0 || mi < 0 || ci < 0) {
        loading_ = false;
        fail(tr("The device, material or chain is not in the library (or the device runs another process)"));
        return false;
    }
    ui_->deviceCombo->setCurrentIndex(di);
    ui_->materialCombo->setCurrentIndex(mi);
    ui_->chainCombo->setCurrentIndex(ci);
    loading_ = false;
    storeChoice();
    return !resolved_.is_null();
}

void FabricationWorkspace::storeChoice()
{
    if (controller_->hasProject()) {
        json args = choiceArguments();
        args["chain"] = chain().toStdString();
        args["job"] = jobSettings();
        controller_->call("fabrication.select", args);
    }
    showResolved();
}

void FabricationWorkspace::showResolved()
{
    resolved_ = controller_->call("fabrication.resolve", choiceArguments());
    if (resolved_.is_null()) {
        fail(controller_->lastError());
        ui_->resolvedLabel->clear();
        return;
    }
    ui_->statusLabel->clear();
    const json p = resolved_.value("profile", json::object());
    QString text = QStringLiteral("<b>%1</b>").arg(q(p, "name").toHtmlEscaped());
    const std::string status = p.value("calibrationStatus", std::string("uncharacterized"));
    text += status == "characterized" ? tr(" · characterized (%1)").arg(q(p, "calibration").toHtmlEscaped())
                                      : tr(" · uncharacterized: nothing is demonstrated");
    QStringList lines;
    for (const json& s : resolved_.value("statements", json::array()))
        lines << QStringLiteral("• ") + q(s.get<std::string>());
    if (!lines.isEmpty())
        text += QStringLiteral(" · <i>%1</i>").arg(tr("how it resolves: the Device tab"));
    ui_->resolvedLabel->setText(text);
    ui_->resolvedLabel->setToolTip(lines.join(QLatin1Char('\n')));
    ui_->statementsLabel->setText(lines.join(QLatin1Char('\n')));
    // The effective limits.
    ui_->limitsTable->setRowCount(0);
    for (const auto& [key, label] : kLimits) {
        const json l = p.value(key, json::object());
        const json d = l.value("demonstrated", json::object()), n = l.value("nominal", json::object());
        const bool demonstrated = d.value("basis", std::string("unknown")) != "unknown";
        const json& v = demonstrated ? d : n;
        const bool slope = std::string(key) == "maxSlope";
        const int row = ui_->limitsTable->rowCount();
        ui_->limitsTable->insertRow(row);
        ui_->limitsTable->setItem(row, 0, cell(tr(label)));
        ui_->limitsTable->setItem(row, 1, cell(valueText(v, slope ? 180.0 / kPi : 1e6, slope ? QStringLiteral("°") : QStringLiteral("µm"))));
        ui_->limitsTable->setItem(row, 2, cell(q(v.value("basis", std::string("unknown")))));
        ui_->limitsTable->setItem(row, 3, cell(q(v.value("source", std::string()))));
    }
    showDevice();
    showArtifacts();
}

void FabricationWorkspace::showDevice()
{
    deviceProfile_ = json();
    for (const json& d : library_.value("devices", json::array()))
        if (q(d, "id") == device())
            deviceProfile_ = d;
    const bool has = deviceProfile_.is_object();
    ui_->parametersTable->setRowCount(0);
    for (QWidget* w : std::initializer_list<QWidget*>{ui_->saveDeviceButton, ui_->saveUserDeviceButton, ui_->changeEdit})
        w->setEnabled(has);
    if (!has) {
        ui_->deviceSummaryLabel->setText(tr("No device is chosen: the process is judged on its family's nominal orders of magnitude. "
                                            "Choose a device to judge it on a machine's own values."));
        return;
    }
    ui_->deviceSummaryLabel->setText(tr("%1 (version %2, %3). %4")
                                         .arg(q(deviceProfile_, "name"), q(deviceProfile_, "version"), q(deviceProfile_, "origin"),
                                              q(deviceProfile_, "description")));
    for (const json& p : deviceProfile_.value("parameters", json::array())) {
        const Shown s = shownUnit(p.value("id", std::string()), p.value("unit", std::string()));
        json v = p.value("value", json::object());
        QString basis = q(v.value("basis", std::string("unknown")));
        QString source = q(v.value("source", std::string()));
        QString shown = valueText(v, s.scale, {});
        if (shown == QLatin1String("unknown") && p.contains("max") && p["max"].value("basis", std::string("unknown")) != "unknown") {
            // Only its maximum is stated (a 20 W laser): the setting stays the user's to state.
            shown = QStringLiteral("≤ ") + valueText(p["max"], s.scale, {});
            basis = tr("maximum %1").arg(q(p["max"].value("basis", std::string())));
            source = q(p["max"].value("source", std::string()));
        }
        const int row = ui_->parametersTable->rowCount();
        ui_->parametersTable->insertRow(row);
        auto* name = cell(q(p, "label"));
        name->setData(Qt::UserRole, q(p, "id"));
        ui_->parametersTable->setItem(row, 0, name);
        auto* setting = cell(shown, true);
        setting->setData(Qt::UserRole, shown);
        ui_->parametersTable->setItem(row, 1, setting);
        ui_->parametersTable->setItem(row, 2, cell(s.unit));
        ui_->parametersTable->setItem(row, 3, cell(basis));
        ui_->parametersTable->setItem(row, 4, cell(source));
    }
    // The device's formats first in the job's format list.
    const json formats = deviceProfile_.value("outputFormats", json::array());
    if (!formats.empty() && !loading_) {
        const int fi = ui_->formatCombo->findData(q(formats[0].get<std::string>()));
        bool reads = false;
        for (const json& f : formats)
            reads = reads || q(f.get<std::string>()) == ui_->formatCombo->currentData().toString();
        if (!reads && fi >= 0)
            ui_->formatCombo->setCurrentIndex(fi);
    }
}

bool FabricationWorkspace::setParameter(const QString& id, const QString& shown)
{
    for (int r = 0; r < ui_->parametersTable->rowCount(); ++r)
        if (ui_->parametersTable->item(r, 0)->data(Qt::UserRole).toString() == id) {
            ui_->parametersTable->item(r, 1)->setText(shown);
            return true;
        }
    fail(tr("The device has no parameter '%1'").arg(id));
    return false;
}

bool FabricationWorkspace::saveDevice(bool userLibrary)
{
    if (!deviceProfile_.is_object()) {
        fail(tr("Choose a device first"));
        return false;
    }
    json profile = deviceProfile_;
    profile.erase("origin");
    const std::string today = resonant::utcNowIso8601().substr(0, 10);
    bool edited = false;
    for (int r = 0; r < ui_->parametersTable->rowCount(); ++r) {
        const QString id = ui_->parametersTable->item(r, 0)->data(Qt::UserRole).toString();
        QTableWidgetItem* setting = ui_->parametersTable->item(r, 1);
        const QString text = setting->text().trimmed();
        if (text == setting->data(Qt::UserRole).toString())
            continue;
        for (json& p : profile["parameters"]) {
            if (q(p, "id") != id)
                continue;
            const Shown s = shownUnit(p.value("id", std::string()), p.value("unit", std::string()));
            if (text.startsWith(QStringLiteral("≤"))) {
                fail(tr("State a setting for %1 as one value (its maximum is the profile's)").arg(q(p, "label")));
                return false;
            }
            if (text.isEmpty() || text == QLatin1String("unknown")) {
                p["value"] = {{"basis", "unknown"}};
            } else {
                bool ok = false;
                QString bare = text;
                if (!s.unit.isEmpty())
                    bare.remove(s.unit);
                const double v = bare.trimmed().toDouble(&ok);
                if (!ok || (v < 0.0 && id != QLatin1String("focus"))) {  // only a focus offset is signed
                    fail(tr("'%1' is not a value for %2").arg(text, q(p, "label")));
                    return false;
                }
                p["value"] = {{"value", v / s.scale}, {"basis", "nominal"}, {"source", "stated in LumaForge on " + today}};
            }
            edited = true;
        }
    }
    if (!edited && !userLibrary) {
        fail(tr("Nothing was changed: edit a setting first"));
        return false;
    }
    json args = {{"kind", "device"}, {"profile", profile}, {"scope", userLibrary ? "user" : "project"}};
    const QString change = ui_->changeEdit->text().trimmed();
    args["change"] = (change.isEmpty() ? tr("parameters stated in LumaForge") : change).toStdString();
    const json saved = controller_->call("fabrication.save", args);
    if (saved.is_null()) {
        fail(controller_->lastError());
        return false;
    }
    ui_->changeEdit->clear();
    const QString keep = device();
    refresh();
    const int di = ui_->deviceCombo->findData(keep);
    if (di >= 0)
        ui_->deviceCombo->setCurrentIndex(di);
    ui_->statusLabel->setText(userLibrary ? tr("Saved to your library: %1").arg(q(saved, "file"))
                                          : tr("Saved as version %1 of the device in this project").arg(q(saved.value("profile", json::object()), "version")));
    return true;
}

bool FabricationWorkspace::start(const std::string& kind, const std::string& operation, json arguments)
{
    if (task_->running()) {
        fail(tr("A calculation is running"));
        return false;
    }
    const FabricationContext ctx = context();
    lastError_.clear();
    if (arguments.value("artifact", std::string()).empty() && (!ctx.projectDesign.is_object() || ctx.projectDesign.empty())) {
        fail(tr("Open a diffractive design or a hologram: these calculations judge its relief"));
        return false;
    }
    auto out = std::make_shared<json>();
    pending_ = out;
    pendingKind_ = kind;
    for (QPushButton* b : {ui_->assessButton, ui_->optimizeButton, ui_->replicateButton, ui_->prepareButton})
        b->setEnabled(false);
    ui_->statusLabel->setText(tr("Calculating with the optical engine..."));
    return task_->start(q(operation), [ctx, operation, arguments, out](resonant::compute::ThreadPool*) -> std::string {
        FabricationUpdate update;
        auto r = fabricationOperation(operation, arguments, ctx, update);
        if (!r)
            return "no operation " + operation;
        if (!*r)
            return r->message();
        *out = r->value();
        return {};
    });
}

bool FabricationWorkspace::assess()
{
    json args = choiceArguments();
    args["values"] = true;
    if (ui_->roughnessSpin->value() > 0.0)
        args["roughness"] = ui_->roughnessSpin->value() * 1e-9;
    return start("feasibility", "fabrication.feasibility", args);
}

bool FabricationWorkspace::optimize()
{
    return start("optimize", "fabrication.optimize", choiceArguments());
}

bool FabricationWorkspace::replicate()
{
    json args = choiceArguments();
    args["chain"] = chain().toStdString();
    args["precompensate"] = ui_->precompensateCheck->isChecked();
    args["values"] = true;
    return start("replication", "replication.assess", args);
}

bool FabricationWorkspace::prepareJob()
{
    json args = choiceArguments();
    args["settings"] = jobSettings();
    args["values"] = true;
    const QString artifact = ui_->jobSourceCombo->currentData().toString();
    if (!artifact.isEmpty())
        args["artifact"] = artifact.toStdString();
    return start("job", "jobs.prepare", args);
}

bool FabricationWorkspace::showArtifactJob(const QString& artifact)
{
    const int i = ui_->jobSourceCombo->findData(artifact);
    if (i < 0)
        return false;
    ui_->jobSourceCombo->setCurrentIndex(i);
    ui_->tabs->setCurrentWidget(ui_->jobTab);
    return true;
}

bool FabricationWorkspace::running() const
{
    return task_->running();
}

bool FabricationWorkspace::waitForResult(int milliseconds)
{
    return task_->wait(milliseconds) && lastError_.isEmpty();
}

const json& FabricationWorkspace::result(const std::string& kind) const
{
    static const json none;
    const auto it = results_.find(kind);
    return it == results_.end() ? none : it->second;
}

void FabricationWorkspace::showFeasibility()
{
    lastError_.clear();
    const json& r = results_["feasibility"];
    const json a = r.value("assessment", json::object());
    const std::string c = a.value("classification", std::string());
    ui_->classificationLabel->setText(QStringLiteral("<span style=\"color:%1; font-size:large\"><b>%2</b></span><br>%3")
                                          .arg(colour(c), classificationWords(c), q(a, "summary").toHtmlEscaped()));
    const json res = a.value("resolutions", json::object());
    auto resolution = [](const json& v) { return v.is_number() && v.get<double>() > 0.0 ? micro(v.get<double>()) : tr("unknown"); };
    const json fig = r.value("figure", json::object());
    ui_->resolutionsLabel->setText(tr("Design resolution %1 · process resolution %2 · demonstrated %3.   %4: as designed %5, as made %6.")
                                       .arg(resolution(res.value("design", json())), resolution(res.value("process", json())),
                                            resolution(res.value("demonstrated", json())), q(fig, "name"),
                                            number(fig.value("ideal", 0.0)), number(fig.value("asMade", 0.0))));
    ui_->checksTable->setRowCount(0);
    for (const json& check : a.value("checks", json::array())) {
        const std::string unit = check.value("unit", std::string());
        auto shown = [&](double v) {
            if (unit == "m")
                return micro(v);
            if (unit == "rad")
                return QStringLiteral("%1°").arg(number(v * 180.0 / kPi));
            return number(v);
        };
        const int row = ui_->checksTable->rowCount();
        ui_->checksTable->insertRow(row);
        ui_->checksTable->setItem(row, 0, cell(q(check, "label")));
        ui_->checksTable->setItem(row, 1, cell(unit == "material" ? QString() : shown(check.value("required", 0.0))));
        ui_->checksTable->setItem(row, 2, cell(unit == "material" ? QString() : shown(check.value("limit", 0.0))));
        ui_->checksTable->setItem(row, 3, cell(q(check, "basis")));
        auto* result = cell(q(check, "result"));
        result->setForeground(QColor(colour(check.value("result", std::string()))));
        result->setToolTip(q(check, "explanation"));
        ui_->checksTable->setItem(row, 4, result);
    }
    QStringList lines;
    for (const json& s : a.value("reasons", json::array()))
        lines << QStringLiteral("• ") + q(s.get<std::string>());
    for (const json& s : a.value("unstated", json::array()))
        lines << QStringLiteral("○ ") + q(s.get<std::string>());
    if (!a.value("alternatives", json::array()).empty()) {
        QStringList alt;
        for (const json& s : a["alternatives"])
            alt << q(s.get<std::string>());
        lines << tr("Processes that would make it: %1").arg(alt.join(QStringLiteral(", ")));
    }
    for (const json& s : r.value("changes", json::array()))
        lines << tr("As made: %1").arg(q(s.get<std::string>()));
    if (!r.value("tile", std::string()).empty())
        lines << q(r["tile"].get<std::string>());
    ui_->reasonsText->setPlainText(lines.join(QLatin1Char('\n')));
    const json views = r.value("views", json::array());
    for (std::size_t k = 0; k < 2 && k < views.size(); ++k)
        views_[k]->setView(viewFrom(views[k]));
    if (views.size() > 2)
        views_[5]->setView(viewFrom(views[2]));
    else
        views_[5]->clear(tr("The process leaves the relief as designed, or the two lie on different grids."));
}

void FabricationWorkspace::showOptimization()
{
    lastError_.clear();
    const json& r = results_["optimize"];
    ui_->variantsTable->setRowCount(0);
    for (const json& v : r.value("variants", json::array())) {
        const json a = v.value("assessment", json::object());
        const json fig = a.value("figure", json::object());
        const int row = ui_->variantsTable->rowCount();
        ui_->variantsTable->insertRow(row);
        const bool best = v.value("id", std::string()) == r.value("recommended", std::string());
        ui_->variantsTable->setItem(row, 0, cell((best ? QStringLiteral("★ ") : QString()) + q(v, "label")));
        ui_->variantsTable->setItem(row, 1, cell(q(v, "tradeoff")));
        ui_->variantsTable->setItem(row, 2, cell(number(fig.value("ideal", 0.0))));
        ui_->variantsTable->setItem(row, 3, cell(number(fig.value("asMade", 0.0))));
        const std::string c = a.value("assessment", json::object()).value("classification", std::string());
        auto* item = cell(classificationWords(c));
        item->setForeground(QColor(colour(c)));
        ui_->variantsTable->setItem(row, 4, item);
    }
    QStringList lines;
    for (const json& s : r.value("statements", json::array()))
        lines << q(s.get<std::string>());
    ui_->recommendedLabel->setText(lines.join(QLatin1Char(' ')));
}

void FabricationWorkspace::showReplication()
{
    lastError_.clear();
    const json& r = results_["replication"];
    const json rep = r.value("replication", json::object());
    const std::string c = rep.value("classification", std::string());
    const json fig = r.value("figure", json::object());
    const QString word = c == "replicable" ? tr("Replicable") : c == "replicable-with-warnings" ? tr("Replicable, with warnings")
                                                                                                 : tr("Not replicable");
    ui_->replicationLabel->setText(QStringLiteral("<span style=\"color:%1; font-size:large\"><b>%2</b></span><br>%3<br>%4: as designed %5, "
                                                  "the copy %6")
                                       .arg(colour(c), word, q(rep, "summary").toHtmlEscaped(), q(fig, "name").toHtmlEscaped(),
                                            number(fig.value("ideal", 0.0)), number(fig.value("asMade", 0.0))));
    ui_->stagesTable->setRowCount(0);
    for (const json& s : rep.value("stages", json::array())) {
        QStringList changes;
        for (const json& x : s.value("changes", json::array()))
            changes << q(x.get<std::string>());
        const int row = ui_->stagesTable->rowCount();
        ui_->stagesTable->insertRow(row);
        ui_->stagesTable->setItem(row, 0, cell(q(s, "label") + (s.value("inverted", false) ? tr(" (inverted)") : QString())));
        ui_->stagesTable->setItem(row, 1, cell(changes.isEmpty() ? tr("as made") : changes.join(QStringLiteral("; "))));
    }
    ui_->warningsTable->setRowCount(0);
    for (const json& w : rep.value("warnings", json::array())) {
        const int row = ui_->warningsTable->rowCount();
        ui_->warningsTable->insertRow(row);
        ui_->warningsTable->setItem(row, 0, cell(q(w, "message")));
        QString where;
        if (w.contains("location"))
            where = QStringLiteral("x %1, y %2").arg(micro(w["location"].value("x", 0.0)), micro(w["location"].value("y", 0.0)));
        ui_->warningsTable->setItem(row, 1, cell(where));
        ui_->warningsTable->setItem(row, 2, cell(QString::number(w.value("count", 0))));
    }
    QStringList lines;
    for (const json& s : r.value("statements", json::array()))
        lines << q(s.get<std::string>());
    ui_->replicationText->setPlainText(lines.join(QLatin1Char('\n')));
    const json views = r.value("views", json::array());
    for (std::size_t k = 0; k < 2 && k < views.size(); ++k)
        views_[2 + k]->setView(viewFrom(views[k]));
}

void FabricationWorkspace::showJob()
{
    lastError_.clear();
    const json& r = results_["job"];
    const json job = r.value("job", json::object());
    const json pre = r.value("preflight", json::object());
    const bool ready = pre.value("ready", false);
    ui_->readyLabel->setText(QStringLiteral("<span style=\"color:%1\"><b>%2</b></span>")
                                 .arg(ready ? colour("pass") : colour("fail"), q(pre, "summary").toHtmlEscaped()));
    const json t = job.value("markingTime", json());
    QStringList lines;
    const std::size_t layers = job.value("layers", json::array()).size();
    const QString layerCount = layers == 1 ? tr("1 layer") : tr("%1 layers").arg(layers);
    lines << tr("%1 (%2), hatch %3 apart, %4 mm of lines in all, marking time %5.")
                 .arg(layerCount, q(job, "mode"), micro(job.value("hatchSpacing", 0.0)), number(job.value("totalLength", 0.0) * 1e3),
                      t.is_number() ? tr("%1 s").arg(number(t.get<double>())) : tr("unknown"));
    for (const json& s : job.value("statements", json::array()))
        lines << q(s.get<std::string>());
    for (const json& s : r.value("statements", json::array()))
        lines << q(s.get<std::string>());
    ui_->previewLabel->setText(lines.join(QLatin1Char(' ')));
    ui_->layersTable->setRowCount(0);
    for (const json& l : job.value("layers", json::array())) {
        const int row = ui_->layersTable->rowCount();
        ui_->layersTable->insertRow(row);
        ui_->layersTable->setItem(row, 0, cell(QString::number(l.value("index", 0))));
        ui_->layersTable->setItem(row, 1, cell(micro(l.value("level", 0.0))));
        ui_->layersTable->setItem(row, 2, cell(micro(l.value("thickness", 0.0))));
        const json passes = l.value("passes", json());
        ui_->layersTable->setItem(row, 3, cell(passes.is_number() ? QString::number(passes.get<int>()) : tr("unknown")));
        ui_->layersTable->setItem(row, 4, cell(QStringLiteral("%1 mm²").arg(number(l.value("area", 0.0) * 1e6))));
        ui_->layersTable->setItem(row, 5, cell(QString::number(l.value("lines", 0))));
        ui_->layersTable->setItem(row, 6, cell(QStringLiteral("%1 mm").arg(number(l.value("length", 0.0) * 1e3))));
    }
    ui_->preflightTable->setRowCount(0);
    for (const json& i : pre.value("items", json::array())) {
        const int row = ui_->preflightTable->rowCount();
        ui_->preflightTable->insertRow(row);
        ui_->preflightTable->setItem(row, 0, cell(q(i, "label")));
        auto* result = cell(q(i, "result"));
        result->setForeground(QColor(colour(i.value("result", std::string()))));
        ui_->preflightTable->setItem(row, 1, result);
        ui_->preflightTable->setItem(row, 2, cell(q(i, "explanation")));
    }
    views_[4]->setView(viewFrom(r.value("view", json())));
}

void FabricationWorkspace::showArtifacts()
{
    json a = controller_->call("calibration.artifacts", choiceArguments());
    if (!a.is_object())
        a = json::object();
    const QString keepSource = ui_->jobSourceCombo->currentData().toString();
    const QSignalBlocker b1(ui_->jobSourceCombo), b2(ui_->artifactCombo);
    ui_->jobSourceCombo->clear();
    ui_->jobSourceCombo->addItem(tr("The design's relief"), QString());
    ui_->artifactCombo->clear();
    ui_->artifactCombo->addItem(tr("None"), QString());
    ui_->artifactsTable->setRowCount(0);
    for (const json& x : a.value("artifacts", json::array())) {
        const int row = ui_->artifactsTable->rowCount();
        ui_->artifactsTable->insertRow(row);
        ui_->artifactsTable->setItem(row, 0, cell(q(x, "label")));
        const int qi = ui_->quantityCombo->findData(q(x, "measures"));
        ui_->artifactsTable->setItem(row, 1, cell(qi >= 0 ? ui_->quantityCombo->itemText(qi) : q(x, "measures")));
        QStringList steps;
        const std::string unit = x.value("stepUnit", std::string("m"));
        for (const json& s : x.value("steps", json::array()))
            steps << (unit == "m" ? number(s.get<double>() * 1e6) : unit == "rad" ? number(s.get<double>() * 180.0 / kPi) : number(s.get<double>()));
        ui_->artifactsTable->setItem(row, 2, cell(steps.join(QStringLiteral(", ")) +
                                                  (unit == "m" ? QStringLiteral(" µm") : unit == "rad" ? QStringLiteral("°") : QStringLiteral(" passes"))));
        ui_->artifactsTable->setItem(row, 3, cell(q(x, "description")));
        ui_->jobSourceCombo->addItem(tr("Calibration: %1").arg(q(x, "label")), q(x, "id"));
        ui_->artifactCombo->addItem(q(x, "label"), q(x, "id"));
    }
    const int si = ui_->jobSourceCombo->findData(keepSource);
    ui_->jobSourceCombo->setCurrentIndex(si >= 0 ? si : 0);
    // The calibration this device, process and material would revise.
    const QString id = QStringLiteral("%1-%2-%3").arg(device().isEmpty() ? QStringLiteral("no-device") : device(), process(),
                                                      material().isEmpty() ? QStringLiteral("no-material") : material());
    ui_->calibrationIdEdit->setText(id);
    QString status = tr("No calibration yet: the first record makes revision 1.");
    for (const json& c : library_.value("calibrations", json::array()))
        if (q(c, "id") == id)
            status = tr("Revision %1 (%2), %3 measurements; a record makes revision %4.")
                         .arg(c.value("revision", 0))
                         .arg(q(c, "date"))
                         .arg(c.value("measurements", json::array()).size())
                         .arg(c.value("revision", 0) + 1);
    if (device().isEmpty() || material().isEmpty())
        status = tr("Choose a device and a material: a calibration belongs to both.");
    ui_->calibrationStatusLabel->setText(status);
    ui_->recordButton->setEnabled(!device().isEmpty() && !material().isEmpty());
}

bool FabricationWorkspace::addMeasurement(const QString& quantity, double shown, const QString& artifact)
{
    const std::string qid = quantity.toStdString();
    const auto& known = resonant::fabrication::measuredQuantities();
    if (std::find(known.begin(), known.end(), qid) == known.end() || !(shown > 0.0)) {
        fail(tr("A measurement is a known quantity with a positive value"));
        return false;
    }
    const Shown s = quantityUnit(qid);
    json m = {{"quantity", qid}, {"value", shown / s.scale}, {"method", ui_->methodEdit->text().toStdString()}};
    if (!artifact.isEmpty())
        m["artifact"] = artifact.toStdString();
    measurements_.push_back(m);
    const int row = ui_->measurementsTable->rowCount();
    ui_->measurementsTable->insertRow(row);
    const int qi = ui_->quantityCombo->findData(quantity);
    ui_->measurementsTable->setItem(row, 0, cell(qi >= 0 ? ui_->quantityCombo->itemText(qi) : quantity));
    ui_->measurementsTable->setItem(row, 1, cell(QStringLiteral("%1 %2").arg(number(shown), s.unit)));
    ui_->measurementsTable->setItem(row, 2, cell(artifact));
    ui_->measurementsTable->setItem(row, 3, cell(ui_->methodEdit->text()));
    return true;
}

bool FabricationWorkspace::recordCalibration()
{
    if (measurements_.empty()) {
        fail(tr("Add the measurements first"));
        return false;
    }
    json args = choiceArguments();
    args["id"] = ui_->calibrationIdEdit->text().trimmed().toStdString();
    args["name"] = tr("%1 on %2").arg(ui_->deviceCombo->currentText(), ui_->materialCombo->currentText()).toStdString();
    args["measurements"] = measurements_;
    const json saved = controller_->call("calibration.record", args);
    if (saved.is_null()) {
        fail(controller_->lastError());
        return false;
    }
    measurements_ = json::array();
    ui_->measurementsTable->setRowCount(0);
    refresh();
    const json calibration = saved.value("calibration", json::object());
    ui_->statusLabel->setText(tr("Recorded revision %1 of %2: its values are now demonstrated for this device, process and material.")
                                  .arg(calibration.value("revision", 0))
                                  .arg(q(calibration, "id")));
    return true;
}

bool FabricationWorkspace::exportJob(const QString& directory)
{
    QString dir = directory;
    if (dir.isEmpty())
        dir = chooseDirectory ? chooseDirectory() : QFileDialog::getExistingDirectory(this, tr("Export the job to a folder"));
    if (dir.isEmpty())
        return false;
    json args = choiceArguments();
    args["settings"] = jobSettings();
    args["directory"] = dir.toStdString();
    const QString artifact = ui_->jobSourceCombo->currentData().toString();
    if (!artifact.isEmpty())
        args["artifact"] = artifact.toStdString();
    args["stem"] = (artifact.isEmpty() ? QStringLiteral("lumaforge-job") : artifact).toStdString();
    const json out = controller_->call("jobs.export", args);
    if (out.is_null()) {
        fail(controller_->lastError());
        return false;
    }
    results_["export"] = out;
    ui_->statusLabel->setText(tr("Exported %1 files to %2 for review. Nothing was sent to a machine.")
                                  .arg(out.value("files", json::array()).size())
                                  .arg(dir));
    return true;
}

}  // namespace lumaforge
