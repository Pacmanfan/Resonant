#include "AdaptivePanel.h"

#include "AdaptiveController.h"
#include "PlotWidget.h"
#include "ui_AdaptivePanel.h"

#include <QSignalBlocker>

#include <algorithm>
#include <cmath>

using nlohmann::json;
using resonant::coupling::AdaptiveView;
using resonant::coupling::ViewCurve;

namespace {
QVector<double> toQ(const std::vector<double>& v)
{
    return QVector<double>(v.begin(), v.end());
}
QString axis(const std::string& label, const std::string& unit)
{
    return unit.empty() ? QString::fromStdString(label) : QString::fromStdString(label + " (" + unit + ")");
}
const QColor kColors[] = {QColor(31, 119, 180), QColor(214, 39, 40), QColor(44, 160, 44), QColor(255, 127, 14),
                          QColor(148, 103, 189), QColor(140, 86, 75), QColor(23, 190, 207), QColor(127, 127, 127)};
QString number(const json& v)
{
    if (v.is_number_integer() || v.is_number_unsigned())
        return QString::number(v.get<long long>());
    if (v.is_number())
        return QString::number(v.get<double>(), 'g', 5);
    if (v.is_boolean())
        return v.get<bool>() ? QStringLiteral("yes") : QStringLiteral("no");
    if (v.is_string())
        return QString::fromStdString(v.get<std::string>());
    return QStringLiteral("-");
}
}  // namespace

AdaptivePanel::AdaptivePanel(QWidget* parent) : QWidget(parent), ui_(std::make_unique<Ui::AdaptivePanel>())
{
    ui_->setupUi(this);
    ui_->valuesTable->horizontalHeader()->setStretchLastSection(true);
    connect(ui_->kindCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (!filling_)
            showKind();
    });
    connect(ui_->exampleButton, &QPushButton::clicked, this, [this] {
        const QString kind = ui_->kindCombo->currentData().toString();
        for (const json& k : catalog_.value("studyKinds", json::array()))
            if (QString::fromStdString(k.value("id", std::string())) == kind && k.contains("example") && k["example"].is_object())
                ui_->studyEdit->setPlainText(QString::fromStdString(k["example"].dump(2)));
    });
    connect(ui_->studyCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (filling_ || !controller_)
            return;
        const QString id = ui_->studyCombo->currentData().toString();
        ui_->deleteButton->setEnabled(!id.isEmpty());
        for (const json& s : controller_->studies())
            if (QString::fromStdString(s.value("id", std::string())) == id) {
                ui_->studyEdit->setPlainText(QString::fromStdString(s.dump(2)));
                const int kind = ui_->kindCombo->findData(QString::fromStdString(s.value("kind", std::string())));
                if (kind >= 0) {
                    QSignalBlocker block(ui_->kindCombo);
                    ui_->kindCombo->setCurrentIndex(kind);
                    showKind();
                }
            }
    });
    connect(ui_->runButton, &QPushButton::clicked, this, &AdaptivePanel::runStudy);
    connect(ui_->saveButton, &QPushButton::clicked, this, [this] {
        if (!controller_)
            return;
        json study = json::parse(ui_->studyEdit->toPlainText().toStdString(), nullptr, false);
        if (study.is_discarded() || !study.is_object()) {
            ui_->statusLabel->setText(tr("The study is not a JSON object; it was not saved."));
            return;
        }
        if (!study.contains("id") || !study["id"].is_string() || study["id"].get<std::string>().empty()) {
            // An id from the name, or from the kind: unique among the stored studies.
            std::string base = study.value("kind", std::string("study"));
            std::string id = base;
            const json stored = controller_->studies();
            for (int n = 2;; ++n) {
                bool taken = false;
                for (const json& s : stored)
                    taken = taken || s.value("id", std::string()) == id;
                if (!taken)
                    break;
                id = base + "-" + std::to_string(n);
            }
            study["id"] = id;
        }
        auto saved = controller_->save(study);
        if (!saved) {
            ui_->statusLabel->setText(tr("Not saved: %1").arg(QString::fromStdString(saved.message())));
            return;
        }
        ui_->studyEdit->setPlainText(QString::fromStdString(study.dump(2)));
        fillStored();
        selectStored(saved.value());
        ui_->statusLabel->setText(tr("Saved in the project as '%1'.").arg(saved.value()));
    });
    connect(ui_->deleteButton, &QPushButton::clicked, this, [this] {
        if (!controller_)
            return;
        const QString id = ui_->studyCombo->currentData().toString();
        if (id.isEmpty())
            return;
        auto removed = controller_->remove(id);
        ui_->statusLabel->setText(removed ? tr("Deleted '%1' from the project.").arg(id) : tr("Not deleted: %1").arg(QString::fromStdString(removed.message())));
        fillStored();
    });
    connect(ui_->viewCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (!filling_)
            showView();
    });
    connect(ui_->timeSlider, &QSlider::valueChanged, this, [this](int value) {
        if (filling_)
            return;
        time_ = timeFrom_ + (timeTo_ - timeFrom_) * value / 1000.0;
        showTime();
    });
}

