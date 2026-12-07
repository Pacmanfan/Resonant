#include "OpticsPanel.h"

#include "FieldImageWidget.h"
#include "OpticsController.h"
#include "PlotWidget.h"
#include "ui_OpticsPanel.h"

#include "coupling/OpticsVisualization.h"
#include "visualization/ColorMap.h"

#include <QFileDialog>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <QTreeWidget>

#include <algorithm>
#include <cmath>
#include <functional>

using nlohmann::json;
using resonant::Status;

namespace {

QString qs(const std::string& s)
{
    return QString::fromStdString(s);
}

QString numberText(double v)
{
    if (v == 0.0)
        return QStringLiteral("0");
    const double a = std::abs(v);
    return (a >= 1e-3 && a < 1e6) ? QString::number(v, 'g', 5) : QString::number(v, 'e', 3);
}

QString summaryOf(const json& v)
{
    if (v.is_object()) {
        if (v.contains("name") && v["name"].is_string())
            return qs(v["name"].get<std::string>());
        if (v.contains("kind") && v["kind"].is_string())
            return qs(v["kind"].get<std::string>());
        return QStringLiteral("%1 members").arg(v.size());
    }
    if (v.is_array())
        return QStringLiteral("%1 entries").arg(v.size());
    const std::string d = v.dump();
    return qs(d.size() > 60 ? d.substr(0, 57) + "..." : d);
}

// The numbers of a result's report and analysis, by dotted path (a pair of numbers: before and after a design).
void collectNumbers(const json& v, const std::string& path, json& out, int depth)
{
    static const std::vector<std::string> skip{"convergence", "settings", "source", "sourceModel", "spec", "sampling", "energy", "trace",
                                               "iterations", "limitations", "constraints", "input", "seed", "version", "history",
                                               "rows", "columns", "values", "heights", "maps", "scene", "scenes", "geometry", "media"};
    if (depth > 5 || out.size() > 240)
        return;
    if (v.is_number()) {
        out[path] = v;
        return;
    }
    if (v.is_array() && v.size() == 2 && v[0].is_number() && v[1].is_number()) {
        out[path] = v;
        return;
    }
    // A design's conditions, a chromatic study's cases, a spatial design's parts: each by its id.
    if (v.is_array()) {
        for (const json& x : v)
            if (x.is_object() && x.contains("id") && x["id"].is_string())
                collectNumbers(x, path + "." + x["id"].get<std::string>(), out, depth + 1);
        return;
    }
    if (!v.is_object())
        return;
    for (const auto& [k, x] : v.items()) {
        if (std::find(skip.begin(), skip.end(), k) != skip.end())
            continue;
        collectNumbers(x, path.empty() ? k : path + "." + k, out, depth + 1);
    }
}

// The first object holding a design's "convergence" (a chromatic study keeps it in its base case).
const json* convergenceOf(const json& v, int depth = 0)
{
    if (depth > 5 || !(v.is_object() || v.is_array()))
        return nullptr;
    if (v.is_object() && v.contains("convergence") && v["convergence"].is_object())
        return &v["convergence"];
    for (const auto& x : v)
        if (const json* c = convergenceOf(x, depth + 1))
            return c;
    return nullptr;
}

}  // namespace

OpticsPanel::OpticsPanel(QWidget* parent) : QWidget(parent), ui_(std::make_unique<Ui::OpticsPanel>())
{
    ui_->setupUi(this);
    // Every tab scrolls, so the panel asks little of the dock column it shares with the other studios: its own
    // minimum size would otherwise raise the main window's minimum height beyond the screen (the Design tab
    // scrolls in the form already).
    for (int i = 0; i < ui_->tabs->count(); ++i) {
        QWidget* page = ui_->tabs->widget(i);
        if (page == ui_->designTab)
            continue;
        const QString title = ui_->tabs->tabText(i);
        auto* scroll = new QScrollArea;
        scroll->setObjectName(page->objectName() + QStringLiteral("Scroll"));
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        ui_->tabs->removeTab(i);
        scroll->setWidget(page);
        ui_->tabs->insertTab(i, scroll, title);
    }
    ui_->tabs->setCurrentIndex(0);
    poll_ = new QTimer(this);
    poll_->setInterval(150);
    connect(poll_, &QTimer::timeout, this, &OpticsPanel::pollJob);

    for (const char* k : {"text", "image", "svg", "shapes", "grid"})
        ui_->targetKindCombo->addItem(k == std::string("text")     ? tr("Text")
                                      : k == std::string("image")  ? tr("Image file")
                                      : k == std::string("svg")    ? tr("SVG drawing")
                                      : k == std::string("shapes") ? tr("Geometric pattern")
                                                                   : tr("Grid of spots"),
                                      QString::fromLatin1(k));
    for (const auto& [label, id] : std::vector<std::pair<QString, QString>>{{tr("Disc"), "disc"}, {tr("Ring"), "ring"}, {tr("Square"), "rectangle"},
                                                                          {tr("Checkerboard"), "checker"}, {tr("Radial gradient"), "radial-gradient"},
                                                                          {tr("Linear gradient"), "linear-gradient"}, {tr("Gaussian glow"), "gaussian"}})
        ui_->shapeCombo->addItem(label, id);
    for (const char* f : {"preview", "standard", "high"})
        ui_->fidelityCombo->addItem(QString::fromLatin1(f), QString::fromLatin1(f));
    ui_->runFidelityCombo->addItem(tr("The design's own fidelity"), QString());
    for (const char* f : {"preview", "standard", "high"})
        ui_->runFidelityCombo->addItem(QString::fromLatin1(f), QString::fromLatin1(f));
    for (const std::string& v : resonant::coupling::opticsViews()) {
        const QString label = v == "engineering" ? tr("Engineering view")
                              : v == "rays"      ? tr("Ray paths")
                              : v == "surface"   ? tr("Surface geometry")
                              : v == "irradiance" ? tr("Irradiance heat map")
                              : v == "volume"    ? tr("Volumetric view")
                                                 : tr("Cinematic presentation");
        ui_->viewCombo->addItem(label, qs(v));
    }
    ui_->caseCombo->addItem(tr("The design's final trace"), QStringLiteral("final"));
    ui_->caseCombo->addItem(tr("Before the design (the element as given)"), QStringLiteral("initial"));
    ui_->membersTree->setRootIsDecorated(false);
    ui_->metricsTree->setRootIsDecorated(false);
    ui_->viewSummaryTree->setRootIsDecorated(false);
    ui_->materialsTree->setRootIsDecorated(false);
    ui_->partsTree->setRootIsDecorated(false);

    connect(ui_->exampleCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (!filling_)
            showExample();
    });
    connect(ui_->keepButton, &QPushButton::clicked, this, &OpticsPanel::keep);
    connect(ui_->restoreButton, &QPushButton::clicked, this, &OpticsPanel::restore);
    connect(ui_->deleteButton, &QPushButton::clicked, this, &OpticsPanel::removeScene);
    connect(ui_->sceneCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (!filling_)
            sceneChanged();
    });
    connect(ui_->membersTree, &QTreeWidget::currentItemChanged, this, &OpticsPanel::showMember);
    connect(ui_->applyMemberButton, &QPushButton::clicked, this, &OpticsPanel::applyMember);
    connect(ui_->removeMemberButton, &QPushButton::clicked, this, &OpticsPanel::removeMember);
    connect(ui_->targetKindCombo, &QComboBox::currentIndexChanged, this, &OpticsPanel::targetKindChanged);
    connect(ui_->targetChoiceCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (!filling_)
            fillTarget();
    });
    connect(ui_->browseButton, &QPushButton::clicked, this, &OpticsPanel::browse);
    connect(ui_->applyTargetButton, &QPushButton::clicked, this, &OpticsPanel::applyTarget);
    connect(ui_->applyParametersButton, &QPushButton::clicked, this, &OpticsPanel::applyParameters);
    connect(ui_->resetParametersButton, &QPushButton::clicked, this, &OpticsPanel::fillParameters);
    connect(ui_->designButton, &QPushButton::clicked, this, &OpticsPanel::design);
    connect(ui_->forwardButton, &QPushButton::clicked, this, [this] { forwardValidation(); });
    connect(ui_->analysisButton, &QPushButton::clicked, this, &OpticsPanel::analyse);
    connect(ui_->sensitivityButton, &QPushButton::clicked, this, &OpticsPanel::sweep);
    connect(ui_->cancelButton, &QPushButton::clicked, this, &OpticsPanel::cancelJob);
    connect(ui_->showViewButton, &QPushButton::clicked, this, [this] {
        QString why;
        if (!showView(ui_->viewCombo->currentData().toString(), &why))
            status(why);
    });
    connect(ui_->exportButton, &QPushButton::clicked, this, &OpticsPanel::exportResult);
    targetKindChanged();
    ui_->cancelButton->setEnabled(false);
}

