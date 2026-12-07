#include "AdvancedWorkspace.h"

#include "BackgroundTask.h"
#include "DemoStudio.h"
#include "DemoViewWidget.h"
#include "DiffractiveAnalysis.h"
#include "DiffractiveDesign.h"
#include "FabricationOperations.h"
#include "LumaProjectController.h"
#include "ConditionDesign.h"
#include "OpticalSceneView.h"
#include "ui_AdvancedWorkspace.h"

#include <QBrush>
#include <QColor>
#include <QGridLayout>
#include <QHeaderView>
#include <QSignalBlocker>
#include <QTableWidgetItem>

#include <algorithm>
#include <cmath>
#include <memory>

namespace lumaforge {

using nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;

QString q(const std::string& s)
{
    return QString::fromStdString(s);
}

QString number(double v, int digits = 4)
{
    return QString::number(v, 'g', digits);
}

void fit(QTableWidget* t, int stretch)
{
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->horizontalHeader()->setSectionResizeMode(stretch, QHeaderView::Stretch);
    t->verticalHeader()->setVisible(false);
    t->setWordWrap(true);
}

QTableWidgetItem* cell(const QString& text, bool editable = false)
{
    auto* item = new QTableWidgetItem(text);
    if (!editable)
        item->setFlags(item->flags() & ~Qt::ItemIsEditable);
    return item;
}

// Every leaf of a design's JSON that a person can set (numbers, words, yes/no), by its path; the
// rest (pictures, phase maps, the design key) shown but not editable.
void flatten(const json& j, const std::string& prefix, std::vector<std::pair<std::string, json>>& out)
{
    for (auto it = j.begin(); it != j.end(); ++it) {
        const std::string path = prefix.empty() ? it.key() : prefix + "." + it.key();
        if (it->is_object() && it.key() != "picture")
            flatten(*it, path, out);
        else
            out.push_back({path, *it});
    }
}

json* at(json& j, const std::string& path)
{
    json* node = &j;
    std::size_t start = 0;
    while (true) {
        const std::size_t dot = path.find('.', start);
        const std::string key = path.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
        if (!node->is_object() || !node->contains(key))
            return nullptr;
        node = &(*node)[key];
        if (dot == std::string::npos)
            return node;
        start = dot + 1;
    }
}

QString shown(const json& v)
{
    if (v.is_string())
        return q(v.get<std::string>());
    if (v.is_boolean())
        return v.get<bool>() ? QStringLiteral("true") : QStringLiteral("false");
    if (v.is_number_integer())
        return QString::number(v.get<long long>());
    if (v.is_number())
        return QString::number(v.get<double>(), 'g', 10);
    if (v.is_array())
        return QObject::tr("(%1 values)").arg(v.size());
    if (v.is_object())
        return QObject::tr("(a picture: %1)").arg(q(v.value("kind", std::string("?"))));
    return QString();
}

bool editable(const std::string& path, const json& v)
{
    return (v.is_string() || v.is_number() || v.is_boolean()) && path != "designKey";
}

QString statementsHtml(const json& list)
{
    QString html;
    if (list.is_array())
        for (const json& s : list)
            if (s.is_string())
                html += QStringLiteral("<p>%1</p>").arg(q(s.get<std::string>()).toHtmlEscaped());
    return html;
}

QString modelHtml(const json& m)
{
    if (!m.is_object())
        return {};
    QString html = QObject::tr("<p><b>Model:</b> %1, %2.").arg(q(m.value("model", std::string())).toHtmlEscaped(),
                                                             q(m.value("method", std::string())).toHtmlEscaped());
    if (m.contains("validity") && m["validity"].is_string() && !m["validity"].get<std::string>().empty())
        html += QStringLiteral(" ") + q(m["validity"].get<std::string>()).toHtmlEscaped();
    return html + QStringLiteral("</p>");
}

}  // namespace

