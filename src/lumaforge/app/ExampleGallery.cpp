#include "ExampleGallery.h"

#include "ExampleBuilder.h"

#include "ui_ExampleGallery.h"

#include "LumaMark.h"
#include "LumaTheme.h"

#include <QDir>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>

#include <set>

namespace lumaforge {

namespace {

constexpr int kColumns = 3;
const QString kAll = QStringLiteral("All examples");

QPixmap placeholderThumbnail(QSize size)
{
    QPixmap pixmap(size);
    pixmap.fill(QColor(0x05, 0x07, 0x0e));
    QPainter p(&pixmap);
    p.setOpacity(0.35);
    LumaMark::paint(p, QRectF(size.width() * 0.2, size.height() * 0.18, size.width() * 0.6, size.height() * 0.64));
    return pixmap;
}

QLabel* chip(const QString& text, QWidget* parent)
{
    auto* label = new QLabel(text, parent);
    setLumaRole(label, "chip");
    return label;
}

}  // namespace

ExampleGallery::ExampleGallery(QWidget* parent) : QWidget(parent), ui_(std::make_unique<Ui::ExampleGallery>())
{
    ui_->setupUi(this);
    setObjectName(QStringLiteral("examplesPage"));
    setLumaRole(ui_->titleLabel, "title");
    setLumaRole(ui_->subtitleLabel, "subtitle");
    setLumaRole(ui_->messageLabel, "caption");
    setLumaRole(ui_->homeButton, "link");
    connect(ui_->homeButton, &QPushButton::clicked, this, &ExampleGallery::homeRequested);
    connect(ui_->categoryCombo, &QComboBox::currentTextChanged, this, [this] { rebuild(); });
}

ExampleGallery::~ExampleGallery() = default;

void ExampleGallery::setLibrary(const QString& root)
{
    catalog_ = {};
    error_.clear();
    if (root.isEmpty()) {
        error_ = QStringLiteral("No example library is installed. Preferences > Folders can name its folder.");
    } else {
        auto loaded = loadExampleCatalog(root.toStdString());
        if (loaded)
            catalog_ = loaded.take();
        else
            error_ = QStringLiteral("The example library cannot be read: %1").arg(QString::fromStdString(loaded.message()));
    }
    const QSignalBlocker block(ui_->categoryCombo);
    ui_->categoryCombo->clear();
    ui_->categoryCombo->addItem(kAll);
    std::set<std::string> categories;
    for (const ExampleEntry& e : catalog_.entries)
        if (!e.category.empty() && categories.insert(e.category).second)
            ui_->categoryCombo->addItem(QString::fromStdString(e.category));
    rebuild();
}

QPushButton* ExampleGallery::openButton(const QString& id) const
{
    return ui_->cardsContainer->findChild<QPushButton*>(QStringLiteral("open-") + id);
}

void ExampleGallery::rebuild()
{
    QLayoutItem* item;
    while ((item = ui_->cardsLayout->takeAt(0)) != nullptr) {
        delete item->widget();
        delete item;
    }
    const QString category = ui_->categoryCombo->currentText();
    int index = 0, available = 0, preparing = 0;
    for (const ExampleEntry& e : catalog_.entries) {
        if (category != kAll && !category.isEmpty() && QString::fromStdString(e.category) != category)
            continue;
        const QString id = QString::fromStdString(e.id);
        auto* card = new QFrame(ui_->cardsContainer);
        card->setObjectName(QStringLiteral("card-") + id);
        setLumaRole(card, "card");
        card->setMinimumWidth(300);
        auto* layout = new QVBoxLayout(card);
        layout->setContentsMargins(14, 14, 14, 14);
        layout->setSpacing(8);

        auto* thumbnail = new QLabel(card);
        const QSize thumbSize(320, 180);
        QPixmap pixmap;
        if (!e.thumbnail.empty())
            pixmap.load(QDir(QString::fromStdString(catalog_.root.string())).filePath(QString::fromStdString(e.thumbnail)));
        if (pixmap.isNull())
            pixmap = placeholderThumbnail(thumbSize);
        thumbnail->setPixmap(pixmap.scaled(thumbSize, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        thumbnail->setAlignment(Qt::AlignCenter);
        thumbnail->setAccessibleName(QString::fromStdString(e.name) + QStringLiteral(" thumbnail"));
        layout->addWidget(thumbnail);

        auto* name = new QLabel(QString::fromStdString(e.name), card);
        setLumaRole(name, "section");
        layout->addWidget(name);
        auto* chips = new QHBoxLayout;
        chips->setSpacing(6);
        for (const std::string& c : {e.difficulty, e.light, e.opticalType})
            if (!c.empty())
                chips->addWidget(chip(QString::fromStdString(c), card));
        chips->addStretch(1);
        layout->addLayout(chips);
        auto* description = new QLabel(QString::fromStdString(e.description), card);
        description->setWordWrap(true);
        setLumaRole(description, "explain");
        layout->addWidget(description);
        if (!e.learn.empty()) {
            QStringList learn;
            for (const std::string& l : e.learn)
                learn << QStringLiteral("• ") + QString::fromStdString(l);
            auto* learnLabel = new QLabel(QStringLiteral("You will learn:\n") + learn.join(QLatin1Char('\n')), card);
            learnLabel->setWordWrap(true);
            setLumaRole(learnLabel, "caption");
            layout->addWidget(learnLabel);
        }
        if (e.available() && e.expected.is_object() && e.expected.contains("metrics")) {
            // The numbers the example was calculated with (its catalogue expectation, checked
            // against the stored project and a rebuild by the example tests).
            const ExampleMetrics m = ExampleMetrics::fromJson(e.expected["metrics"]);
            auto* result = new QLabel(QStringLiteral("As calculated: similarity %1, %2 % of the light in the image (%3).")
                                          .arg(m.ncc, 0, 'f', 2)
                                          .arg(qRound(100.0 * m.efficiency))
                                          .arg(QString::fromStdString(m.verdict)),
                                      card);
            result->setObjectName(QStringLiteral("result-") + id);
            result->setWordWrap(true);
            setLumaRole(result, "caption");
            layout->addWidget(result);
        }
        layout->addStretch(1);
        auto* footer = new QHBoxLayout;
        if (!e.available()) {
            auto* status = new QLabel(e.statusNote.empty() ? QStringLiteral("In preparation") : QString::fromStdString(e.statusNote), card);
            status->setWordWrap(true);
            setLumaRole(status, "caption");
            footer->addWidget(status, 1);
            ++preparing;
        } else {
            footer->addStretch(1);
            ++available;
        }
        auto* open = new QPushButton(e.available() ? QStringLiteral("Open a copy") : QStringLiteral("In preparation"), card);
        open->setObjectName(QStringLiteral("open-") + id);
        open->setEnabled(e.available());
        open->setAccessibleName(QStringLiteral("Open ") + QString::fromStdString(e.name));
        if (e.available())
            setLumaRole(open, "primary");
        connect(open, &QPushButton::clicked, this, [this, id] { emit openRequested(id); });
        footer->addWidget(open);
        layout->addLayout(footer);
        ui_->cardsLayout->addWidget(card, index / kColumns, index % kColumns);
        ++index;
    }
    ui_->cardsLayout->setRowStretch(index / kColumns + 1, 1);
    if (!error_.isEmpty())
        ui_->messageLabel->setText(error_);
    else if (catalog_.entries.empty())
        ui_->messageLabel->setText(QStringLiteral("The example library is empty."));
    else
        ui_->messageLabel->setText(QStringLiteral("%1 %2 ready to open%3.")
                                       .arg(available)
                                       .arg(available == 1 ? QStringLiteral("example") : QStringLiteral("examples"))
                                       .arg(preparing ? QStringLiteral(", %1 in preparation").arg(preparing) : QString()));
}

}  // namespace lumaforge
