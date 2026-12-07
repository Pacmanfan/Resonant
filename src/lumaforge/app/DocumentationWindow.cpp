#include "DocumentationWindow.h"

#include "ui_DocumentationWindow.h"

#include "LumaTheme.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QListWidgetItem>
#include <QRegularExpression>
#include <QUrl>

namespace lumaforge {

namespace {

// The guide's reading order (the order of docs/lumaforge/README.md); other Markdown files of the
// folder follow alphabetically.
const QStringList kOrder = {QStringLiteral("README.md"),      QStringLiteral("GETTING_STARTED.md"), QStringLiteral("GUIDED_WORKFLOW.md"),
                            QStringLiteral("TARGETS.md"),     QStringLiteral("LIGHTS.md"),          QStringLiteral("PROJECTION.md"),
                            QStringLiteral("MATERIALS.md"),   QStringLiteral("DESIGN.md"),          QStringLiteral("FABRICATION.md"),
                            QStringLiteral("EXAMPLES.md"),    QStringLiteral("ADVANCED.md"),        QStringLiteral("DIFFRACTIVE_DESIGNER.md"), QStringLiteral("ADVANCED_WORKSPACE.md"),
                            QStringLiteral("HYBRID.md"),      QStringLiteral("FABRICATION_ENGINEERING.md"), QStringLiteral("LABORATORY.md"), QStringLiteral("PLAYGROUND.md"),  QStringLiteral("DEMO_STUDIO.md"),
                            QStringLiteral("SCIENCE.md"),
                            QStringLiteral("CAPABILITIES.md"), QStringLiteral("PROJECT_FORMAT.md"), QStringLiteral("API.md")};

QString titleOf(const QString& path)
{
    QFile file(path);
    if (file.open(QIODevice::ReadOnly | QIODevice::Text))
        while (!file.atEnd()) {
            const QString line = QString::fromUtf8(file.readLine()).trimmed();
            if (line.startsWith(QStringLiteral("# ")))
                return line.mid(2).trimmed();
        }
    return QFileInfo(path).completeBaseName();
}

}  // namespace

DocumentationWindow::DocumentationWindow(const QString& folder, QWidget* parent)
    : QWidget(parent, Qt::Window), ui_(std::make_unique<Ui::DocumentationWindow>()), folder_(folder)
{
    ui_->setupUi(this);
    setLumaRole(ui_->contentsTitle, "section");
    QStringList files;
    const QDir dir(folder);
    if (!folder.isEmpty() && dir.exists()) {
        const QStringList present = dir.entryList({QStringLiteral("*.md")}, QDir::Files, QDir::Name);
        for (const QString& f : kOrder)
            if (present.contains(f))
                files << f;
        for (const QString& f : present)
            if (!files.contains(f))
                files << f;
    }
    for (const QString& f : files) {
        auto* item = new QListWidgetItem(titleOf(dir.filePath(f)), ui_->documentList);
        item->setData(Qt::UserRole, f);
    }
    connect(ui_->documentList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* item) {
        if (item)
            showDocument(item->data(Qt::UserRole).toString());
    });
    connect(ui_->browser, &QTextBrowser::anchorClicked, this, [this](const QUrl& url) {
        if (url.scheme().startsWith(QStringLiteral("http"))) {
            QDesktopServices::openUrl(url);
            return;
        }
        const QString name = QFileInfo(url.path()).fileName();
        if (!showDocument(name) && !url.fragment().isEmpty())
            ui_->browser->scrollToAnchor(url.fragment());
    });
    if (files.isEmpty())
        ui_->browser->setMarkdown(QStringLiteral("# The guide is not installed\n\nLumaForge could not find its documentation folder."));
    else
        showDocument(files.first());
}

DocumentationWindow::~DocumentationWindow() = default;

int DocumentationWindow::documentCount() const
{
    return ui_->documentList->count();
}

bool DocumentationWindow::showDocument(const QString& fileName)
{
    QFile file(QDir(folder_).filePath(fileName));
    if (fileName.isEmpty() || !file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;
    shown_ = fileName;
    QString text = QString::fromUtf8(file.readAll());
    // Links into the repository outside the guide are not part of the offline guide: keep their text.
    text.replace(QRegularExpression(QStringLiteral(R"(\]\(\.\./[^)]*\))")), QStringLiteral("]"));
    ui_->browser->setMarkdown(text);
    ui_->browser->document()->setDocumentMargin(18);
    for (int i = 0; i < ui_->documentList->count(); ++i)
        if (ui_->documentList->item(i)->data(Qt::UserRole).toString() == fileName) {
            const QSignalBlocker block(ui_->documentList);
            ui_->documentList->setCurrentRow(i);
        }
    setWindowTitle(QStringLiteral("LumaForge Guide — %1").arg(titleOf(file.fileName())));
    return true;
}

}  // namespace lumaforge
