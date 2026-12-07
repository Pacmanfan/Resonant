#include "DemoStudioWindow.h"
#include "ui_DemoStudioWindow.h"

#include "CollapsibleSection.h"
#include "DemoViewWidget.h"
#include "LumaTheme.h"

#include "compute/ThreadPool.h"
#include "optics/OpticalMaterialData.h"
#include "simulation/Job.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QThread>

#include <algorithm>
#include <map>
#include <cmath>
#include <thread>

namespace lumaforge {

using nlohmann::json;

// One run of a demonstration on the job manager's thread.
class DemoJob : public resonant::Job {
public:
    DemoJob(DemoInfo demo, json parameters, resonant::compute::ThreadPool* pool)
        : demo_(std::move(demo)), parameters_(std::move(parameters)), pool_(pool)
    {
    }
    std::string name() const override { return "LumaForge demonstration " + demo_.letter; }
    resonant::JobEnd run(resonant::JobContext& context) override
    {
        context.reportProgress(0.05, "computing the light");
        auto result = runDemo(demo_, parameters_, pool_);
        if (!result)
            return resonant::JobEnd::failed(result.message());
        run_ = std::make_unique<DemoRun>(result.take());
        context.reportProgress(1.0);
        return resonant::JobEnd::completed();
    }
    std::unique_ptr<DemoRun> takeRun() { return std::move(run_); }

private:
    DemoInfo demo_;
    json parameters_;
    resonant::compute::ThreadPool* pool_;
    std::unique_ptr<DemoRun> run_;
};

namespace {

// "sinusoidal-phase" -> "Sinusoidal phase"; a material's id -> its name in the engine's catalogue.
QString choiceText(const std::string& id)
{
    if (const auto* m = resonant::optics::findReferenceOpticalMaterial(id))
        return QString::fromStdString(m->name);
    static const std::map<std::string, const char*> names = {
        {"gerchberg-saxton", QT_TRANSLATE_NOOP("DemoStudioWindow", "Gerchberg-Saxton")},
        {"adjoint-gradient", QT_TRANSLATE_NOOP("DemoStudioWindow", "Adjoint gradient")},
        {"auto", QT_TRANSLATE_NOOP("DemoStudioWindow", "Both in turn")},
        {"fresnel", QT_TRANSLATE_NOOP("DemoStudioWindow", "Free space, at the distance (Fresnel)")},
        {"lens", QT_TRANSLATE_NOOP("DemoStudioWindow", "A lens's focal plane (Fourier)")},
        {"quadratic", QT_TRANSLATE_NOOP("DemoStudioWindow", "Smooth (quadratic)")},
        {"random", QT_TRANSLATE_NOOP("DemoStudioWindow", "Random (diffuse)")},
        {"file", QT_TRANSLATE_NOOP("DemoStudioWindow", "My own picture (a file)")},
        {"image", QT_TRANSLATE_NOOP("DemoStudioWindow", "A black-and-white image (a file)")},
        {"moon", QT_TRANSLATE_NOOP("DemoStudioWindow", "Full moon")},
        {"logo", QT_TRANSLATE_NOOP("DemoStudioWindow", "Lens logo")},
    };
    if (const auto found = names.find(id); found != names.end())
        return QCoreApplication::translate("DemoStudioWindow", found->second);
    QString text = QString::fromStdString(id);
    text.replace(QLatin1Char('-'), QLatin1Char(' '));
    if (!text.isEmpty())
        text[0] = text[0].toUpper();
    return text;
}

QString formatValue(double v)
{
    if (v != 0.0 && (std::abs(v) < 1e-3 || std::abs(v) >= 1e5))
        return QString::number(v, 'e', 3);
    return QString::number(v, 'g', 5);
}

QString escaped(const std::string& text)
{
    return QString::fromStdString(text).toHtmlEscaped();
}

QTableWidgetItem* item(const QString& text)
{
    auto* it = new QTableWidgetItem(text);
    it->setToolTip(text);
    return it;
}

}  // namespace

DemoStudioWindow::DemoStudioWindow(const QString& demosDirectory, QWidget* parent)
    : QWidget(parent, Qt::Window), ui_(std::make_unique<Ui::DemoStudioWindow>())
{
    ui_->setupUi(this);
    setObjectName(QStringLiteral("demoStudioWindow"));
    setLumaRole(ui_->galleryLabel, "section");
    setLumaRole(ui_->galleryNote, "caption");
    setLumaRole(ui_->titleLabel, "title");
    setLumaRole(ui_->objectiveLabel, "subtitle");
    setLumaRole(ui_->explanationLabel, "explain");
    setLumaRole(ui_->statusLabel, "caption");
    setLumaRole(ui_->criteriaHeading, "section");
    setLumaRole(ui_->measurementsHeading, "section");
    setLumaRole(ui_->runButton, "primary");
    ui_->splitter->setStretchFactor(0, 0);
    ui_->splitter->setStretchFactor(1, 1);
    ui_->splitter->setSizes({280, 940});
    explanation_ = new CollapsibleSection(ui_->explanationToggle, ui_->explanationLabel, tr("How it works"), true, this);
    advanced_ = new CollapsibleSection(ui_->advancedToggle, ui_->advancedBody, tr("Advanced settings"), false, this);
    details_ = new CollapsibleSection(ui_->detailsToggle, ui_->detailsLabel, tr("Model, limitations and manufacturing"), false, this);
    ui_->progressBar->setVisible(false);
    ui_->criteriaTable->setColumnCount(4);
    ui_->criteriaTable->setHorizontalHeaderLabels({tr("Criterion"), tr("Measured"), tr("Accepted"), tr("Result")});
    ui_->criteriaTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    ui_->criteriaTable->verticalHeader()->setVisible(false);
    ui_->measurementsTable->setColumnCount(4);
    ui_->measurementsTable->setHorizontalHeaderLabels({tr("Quantity"), tr("Value"), tr("Unit"), tr("Reference")});
    ui_->measurementsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    ui_->measurementsTable->verticalHeader()->setVisible(false);

    const unsigned cores = std::max(1u, std::thread::hardware_concurrency());
    pool_ = std::make_unique<resonant::compute::ThreadPool>(static_cast<int>(std::max(1u, cores > 2 ? cores - 1 : cores)));
    jobs_ = std::make_unique<resonant::JobManager>(1);
    listener_ = jobs_->addListener([this](const resonant::JobInfo& info) {
        // Called on the job's thread: forward to the window's thread.
        QMetaObject::invokeMethod(this, [this, info] { onJob(info); }, Qt::QueuedConnection);
    });

    auto loaded = loadDemoCatalogue(demosDirectory.toStdString());
    if (loaded) {
        demos_ = loaded.take();
    } else {
        loadError_ = QString::fromStdString(loaded.message());
    }
    for (const DemoInfo& d : demos_) {
        auto* it = new QListWidgetItem(QStringLiteral("%1  %2").arg(QString::fromStdString(d.letter), QString::fromStdString(d.title)));
        it->setData(Qt::UserRole, QString::fromStdString(d.id));
        it->setToolTip(QString::fromStdString(d.objective));
        if (!d.available) {
            it->setText(it->text() + tr("\n     arrives with phase %1").arg(d.phase));
            it->setForeground(palette().color(QPalette::Disabled, QPalette::Text));
        }
        ui_->demoList->addItem(it);
    }
    connect(ui_->demoList, &QListWidget::currentRowChanged, this, &DemoStudioWindow::showDemo);
    connect(ui_->runButton, &QPushButton::clicked, this, [this] { runCurrent(); });
    connect(ui_->defaultsButton, &QPushButton::clicked, this, &DemoStudioWindow::restoreDefaults);
    connect(ui_->exportButton, &QPushButton::clicked, this, &DemoStudioWindow::chooseExport);
    if (demos_.empty()) {
        ui_->titleLabel->setText(tr("No demonstrations found"));
        ui_->objectiveLabel->setText(loadError_.isEmpty() ? tr("The Demo Studio's folder holds no demonstrations.") : loadError_);
        ui_->parametersGroup->setEnabled(false);
        ui_->runButton->setEnabled(false);
        ui_->exportButton->setEnabled(false);
        clearResults({});
    } else {
        ui_->demoList->setCurrentRow(0);
    }
}

DemoStudioWindow::~DemoStudioWindow()
{
    jobs_->removeListener(listener_);
    jobs_.reset();  // waits for a running demonstration
}

const DemoInfo* DemoStudioWindow::current() const
{
    const int row = ui_->demoList->currentRow();
    return row >= 0 && row < static_cast<int>(demos_.size()) ? &demos_[static_cast<std::size_t>(row)] : nullptr;
}

QString DemoStudioWindow::currentDemo() const
{
    const DemoInfo* d = current();
    return d ? QString::fromStdString(d->id) : QString();
}

bool DemoStudioWindow::selectDemo(const QString& id)
{
    const DemoInfo* d = findDemo(demos_, id.toStdString());
    if (!d)
        return false;
    ui_->demoList->setCurrentRow(static_cast<int>(d - demos_.data()));
    return true;
}

void DemoStudioWindow::showDemo(int row)
{
    if (row < 0 || row >= static_cast<int>(demos_.size()))
        return;
    const DemoInfo& d = demos_[static_cast<std::size_t>(row)];
    ui_->titleLabel->setText(QStringLiteral("%1 · %2").arg(QString::fromStdString(d.letter), QString::fromStdString(d.title)));
    ui_->objectiveLabel->setText(QString::fromStdString(d.objective));
    ui_->explanationLabel->setText(QString::fromStdString(d.explanation));
    buildParameters(d);
    ui_->parametersGroup->setVisible(d.available);
    ui_->runButton->setEnabled(d.available && !running_);
    ui_->defaultsButton->setEnabled(d.available);
    ui_->runButton->setToolTip(d.available ? tr("Compute the demonstration with these settings")
                                           : tr("This demonstration arrives with phase %1 (%2).").arg(d.phase).arg(QString::fromStdString(d.request)));
    if (run_ && run_->id == d.id) {
        showRun();
    } else {
        clearResults(d.available ? tr("Choose the settings and run the demonstration: the views, the measurements and the acceptance "
                                      "criteria appear here.")
                                 : tr("This demonstration arrives with phase %1 of the work (%2). Its objective and explanation are "
                                      "shown above; it cannot be computed in this version.")
                                       .arg(d.phase)
                                       .arg(QString::fromStdString(d.request)));
    }
}

void DemoStudioWindow::buildParameters(const DemoInfo& d)
{
    for (QFormLayout* form : {ui_->parametersForm, ui_->advancedForm})
        while (form->rowCount() > 0)
            form->removeRow(0);
    editors_.clear();
    bool anyAdvanced = false;
    for (auto it = d.parameters.begin(); it != d.parameters.end(); ++it) {
        const json& spec = it.value();
        const QString label = QString::fromStdString(spec.value("label", it.key()));
        const QString unit = QString::fromStdString(spec.value("unit", std::string()));
        QWidget* editor = nullptr;
        QWidget* row = nullptr;  // the editor with its button, for a file
        if (spec.contains("choices")) {
            auto* combo = new QComboBox;
            for (const json& c : spec["choices"])
                combo->addItem(choiceText(c.get<std::string>()), QString::fromStdString(c.get<std::string>()));
            combo->setCurrentIndex(std::max(0, combo->findData(QString::fromStdString(spec.at("value").get<std::string>()))));
            editor = combo;
        } else if (spec.at("value").is_boolean()) {
            auto* box = new QCheckBox;
            box->setChecked(spec.at("value").get<bool>());
            editor = box;
        } else if (spec.at("value").is_string()) {
            // A text (a message), or a file chosen with its button (empty: none).
            auto* line = new QLineEdit(QString::fromStdString(spec.at("value").get<std::string>()));
            line->setMaxLength(spec.value("maxLength", 256));
            line->setClearButtonEnabled(true);
            editor = line;
            if (spec.value("kind", std::string()) == "file") {
                line->setPlaceholderText(tr("No file chosen"));
                row = new QWidget;
                auto* layout = new QHBoxLayout(row);
                layout->setContentsMargins(0, 0, 0, 0);
                layout->addWidget(line, 1);
                auto* choose = new QPushButton(tr("Choose..."));
                choose->setObjectName(QStringLiteral("choose_") + QString::fromStdString(it.key()));
                choose->setToolTip(tr("Choose the file"));
                const QString filter = QString::fromStdString(spec.value("filter", std::string()));
                connect(choose, &QPushButton::clicked, line, [this, line, filter, label] {
                    const QString file = QFileDialog::getOpenFileName(this, label, QFileInfo(line->text()).path(), filter);
                    if (!file.isEmpty())
                        line->setText(file);
                });
                layout->addWidget(choose);
            }
        } else if (spec.at("value").is_number_integer()) {
            auto* spin = new QSpinBox;
            spin->setRange(spec.value("min", -1000000), spec.value("max", 1000000));
            spin->setValue(spec.at("value").get<int>());
            if (!unit.isEmpty())
                spin->setSuffix(QStringLiteral(" ") + unit);
            spin->setKeyboardTracking(false);
            editor = spin;
        } else {
            auto* spin = new QDoubleSpinBox;
            const double value = spec.at("value").get<double>();
            const double lo = spec.value("min", -1e9), hi = spec.value("max", 1e9);
            const double span = std::max(std::abs(lo), std::abs(hi));
            spin->setDecimals(span < 10 ? 3 : (span < 1000 ? 2 : 1));
            spin->setRange(lo, hi);
            spin->setSingleStep(std::max((hi - lo) / 100.0, std::pow(10.0, -spin->decimals())));
            spin->setValue(value);
            if (!unit.isEmpty())
                spin->setSuffix(QStringLiteral(" ") + unit);
            spin->setKeyboardTracking(false);
            editor = spin;
        }
        editor->setObjectName(QStringLiteral("parameter_") + QString::fromStdString(it.key()));
        editor->setAccessibleName(label);
        if (spec.contains("min") && spec.contains("max"))
            editor->setToolTip(tr("From %1 to %2 %3").arg(formatValue(spec["min"].get<double>()), formatValue(spec["max"].get<double>()), unit));
        const bool advanced = spec.value("advanced", false);
        anyAdvanced = anyAdvanced || advanced;
        (advanced ? ui_->advancedForm : ui_->parametersForm)->addRow(label, row ? row : editor);
        editors_[it.key()] = editor;
    }
    ui_->advancedToggle->setVisible(anyAdvanced);
    if (!anyAdvanced)
        ui_->advancedBody->setVisible(false);
    else
        ui_->advancedBody->setVisible(advanced_->isExpanded());
}

json DemoStudioWindow::parameterValues() const
{
    json values = json::object();
    for (const auto& [name, editor] : editors_) {
        if (auto* combo = qobject_cast<QComboBox*>(editor))
            values[name] = combo->currentData().toString().toStdString();
        else if (auto* box = qobject_cast<QCheckBox*>(editor))
            values[name] = box->isChecked();
        else if (auto* line = qobject_cast<QLineEdit*>(editor))
            values[name] = line->text().toStdString();
        else if (auto* spin = qobject_cast<QSpinBox*>(editor))
            values[name] = spin->value();
        else if (auto* dspin = qobject_cast<QDoubleSpinBox*>(editor))
            values[name] = dspin->value();
    }
    return values;
}

bool DemoStudioWindow::setParameter(const QString& name, const QVariant& value)
{
    const auto found = editors_.find(name.toStdString());
    if (found == editors_.end())
        return false;
    QWidget* editor = found->second;
    if (auto* combo = qobject_cast<QComboBox*>(editor)) {
        const int index = combo->findData(value.toString());
        if (index < 0)
            return false;
        combo->setCurrentIndex(index);
    } else if (auto* box = qobject_cast<QCheckBox*>(editor)) {
        box->setChecked(value.toBool());
    } else if (auto* line = qobject_cast<QLineEdit*>(editor)) {
        if (value.toString().size() > line->maxLength())
            return false;
        line->setText(value.toString());
    } else if (auto* spin = qobject_cast<QSpinBox*>(editor)) {
        if (value.toInt() < spin->minimum() || value.toInt() > spin->maximum())
            return false;
        spin->setValue(value.toInt());
    } else if (auto* dspin = qobject_cast<QDoubleSpinBox*>(editor)) {
        if (value.toDouble() < dspin->minimum() || value.toDouble() > dspin->maximum())
            return false;
        dspin->setValue(value.toDouble());
    }
    return true;
}

void DemoStudioWindow::restoreDefaults()
{
    if (const DemoInfo* d = current())
        buildParameters(*d);
}

bool DemoStudioWindow::runCurrent()
{
    const DemoInfo* d = current();
    if (!d) {
        lastError_ = tr("no demonstration is chosen");
        return false;
    }
    if (running_) {
        lastError_ = tr("a demonstration is already running");
        return false;
    }
    if (!d->available) {
        lastError_ = tr("demonstration %1 arrives with phase %2").arg(QString::fromStdString(d->letter)).arg(d->phase);
        ui_->statusLabel->setText(lastError_);
        return false;
    }
    lastError_.clear();
    job_ = std::make_shared<DemoJob>(*d, parameterValues(), pool_.get());
    running_ = true;
    ui_->runButton->setEnabled(false);
    ui_->demoList->setEnabled(false);
    ui_->progressBar->setVisible(true);
    ui_->statusLabel->setText(tr("Computing the light with the wave optics engine..."));
    jobs_->submit(job_);
    return true;
}

bool DemoStudioWindow::waitForRun(int milliseconds)
{
    QElapsedTimer timer;
    timer.start();
    while (running_ && timer.elapsed() < milliseconds) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        if (running_)
            QThread::msleep(5);
    }
    QCoreApplication::processEvents();
    return !running_;
}