OpticsPanel::~OpticsPanel() = default;

void OpticsPanel::setController(OpticsController* controller)
{
    controller_ = controller;
    if (controller_)
        connect(controller_, &OpticsController::modelChanged, this, &OpticsPanel::refresh);
    refresh();
}

void OpticsPanel::status(const QString& text)
{
    ui_->statusLabel->setText(text);
}

QString OpticsPanel::statusText() const
{
    return ui_->statusLabel->text();
}

QPushButton* OpticsPanel::button(const QString& name) const
{
    return findChild<QPushButton*>(name);
}

QTreeWidget* OpticsPanel::tree(const QString& name) const
{
    return findChild<QTreeWidget*>(name);
}

const PlotWidget& OpticsPanel::convergence() const
{
    return *ui_->convergencePlot;
}

QStringList OpticsPanel::exampleChoices() const
{
    QStringList out;
    for (int i = 0; i < ui_->exampleCombo->count(); ++i)
        out << ui_->exampleCombo->itemData(i).toString();
    return out;
}

QStringList OpticsPanel::sceneChoices() const
{
    QStringList out;
    for (int i = 0; i < ui_->sceneCombo->count(); ++i)
        out << ui_->sceneCombo->itemData(i).toString();
    return out;
}

QString OpticsPanel::currentScene() const
{
    return ui_->sceneCombo->currentData().toString();
}

bool OpticsPanel::selectScene(const QString& name)
{
    const int i = ui_->sceneCombo->findData(name);
    if (i < 0)
        return false;
    ui_->sceneCombo->setCurrentIndex(i);
    sceneChanged();
    return true;
}

bool OpticsPanel::selectExample(const QString& id)
{
    const int i = ui_->exampleCombo->findData(id);
    if (i < 0)
        return false;
    ui_->exampleCombo->setCurrentIndex(i);
    showExample();
    return true;
}

QStringList OpticsPanel::viewChoices() const
{
    QStringList out;
    for (int i = 0; i < ui_->viewCombo->count(); ++i)
        out << ui_->viewCombo->itemData(i).toString();
    return out;
}

QStringList OpticsPanel::tabChoices() const
{
    QStringList out;
    for (int i = 0; i < ui_->tabs->count(); ++i)
        out << ui_->tabs->tabText(i);
    return out;
}

bool OpticsPanel::showTab(const QString& name)
{
    for (int i = 0; i < ui_->tabs->count(); ++i)
        if (ui_->tabs->tabText(i).compare(name, Qt::CaseInsensitive) == 0) {
            ui_->tabs->setCurrentIndex(i);
            return true;
        }
    return false;
}

void OpticsPanel::refresh()
{
    if (!controller_)
        return;
    filling_ = true;
    catalog_ = controller_->catalog();
    if (ui_->exampleCombo->count() == 0)
        fillExamples();
    const QString current = currentScene();
    ui_->sceneCombo->clear();
    for (const json& s : controller_->scenes().value("scenes", json::array())) {
        const QString name = qs(s.value("name", std::string()));
        ui_->sceneCombo->addItem(QStringLiteral("%1 (%2)").arg(name, qs(s.value("kind", std::string()))), name);
    }
    const int i = ui_->sceneCombo->findData(current);
    ui_->sceneCombo->setCurrentIndex(i >= 0 ? i : (ui_->sceneCombo->count() > 0 ? 0 : -1));
    filling_ = false;
    fillMaterials();
    sceneChanged();
}

void OpticsPanel::fillExamples()
{
    ui_->exampleCombo->clear();
    for (const json& e : catalog_.value("examples", json::array()))
        ui_->exampleCombo->addItem(qs(e.value("name", e.value("id", std::string()))), qs(e.value("id", std::string())));
    showExample();
}

void OpticsPanel::showExample()
{
    const QString id = ui_->exampleCombo->currentData().toString();
    ui_->selectedCombo->clear();
    for (const json& e : catalog_.value("examples", json::array())) {
        if (qs(e.value("id", std::string())) != id)
            continue;
        ui_->selectedCombo->addItem(tr("(as the configuration selects)"), QString());
        for (const json& t : e.value("targets", json::array()))
            ui_->selectedCombo->addItem(qs(t.is_string() ? t.get<std::string>() : t.value("id", std::string())),
                                        qs(t.is_string() ? t.get<std::string>() : t.value("id", std::string())));
        ui_->exampleText->setText(QStringLiteral("<b>%1</b><br>%2<br><i>%3</i>")
                                      .arg(qs(e.value("name", std::string())).toHtmlEscaped(), qs(e.value("description", std::string())).toHtmlEscaped(),
                                           tr("Kind: %1").arg(qs(e.value("kind", std::string())))));
        // A name for the scene: the configuration's letter, unless one is being edited.
        if (ui_->sceneNameEdit->text().isEmpty() || ui_->sceneNameEdit->property("automatic").toBool()) {
            ui_->sceneNameEdit->setText(id.section(QLatin1Char('-'), 0, 0).toUpper());
            ui_->sceneNameEdit->setProperty("automatic", true);
        }
    }
    ui_->selectedCombo->setEnabled(ui_->selectedCombo->count() > 1);
}

void OpticsPanel::keep()
{
    if (!controller_)
        return;
    const QString name = ui_->sceneNameEdit->text().trimmed();
    const QString example = ui_->exampleCombo->currentData().toString();
    if (name.isEmpty() || example.isEmpty()) {
        status(tr("Choose a configuration and a name to keep it under."));
        return;
    }
    if (Status s = controller_->keepExample(name, example, ui_->selectedCombo->currentData().toString()); !s) {
        status(tr("The configuration was not kept: %1").arg(qs(s.message())));
        return;
    }
    selectScene(name);
    status(tr("The configuration '%1' is kept in the project as '%2' (one undoable step).").arg(example, name));
}