AdaptivePanel::~AdaptivePanel() = default;

void AdaptivePanel::setController(AdaptiveController* controller)
{
    controller_ = controller;
    connect(controller_, &AdaptiveController::modelChanged, this, &AdaptivePanel::fillStored);
    refresh();
}

void AdaptivePanel::refresh()
{
    if (!controller_)
        return;
    catalog_ = controller_->catalog();
    filling_ = true;
    const QString current = ui_->kindCombo->currentData().toString();
    ui_->kindCombo->clear();
    for (const json& k : catalog_.value("studyKinds", json::array()))
        ui_->kindCombo->addItem(QString::fromStdString(k.value("title", k.value("id", std::string()))), QString::fromStdString(k.value("id", std::string())));
    const int index = ui_->kindCombo->findData(current);
    ui_->kindCombo->setCurrentIndex(index >= 0 ? index : 0);
    filling_ = false;
    showKind();
    fillStored();
}

void AdaptivePanel::fillStored()
{
    if (!controller_)
        return;
    filling_ = true;
    const QString current = ui_->studyCombo->currentData().toString();
    ui_->studyCombo->clear();
    ui_->studyCombo->addItem(tr("(not stored)"), QString());
    for (const json& s : controller_->studies()) {
        const std::string id = s.value("id", std::string());
        ui_->studyCombo->addItem(QString::fromStdString(s.value("name", id)), QString::fromStdString(id));
    }
    const int index = ui_->studyCombo->findData(current);
    ui_->studyCombo->setCurrentIndex(index >= 0 ? index : 0);
    ui_->deleteButton->setEnabled(!ui_->studyCombo->currentData().toString().isEmpty());
    filling_ = false;
}

void AdaptivePanel::showKind()
{
    const QString kind = ui_->kindCombo->currentData().toString();
    for (const json& k : catalog_.value("studyKinds", json::array()))
        if (QString::fromStdString(k.value("id", std::string())) == kind) {
            ui_->kindDescription->setText(QString::fromStdString(k.value("description", std::string())));
            if (ui_->studyEdit->toPlainText().trimmed().isEmpty() && k.contains("example") && k["example"].is_object())
                ui_->studyEdit->setPlainText(QString::fromStdString(k["example"].dump(2)));
        }
}

void AdaptivePanel::runStudy()
{
    if (!controller_)
        return;
    const json study = json::parse(ui_->studyEdit->toPlainText().toStdString(), nullptr, false);
    if (study.is_discarded() || !study.is_object()) {
        ui_->statusLabel->setText(tr("The study is not a JSON object."));
        return;
    }
    ui_->statusLabel->setText(tr("Running…"));
    setCursor(Qt::BusyCursor);
    auto run = controller_->run(study);
    unsetCursor();
    if (!run) {
        // A failed run shows nothing: the previous result is cleared rather than left as if it were this study's.
        result_ = json::object();
        views_.clear();
        showResult();
        ui_->statusLabel->setText(tr("Not run: %1").arg(QString::fromStdString(run.message())));
        return;
    }
    result_ = run.take();
    try {
        views_ = resonant::coupling::adaptiveViews(result_);
    } catch (const std::exception& e) {
        views_.clear();
        ui_->statusLabel->setText(tr("The result has no views: %1").arg(QString::fromUtf8(e.what())));
    }
    showResult();
    ui_->statusLabel->setText(tr("%1: computed (a simulation of the model; no measurement).").arg(QString::fromStdString(result_.value("kind", std::string()))));
}

