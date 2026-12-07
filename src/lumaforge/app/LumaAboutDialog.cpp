#include "LumaAboutDialog.h"

#include "ui_LumaAboutDialog.h"

#include "CapabilityMatrix.h"
#include "LumaApplication.h"
#include "LumaTheme.h"
#include "LumaVersion.h"

#include "compute/Compute.h"
#include "foundation/Version.h"

#include <QHeaderView>
#include <QSysInfo>

namespace lumaforge {

LumaAboutDialog::LumaAboutDialog(QWidget* parent) : QDialog(parent), ui_(std::make_unique<Ui::LumaAboutDialog>())
{
    ui_->setupUi(this);
    setLumaRole(ui_->titleLabel, "title");
    setLumaRole(ui_->taglineLabel, "tagline");
    setLumaRole(ui_->versionLabel, "caption");
    setLumaRole(ui_->detailsLabel, "caption");
    ui_->versionLabel->setText(QStringLiteral("Version %1 · project format %2 v%3")
                                   .arg(QString::fromLatin1(kLumaForgeVersion), QString::fromLatin1(kProjectFormat))
                                   .arg(kProjectSchemaVersion));

    const auto& rows = physicsCapabilities();
    ui_->capabilityTable->setColumnCount(3);
    ui_->capabilityTable->setHorizontalHeaderLabels({QStringLiteral("Effect"), QStringLiteral("Status"), QStringLiteral("Note")});
    ui_->capabilityTable->setRowCount(int(rows.size()));
    for (int i = 0; i < int(rows.size()); ++i) {
        const PhysicsCapability& c = rows[std::size_t(i)];
        const QString status = c.status == "modelled" ? QStringLiteral("Modelled") : c.status == "metadata" ? QStringLiteral("Recorded only")
                                                                                                         : QStringLiteral("Not modelled");
        ui_->capabilityTable->setItem(i, 0, new QTableWidgetItem(QString::fromStdString(c.capability)));
        ui_->capabilityTable->setItem(i, 1, new QTableWidgetItem(status));
        ui_->capabilityTable->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(c.note)));
    }
    ui_->capabilityTable->verticalHeader()->setVisible(false);
    ui_->capabilityTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    ui_->capabilityTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    ui_->capabilityTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    ui_->capabilityTable->setWordWrap(true);

    ui_->detailsLabel->setText(QStringLiteral("Built on the RESONANT core %1 and its shared optical engine (src/core/optics). "
                                              "Qt %2 on %3. Compute: %4.%5\n\n"
                                              // The licence (RES-REL-002): LumaForge is part of Resonant's sources.
                                              "Copyright (C) 2026 the Resonant authors. Free software under the GNU Lesser "
                                              "General Public License, version 3 (the file LICENSE, with the GNU General Public "
                                              "License it incorporates in licenses/); no warranty.\n\n%6")
                                   .arg(QString::fromLatin1(resonant::kApplicationVersion), QString::fromLatin1(qVersion()),
                                        QSysInfo::prettyProductName(), QString::fromStdString(resonant::compute::detectCompute().summary()),
                                        lumaLogFile().isEmpty() ? QString() : QStringLiteral(" Log: ") + lumaLogFile(),
                                        QString::fromStdString(physicsStatement())));
}

LumaAboutDialog::~LumaAboutDialog() = default;

}  // namespace lumaforge