void OpticsPanel::restore()
{
    if (!controller_)
        return;
    const QString name = currentScene();
    const std::string origin = scene_.value("origin", std::string());
    if (name.isEmpty() || origin.rfind("example:", 0) != 0) {
        status(tr("The scene was not made from one of the configurations: there is no original to restore."));
        return;
    }
    const QString example = qs(origin.substr(8));
    const QString selected = qs(scene_.value("document", json::object()).value("selected", std::string()));
    if (Status s = controller_->keepExample(name, example, selected); !s) {
        status(tr("The original was not restored: %1").arg(qs(s.message())));
        return;
    }
    selectScene(name);
    status(tr("'%1' is the configuration '%2' as it was given again (one undoable step).").arg(name, example));
}

void OpticsPanel::removeScene()
{
    if (!controller_ || currentScene().isEmpty())
        return;
    const QString name = currentScene();
    if (Status s = controller_->deleteScene(name); !s)
        status(tr("The scene was not deleted: %1").arg(qs(s.message())));
    else
        status(tr("'%1' is no longer kept (one undoable step).").arg(name));
}

json OpticsPanel::document() const
{
    return scene_.value("document", json::object());
}

void OpticsPanel::clearShown()
{
    if (controller_ && controller_->visualization())
        controller_->clearViewport();
    picture_ = QImage();
    ui_->heatmapWidget->clear();
    ui_->intendedWidget->clear();
    ui_->pictureLabel->clear();
    for (QWidget* w : {static_cast<QWidget*>(ui_->intendedWidget), static_cast<QWidget*>(ui_->intendedTitle),
                       static_cast<QWidget*>(ui_->heatmapTitle)})
        w->setVisible(false);
    ui_->imageStack->setCurrentWidget(ui_->heatmapPage);
    ui_->viewSummaryTree->clear();
    shownScene_.clear();
}

void OpticsPanel::sceneChanged()
{
    if (!shownScene_.isEmpty() && shownScene_ != currentScene())
        clearShown();
    scene_ = json::object();
    if (controller_ && !currentScene().isEmpty()) {
        auto s = controller_->scene(currentScene());
        if (s)
            scene_ = s.value();
    }
    const bool has = !scene_.empty();
    for (QWidget* w : {static_cast<QWidget*>(ui_->restoreButton), static_cast<QWidget*>(ui_->deleteButton), static_cast<QWidget*>(ui_->applyMemberButton),
                       static_cast<QWidget*>(ui_->applyTargetButton), static_cast<QWidget*>(ui_->applyParametersButton),
                       static_cast<QWidget*>(ui_->designButton), static_cast<QWidget*>(ui_->forwardButton)})
        w->setEnabled(has && !jobRunning());
    fillMembers();
    fillTarget();
    fillParameters();
}

void OpticsPanel::fillMembers()
{
    ui_->membersTree->clear();
    ui_->memberEdit->clear();
    const json doc = document();  // kept: items() refers to it
    for (const auto& [k, v] : doc.items()) {
        if (k == "format" || k == "version")
            continue;
        auto* item = new QTreeWidgetItem(ui_->membersTree, {qs(k), summaryOf(v)});
        item->setData(0, Qt::UserRole, qs(k));
    }
    ui_->membersTree->resizeColumnToContents(0);
}

void OpticsPanel::showMember()
{
    const QTreeWidgetItem* item = ui_->membersTree->currentItem();
    if (!item) {
        ui_->memberEdit->clear();
        return;
    }
    ui_->memberEdit->setPlainText(qs(document().value(item->data(0, Qt::UserRole).toString().toStdString(), json()).dump(2)));
}

void OpticsPanel::applyMember()
{
    const QTreeWidgetItem* item = ui_->membersTree->currentItem();
    if (!controller_ || !item)
        return;
    const QString part = item->data(0, Qt::UserRole).toString();
    json value;
    try {
        value = json::parse(ui_->memberEdit->toPlainText().toStdString());
    } catch (const std::exception& e) {
        status(tr("'%1' is not JSON: %2").arg(part, QString::fromUtf8(e.what())));
        return;
    }
    if (Status s = controller_->setScenePart(currentScene(), part, value); !s)
        status(tr("'%1' was not changed: %2").arg(part, qs(s.message())));
    else
        status(tr("'%1' of '%2' changed (one undoable step).").arg(part, currentScene()));
}

void OpticsPanel::removeMember()
{
    const QTreeWidgetItem* item = ui_->membersTree->currentItem();
    if (!controller_ || !item)
        return;
    const QString part = item->data(0, Qt::UserRole).toString();
    if (Status s = controller_->setScenePart(currentScene(), part, json()); !s)
        status(tr("'%1' was not removed: %2").arg(part, qs(s.message())));
    else
        status(tr("'%1' removed from '%2' (one undoable step).").arg(part, currentScene()));
}

void OpticsPanel::fillMaterials()
{
    ui_->materialsTree->clear();
    filling_ = true;
    const QString chosen = ui_->materialCombo->currentData().toString();
    ui_->materialCombo->clear();
    for (const json& m : catalog_.value("materials", json::array())) {
        new QTreeWidgetItem(ui_->materialsTree, {qs(m.value("name", std::string())), qs(m.value("id", std::string())), tr("reference catalogue")});
        ui_->materialCombo->addItem(qs(m.value("name", std::string())), qs(m.value("id", std::string())));
    }
    for (const json& m : catalog_.value("projectMaterials", json::array())) {
        new QTreeWidgetItem(ui_->materialsTree, {qs(m.value("name", std::string())), qs(m["use"].dump()), tr("the project")});
        ui_->materialCombo->addItem(tr("%1 (the project's)").arg(qs(m.value("name", std::string()))), qs(m["use"].dump()));
    }
    const int i = ui_->materialCombo->findData(chosen);
    if (i >= 0)
        ui_->materialCombo->setCurrentIndex(i);
    ui_->materialsTree->resizeColumnToContents(0);
    ui_->sourceKindCombo->clear();
    for (const json& s : catalog_.value("sources", json::array()))
        ui_->sourceKindCombo->addItem(qs(s.get<std::string>()), qs(s.get<std::string>()));
    ui_->sensitivityParameterCombo->clear();
    for (const json& p : catalog_.value("sensitivityParameters", json::array()))
        ui_->sensitivityParameterCombo->addItem(QStringLiteral("%1 (%2)").arg(qs(p.value("id", std::string())), qs(p.value("unit", std::string()))),
                                                qs(p.value("id", std::string())));
    filling_ = false;
}