AdvancedWorkspace::AdvancedWorkspace(LumaProjectController* controller, QWidget* parent)
    : QWidget(parent), controller_(controller), ui_(std::make_unique<Ui::AdvancedWorkspace>()), task_(new BackgroundTask(this))
{
    ui_->setupUi(this);
    setWindowFlag(Qt::Window, true);
    fit(ui_->parametersTable, 1);
    fit(ui_->peaksTable, 3);
    fit(ui_->checksTable, 2);
    fit(ui_->limitsTable, 2);
    fit(ui_->measuredTable, 4);
    ui_->progressBar->setVisible(false);
    relief3d_ = new OpticalSceneView(this);
    relief3d_->setMinimumSize(260, 220);
    relief3d_->setAccessibleName(tr("The relief in 3D"));
    ui_->elementViewsLayout->addWidget(relief3d_, 1, 2);
    for (const auto& m : {std::pair<const char*, const char*>{"recommended", "As the engine recommends"},
                          {"angular-spectrum", "Angular spectrum (exact scalar)"},
                          {"fresnel-transfer-function", "Fresnel transfer function (near)"},
                          {"fresnel-single-transform", "Fresnel single transform (far)"},
                          {"fraunhofer", "Fraunhofer (far field)"}})
        ui_->methodCombo->addItem(tr(m.second), QString::fromLatin1(m.first));
    for (const auto& s : {std::pair<const char*, long long>{"1 M samples", 1LL << 20}, {"4 M samples", 1LL << 22}, {"16 M samples", 1LL << 24}})
        ui_->maxSamplesCombo->addItem(tr(s.first), QVariant::fromValue(s.second));
    ui_->maxSamplesCombo->setCurrentIndex(2);
    ui_->algorithmCombo->addItem(tr("Both in turn (recommended)"), QStringLiteral("auto"));
    ui_->algorithmCombo->addItem(tr("Iterative Fourier transform (Gerchberg-Saxton)"), QStringLiteral("gerchberg-saxton"));
    ui_->algorithmCombo->addItem(tr("Adjoint gradient"), QStringLiteral("adjoint-gradient"));
    for (int c : {64, 128, 256})
        ui_->cellsCombo->addItem(tr("%1 × %1").arg(c), c);
    ui_->startCombo->addItem(tr("Smooth (less speckle)"), QStringLiteral("quadratic"));
    ui_->startCombo->addItem(tr("Random (a diffuse element)"), QStringLiteral("random"));
    for (QWidget* w : {static_cast<QWidget*>(ui_->focalLabel), static_cast<QWidget*>(ui_->focalSpin)})
        w->setEnabled(false);

    connect(ui_->applyParametersButton, &QPushButton::clicked, this, [this] { applyParameters(); });
    connect(ui_->revertParametersButton, &QPushButton::clicked, this, [this] { fillParameters(); });
    connect(ui_->elementButton, &QPushButton::clicked, this, [this] { computeElement(); });
    connect(ui_->spectrumButton, &QPushButton::clicked, this, [this] { computeSpectrum(); });
    connect(ui_->propagateButton, &QPushButton::clicked, this, [this] { propagate(); });
    connect(ui_->focalButton, &QPushButton::clicked, this, [this] { computeFocalRegion(); });
    connect(ui_->feasibilityButton, &QPushButton::clicked, this, [this] { checkFeasibility(); });
    connect(ui_->designButton, &QPushButton::clicked, this, [this] { designAgain(); });
    connect(ui_->openFabricationButton, &QPushButton::clicked, this, &AdvancedWorkspace::fabricationRequested);
    connect(ui_->openLaboratoryButton, &QPushButton::clicked, this, &AdvancedWorkspace::laboratoryRequested);
    connect(ui_->lensCheck, &QCheckBox::toggled, this, [this](bool lens) {
        ui_->focalLabel->setEnabled(lens);
        ui_->focalSpin->setEnabled(lens);
        for (QWidget* w : {static_cast<QWidget*>(ui_->distanceLabel), static_cast<QWidget*>(ui_->distanceSpin),
                           static_cast<QWidget*>(ui_->methodLabel), static_cast<QWidget*>(ui_->methodCombo),
                           static_cast<QWidget*>(ui_->paddingLabel), static_cast<QWidget*>(ui_->paddingSpin),
                           static_cast<QWidget*>(ui_->maxSamplesLabel), static_cast<QWidget*>(ui_->maxSamplesCombo)})
            w->setEnabled(!lens);
    });
    connect(ui_->materialCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (!loading_)
            showMaterial();
    });
    for (QSpinBox* s : {ui_->rangeFromSpin, ui_->rangeToSpin})
        connect(s, &QSpinBox::valueChanged, this, [this] {
            if (!loading_)
                showMaterial();
        });
    connect(ui_->tabs, &QTabWidget::currentChanged, this, [this] {
        // A tab computes when it is first shown; afterwards its button recomputes.
        QWidget* tab = ui_->tabs->currentWidget();
        if (running() || design_.is_null())
            return;
        if (tab == ui_->elementTab && views(QStringLiteral("element")).empty())
            computeElement();
        else if (tab == ui_->frequencyTab && views(QStringLiteral("spectrum")).empty())
            computeSpectrum();
        else if (tab == ui_->materialTab && views(QStringLiteral("material")).empty())
            showMaterial();
    });
    connect(controller_, &LumaProjectController::changed, this, [this] {
        if (isVisible() && !running())
            refresh();
    });
    connect(controller_, &LumaProjectController::projectReplaced, this, [this] { refresh(); });
    connect(task_, &BackgroundTask::finished, this, [this](bool ok, const QString& message) {
        ui_->progressBar->setVisible(false);
        const auto out = pendingOut_;
        Done done = std::move(pendingDone_);
        pendingOut_.reset();
        pendingDone_ = nullptr;
        if (!ok || !out) {
            fail(message.isEmpty() ? tr("the calculation failed") : message);
            updateEnabled();
            return;
        }
        lastResult_ = *out;
        ui_->statusLabel->setText(tr("Computed by the optical engine."));
        if (done)
            done(*out);
        updateEnabled();
    });
    refresh();
}

AdvancedWorkspace::~AdvancedWorkspace() = default;

