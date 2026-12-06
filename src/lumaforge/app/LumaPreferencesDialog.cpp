#include "LumaPreferencesDialog.h"

#include "ui_LumaPreferencesDialog.h"

#include "ChoiceCatalog.h"
#include "LumaApplication.h"
#include "LumaTheme.h"

#include "compute/Compute.h"

#include <QDir>
#include <QFileDialog>

namespace lumaforge {

namespace {

void addChoices(QComboBox* combo, const std::vector<Choice>& choices)
{
    for (const Choice& c : choices)
        if (c.id != "recommended")
            combo->addItem(QString::fromStdString(c.label), QString::fromStdString(c.id));
}

void select(QComboBox* combo, const std::string& id)
{
    const int index = combo->findData(QString::fromStdString(id));
    if (index >= 0)
        combo->setCurrentIndex(index);
}

std::string current(const QComboBox* combo)
{
    return combo->currentData().toString().toStdString();
}

}  // namespace

LumaPreferencesDialog::LumaPreferencesDialog(const LumaPreferences& preferences, QWidget* parent)
    : QDialog(parent), ui_(std::make_unique<Ui::LumaPreferencesDialog>())
{
    ui_->setupUi(this);
    for (QLabel* l : {ui_->foldersNote, ui_->computeNote, ui_->logFileLabel})
        setLumaRole(l, "caption");
    ui_->themeCombo->addItem(QStringLiteral("Dark"), QStringLiteral("dark"));
    ui_->themeCombo->addItem(QStringLiteral("Light"), QStringLiteral("light"));
    ui_->unitsCombo->addItem(QStringLiteral("Millimetres (mm)"), QStringLiteral("mm"));
    ui_->unitsCombo->addItem(QStringLiteral("Centimetres (cm)"), QStringLiteral("cm"));
    ui_->unitsCombo->addItem(QStringLiteral("Metres (m)"), QStringLiteral("m"));
    addChoices(ui_->defaultLightCombo, lightPresets());
    addChoices(ui_->defaultMaterialCombo, materialChoices());
    addChoices(ui_->defaultProjectionCombo, projectionPresets());
    addChoices(ui_->defaultQualityCombo, qualityChoices());
    ui_->computeCombo->addItem(QStringLiteral("Processor (CPU)"), QStringLiteral("cpu"));
    ui_->computeCombo->addItem(QStringLiteral("Graphics processor (GPU) when available"), QStringLiteral("gpu"));
    ui_->computeNote->setText(QStringLiteral("Detected: %1. The optical engine traces rays on the processor's threads; a "
                                             "graphics-processor tracer is a future extension, so both settings use the processor today.")
                                  .arg(QString::fromStdString(resonant::compute::detectCompute().summary())));
    for (const char* level : {"debug", "info", "warning", "error"})
        ui_->logLevelCombo->addItem(QString::fromLatin1(level).replace(0, 1, QString::fromLatin1(level).left(1).toUpper()), QString::fromLatin1(level));
    const QString logFile = lumaLogFile();
    ui_->logFileLabel->setText(logFile.isEmpty() ? QStringLiteral("No log file is written in this session.")
                                                 : QStringLiteral("This session's log: %1").arg(QDir::toNativeSeparators(logFile)));
    connect(ui_->projectFolderButton, &QPushButton::clicked, this, [this] {
        const QString d = QFileDialog::getExistingDirectory(this, QStringLiteral("Project folder"), ui_->projectFolderEdit->text());
        if (!d.isEmpty())
            ui_->projectFolderEdit->setText(d);
    });
    connect(ui_->examplesFolderButton, &QPushButton::clicked, this, [this] {
        const QString d = QFileDialog::getExistingDirectory(this, QStringLiteral("Example library"), ui_->examplesFolderEdit->text());
        if (!d.isEmpty())
            ui_->examplesFolderEdit->setText(d);
    });
    connect(ui_->resetButton, &QPushButton::clicked, this, [this] { setPreferences(LumaPreferences{}); });
    setPreferences(preferences);
}

LumaPreferencesDialog::~LumaPreferencesDialog() = default;

void LumaPreferencesDialog::setPreferences(const LumaPreferences& p)
{
    select(ui_->themeCombo, p.theme);
    select(ui_->unitsCombo, p.units);
    ui_->advancedCheck->setChecked(p.advancedMode);
    ui_->recentSpin->setValue(p.recentLimit);
    select(ui_->defaultLightCombo, p.defaultLight);
    select(ui_->defaultMaterialCombo, p.defaultMaterial);
    select(ui_->defaultProjectionCombo, p.defaultProjection);
    ui_->defaultDistanceSpin->setValue(p.defaultDistance);
    ui_->defaultSizeSpin->setValue(p.defaultSize);
    select(ui_->defaultQualityCombo, p.defaultQuality);
    ui_->projectFolderEdit->setText(QString::fromStdString(p.projectFolder));
    ui_->examplesFolderEdit->setText(QString::fromStdString(p.examplesFolder));
    select(ui_->computeCombo, p.compute);
    select(ui_->logLevelCombo, p.logLevel);
    ui_->logToFileCheck->setChecked(p.logToFile);
}

LumaPreferences LumaPreferencesDialog::preferences() const
{
    nlohmann::json j = {{"theme", current(ui_->themeCombo)},
                        {"units", current(ui_->unitsCombo)},
                        {"advancedMode", ui_->advancedCheck->isChecked()},
                        {"recentLimit", ui_->recentSpin->value()},
                        {"defaultLight", current(ui_->defaultLightCombo)},
                        {"defaultMaterial", current(ui_->defaultMaterialCombo)},
                        {"defaultProjection", current(ui_->defaultProjectionCombo)},
                        {"defaultDistance", ui_->defaultDistanceSpin->value()},
                        {"defaultSize", ui_->defaultSizeSpin->value()},
                        {"defaultQuality", current(ui_->defaultQualityCombo)},
                        {"projectFolder", ui_->projectFolderEdit->text().trimmed().toStdString()},
                        {"examplesFolder", ui_->examplesFolderEdit->text().trimmed().toStdString()},
                        {"compute", current(ui_->computeCombo)},
                        {"logLevel", current(ui_->logLevelCombo)},
                        {"logToFile", ui_->logToFileCheck->isChecked()}};
    return LumaPreferences::fromJson(j);
}

}  // namespace lumaforge