void OpticsPanel::fillTarget()
{
    const json doc = document();
    const bool wasFilling = filling_;
    filling_ = true;
    const QString chosen = ui_->targetChoiceCombo->currentData().toString();
    ui_->targetChoiceCombo->clear();
    if (doc.contains("distribution"))
        ui_->targetChoiceCombo->addItem(tr("The design's target"), QStringLiteral("distribution"));
    const json targets = doc.value("targets", json::object());  // kept: items() refers to it
    for (const auto& [k, v] : targets.items())
        ui_->targetChoiceCombo->addItem(tr("Named target '%1'%2").arg(qs(k), doc.value("selected", std::string()) == k ? tr(" (selected)") : QString()),
                                        QStringLiteral("targets/") + qs(k));
    int i = ui_->targetChoiceCombo->findData(chosen);
    if (i < 0)  // another scene: the target its design uses (the selected one) first
        i = ui_->targetChoiceCombo->findData(QStringLiteral("targets/") + qs(doc.value("selected", std::string())));
    ui_->targetChoiceCombo->setCurrentIndex(i >= 0 ? i : 0);
    filling_ = wasFilling;
    // The distribution shown, read into the editor's fields.
    json d;
    const QString which = ui_->targetChoiceCombo->currentData().toString();
    if (which == "distribution")
        d = doc.value("distribution", json::object());
    else if (which.startsWith("targets/"))
        d = doc.value("targets", json::object()).value(which.mid(8).toStdString(), json::object());
    if (d.is_object() && !d.empty()) {
        const QString kind = qs(d.value("kind", std::string("text")));
        const int k = ui_->targetKindCombo->findData(kind == "points" ? QStringLiteral("grid") : kind);
        if (k >= 0)
            ui_->targetKindCombo->setCurrentIndex(k);
        ui_->targetTextEdit->setText(qs(d.value("text", std::string())));
        ui_->targetFileEdit->setText(qs(d.value("path", std::string())));
        const json p = d.value("processing", json::object());
        ui_->gammaSpin->setValue(p.value("gamma", 1.0));
        ui_->floorSpin->setValue(p.value("floor", 0.0));
        ui_->backgroundSpin->setValue(p.value("background", 0.0));
        ui_->blurSpin->setValue(p.value("blur", 0.0));
        ui_->invertCheck->setChecked(p.value("invert", false));
        if (d.contains("rows"))
            ui_->gridRowsSpin->setValue(d.value("rows", 3));
        if (d.contains("columns"))
            ui_->gridColumnsSpin->setValue(d.value("columns", 3));
    }
    ui_->applyTargetButton->setEnabled(ui_->targetChoiceCombo->count() > 0 && !jobRunning());
    // Conditions and spatial targets.
    ui_->partsTree->clear();
    for (const json& c : doc.value("conditions", json::array()))
        new QTreeWidgetItem(ui_->partsTree, {qs(c.value("id", std::string())), tr("lights the target '%1': %2")
                                                                                  .arg(qs(c.value("target", std::string())), qs(c.value("name", std::string())))});
    for (const json& p : doc.value("parts", json::array()))
        new QTreeWidgetItem(ui_->partsTree, {qs(p.value("id", std::string())), tr("a spatial target: %1").arg(qs(p.value("kind", std::string())))});
    ui_->partsTree->resizeColumnToContents(0);
}

void OpticsPanel::targetKindChanged()
{
    const QString k = ui_->targetKindCombo->currentData().toString();
    ui_->targetTextEdit->setEnabled(k == "text");
    ui_->targetFileEdit->setEnabled(k == "image" || k == "svg");
    ui_->browseButton->setEnabled(k == "image" || k == "svg");
    ui_->shapeCombo->setEnabled(k == "shapes");
    ui_->shapeSizeSpin->setEnabled(k == "shapes" || k == "grid");
    ui_->gridRowsSpin->setEnabled(k == "grid");
    ui_->gridColumnsSpin->setEnabled(k == "grid");
}

void OpticsPanel::browse()
{
    const QString k = ui_->targetKindCombo->currentData().toString();
    const QString file = QFileDialog::getOpenFileName(this, tr("A target picture"), QString(),
                                                      k == "svg" ? tr("SVG drawings (*.svg)") : tr("Images (*.png *.jpg *.jpeg *.bmp)"));
    if (!file.isEmpty())
        ui_->targetFileEdit->setText(file);
}

void OpticsPanel::applyTarget()
{
    if (!controller_ || scene_.empty())
        return;
    const json doc = document();
    const QString k = ui_->targetKindCombo->currentData().toString();
    // The target's size, for a pattern given as a fraction of it.
    double w = 0.3, h = 0.3;
    if (doc.contains("target") && doc["target"].contains("surface")) {
        w = doc["target"]["surface"].value("width", w);
        h = doc["target"]["surface"].value("height", h);
    }
    const double size = ui_->shapeSizeSpin->value() * std::min(w, h);
    json d;
    if (k == "text") {
        if (ui_->targetTextEdit->text().trimmed().isEmpty()) {
            status(tr("Type the text the light should write."));
            return;
        }
        d = {{"kind", "text"}, {"text", ui_->targetTextEdit->text().toStdString()}, {"font", "builtin"}, {"weight", "bold"}};
    } else if (k == "image" || k == "svg") {
        if (ui_->targetFileEdit->text().trimmed().isEmpty()) {
            status(tr("Choose the file."));
            return;
        }
        d = {{"kind", k.toStdString()}, {"path", ui_->targetFileEdit->text().toStdString()}};
    } else if (k == "shapes") {
        const QString shape = ui_->shapeCombo->currentData().toString();
        json s{{"type", shape.toStdString()}};
        if (shape == "disc")
            s["radius"] = 0.5 * size;
        else if (shape == "ring") {
            s["radius"] = 0.5 * size;
            s["width"] = 0.12 * size;
        } else if (shape == "rectangle") {
            s["size"] = {size, size};
        } else if (shape == "checker") {
            s["cells"] = 6;
        } else if (shape == "gaussian") {
            s["radius"] = 0.5 * size;
        }
        d = {{"kind", "shapes"}, {"shapes", json::array({s})}};
    } else {
        const int rows = ui_->gridRowsSpin->value(), columns = ui_->gridColumnsSpin->value();
        const double pitch = size / std::max(1, std::max(rows, columns));
        d = {{"kind", "grid"}, {"rows", rows}, {"columns", columns}, {"pitch", {pitch, pitch}}, {"radius", 0.15 * pitch}, {"power", 1.0}};
    }
    json processing = json::object();
    if (ui_->gammaSpin->value() != 1.0)
        processing["gamma"] = ui_->gammaSpin->value();
    if (ui_->floorSpin->value() > 0)
        processing["floor"] = ui_->floorSpin->value();
    if (ui_->backgroundSpin->value() > 0)
        processing["background"] = ui_->backgroundSpin->value();
    if (ui_->blurSpin->value() > 0)
        processing["blur"] = ui_->blurSpin->value();
    if (ui_->invertCheck->isChecked())
        processing["invert"] = true;
    if (!processing.empty())
        d["processing"] = processing;
    const QString which = ui_->targetChoiceCombo->currentData().toString();
    Status s = Status::success();
    if (which == "distribution")
        s = controller_->setScenePart(currentScene(), QStringLiteral("distribution"), d);
    else if (which.startsWith("targets/")) {
        json targets = doc.value("targets", json::object());
        targets[which.mid(8).toStdString()] = d;
        s = controller_->setScenePart(currentScene(), QStringLiteral("targets"), targets);
    } else
        s = Status::failure("this document has no target distribution to edit here (a spatial design's targets are its parts: the Scene tab)");
    if (!s)
        status(tr("The target was not changed: %1").arg(qs(s.message())));
    else
        status(tr("The target of '%1' is now made from %2 (one undoable step).").arg(currentScene(), ui_->targetKindCombo->currentText().toLower()));
}