void AdvancedWorkspace::fail(const QString& message)
{
    lastError_ = message;
    ui_->statusLabel->setText(tr("Not computed: %1").arg(message));
}

bool AdvancedWorkspace::running() const
{
    return task_->running();
}

bool AdvancedWorkspace::waitForResult(int milliseconds)
{
    return task_->wait(milliseconds) && lastError_.isEmpty();
}

std::vector<DemoViewWidget*> AdvancedWorkspace::views(const QString& tab) const
{
    std::vector<DemoViewWidget*> list;
    for (const auto& v : views_)
        if (v.first == tab)
            list.push_back(v.second);
    return list;
}

void AdvancedWorkspace::refresh()
{
    loading_ = true;
    design_ = json();
    if (controller_->hasProject() && controller_->diffractiveKind()) {
        const json got = controller_->service().call("diffractive.get");
        if (got.value("ok", false) && got.contains("result"))
            design_ = got["result"].value("design", json());
    }
    const bool has = design_.is_object();
    if (has) {
        const json source = design_.value("source", json::object());
        ui_->designLabel->setText(tr("<b>%1</b> — %2, %3 nm, %4 levels")
                                      .arg(controller_->displayName().toHtmlEscaped(),
                                           q(design_.value("goal", std::string())).toHtmlEscaped(),
                                           number(source.value("wavelength", 0.0) * 1e9),
                                           design_.value("levels", 0) > 0 ? QString::number(design_.value("levels", 0)) : tr("continuous")));
        const json target = design_.value("target", json::object());
        if (target.contains("focalLength") && target["focalLength"].is_number()) {
            const QSignalBlocker b1(ui_->focalSpin), b2(ui_->fromSpin), b3(ui_->toSpin), b4(ui_->distanceSpin);
            const double f = target["focalLength"].get<double>() * 1e3;
            ui_->focalSpin->setValue(f);
            if (design_.value("goal", std::string()) == "focus") {
                ui_->fromSpin->setValue(0.5 * f);
                ui_->toSpin->setValue(1.5 * f);
                ui_->distanceSpin->setValue(f);
            }
        }
    } else {
        ui_->designLabel->setText(tr("Open or create a diffractive surface or a hologram: the Advanced Workspace analyses its element."));
    }
    fillParameters();
    fillOptimization();
    fillMeasured();
    // The material catalogue.
    {
        const QSignalBlocker block(ui_->materialCombo);
        const QString keep = ui_->materialCombo->currentData().toString();
        ui_->materialCombo->clear();
        auto list = diffractiveAnalysisOperation("materials.dispersion", json::object(), json());
        if (list && *list)
            for (const json& m : list->value()["materials"])
                if (m.value("category", std::string()) != "gas")
                    ui_->materialCombo->addItem(q(m.value("name", std::string())), q(m.value("id", std::string())));
        QString wanted = keep;
        if (has)
            wanted = q(design_["conditions"].value("material", std::string()));
        const int index = ui_->materialCombo->findData(wanted);
        ui_->materialCombo->setCurrentIndex(std::max(0, index));
    }
    loading_ = false;
    updateEnabled();
}

void AdvancedWorkspace::updateEnabled()
{
    const bool has = design_.is_object();
    const bool busy = task_->running();
    for (QPushButton* b : {ui_->applyParametersButton, ui_->elementButton, ui_->spectrumButton, ui_->propagateButton, ui_->focalButton,
                           ui_->feasibilityButton})
        b->setEnabled(has && !busy);
    const std::string goal = has ? design_.value("goal", std::string()) : std::string();
    const bool inverse = goal == "beam-shape" || goal == "image" || goal == "hologram" || goal == "two-images";
    for (QWidget* w : {static_cast<QWidget*>(ui_->algorithmCombo), static_cast<QWidget*>(ui_->iterationsSpin),
                       static_cast<QWidget*>(ui_->cellsCombo), static_cast<QWidget*>(ui_->startCombo),
                       static_cast<QWidget*>(ui_->seedSpin), static_cast<QWidget*>(ui_->designButton)})
        w->setEnabled(inverse && !busy);
    ui_->focalButton->setToolTip(goal == "focus" ? QString()
                                                 : tr("Only a focusing element has a focal region of its own; the others are seen in a "
                                                      "lens's focal plane (Propagation)."));
}

// ---------------------------------------------------------------- parameters

void AdvancedWorkspace::fillParameters()
{
    ui_->parametersTable->setRowCount(0);
    if (!design_.is_object())
        return;
    std::vector<std::pair<std::string, json>> leaves;
    flatten(design_, "", leaves);
    ui_->parametersTable->setRowCount(static_cast<int>(leaves.size()));
    int row = 0;
    for (const auto& [path, value] : leaves) {
        ui_->parametersTable->setItem(row, 0, cell(q(path)));
        QTableWidgetItem* v = cell(shown(value), editable(path, value));
        if (!editable(path, value))
            v->setForeground(QBrush(QColor(140, 140, 140)));
        ui_->parametersTable->setItem(row, 1, v);
        ++row;
    }
}