void DemoStudioWindow::onJob(const resonant::JobInfo& info)
{
    if (!running_ || !resonant::isFinished(info.state))
        return;
    running_ = false;
    ui_->progressBar->setVisible(false);
    ui_->demoList->setEnabled(true);
    const DemoInfo* d = current();
    ui_->runButton->setEnabled(d && d->available);
    if (info.state == resonant::JobState::Completed && job_) {
        run_ = job_->takeRun();
        job_.reset();
        if (run_) {
            showRun();
            emit runFinished(run_->passed);
            return;
        }
    }
    job_.reset();
    lastError_ = QString::fromStdString(info.message.empty() ? std::string("the demonstration could not be computed") : info.message);
    ui_->statusLabel->setText(tr("Not computed: %1").arg(lastError_));
    emit runFinished(false);
}

void DemoStudioWindow::clearResults(const QString& message)
{
    while (QLayoutItem* it = ui_->viewsGrid->takeAt(0)) {
        delete it->widget();
        delete it;
    }
    viewWidgets_.clear();
    ui_->verdictLabel->setText(message.toHtmlEscaped());
    ui_->statusLabel->clear();
    ui_->criteriaTable->setRowCount(0);
    ui_->measurementsTable->setRowCount(0);
    ui_->detailsLabel->clear();
    ui_->exportButton->setEnabled(false);
    for (QWidget* w : {static_cast<QWidget*>(ui_->criteriaHeading), static_cast<QWidget*>(ui_->criteriaTable),
                       static_cast<QWidget*>(ui_->measurementsHeading), static_cast<QWidget*>(ui_->measurementsTable),
                       static_cast<QWidget*>(ui_->detailsToggle)})
        w->setVisible(false);
    ui_->detailsLabel->setVisible(false);
}

