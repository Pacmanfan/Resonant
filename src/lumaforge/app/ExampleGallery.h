// The example gallery (REQ-CHAT-20261206-013, RES-LUMA-016): a card per example with its
// thumbnail, description, difficulty, light source, optical type and what it teaches. An
// example in preparation is shown as such and cannot be opened.
#pragma once

#include "ExampleCatalog.h"

#include <QWidget>

#include <memory>

namespace Ui {
class ExampleGallery;
}

class QPushButton;

namespace lumaforge {

class ExampleGallery : public QWidget {
    Q_OBJECT
public:
    explicit ExampleGallery(QWidget* parent = nullptr);
    ~ExampleGallery() override;

    // Loads the catalogue from `root`; an empty or missing library is stated on the page.
    void setLibrary(const QString& root);
    const ExampleCatalog& catalog() const { return catalog_; }
    // The card's open button of an example (null when there is none), for the tests.
    QPushButton* openButton(const QString& id) const;
    Ui::ExampleGallery& ui() { return *ui_; }

signals:
    void homeRequested();
    void openRequested(const QString& id);

private:
    void rebuild();

    std::unique_ptr<Ui::ExampleGallery> ui_;
    ExampleCatalog catalog_;
    QString error_;
};

}  // namespace lumaforge