bool AdvancedWorkspace::setParameter(const QString& path, const QString& value)
{
    for (int row = 0; row < ui_->parametersTable->rowCount(); ++row)
        if (ui_->parametersTable->item(row, 0)->text() == path) {
            if (!(ui_->parametersTable->item(row, 1)->flags() & Qt::ItemIsEditable)) {
                fail(tr("%1 is not set here").arg(path));
                return false;
            }
            ui_->parametersTable->item(row, 1)->setText(value);
            return true;
        }
    fail(tr("the design has no parameter %1").arg(path));
    return false;
}

bool AdvancedWorkspace::applyParameters()
{
    lastError_.clear();
    if (!design_.is_object()) {
        fail(tr("No diffractive design is open"));
        return false;
    }
    json changed = design_;
    for (int row = 0; row < ui_->parametersTable->rowCount(); ++row) {
        QTableWidgetItem* v = ui_->parametersTable->item(row, 1);
        if (!(v->flags() & Qt::ItemIsEditable))
            continue;
        const std::string path = ui_->parametersTable->item(row, 0)->text().toStdString();
        json* node = at(changed, path);
        if (!node)
            continue;
        const QString text = v->text().trimmed();
        bool ok = true;
        if (node->is_boolean()) {
            ok = text == QStringLiteral("true") || text == QStringLiteral("false");
            *node = text == QStringLiteral("true");
        } else if (node->is_number_integer()) {
            const long long n = text.toLongLong(&ok);
            *node = n;
        } else if (node->is_number()) {
            const double x = text.toDouble(&ok);
            ok = ok && std::isfinite(x);
            *node = x;
        } else {
            *node = text.toStdString();
        }
        if (!ok) {
            fail(tr("%1: '%2' is not a value of its kind").arg(q(path), text));
            return false;
        }
    }
    if (changed == design_) {
        ui_->statusLabel->setText(tr("Nothing changed."));
        return true;
    }
    const json r = controller_->call("diffractive.set", {{"design", changed}});
    if (r.is_null()) {
        fail(controller_->lastError());
        return false;
    }
    refresh();
    ui_->statusLabel->setText(tr("The design takes the new values."));
    return true;
}

// ---------------------------------------------------------------- the background

bool AdvancedWorkspace::start(const QString& name, Work work, Done done)
{
    if (task_->running()) {
        fail(tr("A calculation is running"));
        return false;
    }
    lastError_.clear();
    auto out = std::make_shared<json>();
    pendingOut_ = out;
    pendingDone_ = std::move(done);
    basedOn_ = controller_->changeCount();
    ui_->progressBar->setVisible(true);
    ui_->statusLabel->setText(tr("Calculating with the optical engine..."));
    const bool started = task_->start(name, [out, work](resonant::compute::ThreadPool* pool) { return work(*out, pool); });
    if (!started) {
        ui_->progressBar->setVisible(false);
        pendingOut_.reset();
        pendingDone_ = nullptr;
        fail(tr("A calculation is running"));
    }
    updateEnabled();
    return started;
}

bool AdvancedWorkspace::analysis(const std::string& operation, json arguments, Done done)
{
    if (!design_.is_object()) {
        fail(tr("No diffractive design is open"));
        return false;
    }
    const json design = design_;
    arguments["values"] = true;
    return start(q(operation),
                 [operation, arguments, design](json& out, resonant::compute::ThreadPool*) -> std::string {
                     auto r = diffractiveAnalysisOperation(operation, arguments, design);
                     if (!r)
                         return "no operation " + operation;
                     if (!*r)
                         return r->message();
                     out = r->value();
                     return {};
                 },
                 std::move(done));
}

void AdvancedWorkspace::showViews(const QString& tab, QLayout* layout, const json& views, int columns)
{
    for (auto it = views_.begin(); it != views_.end();) {
        if (it->first == tab) {
            layout->removeWidget(it->second);
            it->second->deleteLater();
            it = views_.erase(it);
        } else {
            ++it;
        }
    }
    if (!views.is_array())
        return;
    int index = 0;
    for (const json& v : views) {
        auto* w = new DemoViewWidget(this);
        w->setView(demoViewFromJson(v));
        w->setMinimumSize(260, 220);
        if (auto* grid = qobject_cast<QGridLayout*>(layout); grid && columns > 0)
            grid->addWidget(w, index / columns, index % columns);
        else
            layout->addWidget(w);
        views_.push_back({tab, w});
        ++index;
    }
}

// ---------------------------------------------------------------- the analyses