void OpticsPanel::fillParameters()
{
    parameters_ = json::object();
    if (controller_ && !currentScene().isEmpty()) {
        auto p = controller_->parameters(currentScene());
        if (p)
            parameters_ = p.value();
    }
    const json& p = parameters_;
    auto setSpin = [&](QDoubleSpinBox* spin, const char* key, double scale) {
        spin->setEnabled(p.contains(key));
        if (p.contains(key))
            spin->setValue(p[key].get<double>() * scale);
    };
    auto setInt = [&](QSpinBox* spin, const char* key) {
        spin->setEnabled(p.contains(key));
        if (p.contains(key))
            spin->setValue(p[key].get<int>());
    };
    if (p.contains("material")) {
        const QString id = p["material"].is_string() ? qs(p["material"].get<std::string>()) : qs(p["material"].dump());
        const int i = ui_->materialCombo->findData(id);
        if (i >= 0)
            ui_->materialCombo->setCurrentIndex(i);
    }
    ui_->materialCombo->setEnabled(p.contains("materialKey"));
    ui_->materialLabel->setText(p.value("materialKey", std::string()) == "coating" ? tr("Mirror coating") : tr("Optical material"));
    setSpin(ui_->elementWidthSpin, "elementWidth", 1e3);
    setSpin(ui_->elementHeightSpin, "elementHeight", 1e3);
    setSpin(ui_->elementThicknessSpin, "elementThickness", 1e3);
    ui_->sourceKindCombo->setEnabled(p.contains("sourceKind"));
    if (p.contains("sourceKind"))
        ui_->sourceKindCombo->setCurrentIndex(std::max(0, ui_->sourceKindCombo->findData(qs(p["sourceKind"].get<std::string>()))));
    setSpin(ui_->sourcePowerSpin, "sourcePower", 1.0);
    setSpin(ui_->wavelengthSpin, "wavelength", 1e9);
    setSpin(ui_->sourceTiltSpin, "sourceTilt", 1.0);
    setSpin(ui_->targetDistanceSpin, "targetDistance", 1e3);
    setSpin(ui_->targetTiltSpin, "targetTilt", 1.0);
    setSpin(ui_->targetWidthSpin, "targetWidth", 1e3);
    setSpin(ui_->targetHeightSpin, "targetHeight", 1e3);
    if (p.contains("fidelity"))
        ui_->fidelityCombo->setCurrentIndex(std::max(0, ui_->fidelityCombo->findData(qs(p["fidelity"].get<std::string>()))));
    ui_->fidelityCombo->setEnabled(p.contains("fidelity"));
    setInt(ui_->raysSpin, "rays");
    setInt(ui_->nodesSpin, "nodes");
    setInt(ui_->targetCellsSpin, "targetCells");
    setInt(ui_->iterationsSpin, "surfaceIterations");
    setInt(ui_->correctionsSpin, "corrections");
}

void OpticsPanel::applyParameters()
{
    if (!controller_ || scene_.empty())
        return;
    // Only what was changed: a parameter read again unchanged is not sent (an angle read back as 19.9999 stays).
    json changed = json::object();
    auto differs = [&](const char* key, double value, double scale) {
        if (parameters_.contains(key) && std::abs(parameters_[key].get<double>() * scale - value) > 1e-9 * std::max(1.0, std::abs(value)))
            changed[key] = value / scale;
    };
    auto differsInt = [&](const char* key, int value) {
        if (parameters_.contains(key) && parameters_[key].get<int>() != value)
            changed[key] = value;
    };
    if (parameters_.contains("material")) {
        const QString id = ui_->materialCombo->currentData().toString();
        json m = id.startsWith('{') ? json::parse(id.toStdString()) : json(id.toStdString());
        if (m != parameters_["material"])
            changed["material"] = m;
    }
    differs("elementWidth", ui_->elementWidthSpin->value(), 1e3);
    differs("elementHeight", ui_->elementHeightSpin->value(), 1e3);
    differs("elementThickness", ui_->elementThicknessSpin->value(), 1e3);
    if (parameters_.contains("sourceKind") && qs(parameters_["sourceKind"].get<std::string>()) != ui_->sourceKindCombo->currentData().toString())
        changed["sourceKind"] = ui_->sourceKindCombo->currentData().toString().toStdString();
    differs("sourcePower", ui_->sourcePowerSpin->value(), 1.0);
    differs("wavelength", ui_->wavelengthSpin->value(), 1e9);
    differs("sourceTilt", ui_->sourceTiltSpin->value(), 1.0);
    differs("targetDistance", ui_->targetDistanceSpin->value(), 1e3);
    differs("targetTilt", ui_->targetTiltSpin->value(), 1.0);
    differs("targetWidth", ui_->targetWidthSpin->value(), 1e3);
    differs("targetHeight", ui_->targetHeightSpin->value(), 1e3);
    if (parameters_.contains("fidelity") && qs(parameters_["fidelity"].get<std::string>()) != ui_->fidelityCombo->currentData().toString())
        changed["fidelity"] = ui_->fidelityCombo->currentData().toString().toStdString();
    differsInt("rays", ui_->raysSpin->value());
    differsInt("nodes", ui_->nodesSpin->value());
    differsInt("targetCells", ui_->targetCellsSpin->value());
    differsInt("surfaceIterations", ui_->iterationsSpin->value());
    differsInt("corrections", ui_->correctionsSpin->value());
    if (changed.empty()) {
        status(tr("No parameter was changed."));
        return;
    }
    if (Status s = controller_->setParameters(currentScene(), changed); !s)
        status(tr("The design's parameters were not changed: %1").arg(qs(s.message())));
    else
        status(tr("%1 changed in '%2' (one undoable step).").arg(qs([&] {
                                                                   std::string list;
                                                                   for (const auto& [k, v] : changed.items())
                                                                       list += (list.empty() ? "" : ", ") + k;
                                                                   return list;
                                                               }()),
                                                               currentScene()));
}

bool OpticsPanel::startJob(const json& request, const QString& what, QString* why)
{
    auto fail = [&](const QString& text) {
        status(text);
        if (why)
            *why = text;
        return false;
    };
    if (!controller_)
        return fail(tr("The workspace has no session."));
    if (jobRunning())
        return fail(tr("A run is going on: wait for it or cancel it."));
    auto j = controller_->start(request);
    if (!j)
        return fail(tr("The run did not start: %1").arg(qs(j.message())));
    job_ = j.value();
    jobWhat_ = what;
    jobOperation_ = request.value("operation", std::string());
    jobScene_ = currentScene();
    ui_->progressBar->setValue(0);
    ui_->phaseLabel->setText(tr("%1: started").arg(what));
    ui_->cancelButton->setEnabled(true);
    for (QWidget* w : {static_cast<QWidget*>(ui_->designButton), static_cast<QWidget*>(ui_->forwardButton), static_cast<QWidget*>(ui_->analysisButton),
                       static_cast<QWidget*>(ui_->sensitivityButton)})
        w->setEnabled(false);
    status(tr("%1 is running as a job.").arg(what));
    poll_->start();
    return true;
}