void DemoStudioWindow::showRun()
{
    if (!run_)
        return;
    const DemoRun& r = *run_;
    clearResults({});
    std::size_t met = 0;
    for (const DemoCriterion& c : r.criteria)
        met += c.result.passed ? 1 : 0;
    const QString verdict = r.passed ? tr("<b>Passed.</b> All %1 acceptance criteria are met.").arg(r.criteria.size())
                                     : tr("<b>Not passed.</b> %1 of %2 acceptance criteria are met.").arg(met).arg(r.criteria.size());
    ui_->verdictLabel->setText(verdict + QStringLiteral(" ") +
                               (r.seconds < 0.05 ? tr("Computed in under 0.1 s. %1").arg(escaped(r.manufacturing))
                                                 : tr("Computed in %1 s. %2").arg(r.seconds, 0, 'f', 1).arg(escaped(r.manufacturing))));
    ui_->statusLabel->setText(tr("Computed %1.").arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"))));

    // The views, two to a row; a colour strip or a plot over its own row when it is wide.
    int row = 0, column = 0;
    for (const DemoView& v : r.views) {
        auto* panel = new QWidget;
        auto* layout = new QVBoxLayout(panel);
        layout->setContentsMargins(0, 0, 0, 0);
        auto* view = new DemoViewWidget;
        view->setView(v);
        layout->addWidget(view, 1);
        auto* caption = new QLabel(tr("%1. Scale: %2.").arg(QString::fromStdString(v.method), QString::fromStdString(v.normalization)));
        caption->setWordWrap(true);
        setLumaRole(caption, "caption");
        layout->addWidget(caption);
        const bool wide = v.kind == "colour" || (v.kind == "map" && v.nx > 2 * v.ny);
        if (wide && column == 1) {
            ++row;
            column = 0;
        }
        ui_->viewsGrid->addWidget(panel, row, column, 1, wide ? 2 : 1);
        viewWidgets_.push_back(view);
        if (wide || column == 1) {
            ++row;
            column = 0;
        } else {
            column = 1;
        }
    }

    // The acceptance criteria.
    ui_->criteriaTable->setRowCount(static_cast<int>(r.criteria.size()));
    for (std::size_t k = 0; k < r.criteria.size(); ++k) {
        const DemoCriterion& c = r.criteria[k];
        const QString unit = QString::fromStdString(c.criterion.unit);
        QString range;
        if (c.criterion.min && c.criterion.max)
            range = tr("%1 to %2").arg(formatValue(*c.criterion.min), formatValue(*c.criterion.max));
        else if (c.criterion.max)
            range = tr("at most %1").arg(formatValue(*c.criterion.max));
        else if (c.criterion.min)
            range = tr("at least %1").arg(formatValue(*c.criterion.min));
        if (!unit.isEmpty())
            range += QStringLiteral(" ") + unit;
        const int i = static_cast<int>(k);
        ui_->criteriaTable->setItem(i, 0, item(QString::fromStdString(c.criterion.description)));
        ui_->criteriaTable->setItem(i, 1, item(c.result.value ? formatValue(*c.result.value) + (unit.isEmpty() ? QString() : QStringLiteral(" ") + unit)
                                                              : tr("none")));
        ui_->criteriaTable->setItem(i, 2, item(range));
        ui_->criteriaTable->setItem(i, 3, item(c.result.passed ? tr("Met") : tr("Not met")));
    }
    ui_->criteriaTable->resizeColumnsToContents();
    ui_->criteriaTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    ui_->criteriaTable->resizeRowsToContents();

    // The measurements (a table of values goes to the details).
    QString tables;
    int rows = 0;
    ui_->measurementsTable->setRowCount(0);
    for (const json& m : r.measurements) {
        if (m.contains("table")) {
            tables += QStringLiteral("<h4>%1</h4><table cellpadding='3'>").arg(escaped(m.value("name", std::string())));
            const json& t = m["table"];
            if (!t.empty()) {
                tables += QStringLiteral("<tr>");
                for (auto it = t[0].begin(); it != t[0].end(); ++it)
                    tables += QStringLiteral("<th align='left'>%1</th>").arg(escaped(it.key()));
                tables += QStringLiteral("</tr>");
                for (const json& line : t) {
                    tables += QStringLiteral("<tr>");
                    for (auto it = line.begin(); it != line.end(); ++it)
                        tables += QStringLiteral("<td>%1</td>").arg(it->is_number() ? formatValue(it->get<double>()) : escaped(it->dump()));
                    tables += QStringLiteral("</tr>");
                }
            }
            tables += QStringLiteral("</table>");
            continue;
        }
        ui_->measurementsTable->insertRow(rows);
        ui_->measurementsTable->setItem(rows, 0, item(QString::fromStdString(m.value("name", std::string()))));
        ui_->measurementsTable->setItem(rows, 1, item(m.contains("value") && m["value"].is_number() ? formatValue(m["value"].get<double>()) : QString()));
        ui_->measurementsTable->setItem(rows, 2, item(QString::fromStdString(m.value("unit", std::string()))));
        ui_->measurementsTable->setItem(rows, 3, item(m.contains("reference") && m["reference"].is_number()
                                                          ? tr("%1 (ideal, scalar theory)").arg(formatValue(m["reference"].get<double>()))
                                                          : QStringLiteral("—")));
        ++rows;
    }
    ui_->measurementsTable->resizeColumnsToContents();
    ui_->measurementsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);

    // The model, the limitations, the feasibility and the manufacturing status.
    QString html = QStringLiteral("<h4>%1</h4>").arg(tr("Model"));
    for (const json& m : r.model) {
        html += QStringLiteral("<p><b>%1</b>: %2.").arg(escaped(m.value("model", std::string())), escaped(m.value("method", std::string())));
        if (m.contains("approximations") && !m["approximations"].empty()) {
            html += QStringLiteral("<br/>%1").arg(tr("Approximations:"));
            for (const json& a : m["approximations"])
                html += QStringLiteral(" %1;").arg(escaped(a.get<std::string>()));
        }
        html += QStringLiteral("<br/>%1</p>").arg(escaped(m.value("validity", std::string())));
    }
    html += QStringLiteral("<h4>%1</h4><ul>").arg(tr("Limitations"));
    for (const std::string& l : r.limitations)
        html += QStringLiteral("<li>%1</li>").arg(escaped(l));
    html += QStringLiteral("</ul><h4>%1</h4><p>%2</p><h4>%3</h4><p>%4</p>")
                .arg(tr("Feasibility"), escaped(r.feasibility), tr("Manufacturing"), escaped(r.manufacturing));
    ui_->detailsLabel->setText(html + tables);

    for (QWidget* w : {static_cast<QWidget*>(ui_->criteriaHeading), static_cast<QWidget*>(ui_->criteriaTable),
                       static_cast<QWidget*>(ui_->measurementsHeading), static_cast<QWidget*>(ui_->measurementsTable),
                       static_cast<QWidget*>(ui_->detailsToggle)})
        w->setVisible(true);
    ui_->detailsLabel->setVisible(details_->isExpanded());
    ui_->exportButton->setEnabled(true);
}

bool DemoStudioWindow::exportRun(const QString& directory)
{
    if (!run_) {
        lastError_ = tr("there is no run to export");
        return false;
    }
    const auto written = writeDemoRun(*run_, directory.toStdString());
    if (!written) {
        lastError_ = QString::fromStdString(written.message());
        ui_->statusLabel->setText(tr("Not exported: %1").arg(lastError_));
        return false;
    }
    ui_->statusLabel->setText(tr("Exported to %1").arg(QDir::toNativeSeparators(directory)));
    return true;
}

void DemoStudioWindow::chooseExport()
{
    if (!run_)
        return;
    const QString parent = QFileDialog::getExistingDirectory(this, tr("Export the run into"), QDir::homePath());
    if (parent.isEmpty())
        return;
    const QString name = QStringLiteral("%1-%2").arg(QString::fromStdString(run_->id),
                                                     QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
    exportRun(QDir(parent).filePath(name));
}

}  // namespace lumaforge