bool AdvancedWorkspace::computeElement()
{
    if (!design_.is_object()) {
        fail(tr("No diffractive design is open"));
        return false;
    }
    // The element plane through its operation, and the relief itself for the 3D view.
    const json design = design_;
    auto relief = std::make_shared<resonant::fabrication::MicroRelief>();
    auto reliefNote = std::make_shared<std::string>();
    return start(QStringLiteral("diffractive.element"),
                 [design, relief, reliefNote](json& out, resonant::compute::ThreadPool*) -> std::string {
                     auto r = diffractiveAnalysisOperation("diffractive.element", {{"values", true}}, design);
                     if (!r)
                         return "no operation diffractive.element";
                     if (!*r)
                         return r->message();
                     out = r->value();
                     auto d = diffractiveDesignFromJson(design);
                     if (d) {
                         auto made = isTwoImagesGoal(d.value().goal) ? twoImagesRelief(d.value()) : diffractiveRelief(d.value());
                         if (made)
                             *relief = made.value();
                         else
                             *reliefNote = made.message();
                     }
                     return {};
                 },
                 [this, relief, reliefNote](const json& r) {
        double used = 0.0;
        relief3d_->setDrawing(reliefDrawing(*relief, 0.0, &used), true);
        exaggeration_ = relief->height.empty() ? 0.0 : used;
        showViews(QStringLiteral("element"), ui_->elementViewsLayout, r["views"], 3);
        const json g = r.value("grid", json::object());
        QString html = tr("<p><b>%1</b> grid of %2 × %3 samples, %4 µm apart (%5 × %6 mm); wavelength %7 nm in vacuum, %8 nm in the "
                          "medium. The phase spans %9 to %10 rad; %11 % of the light arriving leaves the element.</p>")
                           .arg(r.value("layout", std::string()) == "periodic" ? tr("A tile of whole periods:") : tr("The aperture:"))
                           .arg(g.value("nx", 0))
                           .arg(g.value("ny", 0))
                           .arg(number(g.value("dx", 0.0) * 1e6))
                           .arg(number(g.value("widthX", 0.0) * 1e3))
                           .arg(number(g.value("widthY", 0.0) * 1e3))
                           .arg(number(g.value("wavelength", 0.0) * 1e9))
                           .arg(number(g.value("wavelengthInMedium", 0.0) * 1e9))
                           .arg(number(r["phaseRange"].value("minimum", 0.0), 3))
                           .arg(number(r["phaseRange"].value("maximum", 0.0), 3))
                           .arg(number(100.0 * r.value("transmittance", 0.0), 3));
        const json inspected = r.value("relief", json());
        if (inspected.is_object() && inspected.contains("summary"))
            html += QStringLiteral("<p>%1</p>").arg(q(inspected.value("summary", std::string())).toHtmlEscaped());
        else if (inspected.is_object() && inspected.contains("refused"))
            html += tr("<p>No relief: %1</p>").arg(q(inspected.value("refused", std::string())).toHtmlEscaped());
        if (!relief->height.empty())
            html += tr("<p>The relief in 3D: heights drawn %1 times their size (the depth beside the width); drag to turn it, scroll "
                       "to zoom.</p>")
                        .arg(number(used, 3));
        else if (!reliefNote->empty())
            html += tr("<p>No relief to draw in 3D: %1</p>").arg(q(*reliefNote).toHtmlEscaped());
        ui_->elementSummary->setHtml(html + statementsHtml(r["statements"]));
    });
}

bool AdvancedWorkspace::computeSpectrum()
{
    return analysis("diffractive.spectrum", {{"padding", ui_->spectrumPaddingSpin->value()}}, [this](const json& r) {
        showViews(QStringLiteral("spectrum"), ui_->spectrumViewsLayout, r["views"]);
        ui_->peaksTable->setRowCount(0);
        int row = 0;
        for (const json& p : r["peaks"]) {
            ui_->peaksTable->insertRow(row);
            ui_->peaksTable->setItem(row, 0, cell(number(p.value("alpha", 0.0), 5)));
            ui_->peaksTable->setItem(row, 1, cell(number(p.value("beta", 0.0), 5)));
            ui_->peaksTable->setItem(row, 2, cell(tr("%1°, %2°").arg(number(p.value("angleX", 0.0) * 180.0 / kPi, 4),
                                                                      number(p.value("angleY", 0.0) * 180.0 / kPi, 4))));
            ui_->peaksTable->setItem(row, 3, cell(tr("%1 %").arg(number(100.0 * p.value("share", 0.0), 4))));
            ++row;
        }
        QString html = tr("<p>Angular resolution %1 (sin θ); evanescent share %2.</p>")
                           .arg(number(r["resolution"].value("alpha", 0.0), 3), number(r.value("evanescentShare", 0.0), 3));
        ui_->spectrumSummary->setHtml(html + statementsHtml(r["statements"]) + modelHtml(r["model"]));
    });
}