void OpticsPanel::design()
{
    if (scene_.empty())
        return;
    json request{{"operation", "design"}, {"scene", currentScene().toStdString()}};
    if (const QString f = ui_->runFidelityCombo->currentData().toString(); !f.isEmpty())
        request["fidelity"] = f.toStdString();
    startJob(request, tr("The design of '%1'").arg(currentScene()), nullptr);
}

void OpticsPanel::forwardValidation(bool ofDesign)
{
    json request{{"operation", "forward"}};
    QString what;
    // The latest design's designed element, traced again on its own: an independent forward validation.
    if (ofDesign && !designId_.isEmpty() && controller_) {
        const QString designed = designId_;  // the design validated, whatever was run since
        auto full = controller_->result(designed, json::array({"scene"}));
        if (full && full.value().contains("scene")) {
            request["document"] = full.value()["scene"];
            what = tr("The forward validation of the design %1").arg(designed);
        } else if (full && full.value().contains("scenes") && full.value()["scenes"].is_object() && !full.value()["scenes"].empty()) {
            // A multi-condition design: the scene of the condition chosen in the View tab, else of the first.
            const json& scenes = full.value()["scenes"];
            const QString chosen = ui_->conditionCombo->currentData().toString();
            const std::string id = chosen.startsWith("condition:") && scenes.contains(chosen.mid(10).toStdString()) ? chosen.mid(10).toStdString()
                                                                                                                  : scenes.begin().key();
            request["document"] = scenes[id];
            what = tr("The forward validation of the design %1 under the condition '%2'").arg(designed, qs(id));
        }
    }
    if (!request.contains("document")) {
        if (scene_.empty())
            return;
        request["scene"] = currentScene().toStdString();
        what = tr("The forward simulation of '%1' as it is").arg(currentScene());
    }
    if (const QString f = ui_->runFidelityCombo->currentData().toString(); !f.isEmpty())
        request["fidelity"] = f.toStdString();
    startJob(request, what, nullptr);
}

void OpticsPanel::analyse()
{
    if (designId_.isEmpty()) {
        status(tr("Run a design first: the analysis reads its result."));
        return;
    }
    startJob({{"operation", "analysis"}, {"result", designId_.toStdString()}}, tr("The analysis of the design %1").arg(designId_), nullptr);
}

void OpticsPanel::sweep()
{
    if (designId_.isEmpty()) {
        status(tr("Run a design first: the sweep varies its result."));
        return;
    }
    json values = json::array();
    for (const QString& v : ui_->sensitivityValuesEdit->text().split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        bool ok = false;
        const double x = v.trimmed().toDouble(&ok);
        if (!ok) {
            status(tr("'%1' is not a number.").arg(v.trimmed()));
            return;
        }
        values.push_back(x);
    }
    if (values.empty()) {
        status(tr("Give the values to sweep, separated by commas."));
        return;
    }
    startJob({{"operation", "sensitivity"}, {"result", designId_.toStdString()},
              {"parameter", ui_->sensitivityParameterCombo->currentData().toString().toStdString()}, {"values", values}},
             tr("The sweep of %1").arg(ui_->sensitivityParameterCombo->currentData().toString()), nullptr);
}

void OpticsPanel::cancelJob()
{
    if (!controller_ || job_.isEmpty())
        return;
    if (Status s = controller_->cancel(job_); !s)
        status(tr("The run was not cancelled: %1").arg(qs(s.message())));
    else
        ui_->phaseLabel->setText(tr("Cancelling..."));
}

void OpticsPanel::pollJob()
{
    if (!controller_ || job_.isEmpty()) {
        poll_->stop();
        return;
    }
    const json j = controller_->job(job_);
    const std::string state = j.value("state", std::string());
    ui_->progressBar->setValue(int(std::lround(100.0 * j.value("progress", 0.0))));
    const std::string phase = j.value("phase", std::string());
    if (!phase.empty())
        ui_->phaseLabel->setText(tr("%1: %2").arg(jobWhat_, qs(phase)));
    if (state == "completed" && !j.value("resultIds", json::array()).empty()) {
        resultId_ = qs(j["resultIds"].back().get<std::string>());
        if (jobOperation_ == "design") {
            designId_ = resultId_;
            if (!jobScene_.isEmpty())
                designsByScene_.insert(jobScene_, designId_);
        }
        jobEnded(true, tr("%1 finished: result %2.").arg(jobWhat_, resultId_));
    } else if (state == "failed" || state == "cancelled" || state == "unknown") {
        jobEnded(false, state == "cancelled" ? tr("%1 was cancelled.").arg(jobWhat_)
                                             : tr("%1 failed: %2").arg(jobWhat_, qs(j.value("error", std::string("no reason given")))));
    }
}

void OpticsPanel::jobEnded(bool ok, const QString& message)
{
    poll_->stop();
    job_.clear();
    ui_->cancelButton->setEnabled(false);
    for (QWidget* w : {static_cast<QWidget*>(ui_->analysisButton), static_cast<QWidget*>(ui_->sensitivityButton)})
        w->setEnabled(true);
    for (QWidget* w : {static_cast<QWidget*>(ui_->designButton), static_cast<QWidget*>(ui_->forwardButton)})
        w->setEnabled(!scene_.empty());
    if (ok) {
        ui_->progressBar->setValue(100);
        showResult();
        // A new trace is shown at once in the current mode (an analysis or sweep keeps the view it reads).
        const std::string op = result_.value("operation", std::string());
        if (op == "design" || op == "forward") {
            QString why;
            if (!showView(ui_->viewCombo->currentData().toString(), &why) && !showView(QStringLiteral("engineering"), &why))
                ui_->phaseLabel->setText(why);
        }
    }
    status(message);
    emit runFinished(ok, message);
}

void OpticsPanel::showResult()
{
    result_ = json::object();
    if (!controller_ || resultId_.isEmpty())
        return;
    auto r = controller_->result(resultId_, json::array());
    if (!r) {
        status(tr("The result %1 could not be read: %2").arg(resultId_, qs(r.message())));
        return;
    }
    result_ = r.value();
    ui_->metricsTree->clear();
    json numbers = json::object();
    collectNumbers(result_.value("report", json::object()), "", numbers, 0);
    collectNumbers(result_.value("analysis", json::object()), "analysis", numbers, 0);
    collectNumbers(result_.value("sensitivity", json::object()), "sensitivity", numbers, 0);
    for (const auto& [k, v] : numbers.items()) {
        const QString value = v.is_array() ? tr("%1 before, %2 designed").arg(numberText(v[0].get<double>()), numberText(v[1].get<double>()))
                                           : numberText(v.get<double>());
        new QTreeWidgetItem(ui_->metricsTree, {qs(k), value});
    }
    ui_->metricsTree->resizeColumnToContents(0);
    result_["metrics"] = numbers;
    plotConvergence();
    // An analysis or a sweep is shown through the design it read: its conditions or cases are the design's.
    json cases = result_.value("report", json::object());
    if (const std::string op = result_.value("operation", std::string()); (op == "analysis" || op == "sensitivity") && !designId_.isEmpty())
        if (auto d = controller_->result(designId_, json::array()))
            cases = d.value().value("report", json::object());
    fillCases(cases);
}

