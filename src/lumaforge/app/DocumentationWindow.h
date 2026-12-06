// The guide (REQ-CHAT-20261206-013, RES-LUMA-021): LumaForge's documentation (docs/lumaforge, or
// its installed copy) read inside the application, offline.
#pragma once

#include <QWidget>

#include <memory>

namespace Ui {
class DocumentationWindow;
}

namespace lumaforge {

class DocumentationWindow : public QWidget {
    Q_OBJECT
public:
    explicit DocumentationWindow(const QString& folder, QWidget* parent = nullptr);
    ~DocumentationWindow() override;

    // Shows a document by its file name (README.md, GETTING_STARTED.md, ...); false when absent.
    bool showDocument(const QString& fileName);
    QString shownDocument() const { return shown_; }
    int documentCount() const;
    Ui::DocumentationWindow& ui() { return *ui_; }

private:
    std::unique_ptr<Ui::DocumentationWindow> ui_;
    QString folder_, shown_;
};

}  // namespace lumaforge