bool AdvancedWorkspace::propagate()
{
    json args;
    if (ui_->lensCheck->isChecked()) {
        args = {{"lens", true}, {"focalLength", ui_->focalSpin->value() * 1e-3}};
    } else {
        args = {{"distance", ui_->distanceSpin->value() * 1e-3},
                {"method", ui_->methodCombo->currentData().toString().toStdString()},
                {"padding", ui_->paddingSpin->value()},
                {"maxSamples", ui_->maxSamplesCombo->currentData().toLongLong()}};
    }
    args["acceptUnreliable"] = ui_->unreliableCheck->isChecked();
    args["view"] = ui_->wholeCheck->isChecked() ? "whole" : "light";
    return analysis("diffractive.propagate", args, [this](const json& r) {
        showViews(QStringLiteral("propagation"), ui_->propagationViewsLayout, r["views"]);
        const json d = r.value("diagnostics", json::object());
        ui_->checksTable->setRowCount(0);
        int row = 0;
        for (const json& c : d.value("checks", json::array())) {
            ui_->checksTable->insertRow(row);
            ui_->checksTable->setItem(row, 0, cell(q(c.value("id", std::string()))));
            QTableWidgetItem* result = cell(c.value("passed", false) ? tr("passed") : tr("failed"));
            if (!c.value("passed", false))
                result->setForeground(QBrush(QColor(220, 90, 70)));
            ui_->checksTable->setItem(row, 1, result);
            ui_->checksTable->setItem(row, 2, cell(q(c.value("detail", std::string()))));
            ++row;
        }
        QString html = tr("<p><b>%1</b>%2. Fresnel number %3; computed on %4 × %5 samples (%6 MB) in %7 s; %8 of the power arrived, "
                          "%9 outside the window.</p>")
                           .arg(q(r.value("methodName", std::string())).toHtmlEscaped(),
                                d.value("reliable", true) ? QString() : tr(" — <b>unreliable</b>: a check failed"),
                                number(d.value("fresnelNumber", 0.0), 3))
                           .arg(d["grid"].value("nx", 0))
                           .arg(d["grid"].value("ny", 0))
                           .arg(number(d.value("memoryBytes", 0.0) / 1048576.0, 3))
                           .arg(number(r.value("seconds", 0.0), 3))
                           .arg(number(d.value("outputPower", 0.0) / std::max(d.value("inputPower", 0.0), 1e-300), 4))
                           .arg(number(d.value("outsideWindowPower", 0.0) / std::max(d.value("inputPower", 0.0), 1e-300), 3));
        if (!r.value("choice", std::string()).empty())
            html += QStringLiteral("<p>%1</p>").arg(q(r.value("choice", std::string())).toHtmlEscaped());
        const json rec = r.value("recommendation", json());
        if (rec.is_object())
            html += tr("<p>The engine recommends <b>%1</b>: %2</p>")
                        .arg(q(rec.value("name", std::string())).toHtmlEscaped(), q(rec.value("reason", std::string())).toHtmlEscaped());
        ui_->propagationSummary->setHtml(html + modelHtml(r["model"]));
    });
}

bool AdvancedWorkspace::computeFocalRegion()
{
    if (ui_->toSpin->value() <= ui_->fromSpin->value()) {
        fail(tr("The last distance must lie beyond the first"));
        return false;
    }
    const json args = {{"from", ui_->fromSpin->value() * 1e-3}, {"to", ui_->toSpin->value() * 1e-3}, {"count", ui_->countSpin->value()}};
    return analysis("diffractive.focalRegion", args, [this](const json& r) {
        showViews(QStringLiteral("focal"), ui_->focalViewsLayout, r["views"]);
        const json a = r.value("axis", json::object());
        QString html = tr("<p>The brightest point on the axis lies at <b>%1 mm</b>").arg(number(a.value("peakDistance", 0.0) * 1e3, 5));
        if (a.contains("designFocalLength"))
            html += tr(" (designed: %1 mm)").arg(number(a.value("designFocalLength", 0.0) * 1e3, 5));
        html += tr(". %1 planes from %2 to %3 mm.</p>")
                    .arg(r.value("count", 0))
                    .arg(number(r.value("from", 0.0) * 1e3))
                    .arg(number(r.value("to", 0.0) * 1e3));
        ui_->focalSummary->setHtml(html + modelHtml(r["model"]) + statementsHtml(r["statements"]));
    });
}

bool AdvancedWorkspace::showMaterial(const QString& material)
{
    if (!material.isEmpty()) {
        const int index = ui_->materialCombo->findData(material);
        if (index < 0) {
            fail(tr("no material %1 in the catalogue").arg(material));
            return false;
        }
        const QSignalBlocker block(ui_->materialCombo);
        ui_->materialCombo->setCurrentIndex(index);
    }
    if (ui_->rangeToSpin->value() <= ui_->rangeFromSpin->value()) {
        fail(tr("The longest wavelength must exceed the shortest"));
        return false;
    }
    // The catalogue's data: quick, computed here through the same operation.
    json args = {{"material", ui_->materialCombo->currentData().toString().toStdString()},
                 {"from", ui_->rangeFromSpin->value() * 1e-9},
                 {"to", ui_->rangeToSpin->value() * 1e-9},
                 {"values", true}};
    auto r = diffractiveAnalysisOperation("materials.dispersion", args, design_.is_object() ? design_ : json());
    if (!r || !*r) {
        fail(r ? q(r->message()) : tr("no material operation"));
        return false;
    }
    lastError_.clear();
    const json out = r->value();
    lastResult_ = out;
    showViews(QStringLiteral("material"), ui_->materialViewsLayout, out["views"]);
    const json m = out.value("material", json::object());
    const json a = out.value("at", json::object());
    QString html = tr("<p><b>%1</b> (%2): n = %3, k = %4 at %5 nm.</p>")
                       .arg(q(m.value("name", std::string())).toHtmlEscaped(), q(m.value("category", std::string())).toHtmlEscaped(),
                            number(a.value("n", 0.0), 6), number(a.value("k", 0.0), 4), number(a.value("wavelength", 0.0) * 1e9, 4));
    ui_->materialSummary->setHtml(html + statementsHtml(out["statements"]));
    ui_->statusLabel->setText(tr("From the optical engine's reference catalogue."));
    return true;
}