void OpticsPanel::plotConvergence()
{
    PlotWidget& plot = *ui_->convergencePlot;
    plot.clear();
    const json report = result_.value("report", json::object());  // kept: convergenceOf points into it
    const json* c = convergenceOf(report);
    if (!c)
        return;
    const json iterations = c->value("iterations", json::array());
    QVector<double> x, score, ncc, efficiency;
    for (const json& it : iterations) {
        x << it.value("iteration", 0);
        score << it.value("score", 0.0);
        ncc << it.value("metrics", json::object()).value("ncc", 0.0);
        efficiency << it.value("efficiency", 0.0);
    }
    if (x.size() >= 2) {
        plot.setCurve(x, ncc, tr("Convergence of the forward-validated corrections"), tr("corrected iteration"), tr("value"));
        plot.addCurve(x, score, tr("score"), QColor(0xd9, 0x5f, 0x02));
        plot.addCurve(x, efficiency, tr("efficiency"), QColor(0x1b, 0x9e, 0x77));
        plot.setMarkers({double(c->value("best", 0))});
        return;
    }
    // One iteration: the transport solver's own convergence (its L1 error per iteration).
    if (iterations.empty())
        return;
    const json rows = iterations[0].value("transport", json::object()).value("history", json::object()).value("rows", json::array());
    QVector<double> it, l1;
    for (const json& r : rows)
        if (r.is_array() && r.size() >= 2) {
            it << r[0].get<double>();
            l1 << r[1].get<double>();
        }
    if (!it.isEmpty())
        plot.setCurve(it, l1, tr("Convergence of the transport map"), tr("iteration"), tr("L1 error of the transported density"));
}

void OpticsPanel::fillCases(const json& report)
{
    ui_->conditionCombo->clear();
    for (const json& c : report.value("conditions", json::array()))
        if (c.is_object() && c.contains("id"))
            ui_->conditionCombo->addItem(tr("Condition '%1'").arg(qs(c["id"].get<std::string>())), QStringLiteral("condition:") + qs(c["id"].get<std::string>()));
    for (const json& c : report.value("cases", json::array()))
        if (c.is_object() && c.contains("id"))
            ui_->conditionCombo->addItem(tr("Case '%1'").arg(qs(c["id"].get<std::string>())), QStringLiteral("variant:") + qs(c["id"].get<std::string>()));
    ui_->conditionCombo->setEnabled(ui_->conditionCombo->count() > 0);
}

json OpticsPanel::viewOptions() const
{
    json o{{"case", ui_->caseCombo->currentData().toString().toStdString()}, {"exposure", ui_->exposureSpin->value()}};
    if (ui_->exaggerationSpin->value() > 0)
        o["exaggeration"] = ui_->exaggerationSpin->value();
    const QString c = ui_->conditionCombo->currentData().toString();
    if (c.startsWith("condition:"))
        o["condition"] = c.mid(10).toStdString();
    else if (c.startsWith("variant:"))
        o["variant"] = c.mid(8).toStdString();
    return o;
}

bool OpticsPanel::showView(const QString& which, QString* why)
{
    auto fail = [&](const QString& text) {
        if (why)
            *why = text;
        status(text);
        return false;
    };
    if (!controller_)
        return fail(tr("The workspace has no session."));
    if (resultId_.isEmpty())
        return fail(tr("Run a design or a forward simulation first: a view shows a result."));
    json options = viewOptions();
    // A design's result is shown in its own trace; an analysis or sweep is shown through the run it read.
    QString shownId = resultId_;
    if (const std::string op = result_.value("operation", std::string()); (op == "analysis" || op == "sensitivity") && result_.contains("input")) {
        const json input = result_["input"];
        if (input.is_object() && input.contains("result") && input["result"].is_string())
            shownId = qs(input["result"].get<std::string>());
    }
    auto v = controller_->view(shownId, which, options);
    if (!v && options.value("case", std::string()) != "final") {
        options["case"] = "final";
        v = controller_->view(shownId, which, options);
    }
    if (!v)
        return fail(tr("The %1 view could not be shown: %2").arg(which, qs(v.message())));
    const auto& view = *v.value();
    view_ = view.summary;
    if (controller_->visualization()) {
        auto shown = controller_->showInViewport(view);
        if (!shown)
            return fail(tr("The %1 view could not be drawn: %2").arg(which, qs(shown.message())));
    }
    shownScene_ = currentScene();
    const int i = ui_->viewCombo->findData(which);
    if (i >= 0 && ui_->viewCombo->currentIndex() != i)
        ui_->viewCombo->setCurrentIndex(i);
    // The heat map or the picture beside the viewport.
    picture_ = QImage();
    ui_->heatmapWidget->clear();
    ui_->intendedWidget->clear();
    ui_->pictureLabel->clear();
    if (!view.picture.empty()) {
        picture_ = QImage(view.picture.rgb.data(), view.picture.width, view.picture.height, 3 * view.picture.width, QImage::Format_RGB888).copy();
        ui_->pictureLabel->setPixmap(QPixmap::fromImage(picture_.scaled(std::max(240, ui_->imageStack->width()), std::max(200, ui_->imageStack->height()),
                                                                        Qt::KeepAspectRatio, Qt::SmoothTransformation)));
        ui_->imageStack->setCurrentWidget(ui_->pictureLabel);
    } else if (view.heatmap) {
        namespace vis = resonant::visualization;
        vis::ColorScale scale;
        scale.colorMap = "viridis";
        double lo = 0, hi = 0;
        for (std::size_t t = 0; t < view.heatmap->tupleCount(); ++t)
            hi = std::max(hi, view.heatmap->real(0, t));
        scale.automaticRange = false;
        scale.minimum = lo;
        scale.maximum = hi > 0 ? hi : 1.0;
        if (const vis::ColorMap* map = vis::findColorMap("viridis")) {
            (void)ui_->heatmapWidget->setDataset(view.heatmap, 0, scale, *map);
            // A design's irradiance beside the distribution it was designed for (relative, peak 1).
            if (view.intendedHeatmap) {
                vis::ColorScale relative = scale;
                relative.minimum = 0.0;
                relative.maximum = 1.0;
                (void)ui_->intendedWidget->setDataset(view.intendedHeatmap, 0, relative, *map);
            }
        }
        for (QWidget* w : {static_cast<QWidget*>(ui_->intendedWidget), static_cast<QWidget*>(ui_->intendedTitle)})
            w->setVisible(view.intendedHeatmap != nullptr);
        ui_->heatmapTitle->setText(view.intendedHeatmap ? tr("Calculated irradiance") : tr("Irradiance"));
        ui_->heatmapTitle->setVisible(true);
        ui_->imageStack->setCurrentWidget(ui_->heatmapPage);
    } else {
        // Nothing beside the viewport: no captions over empty maps.
        for (QWidget* w : {static_cast<QWidget*>(ui_->intendedWidget), static_cast<QWidget*>(ui_->intendedTitle),
                           static_cast<QWidget*>(ui_->heatmapTitle)})
            w->setVisible(false);
        ui_->imageStack->setCurrentWidget(ui_->heatmapPage);
    }
    ui_->viewSummaryTree->clear();
    for (const json& q : view_.value("quantities", json::array()))
        new QTreeWidgetItem(ui_->viewSummaryTree, {qs(q.value("name", std::string())),
                                                   QStringLiteral("%1 %2").arg(numberText(q.value("value", 0.0)), qs(q.value("unit", std::string())))});
    for (const json& n : view_.value("notes", json::array()))
        new QTreeWidgetItem(ui_->viewSummaryTree, {tr("note"), qs(n.get<std::string>())});
    ui_->viewSummaryTree->resizeColumnToContents(0);
    status(tr("%1 of %2: %3").arg(qs(view_.value("title", std::string())), shownId, qs(view_.value("case", std::string()))));
    return true;
}

