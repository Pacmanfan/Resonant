#include "ExperimentWorkspace.h"

#include "ui_ExperimentWorkspace.h"

#include "ChoiceCatalog.h"
#include "LumaDesign.h"
#include "LumaMark.h"
#include "LumaProjectController.h"
#include "LumaStudies.h"
#include "LumaTheme.h"
#include "PropagationModels.h"

#include <QHeaderView>
#include <QListWidgetItem>
#include <QPixmap>
#include <QSignalBlocker>
#include <QTableWidgetItem>

#include <algorithm>
#include <cmath>

namespace lumaforge {

using nlohmann::json;
namespace optics = resonant::optics;

namespace {

QString text(const std::string& s) { return QString::fromStdString(s); }

// A raster (row 0 at the bottom) as a grey picture, scaled to `total` and shown against `white`.
QImage greyImage(const optics::Raster& r, double total, double white)
{
    if (r.nx <= 0 || r.ny <= 0 || r.v.size() != std::size_t(r.nx) * std::size_t(r.ny))
        return {};
    double sum = 0;
    for (double v : r.v)
        sum += v;
    const double scale = sum > 0 && total > 0 ? total / sum : 1.0;
    QImage out(r.nx, r.ny, QImage::Format_RGB32);
    for (int j = 0; j < r.ny; ++j) {
        auto* row = reinterpret_cast<QRgb*>(out.scanLine(r.ny - 1 - j));
        for (int i = 0; i < r.nx; ++i) {
            const double t = white > 0 ? std::clamp(r.v[std::size_t(j) * r.nx + i] * scale / white, 0.0, 1.0) : 0.0;
            const int g = int(std::lround(255.0 * std::pow(t, 1.0 / 2.2)));
            row[i] = qRgb(g, g, g);
        }
    }
    return out;
}

// Linear light in colour (row 0 at the bottom), its brightest channel shown as white.
QImage colourImage(const optics::ColorImage& c)
{
    if (c.width <= 0 || c.height <= 0)
        return {};
    float peak = 0;
    for (float v : c.rgb)
        peak = std::max(peak, v);
    QImage out(c.width, c.height, QImage::Format_RGB32);
    for (int j = 0; j < c.height; ++j) {
        auto* row = reinterpret_cast<QRgb*>(out.scanLine(c.height - 1 - j));
        for (int i = 0; i < c.width; ++i) {
            int rgb[3];
            for (int k = 0; k < 3; ++k) {
                const double t = peak > 0 ? std::clamp(c.channel(i, j, k) / peak, 0.0, 1.0) : 0.0;
                rgb[k] = int(std::lround(255.0 * std::pow(t, 1.0 / 2.2)));
            }
            row[i] = qRgb(rgb[0], rgb[1], rgb[2]);
        }
    }
    return out;
}

void fillTable(QTableWidget* table, const QStringList& headers, const std::vector<QStringList>& rows)
{
    table->clear();
    table->setColumnCount(int(headers.size()));
    table->setHorizontalHeaderLabels(headers);
    table->setRowCount(int(rows.size()));
    for (int r = 0; r < int(rows.size()); ++r)
        for (int c = 0; c < int(rows[std::size_t(r)].size()); ++c)
            table->setItem(r, c, new QTableWidgetItem(rows[std::size_t(r)][c]));
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setStretchLastSection(true);
    table->verticalHeader()->setVisible(false);
}

QString percent(double v) { return QString::number(100.0 * v, 'f', 0) + QStringLiteral(" %"); }
QString millimetres(double m) { return QString::number(1000.0 * m, 'f', 1) + QStringLiteral(" mm"); }

}  // namespace

ExperimentWorkspace::ExperimentWorkspace(LumaProjectController* controller, QWidget* parent)
    : QWidget(parent, Qt::Window), ui_(std::make_unique<Ui::ExperimentWorkspace>()), controller_(controller)
{
    ui_->setupUi(this);
    setWindowIcon(LumaMark::icon());
    setLumaRole(ui_->introLabel, "explain");
    for (QLabel* l : {ui_->parameterDetailLabel, ui_->designLabel, ui_->statusLabel, ui_->robustnessIntroLabel, ui_->colourIntroLabel,
                      ui_->historyIntroLabel, ui_->combinedCaption, ui_->whiteCaption})
        setLumaRole(l, "caption");
    for (QLabel* l : {ui_->robustnessSummaryLabel, ui_->colourSummaryLabel, ui_->diffractionLabel, ui_->modelsLabel})
        setLumaRole(l, "explain");
    for (QPushButton* b : {ui_->runSweepButton, ui_->runRobustnessButton, ui_->runColourButton})
        setLumaRole(b, "primary");
    ui_->qualityCombo->addItem(QStringLiteral("Preview (fast)"), QStringLiteral("preview"));
    ui_->qualityCombo->addItem(QStringLiteral("Design (10x the rays)"), QStringLiteral("design"));
    for (const Choice& c : materialChoices()) {
        if (c.group != "transparent")
            continue;
        auto* item = new QListWidgetItem(text(c.label), ui_->materialList);
        item->setData(Qt::UserRole, text(c.id));
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(c.id == "pmma" || c.id == "polycarbonate" || c.id == "n-bk7" ? Qt::Checked : Qt::Unchecked);
        item->setToolTip(text(c.detail));
    }
    ui_->progressBar->setValue(0);
    ui_->cancelButton->setEnabled(false);

    connect(ui_->parameterCombo, &QComboBox::currentIndexChanged, this, [this] { refreshParameter(); });
    connect(ui_->runSweepButton, &QPushButton::clicked, this, [this] { runStudy(QStringLiteral("sweep")); });
    connect(ui_->runRobustnessButton, &QPushButton::clicked, this, [this] { runStudy(QStringLiteral("robustness")); });
    connect(ui_->runColourButton, &QPushButton::clicked, this, [this] { runStudy(QStringLiteral("colour")); });
    connect(ui_->cancelButton, &QPushButton::clicked, controller_, &LumaProjectController::cancelStudy);
    connect(ui_->tabs, &QTabWidget::currentChanged, this, [this] { refresh(); });
    connect(ui_->keepButton, &QPushButton::clicked, this, [this] {
        const json entry = controller_->recordStudy(currentKind());
        ui_->statusLabel->setText(entry.is_null() ? controller_->lastError() : QStringLiteral("Kept in the project (save it to keep it on disk)."));
        showHistory();
    });
    connect(controller_, &LumaProjectController::studyStarted, this, [this](const QString& kind) {
        ui_->progressBar->setValue(0);
        ui_->statusLabel->setText(QStringLiteral("Starting the %1 study...").arg(kind));
        refresh();
    });
    connect(controller_, &LumaProjectController::studyProgress, this, [this](double f, const QString& stage) {
        ui_->progressBar->setValue(int(std::lround(1000.0 * f)));
        if (!stage.isEmpty())
            ui_->statusLabel->setText(stage);
    });
    connect(controller_, &LumaProjectController::studyFinished, this, [this](const QString& kind, bool ok, const QString& message) {
        ui_->progressBar->setValue(ok ? 1000 : 0);
        ui_->statusLabel->setText(ok ? QStringLiteral("Done.") : message);
        if (ok) {
            if (kind == QStringLiteral("sweep"))
                showSweep();
            else if (kind == QStringLiteral("robustness"))
                showRobustness();
            else
                showColour();
        }
        refresh();
    });
    connect(controller_, &LumaProjectController::changed, this, [this] { refresh(); });
    connect(controller_, &LumaProjectController::projectReplaced, this, [this] {
        shownProject_.clear();
        ui_->sweepTable->clear();
        ui_->sweepTable->setRowCount(0);
        ui_->sweepPictures->clear();
        ui_->robustnessTable->clear();
        ui_->robustnessTable->setRowCount(0);
        ui_->robustnessSummaryLabel->clear();
        ui_->colourTable->clear();
        ui_->colourTable->setRowCount(0);
        ui_->colourSummaryLabel->clear();
        ui_->combinedImage->clear();
        ui_->whiteImage->clear();
        refresh();
    });
    refresh();
}

ExperimentWorkspace::~ExperimentWorkspace() = default;

QString ExperimentWorkspace::currentKind() const
{
    const QWidget* tab = ui_->tabs->currentWidget();
    if (tab == ui_->robustnessTab)
        return QStringLiteral("robustness");
    if (tab == ui_->colourTab)
        return QStringLiteral("colour");
    if (tab == ui_->sweepTab)
        return QStringLiteral("sweep");
    return {};
}

void ExperimentWorkspace::refresh()
{
    const bool open = controller_->hasProject();
    const json* design = open ? latestDesign(controller_->project()) : nullptr;
    const bool running = controller_->studyRunning();
    if (!open)
        ui_->designLabel->setText(QStringLiteral("Open a design first."));
    else if (!design)
        ui_->designLabel->setText(QStringLiteral("Calculate a design first (step 5): the experiments study the designed optic."));
    else if (!designCurrent(controller_->project(), *design))
        ui_->designLabel->setText(QStringLiteral("The settings changed after the newest design: sweeps and robustness trace the designed optic as "
                                                 "it is; the colour analysis needs the design calculated again."));
    else
        ui_->designLabel->setText(QStringLiteral("Studying the newest design."));
    for (QPushButton* b : {ui_->runSweepButton, ui_->runRobustnessButton, ui_->runColourButton})
        b->setEnabled(design && !running);
    ui_->cancelButton->setEnabled(running);
    const QString kind = currentKind();
    ui_->keepButton->setEnabled(!running && ((kind == QStringLiteral("sweep") && controller_->sweepResult()) ||
                                             (kind == QStringLiteral("robustness") && controller_->robustnessResult()) ||
                                             (kind == QStringLiteral("colour") && controller_->colourResult())));
    if (open && shownProject_ != controller_->project().info.id) {
        shownProject_ = controller_->project().info.id;
        const QSignalBlocker block(ui_->parameterCombo);
        ui_->parameterCombo->clear();
        for (const SweepParameter& p : sweepParameters(controller_->project()))
            ui_->parameterCombo->addItem(text(p.label), text(p.id));
        refreshParameter();
    }
    showModels();
    showHistory();
}

void ExperimentWorkspace::refreshParameter()
{
    if (!controller_->hasProject())
        return;
    const std::string id = ui_->parameterCombo->currentData().toString().toStdString();
    for (const SweepParameter& p : sweepParameters(controller_->project())) {
        if (p.id != id)
            continue;
        ui_->parameterDetailLabel->setText(text(p.description));
        for (QWidget* w : std::initializer_list<QWidget*>{ui_->fromLabel, ui_->fromSpin, ui_->toLabel, ui_->toSpin, ui_->stepsLabel, ui_->stepsSpin})
            w->setVisible(!p.categorical);
        ui_->materialsLabel->setVisible(p.categorical);
        ui_->materialList->setVisible(p.categorical);
        if (!p.categorical) {
            const QString suffix = p.unit.empty() ? QString() : QStringLiteral(" ") + text(p.unit);
            const int decimals = p.unit == "m" ? 3 : (p.unit == "°" ? 1 : 0);
            for (QDoubleSpinBox* spin : {ui_->fromSpin, ui_->toSpin}) {
                const QSignalBlocker block(spin);
                spin->setSuffix(suffix);
                spin->setDecimals(decimals);
                spin->setRange(p.unit == "m" ? 0.01 : (p.unit == "°" ? -60.0 : 400.0), p.unit == "m" ? 100.0 : (p.unit == "°" ? 60.0 : 700.0));
                spin->setSingleStep(p.unit == "m" ? 0.05 : (p.unit == "°" ? 1.0 : 10.0));
            }
            ui_->fromSpin->setValue(p.from / p.scale);
            ui_->toSpin->setValue(p.to / p.scale);
        }
        return;
    }
}

bool ExperimentWorkspace::runStudy(const QString& kind)
{
    json args = {{"quality", ui_->qualityCombo->currentData().toString().toStdString()}};
    if (kind == QStringLiteral("sweep")) {
        const std::string id = ui_->parameterCombo->currentData().toString().toStdString();
        args["parameter"] = id;
        double scale = 1.0;
        bool categorical = false;
        for (const SweepParameter& p : sweepParameters(controller_->project()))
            if (p.id == id) {
                scale = p.scale;
                categorical = p.categorical;
            }
        if (categorical) {
            json materials = json::array();
            for (int k = 0; k < ui_->materialList->count(); ++k)
                if (ui_->materialList->item(k)->checkState() == Qt::Checked)
                    materials.push_back(ui_->materialList->item(k)->data(Qt::UserRole).toString().toStdString());
            if (materials.empty()) {
                ui_->statusLabel->setText(QStringLiteral("Tick at least one material to compare."));
                return false;
            }
            args["materials"] = materials;
        } else {
            args["values"] = sweepValues(ui_->fromSpin->value() * scale, ui_->toSpin->value() * scale, ui_->stepsSpin->value());
        }
    }
    return controller_->startStudy(kind, args);
}

void ExperimentWorkspace::showSweep()
{
    const SweepResult* r = controller_->sweepResult();
    if (!r)
        return;
    std::vector<QStringList> rows;
    for (const SweepPoint& p : r->points)
        rows.push_back({text(p.label), QString::number(p.ncc, 'f', 3), QString::number(p.ssim, 'f', 3), percent(p.efficiency), millimetres(p.shift)});
    fillTable(ui_->sweepTable, {text(r->parameter.label), QStringLiteral("Similarity"), QStringLiteral("Structure"), QStringLiteral("Light in the image"),
                                QStringLiteral("Picture moved")},
              rows);
    ui_->sweepPictures->clear();
    double total = 0, white = 0;
    for (double v : r->target.v) {
        total += v;
        white = std::max(white, v);
    }
    const auto addPicture = [this](const QImage& image, const QString& label) {
        auto* item = new QListWidgetItem(QIcon(QPixmap::fromImage(image.scaled(120, 120, Qt::KeepAspectRatio, Qt::SmoothTransformation))), label,
                                         ui_->sweepPictures);
        item->setToolTip(label);
    };
    addPicture(greyImage(r->target, total, white), QStringLiteral("Target"));
    for (const SweepPoint& p : r->points)
        addPicture(greyImage(p.picture, total, white), text(p.label) + QStringLiteral("\n") + QString::number(p.ncc, 'f', 2));
}

void ExperimentWorkspace::showRobustness()
{
    const RobustnessResult* r = controller_->robustnessResult();
    if (!r)
        return;
    ui_->robustnessSummaryLabel->setText(text(r->summary) + QStringLiteral(" Unchanged: similarity %1, %2 of the light in the image.")
                                                                .arg(r->nominalNcc, 0, 'f', 2)
                                                                .arg(percent(r->nominalEfficiency)));
    std::vector<QStringList> rows;
    for (const RobustnessCase& c : r->cases)
        rows.push_back({text(c.label), QString::number(c.ncc, 'f', 3), QString::number(-c.drop, 'f', 3), millimetres(c.shift), text(c.rating)});
    fillTable(ui_->robustnessTable, {QStringLiteral("Change"), QStringLiteral("Similarity"), QStringLiteral("Change of similarity"),
                                     QStringLiteral("Picture moved"), QStringLiteral("Rating")},
              rows);
}

void ExperimentWorkspace::showColour()
{
    const ColourStudy* c = controller_->colourResult();
    if (!c)
        return;
    const auto& ch = c->chromatic;
    QString summary = QStringLiteral("The colours' pictures differ in size by %1 and their centres by %2")
                          .arg(millimetres(ch.lateralColour), millimetres(ch.centroidSpread));
    if (ch.abbe > 0)
        summary += QStringLiteral("; the material's Abbe number is %1 (the higher, the less it separates colours)").arg(ch.abbe, 0, 'f', 1);
    summary += QStringLiteral(". Under white light the similarity is %1.").arg(ch.whiteToTarget.ncc, 0, 'f', 2);
    for (const std::string& n : c->notes)
        summary += QStringLiteral(" ") + text(n);
    ui_->colourSummaryLabel->setText(summary);
    std::vector<QStringList> rows;
    for (const optics::ChromaticChannel& k : ch.channels) {
        const double nm = k.wavelength * 1e9;
        const QString name = nm > 600 ? QStringLiteral("red") : nm > 500 ? QStringLiteral("green") : QStringLiteral("blue");
        rows.push_back({QStringLiteral("%1 nm (%2)").arg(nm, 0, 'f', 0).arg(name), k.index > 0 ? QString::number(k.index, 'f', 4) : QStringLiteral("mirror"),
                        QString::number(k.toTarget.ncc, 'f', 3), percent(k.efficiency), QString::number(k.scale, 'f', 4)});
    }
    fillTable(ui_->colourTable, {QStringLiteral("Colour"), QStringLiteral("Refractive index"), QStringLiteral("Similarity"),
                                 QStringLiteral("Light in the image"), QStringLiteral("Size against the reference")},
              rows);
    const QImage combined = colourImage(ch.combined), white = colourImage(ch.whiteLight);
    ui_->combinedImage->setPixmap(QPixmap::fromImage(combined.scaled(240, 240, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    ui_->whiteImage->setPixmap(white.isNull() ? QPixmap() : QPixmap::fromImage(white.scaled(240, 240, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
}

void ExperimentWorkspace::showModels()
{
    if (controller_->hasProject())
        ui_->diffractionLabel->setText(text(diffractionEstimate(controller_->project()).summary));
    QString list = QStringLiteral("<b>How the light is calculated</b><ul>");
    for (const PropagationModel& m : propagationModels())
        list += QStringLiteral("<li><b>%1</b>%2: %3%4</li>")
                    .arg(text(m.name).toHtmlEscaped(), m.available ? QStringLiteral(" (used)") : QStringLiteral(" (not available)"),
                         text(m.description).toHtmlEscaped(),
                         m.available ? QString() : QStringLiteral(" <i>") + text(m.unavailableReason).toHtmlEscaped() + QStringLiteral("</i>"));
    ui_->modelsLabel->setText(list + QStringLiteral("</ul>"));
}

void ExperimentWorkspace::showHistory()
{
    ui_->historyList->clear();
    if (!controller_->hasProject())
        return;
    for (const json& h : controller_->project().history) {
        if (!h.is_object() || h.value("kind", std::string()) != "study")
            continue;
        const std::string study = h.value("study", std::string());
        QString line;
        if (study == "sweep")
            line = QStringLiteral("Sweep of %1: %2 points").arg(text(h.value("parameter", json::object()).value("label", std::string())))
                       .arg(h.value("points", json::array()).size());
        else if (study == "robustness")
            line = QStringLiteral("Robustness: %1").arg(text(h.value("summary", std::string())));
        else
            line = QStringLiteral("Colour: lateral colour %1").arg(millimetres(h.value("lateralColour", 0.0)));
        new QListWidgetItem(text(h.value("createdUtc", std::string())).left(16).replace(QLatin1Char('T'), QLatin1Char(' ')) + QStringLiteral("  ") + line,
                            ui_->historyList);
    }
}

}  // namespace lumaforge