void AdaptivePanel::showResult()
{
    filling_ = true;
    ui_->viewCombo->clear();
    for (const AdaptiveView& v : views_)
        ui_->viewCombo->addItem(QString::fromStdString(v.title), QString::fromStdString(v.id));
    const auto [from, to] = resonant::coupling::timeRange(views_);
    timeFrom_ = from;
    timeTo_ = to;
    time_ = to;
    ui_->timeSlider->setEnabled(to > from);
    ui_->timeSlider->setValue(1000);
    filling_ = false;

    // The summary: metrics, warnings and limitations, as the result states them.
    QString text;
    if (result_.contains("metrics") && result_["metrics"].is_object()) {
        text += tr("Metrics\n");
        for (const auto& [name, value] : result_["metrics"].items())
            if (!value.is_structured())
                text += QStringLiteral("  %1: %2\n").arg(QString::fromStdString(name), number(value));
    }
    if (result_.contains("comparison") && result_["comparison"].is_object() && result_["comparison"].contains("verdict"))
        text += tr("Verdict\n  %1\n").arg(number(result_["comparison"]["verdict"]));
    if (result_.contains("answers") && result_["answers"].is_object()) {
        text += tr("Answers\n");
        for (const auto& [question, answer] : result_["answers"].items())
            text += QStringLiteral("  %1: %2\n").arg(QString::fromStdString(question), QString::fromStdString(answer.value("statement", std::string())));
    }
    // A result states its scope and limits in "notes" (and, where it has them, "limitations").
    for (const char* list : {"warnings", "notes", "limitations"})
        if (result_.contains(list) && result_[list].is_array() && !result_[list].empty()) {
            const std::string which = list;
            text += which == "warnings" ? tr("Warnings\n") : which == "notes" ? tr("Limitations and notes\n") : tr("Limitations\n");
            for (const json& line : result_[list])
                text += QStringLiteral("  - %1\n").arg(number(line));
        }
    ui_->summaryText->setPlainText(text);
    showView();
    showTime();
}

void AdaptivePanel::showView()
{
    ui_->plot->clear();
    ui_->noteLabel->clear();
    const int index = ui_->viewCombo->currentIndex();
    if (index < 0 || index >= static_cast<int>(views_.size()))
        return;
    const AdaptiveView& v = views_[static_cast<size_t>(index)];
    bool dashed = false;
    int color = 0;
    // The title and the axes, with an empty first curve: every curve of the view then has its legend entry.
    ui_->plot->setCurve({}, {}, QString::fromStdString(v.title), axis(v.xLabel, v.xUnit), axis(v.yLabel, v.yUnit));
    for (const ViewCurve& c : v.curves) {
        // The line plot has lines and points: a dashed curve (an unstable part, a prediction) is drawn as points.
        dashed = dashed || c.style == "dashed";
        ui_->plot->addCurve(toQ(c.x), toQ(c.y), QString::fromStdString(c.label), kColors[color++ % 8], c.style != "line");
    }
    QVector<double> markers = toQ(v.markers);
    if (v.timeAxis && timeTo_ > timeFrom_)
        markers.push_back(time_);
    ui_->plot->setMarkers(markers);
    QString note = QString::fromStdString(v.note);
    if (dashed)
        note += (note.isEmpty() ? QString() : QStringLiteral(" ")) + tr("Unstable parts and predictions are drawn as points here.");
    ui_->noteLabel->setText(note);
}