bool AdvancedWorkspace::checkFeasibility()
{
    if (!design_.is_object()) {
        fail(tr("No diffractive design is open"));
        return false;
    }
    FabricationContext ctx;
    const LumaForgeService& s = controller_->service();
    ctx.hasProject = s.hasProject();
    ctx.userDirectory = s.fabricationLibraryDirectory();
    if (ctx.hasProject) {
        ctx.section = s.project().fabricationEngineering;
        ctx.calibrations = s.project().calibrations;
        ctx.projectDesign = design_;
    }
    return start(QStringLiteral("fabrication.feasibility"),
                 [ctx](json& out, resonant::compute::ThreadPool*) -> std::string {
                     FabricationUpdate update;
                     auto r = fabricationOperation("fabrication.feasibility", json::object(), ctx, update);
                     if (!r)
                         return "no feasibility operation";
                     if (!*r) {
                         if (r->message().find("none is selected") != std::string::npos)
                             return "no fabrication process is chosen yet: choose one in the designer's step 6 or in Fabrication "
                                    "Engineering";
                         return r->message();
                     }
                     out = r->value();
                     return {};
                 },
                 [this](const json& r) {
                     const json a = r.value("assessment", json::object());
                     ui_->limitsTable->setRowCount(0);
                     int row = 0;
                     for (const json& c : a.value("checks", json::array())) {
                         ui_->limitsTable->insertRow(row);
                         ui_->limitsTable->setItem(row, 0, cell(q(c.value("label", std::string()))));
                         const std::string result = c.value("result", std::string());
                         QTableWidgetItem* item = cell(q(result));
                         if (result == "fail")
                             item->setForeground(QBrush(QColor(220, 90, 70)));
                         else if (result != "pass")
                             item->setForeground(QBrush(QColor(220, 170, 60)));
                         ui_->limitsTable->setItem(row, 1, item);
                         ui_->limitsTable->setItem(row, 2, cell(q(c.value("explanation", std::string()))));
                         ++row;
                     }
                     const json fig = r.value("figure", json::object());
                     QString html = tr("<p><b>%1</b>: %2</p><p>%3: %4 as designed, %5 as made.</p>")
                                        .arg(q(a.value("processName", std::string())).toHtmlEscaped(),
                                             q(a.value("summary", std::string())).toHtmlEscaped(),
                                             q(fig.value("name", std::string())).toHtmlEscaped(), number(fig.value("ideal", 0.0), 4),
                                             number(fig.value("asMade", 0.0), 4));
                     ui_->fabricationSummary->setHtml(html + statementsHtml(a["reasons"]));
                 });
}

// ---------------------------------------------------------------- optimization

void AdvancedWorkspace::fillOptimization()
{
    const std::string goal = design_.is_object() ? design_.value("goal", std::string()) : std::string();
    const bool inverse = goal == "beam-shape" || goal == "image" || goal == "hologram" || goal == "two-images";
    ui_->optimizationHint->setText(inverse ? tr("The element's phase is found by inverse design. Each design is validated by an independent "
                                                "forward propagation; the convergence is the algorithm's own error.")
                                           : tr("This structure is calculated directly from its goal: it has nothing to optimize. A beam "
                                                "shaper, a picture, a hologram and two pictures are inverse-designed."));
    if (!design_.is_object())
        return;
    const json target = design_.value("target", json::object());
    const QSignalBlocker b1(ui_->algorithmCombo), b2(ui_->cellsCombo), b3(ui_->startCombo), b4(ui_->seedSpin), b5(ui_->iterationsSpin);
    ui_->algorithmCombo->setCurrentIndex(std::max(0, ui_->algorithmCombo->findData(q(target.value("algorithm", std::string("auto"))))));
    ui_->cellsCombo->setCurrentIndex(std::max(0, ui_->cellsCombo->findData(target.value("samples", 128))));
    const json h = target.value("hologram", json::object());
    ui_->startCombo->setCurrentIndex(std::max(0, ui_->startCombo->findData(q(h.value("initial", std::string("quadratic"))))));
    ui_->seedSpin->setValue(h.value("seed", 1));
    ui_->iterationsSpin->setValue(target.value("iterations", 0));
}

