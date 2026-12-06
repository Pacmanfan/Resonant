// About LumaForge (REQ-CHAT-20261206-013, RES-LUMA-022): the version, what it is built on and
// the capability matrix: what it models, records or does not model.
#pragma once

#include <QDialog>

#include <memory>

namespace Ui {
class LumaAboutDialog;
}

namespace lumaforge {

class LumaAboutDialog : public QDialog {
    Q_OBJECT
public:
    explicit LumaAboutDialog(QWidget* parent = nullptr);
    ~LumaAboutDialog() override;
    Ui::LumaAboutDialog& ui() { return *ui_; }

private:
    std::unique_ptr<Ui::LumaAboutDialog> ui_;
};

}  // namespace lumaforge