void AdaptivePanel::showTime()
{
    ui_->valuesTable->setRowCount(0);
    if (!(timeTo_ > timeFrom_)) {
        ui_->timeLabel->setText(QStringLiteral("-"));
        return;
    }
    ui_->timeLabel->setText(QStringLiteral("%1 s").arg(time_, 0, 'g', 5));
    const json at = resonant::coupling::valuesAt(views_, time_);
    for (const json& value : at.value("values", json::array())) {
        const int row = ui_->valuesTable->rowCount();
        ui_->valuesTable->insertRow(row);
        ui_->valuesTable->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(value.value("view", std::string()) + "/" + value.value("curve", std::string()))));
        ui_->valuesTable->setItem(row, 1, new QTableWidgetItem(QString::number(value.value("value", 0.0), 'g', 6)));
        ui_->valuesTable->setItem(row, 2, new QTableWidgetItem(QString::fromStdString(value.value("unit", std::string()))));
    }
    // The cursor of the plotted view, when it has a time axis.
    const int index = ui_->viewCombo->currentIndex();
    if (index >= 0 && index < static_cast<int>(views_.size()) && views_[static_cast<size_t>(index)].timeAxis) {
        QVector<double> markers = toQ(views_[static_cast<size_t>(index)].markers);
        markers.push_back(time_);
        ui_->plot->setMarkers(markers);
    }
}

QStringList AdaptivePanel::kindChoices() const
{
    QStringList out;
    for (int i = 0; i < ui_->kindCombo->count(); ++i)
        out << ui_->kindCombo->itemData(i).toString();
    return out;
}
void AdaptivePanel::selectKind(const QString& id)
{
    ui_->kindCombo->setCurrentIndex(ui_->kindCombo->findData(id));
}
QPushButton* AdaptivePanel::exampleButton() const
{
    return ui_->exampleButton;
}
QPushButton* AdaptivePanel::runButton() const
{
    return ui_->runButton;
}
QPushButton* AdaptivePanel::saveButton() const
{
    return ui_->saveButton;
}
QPushButton* AdaptivePanel::deleteButton() const
{
    return ui_->deleteButton;
}
QString AdaptivePanel::studyText() const
{
    return ui_->studyEdit->toPlainText();
}
void AdaptivePanel::setStudyText(const QString& text)
{
    ui_->studyEdit->setPlainText(text);
}
int AdaptivePanel::storedCount() const
{
    return ui_->studyCombo->count() - 1;
}
void AdaptivePanel::selectStored(const QString& id)
{
    const int index = ui_->studyCombo->findData(id);
    if (index >= 0)
        ui_->studyCombo->setCurrentIndex(index);
}
QString AdaptivePanel::storedId() const
{
    return ui_->studyCombo->currentData().toString();
}
bool AdaptivePanel::runStored(const QString& id)
{
    selectStored(id);
    if (id.isEmpty() || storedId() != id) {
        ui_->statusLabel->setText(tr("Not run: the project has no adaptive study '%1'.").arg(id));
        return false;
    }
    runStudy();
    return !views_.empty() && result_.contains("kind");
}
QStringList AdaptivePanel::viewChoices() const
{
    QStringList out;
    for (int i = 0; i < ui_->viewCombo->count(); ++i)
        out << ui_->viewCombo->itemData(i).toString();
    return out;
}
void AdaptivePanel::selectView(const QString& id)
{
    ui_->viewCombo->setCurrentIndex(ui_->viewCombo->findData(id));
}
const PlotWidget& AdaptivePanel::plot() const
{
    return *ui_->plot;
}
void AdaptivePanel::setTime(double seconds)
{
    if (!(timeTo_ > timeFrom_))
        return;
    time_ = std::clamp(seconds, timeFrom_, timeTo_);
    {
        QSignalBlocker block(ui_->timeSlider);
        ui_->timeSlider->setValue(static_cast<int>(std::lround(1000.0 * (time_ - timeFrom_) / (timeTo_ - timeFrom_))));
    }
    showTime();
}
int AdaptivePanel::valueRows() const
{
    return ui_->valuesTable->rowCount();
}
QString AdaptivePanel::valueOf(const QString& signal) const
{
    for (int row = 0; row < ui_->valuesTable->rowCount(); ++row)
        if (ui_->valuesTable->item(row, 0)->text() == signal)
            return ui_->valuesTable->item(row, 1)->text();
    return {};
}
QString AdaptivePanel::statusText() const
{
    return ui_->statusLabel->text();
}
QString AdaptivePanel::noteText() const
{
    return ui_->noteLabel->text();
}
QString AdaptivePanel::summary() const
{
    return ui_->summaryText->toPlainText();
}