bool AdvancedWorkspace::designAgain()
{
    if (!design_.is_object()) {
        fail(tr("No diffractive design is open"));
        return false;
    }
    json changed = design_;
    changed["target"]["algorithm"] = ui_->algorithmCombo->currentData().toString().toStdString();
    changed["target"]["samples"] = ui_->cellsCombo->currentData().toInt();
    changed["target"]["iterations"] = ui_->iterationsSpin->value();
    changed["target"]["hologram"]["initial"] = ui_->startCombo->currentData().toString().toStdString();
    changed["target"]["hologram"]["seed"] = ui_->seedSpin->value();
    auto d = diffractiveDesignFromJson(changed);
    if (!d) {
        fail(q(d.message()));
        return false;
    }
    const DiffractiveDesign design = d.value();
    auto designed = std::make_shared<json>();
    return start(QStringLiteral("diffractive.design"),
                 [design, designed](json& out, resonant::compute::ThreadPool* pool) -> std::string {
                     auto sim = simulateDiffractive(design, false, pool);
                     if (!sim)
                         return sim.message();
                     if (!sim.value().designed)
                         return "the design produced no element";
                     *designed = sim.value().designed->toJson();
                     out = sim.value().toJson(true);
                     return {};
                 },
                 [this, designed](const json& r) {
                     if (controller_->changeCount() != basedOn_) {
                         fail(tr("the project changed while designing: nothing was applied"));
                         return;
                     }
                     if (controller_->call("diffractive.set", {{"design", *designed}}).is_null()) {
                         fail(controller_->lastError());
                         return;
                     }
                     refresh();
                     // The convergence, then the light asked for and the light the validation computed
                     // (the last two pictures of light the simulation returns).
                     json views = json::array(), named = json::array(), light = json::array();
                     for (const json& v : r["views"]) {
                         const std::string id = v.value("id", std::string());
                         if (id == "convergence")
                             views.push_back(v);
                         else if (id == "target" || id == "output")
                             named.push_back(v);
                         else if (v.value("kind", std::string()) == "intensity")
                             light.push_back(v);
                     }
                     if (named.empty())
                         for (std::size_t k = light.size() > 2 ? light.size() - 2 : 0; k < light.size(); ++k)
                             named.push_back(light[k]);
                     for (const json& v : named)
                         views.push_back(v);
                     showViews(QStringLiteral("optimization"), ui_->optimizationViewsLayout, views);
                     QString html = QStringLiteral("<p><b>%1</b></p>").arg(q(r.value("summary", std::string())).toHtmlEscaped());
                     for (const json& s : r.value("results", json::array()))
                         html += QStringLiteral("<p>%1</p>").arg(q(s.get<std::string>()).toHtmlEscaped());
                     ui_->optimizationSummary->setHtml(html + statementsHtml(r["limitations"]));
                     ui_->statusLabel->setText(tr("Designed again and validated; the design takes the new element."));
                 });
}

// ---------------------------------------------------------------- measurements

void AdvancedWorkspace::fillMeasured()
{
    ui_->measuredTable->setRowCount(0);
    if (!controller_->hasProject()) {
        ui_->measurementsStatus->setText(tr("No project is open."));
        return;
    }
    const json listed = controller_->service().call("experiment.list", {{"kind", "design"}});
    const json experiments = listed.value("ok", false) ? listed["result"].value("experiments", json::array()) : json::array();
    int row = 0;
    for (const json& e : experiments) {
        const json got = controller_->service().call("experiment.get", {{"id", e.value("id", std::string())}});
        if (!got.value("ok", false))
            continue;
        const json x = got["result"];  // the experiment itself (experiment.get)
        const json predicted = x.value("prediction", json::object()).value("simulation", json::object()).value("figure", json::object());
        const json measured = x.value("measured", json::object());
        for (auto it = measured.begin(); it != measured.end(); ++it) {
            ui_->measuredTable->insertRow(row);
            ui_->measuredTable->setItem(row, 0, cell(q(x.value("name", std::string()))));
            ui_->measuredTable->setItem(row, 1, cell(q(it.key())));
            const json m = it.value();
            // A length in µm; any other figure in its own unit.
            const bool length = m.is_object() && m.value("unit", std::string()) == "m";
            QString value = !m.is_object() ? shown(m)
                            : length       ? tr("%1 µm").arg(number(m.value("value", 0.0) * 1e6, 5))
                                           : tr("%1 %2").arg(number(m.value("value", 0.0), 5), q(m.value("unit", std::string()))).trimmed();
            if (m.is_object() && m.contains("standard"))
                value += tr(" ± %1").arg(number(m.value("standard", 0.0) * (length ? 1e6 : 1.0), 3));
            ui_->measuredTable->setItem(row, 2, cell(value));
            QString p;
            if (predicted.is_object() && predicted.value("name", std::string()) == it.key())
                p = number(predicted.value("value", 0.0), 5);
            ui_->measuredTable->setItem(row, 3, cell(p.isEmpty() ? tr("—") : p));
            ui_->measuredTable->setItem(row, 4, cell(m.is_object() ? q(m.value("analysis", std::string())) : QString()));
            ++row;
        }
    }
    ui_->measurementsStatus->setText(experiments.empty() ? tr("No experiment of this project yet: the Laboratory creates them from the design.")
                                                         : tr("%1 experiment(s), %2 measured figure(s).").arg(experiments.size()).arg(row));
}

}  // namespace lumaforge