void OpticsPanel::exportResult()
{
    if (!controller_ || resultId_.isEmpty()) {
        status(tr("There is no result to export."));
        return;
    }
    const QString folder = QFileDialog::getExistingDirectory(this, tr("Export the result into"));
    if (folder.isEmpty())
        return;
    auto e = controller_->exportResult(resultId_, folder, {});
    if (!e)
        status(tr("The result was not exported: %1").arg(qs(e.message())));
    else
        status(tr("%1 files written into %2.").arg(e.value().value("files", json::array()).size()).arg(folder));
}

bool OpticsPanel::runDemoStep(const std::string& what, const json& p, QString* why)
{
    auto fail = [&](const QString& text) {
        status(text);
        if (why)
            *why = text;
        return false;
    };
    if (!controller_)
        return fail(tr("The workspace has no session."));
    if (p.contains("tab"))
        showTab(qs(p["tab"].get<std::string>()));
    if (what == "optics.scene") {
        // Keep or restore a configuration, then change its parameters or a member: each one undoable step.
        QString name = qs(p.value("name", std::string()));
        if (p.contains("example")) {
            const QString example = qs(p["example"].get<std::string>());
            if (name.isEmpty())
                name = example.section(QLatin1Char('-'), 0, 0).toUpper();
            selectExample(example);
            if (Status s = controller_->keepExample(name, example, qs(p.value("selected", std::string()))); !s)
                return fail(tr("The configuration '%1' was not kept: %2").arg(example, qs(s.message())));
        }
        if (!name.isEmpty() && !selectScene(name))
            return fail(tr("The project keeps no scene '%1'.").arg(name));
        if (currentScene().isEmpty())
            return fail(tr("No scene is kept: name a configuration."));
        if (p.contains("parameters")) {
            if (Status s = controller_->setParameters(currentScene(), p["parameters"]); !s)
                return fail(tr("The parameters were not changed: %1").arg(qs(s.message())));
            selectScene(currentScene());
        }
        if (p.contains("part")) {
            if (Status s = controller_->setScenePart(currentScene(), qs(p["part"].get<std::string>()), p.value("value", json())); !s)
                return fail(tr("'%1' was not changed: %2").arg(qs(p["part"].get<std::string>()), qs(s.message())));
            selectScene(currentScene());
        }
        status(tr("'%1' is kept in the project as the engine reads it.").arg(currentScene()));
        emit runFinished(true, statusText());
        return true;
    }
    if (what == "optics.design" || what == "optics.forward") {
        if (p.contains("scene") && !selectScene(qs(p["scene"].get<std::string>())))
            return fail(tr("The project keeps no scene '%1'.").arg(qs(p["scene"].get<std::string>())));
        if (p.contains("fidelity")) {
            const int i = ui_->runFidelityCombo->findData(qs(p["fidelity"].get<std::string>()));
            if (i < 0)
                return fail(tr("fidelity: preview, standard or high"));
            ui_->runFidelityCombo->setCurrentIndex(i);
        }
        const QString before = job_;
        if (what == "optics.design")
            design();
        else
            forwardValidation(p.value("of", std::string("design")) != "scene");  // "scene": the scene as it is
        if (job_.isEmpty() || job_ == before)
            return fail(statusText());
        return true;
    }
    if (what == "optics.analysis") {
        const std::string op = p.value("operation", std::string("analysis"));
        if (designId_.isEmpty())
            return fail(tr("Run a design first: the analysis reads its result."));
        json request{{"operation", op}, {"result", designId_.toStdString()}};
        for (const char* k : {"parameter", "values", "map", "inset", "spots", "radius", "sweepRays"})
            if (p.contains(k))
                request[k] = p[k];
        QString w;
        if (!startJob(request, op == "sensitivity" ? tr("The sweep of %1").arg(qs(p.value("parameter", std::string()))) : tr("The analysis of the design %1").arg(designId_),
                      &w))
            return fail(w);
        return true;
    }
    if (what == "optics.view") {
        const QString which = qs(p.value("view", std::string("engineering")));
        // Another scene's latest design in this session, shown again (the flagship's montage).
        if (p.contains("scene")) {
            const QString name = qs(p["scene"].get<std::string>());
            const auto design = designsByScene_.constFind(name);
            if (design == designsByScene_.constEnd())
                return fail(tr("The scene '%1' has no design in this session: design it first.").arg(name));
            if (!selectScene(name))
                return fail(tr("The project keeps no scene '%1'.").arg(name));
            resultId_ = designId_ = design.value();
            showResult();
        }
        if (p.contains("case"))
            ui_->caseCombo->setCurrentIndex(std::max(0, ui_->caseCombo->findData(qs(p["case"].get<std::string>()))));
        if (p.contains("exposure"))
            ui_->exposureSpin->setValue(p["exposure"].get<double>());
        if (p.contains("exaggeration"))
            ui_->exaggerationSpin->setValue(p["exaggeration"].get<double>());
        if (p.contains("condition") || p.contains("variant")) {
            const QString key = p.contains("condition") ? QStringLiteral("condition:") + qs(p["condition"].get<std::string>())
                                                        : QStringLiteral("variant:") + qs(p["variant"].get<std::string>());
            const int i = ui_->conditionCombo->findData(key);
            if (i < 0)
                return fail(tr("The result has no %1.").arg(key));
            ui_->conditionCombo->setCurrentIndex(i);
        }
        showTab(QStringLiteral("View"));
        QString w;
        if (!showView(which, &w))
            return fail(w);
        emit runFinished(true, statusText());
        return true;
    }
    return fail(tr("unknown optics step '%1'").arg(qs(what)));
}

json OpticsPanel::stepOutcome(const std::string& what) const
{
    json out{{"status", statusText().toStdString()}, {"scene", currentScene().toStdString()},
             {"provenance", "computed (geometric optics: a Monte Carlo trace of the stated scene; nothing measured)"}};
    if (what == "optics.scene") {
        out["kind"] = scene_.value("document", json::object()).value("format", std::string());
        out["origin"] = scene_.value("origin", std::string());
        out["parameters"] = parameters_;
        return out;
    }
    if (what == "optics.view") {
        out["view"] = view_.value("view", std::string());
        json q = json::object();
        for (const json& x : view_.value("quantities", json::array()))
            q[x.value("name", std::string())] = x.value("value", 0.0);
        out["quantities"] = q;
        out["datasets"] = view_.value("datasets", json::array());
        if (!picture_.isNull())
            out["picture"] = {{"width", picture_.width()}, {"height", picture_.height()}};
        return out;
    }
    out["resultId"] = resultId_.toStdString();
    out["designId"] = designId_.toStdString();
    out["operation"] = result_.value("operation", std::string());
    out["metrics"] = result_.value("metrics", json::object());
    return out;
}
