#include "LumaMainWindow.h"

#include "ui_LumaMainWindow.h"

#include "CapabilityMatrix.h"
#include "DesignWorkspace.h"
#include "DiffractiveWorkspace.h"
#include "FabricationWorkspace.h"
#include "HybridWorkspace.h"
#include "AdvancedWorkspace.h"
#include "LaboratoryWindow.h"
#include "DocumentationWindow.h"
#include "ExampleGallery.h"
#include "HomeScreen.h"
#include "LumaAboutDialog.h"
#include "LumaMark.h"
#include "LumaPaths.h"
#include "LumaPreferencesDialog.h"
#include "LumaPreferencesStore.h"
#include "LumaProjectController.h"
#include "SceneWindow.h"
#include "DemoStudioWindow.h"
#include "ExperimentWorkspace.h"
#include "LumaTheme.h"
#include "LumaVersion.h"
#include "PlaygroundWindow.h"

#include "foundation/Log.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QLabel>
#include <QSettings>
#include <QStatusBar>

namespace lumaforge {

namespace {

const QString kGeometry = QStringLiteral("window/geometry");

}  // namespace

LumaMainWindow::LumaMainWindow(QWidget* parent)
    : QMainWindow(parent), ui_(std::make_unique<Ui::LumaMainWindow>()), controller_(new LumaProjectController(this))
{
    ui_->setupUi(this);
    setWindowIcon(LumaMark::icon());
    home_ = new HomeScreen;
    gallery_ = new ExampleGallery;
    workspace_ = new DesignWorkspace(controller_);
    diffractive_ = new DiffractiveWorkspace(controller_);
    hybrid_ = new HybridWorkspace(controller_);
    ui_->pages->addWidget(home_);
    ui_->pages->addWidget(gallery_);
    ui_->pages->addWidget(workspace_);
    ui_->pages->addWidget(diffractive_);
    ui_->pages->addWidget(hybrid_);
    physics_ = new QLabel(QStringLiteral("Geometric optics"));
    physics_->setToolTip(QString::fromStdString(physicsStatement()));
    setLumaRole(physics_, "caption");
    statusBar()->addPermanentWidget(physics_);

    chooseOpenPath = [this] {
        return QFileDialog::getOpenFileName(this, QStringLiteral("Open a LumaForge project"), defaultProjectDirectory(QString::fromStdString(preferences_.projectFolder)),
                                            QStringLiteral("LumaForge projects (*.lumaforge lumaforge.json);;All files (*)"));
    };
    chooseSavePath = [this](bool folder) {
        const QString base = QDir(defaultProjectDirectory(QString::fromStdString(preferences_.projectFolder)))
                                 .filePath(QString::fromStdString(controller_->project().info.name));
        QDir().mkpath(QFileInfo(base).absolutePath());
        if (folder)
            return QFileDialog::getSaveFileName(this, QStringLiteral("Save as a project folder"), base, QString(), nullptr,
                                                QFileDialog::ShowDirsOnly);
        QString file = QFileDialog::getSaveFileName(this, QStringLiteral("Save the project"), base + QStringLiteral(".lumaforge"),
                                                    QStringLiteral("LumaForge projects (*.lumaforge)"));
        if (!file.isEmpty() && !file.endsWith(QStringLiteral(".lumaforge")))
            file += QStringLiteral(".lumaforge");
        return file;
    };
    askToSave = [this] {
        return QMessageBox::question(this, QStringLiteral("Save your changes?"),
                                     QStringLiteral("\"%1\" has changes that are not saved.").arg(QString::fromStdString(controller_->project().info.name)),
                                     QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    };
    askName = [this](const QString& current) {
        bool ok = false;
        const QString name = QInputDialog::getText(this, QStringLiteral("Rename the design"), QStringLiteral("Name"), QLineEdit::Normal, current, &ok);
        return ok ? name : QString();
    };

    connect(ui_->actionNew, &QAction::triggered, this, [this] { newDesign(); });
    connect(ui_->actionNewDiffractive, &QAction::triggered, this, [this] { newDesign(QStringLiteral("diffractive")); });
    connect(ui_->actionNewHologram, &QAction::triggered, this, [this] { newDesign(QStringLiteral("hologram")); });
    connect(ui_->actionNewHybrid, &QAction::triggered, this, [this] { newDesign(QStringLiteral("hybrid")); });
    connect(ui_->actionPlayground, &QAction::triggered, this, &LumaMainWindow::showPlayground);
    connect(ui_->actionFabrication, &QAction::triggered, this, &LumaMainWindow::showFabrication);
    connect(ui_->actionLaboratory, &QAction::triggered, this, &LumaMainWindow::showLaboratory);
    connect(ui_->actionAdvancedWorkspace, &QAction::triggered, this, &LumaMainWindow::showAdvancedWorkspace);
    connect(ui_->actionOpen, &QAction::triggered, this, [this] {
        const QString path = chooseOpenPath ? chooseOpenPath() : QString();
        if (!path.isEmpty())
            openProject(path);
    });
    connect(ui_->actionOpenExample, &QAction::triggered, this, [this] { showPage(Page::Examples); });
    connect(ui_->actionSave, &QAction::triggered, this, [this] { save(); });
    connect(ui_->actionSaveAs, &QAction::triggered, this, [this] { saveAs(false); });
    connect(ui_->actionSaveFolder, &QAction::triggered, this, [this] { saveAs(true); });
    connect(ui_->actionDuplicate, &QAction::triggered, this, [this] {
        if (controller_->duplicate())
            statusBar()->showMessage(QStringLiteral("This is now an unsaved copy with a new identity."), 6000);
    });
    connect(ui_->actionRecordRevision, &QAction::triggered, this, [this] {
        bool ok = true;
        QString summary;
        if (interactive_)
            summary = QInputDialog::getText(this, QStringLiteral("Record a revision"), QStringLiteral("What changed?"), QLineEdit::Normal, QString(), &ok);
        if (!ok)
            return;
        const auto r = controller_->call("revisions.create", {{"summary", summary.toStdString()}});
        if (!r.is_null())
            statusBar()->showMessage(QStringLiteral("Recorded revision %1.").arg(QString::fromStdString(r.value("id", std::string()))), 6000);
    });
    connect(ui_->actionClose, &QAction::triggered, this, [this] { closeDesign(); });
    connect(ui_->actionQuit, &QAction::triggered, this, &QWidget::close);
    connect(ui_->actionRename, &QAction::triggered, this, [this] {
        if (!controller_->hasProject())
            return;
        const QString name = askName ? askName(QString::fromStdString(controller_->project().info.name)) : QString();
        if (!name.trimmed().isEmpty())
            controller_->call("project.rename", {{"name", name.trimmed().toStdString()}});
    });
    connect(ui_->actionPreferences, &QAction::triggered, this, &LumaMainWindow::showPreferences);
    connect(ui_->actionHome, &QAction::triggered, this, [this] { showPage(Page::Home); });
    connect(ui_->actionExamples, &QAction::triggered, this, [this] { showPage(Page::Examples); });
    connect(ui_->actionWorkspace, &QAction::triggered, this, [this] { showPage(Page::Workspace); });
    connect(ui_->actionAdvancedMode, &QAction::toggled, this, [this](bool on) {
        if (preferences_.advancedMode == on)
            return;
        LumaPreferences p = preferences_;
        p.advancedMode = on;
        applyPreferences(p);
        saveLumaPreferences(p);
    });
    connect(ui_->actionGuide, &QAction::triggered, this, [this] { showGuide(); });
    connect(ui_->actionCapabilities, &QAction::triggered, this, [this] { showGuide(QStringLiteral("CAPABILITIES.md")); });
    connect(ui_->actionAbout, &QAction::triggered, this, &LumaMainWindow::showAbout);
    connect(ui_->actionSimulate, &QAction::triggered, this, [this] {
        if (controller_->startSimulation())
            statusBar()->showMessage(QStringLiteral("Simulating the light…"));
    });
    connect(ui_->actionCancelSimulation, &QAction::triggered, controller_, &LumaProjectController::cancelSimulation);
    connect(ui_->actionScene, &QAction::triggered, this, &LumaMainWindow::showScene);
    connect(ui_->actionExperiments, &QAction::triggered, this, &LumaMainWindow::showExperiments);
    connect(ui_->actionDemoStudio, &QAction::triggered, this, &LumaMainWindow::showDemoStudio);
    connect(workspace_, &DesignWorkspace::showSceneRequested, this, &LumaMainWindow::showScene);
    connect(controller_, &LumaProjectController::simulationStarted, this, &LumaMainWindow::refreshActions);
    connect(controller_, &LumaProjectController::simulationFinished, this, [this](bool ok, const QString& message) {
        refreshActions();
        statusBar()->showMessage(ok ? QStringLiteral("Simulation finished.") : message, 6000);
    });

    connect(home_, &HomeScreen::newDesignRequested, this, [this] { newDesign(); });
    connect(home_, &HomeScreen::examplesRequested, this, [this] { showPage(Page::Examples); });
    connect(home_, &HomeScreen::openRequested, ui_->actionOpen, &QAction::trigger);
    connect(home_, &HomeScreen::learnRequested, this, [this] { showGuide(QStringLiteral("GETTING_STARTED.md")); });
    connect(home_, &HomeScreen::demoStudioRequested, this, &LumaMainWindow::showDemoStudio);
    connect(home_, &HomeScreen::diffractiveRequested, this, [this] { newDesign(QStringLiteral("diffractive")); });
    connect(home_, &HomeScreen::hologramRequested, this, [this] { newDesign(QStringLiteral("hologram")); });
    connect(home_, &HomeScreen::hybridRequested, this, [this] { newDesign(QStringLiteral("hybrid")); });
    connect(hybrid_, &HybridWorkspace::homeRequested, this, [this] { showPage(Page::Home); });
    connect(hybrid_, &HybridWorkspace::saveRequested, this, [this] { save(); });
    connect(home_, &HomeScreen::experimentRequested, this, &LumaMainWindow::showLaboratory);
    connect(home_, &HomeScreen::playgroundRequested, this, &LumaMainWindow::showPlayground);
    connect(diffractive_, &DiffractiveWorkspace::homeRequested, this, [this] { showPage(Page::Home); });
    connect(diffractive_, &DiffractiveWorkspace::saveRequested, this, [this] { save(); });
    connect(diffractive_, &DiffractiveWorkspace::playgroundRequested, this, &LumaMainWindow::showPlayground);
    connect(diffractive_, &DiffractiveWorkspace::fabricationRequested, this, &LumaMainWindow::showFabrication);
    connect(diffractive_, &DiffractiveWorkspace::laboratoryRequested, this, &LumaMainWindow::showLaboratory);
    connect(diffractive_, &DiffractiveWorkspace::advancedRequested, this, &LumaMainWindow::showAdvancedWorkspace);
    connect(home_, &HomeScreen::recentRequested, this, [this](const QString& path) { openProject(path); });
    connect(home_, &HomeScreen::clearRecentRequested, this, [this] {
        clearRecentProjects();
        refreshRecent();
    });
    connect(gallery_, &ExampleGallery::homeRequested, this, [this] { showPage(Page::Home); });
    connect(gallery_, &ExampleGallery::openRequested, this, [this](const QString& id) { openExample(id); });
    connect(workspace_, &DesignWorkspace::homeRequested, this, [this] { showPage(Page::Home); });
    connect(workspace_, &DesignWorkspace::saveRequested, this, [this] { save(); });
    connect(workspace_, &DesignWorkspace::renameRequested, ui_->actionRename, &QAction::trigger);
    connect(controller_, &LumaProjectController::changed, this, [this] {
        refreshTitle();
        refreshActions();
        if (page() == Page::Diffractive && controller_->hasProject())
            diffractive_->refresh();  // a change from the automation API shows here
        if (page() == Page::Hybrid && controller_->hasProject())
            hybrid_->refresh();
    });
    connect(controller_, &LumaProjectController::failed, this, &LumaMainWindow::reportError);

    applyPreferences(loadLumaPreferences());
    restoreGeometry(QSettings().value(kGeometry).toByteArray());
    refreshRecent();
    refreshTitle();
    refreshActions();
    showPage(Page::Home);
    statusBar()->showMessage(QStringLiteral("Welcome to LumaForge."), 4000);
}

LumaMainWindow::~LumaMainWindow() = default;

LumaMainWindow::Page LumaMainWindow::page() const
{
    QWidget* w = ui_->pages->currentWidget();
    return w == gallery_       ? Page::Examples
           : w == workspace_   ? Page::Workspace
           : w == diffractive_ ? Page::Diffractive
           : w == hybrid_      ? Page::Hybrid
                               : Page::Home;
}

void LumaMainWindow::showPage(Page page)
{
    if ((page == Page::Workspace || page == Page::Diffractive || page == Page::Hybrid) && !controller_->hasProject())
        page = Page::Home;
    // A project's workspace is the one of its kind.
    if (page == Page::Workspace || page == Page::Diffractive || page == Page::Hybrid)
        page = controller_->hybridKind() ? Page::Hybrid : controller_->diffractiveKind() ? Page::Diffractive : Page::Workspace;
    if (page == Page::Home)
        refreshRecent();
    if (page == Page::Diffractive)
        diffractive_->refresh();
    if (page == Page::Hybrid)
        hybrid_->refresh();
    ui_->pages->setCurrentWidget(page == Page::Examples      ? static_cast<QWidget*>(gallery_)
                                 : page == Page::Workspace   ? static_cast<QWidget*>(workspace_)
                                 : page == Page::Diffractive ? static_cast<QWidget*>(diffractive_)
                                 : page == Page::Hybrid      ? static_cast<QWidget*>(hybrid_)
                                                             : static_cast<QWidget*>(home_));
    refreshActions();
}

bool LumaMainWindow::maybeSave()
{
    if (!controller_->hasProject() || !controller_->modified())
        return true;
    const QMessageBox::StandardButton answer = askToSave ? askToSave() : QMessageBox::Cancel;
    if (answer == QMessageBox::Cancel)
        return false;
    if (answer == QMessageBox::Save)
        return save();
    return true;
}

bool LumaMainWindow::newDesign(const QString& kind)
{
    if (!maybeSave())
        return false;
    if (!controller_->newProject({}, kind))
        return false;
    showPage(Page::Workspace);
    if (controller_->projectKind() == QStringLiteral("hologram")) {
        // A hologram starts at its picture: the goal (a picture) is chosen already.
        diffractive_->showStep(DiffractiveWorkspace::Conditions);
        statusBar()->showMessage(QStringLiteral("A new hologram. Choose the picture the light should draw, then calculate it."), 6000);
        return true;
    }
    if (controller_->hybridKind()) {
        statusBar()->showMessage(QStringLiteral("A new hybrid assembly: a laser, a grating and a lens. Change them, then simulate."), 6000);
        return true;
    }
    if (controller_->diffractiveKind()) {
        diffractive_->showStep(DiffractiveWorkspace::Goal);
        statusBar()->showMessage(QStringLiteral("A new diffractive surface. Start by choosing what the light should do."), 6000);
        return true;
    }
    workspace_->showStage(1);
    statusBar()->showMessage(QStringLiteral("A new design. Start by telling LumaForge what the light should create."), 6000);
    return true;
}

bool LumaMainWindow::openProject(const QString& path)
{
    if (!maybeSave())
        return false;
    if (!controller_->openProject(path)) {
        if (!QFileInfo::exists(path)) {
            removeRecentProject(path);
            refreshRecent();
        }
        return false;
    }
    if (!controller_->path().isEmpty())
        rememberPath(path);  // an example opened by its path is an untitled copy
    showPage(Page::Workspace);
    QString message = QStringLiteral("Opened %1.").arg(QFileInfo(path).fileName());
    for (const std::string& note : controller_->service().loadNotes()) {
        QString sentence = QString::fromStdString(note);
        if (!sentence.isEmpty())
            sentence[0] = sentence[0].toUpper();
        message += QStringLiteral(" ") + sentence + QStringLiteral(".");
    }
    statusBar()->showMessage(message, 8000);
    return true;
}

bool LumaMainWindow::openExample(const QString& id)
{
    if (!maybeSave())
        return false;
    if (!controller_->openExample(id))
        return false;
    showPage(Page::Workspace);
    statusBar()->showMessage(QStringLiteral("This is your own copy of the example; the original is unchanged."), 6000);
    return true;
}

bool LumaMainWindow::save()
{
    if (!controller_->hasProject())
        return false;
    if (controller_->path().isEmpty())
        return saveAs(false);
    const bool folder = QFileInfo(controller_->path()).isDir();
    if (!controller_->save({}, folder))
        return false;
    rememberPath(controller_->path());
    statusBar()->showMessage(QStringLiteral("Saved %1.").arg(QFileInfo(controller_->path()).fileName()), 5000);
    return true;
}

bool LumaMainWindow::saveAs(bool folder)
{
    if (!controller_->hasProject())
        return false;
    const QString path = chooseSavePath ? chooseSavePath(folder) : QString();
    if (path.isEmpty())
        return false;
    if (!controller_->save(path, folder))
        return false;
    rememberPath(path);
    statusBar()->showMessage(QStringLiteral("Saved %1.").arg(QFileInfo(path).fileName()), 5000);
    return true;
}

bool LumaMainWindow::closeDesign()
{
    if (!maybeSave())
        return false;
    controller_->close();
    showPage(Page::Home);
    return true;
}

void LumaMainWindow::applyPreferences(const LumaPreferences& preferences)
{
    const bool themeChanged = preferences.theme != preferences_.theme || currentLumaTheme() != QString::fromStdString(preferences.theme);
    preferences_ = preferences;
    controller_->service().setPreferences(preferences);
    if (themeChanged)
        if (auto* app = qobject_cast<QApplication*>(QCoreApplication::instance()))
            applyLumaTheme(*app, QString::fromStdString(preferences.theme));
    const QString examples = examplesDirectory(QString::fromStdString(preferences.examplesFolder));
    controller_->service().setExamplesRoot(examples.toStdString());
    controller_->service().setDemosRoot(demosDirectory().toStdString());
    controller_->service().setFabricationLibraryDirectory(fabricationLibraryDirectory().toStdString());
    gallery_->setLibrary(examples);
    workspace_->setUnits(QString::fromStdString(preferences.units));
    workspace_->setAdvancedMode(preferences.advancedMode);
    {
        const QSignalBlocker block(ui_->actionAdvancedMode);
        ui_->actionAdvancedMode->setChecked(preferences.advancedMode);
    }
    refreshRecent();
}

void LumaMainWindow::showPreferences()
{
    LumaPreferencesDialog dialog(preferences_, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const LumaPreferences chosen = dialog.preferences();
    saveLumaPreferences(chosen);
    applyPreferences(chosen);
    statusBar()->showMessage(QStringLiteral("Preferences saved."), 4000);
}

void LumaMainWindow::showGuide(const QString& document)
{
    if (!guide_) {
        guide_ = new DocumentationWindow(documentationDirectory(), this);
        guide_->setAttribute(Qt::WA_DeleteOnClose);
        guide_->resize(1000, 720);
    }
    if (!document.isEmpty())
        guide_->showDocument(document);
    guide_->show();
    guide_->raise();
    guide_->activateWindow();
}

void LumaMainWindow::showAbout()
{
    LumaAboutDialog dialog(this);
    dialog.exec();
}

void LumaMainWindow::closeEvent(QCloseEvent* event)
{
    if (!maybeSave()) {
        event->ignore();
        return;
    }
    QSettings().setValue(kGeometry, saveGeometry());
    if (guide_)
        guide_->close();
    resonant::logInfo("lumaforge", "closing");
    event->accept();
}

void LumaMainWindow::reportError(const QString& message)
{
    lastError_ = message;
    statusBar()->showMessage(message, 10000);
    if (interactive_ && isVisible())
        QMessageBox::warning(this, QStringLiteral("LumaForge"), message);
}

void LumaMainWindow::refreshTitle()
{
    if (!controller_->hasProject()) {
        setWindowTitle(QString::fromLatin1(kLumaForgeName));
        setWindowModified(false);
        return;
    }
    setWindowTitle(QString::fromStdString(controller_->project().info.name) + QStringLiteral("[*] — ") + QString::fromLatin1(kLumaForgeName));
    setWindowModified(controller_->modified());
}

void LumaMainWindow::refreshRecent()
{
    const QStringList recent = recentProjects();
    home_->setRecentProjects(recent);
    ui_->recentMenu->clear();
    for (const QString& path : recent) {
        QAction* a = ui_->recentMenu->addAction(QFileInfo(path).fileName());
        a->setToolTip(path);
        a->setEnabled(QFileInfo::exists(path));
        connect(a, &QAction::triggered, this, [this, path] { openProject(path); });
    }
    ui_->recentMenu->setEnabled(!recent.isEmpty());
}

void LumaMainWindow::refreshActions()
{
    const bool open = controller_->hasProject();
    const bool hybrid = open && controller_->hybridKind();
    const bool diffractive = open && (controller_->diffractiveKind() || hybrid);
    for (QAction* a : {ui_->actionSave, ui_->actionSaveAs, ui_->actionSaveFolder, ui_->actionDuplicate, ui_->actionRecordRevision, ui_->actionClose,
                       ui_->actionRename, ui_->actionWorkspace})
        a->setEnabled(open);
    // The geometric simulation, the 3D setup and the studies are a refractive or reflective
    // design's; a diffractive surface is calculated in its own workspace.
    for (QAction* a : {ui_->actionScene, ui_->actionExperiments})
        a->setEnabled(open && !diffractive);
    ui_->actionSimulate->setEnabled(open && !diffractive && !controller_->simulationRunning());
    ui_->actionCancelSimulation->setEnabled(controller_->simulationRunning());
    home_->setDesignOpen(open);
    physics_->setText(hybrid ? QStringLiteral("Rays and waves") : diffractive ? QStringLiteral("Wave optics") : QStringLiteral("Geometric optics"));
    physics_->setToolTip(diffractive ? QStringLiteral("Scalar wave optics of the shared optical engine: diffraction, interference and phase "
                                                      "(docs/optics/WAVE_OPTICS.md).")
                                     : QString::fromStdString(physicsStatement()));
}

void LumaMainWindow::showScene()
{
    if (!controller_->hasProject())
        return;
    if (!scene_) {
        scene_ = new SceneWindow(controller_, this);
        scene_->setAttribute(Qt::WA_DeleteOnClose);
    }
    scene_->refresh(true);
    scene_->show();
    scene_->raise();
    scene_->activateWindow();
}

SceneWindow* LumaMainWindow::sceneWindow() const
{
    return scene_;
}

void LumaMainWindow::showExperiments()
{
    if (!controller_->hasProject() || controller_->diffractiveKind() || controller_->hybridKind())
        return;
    if (!experiments_) {
        experiments_ = new ExperimentWorkspace(controller_, this);
        experiments_->setAttribute(Qt::WA_DeleteOnClose);
    }
    experiments_->refresh();
    experiments_->show();
    experiments_->raise();
    experiments_->activateWindow();
}

ExperimentWorkspace* LumaMainWindow::experimentWorkspace() const
{
    return experiments_;
}

void LumaMainWindow::showDemoStudio()
{
    if (!demoStudio_) {
        demoStudio_ = new DemoStudioWindow(demosDirectory(), this);
        demoStudio_->setAttribute(Qt::WA_DeleteOnClose);
        demoStudio_->resize(1320, 900);
    }
    demoStudio_->show();
    demoStudio_->raise();
    demoStudio_->activateWindow();
}

DemoStudioWindow* LumaMainWindow::demoStudio() const
{
    return demoStudio_;
}

void LumaMainWindow::showPlayground()
{
    if (!playground_) {
        playground_ = new PlaygroundWindow(this);
        playground_->setAttribute(Qt::WA_DeleteOnClose);
        playground_->resize(1320, 900);
    }
    playground_->show();
    playground_->raise();
    playground_->activateWindow();
}

PlaygroundWindow* LumaMainWindow::playground() const
{
    return playground_;
}

void LumaMainWindow::showFabrication()
{
    if (!fabrication_) {
        fabrication_ = new FabricationWorkspace(controller_, this);
        fabrication_->setAttribute(Qt::WA_DeleteOnClose);
        fabrication_->resize(1280, 900);
    } else {
        fabrication_->refresh();
    }
    fabrication_->show();
    fabrication_->raise();
    fabrication_->activateWindow();
}

FabricationWorkspace* LumaMainWindow::fabricationWorkspace() const
{
    return fabrication_;
}

void LumaMainWindow::showLaboratory()
{
    if (!laboratory_) {
        laboratory_ = new LaboratoryWindow(controller_, this);
        laboratory_->setAttribute(Qt::WA_DeleteOnClose);
        laboratory_->resize(1320, 920);
        // Steps 2 and 3 of a calibration: the artifact's job in Fabrication Engineering.
        connect(laboratory_, &LaboratoryWindow::jobRequested, this, [this](const QString& artifact) {
            showFabrication();
            if (fabrication_ && !fabrication_->showArtifactJob(artifact))
                statusBar()->showMessage(QStringLiteral("The artifact is not offered for the chosen process and device."), 6000);
        });
        connect(laboratory_, &LaboratoryWindow::fabricationRequested, this, &LumaMainWindow::showFabrication);
    } else {
        laboratory_->refresh();
    }
    laboratory_->show();
    laboratory_->raise();
    laboratory_->activateWindow();
}

LaboratoryWindow* LumaMainWindow::laboratoryWindow() const
{
    return laboratory_;
}

void LumaMainWindow::showAdvancedWorkspace()
{
    if (!advanced_) {
        advanced_ = new AdvancedWorkspace(controller_, this);
        advanced_->setAttribute(Qt::WA_DeleteOnClose);
        advanced_->resize(1320, 920);
        connect(advanced_, &AdvancedWorkspace::fabricationRequested, this, &LumaMainWindow::showFabrication);
        connect(advanced_, &AdvancedWorkspace::laboratoryRequested, this, &LumaMainWindow::showLaboratory);
    } else {
        advanced_->refresh();
    }
    advanced_->show();
    advanced_->raise();
    advanced_->activateWindow();
}

AdvancedWorkspace* LumaMainWindow::advancedWorkspace() const
{
    return advanced_;
}

void LumaMainWindow::rememberPath(const QString& path)
{
    addRecentProject(QFileInfo(path).absoluteFilePath(), preferences_.recentLimit);
    refreshRecent();
}

}  // namespace lumaforge
