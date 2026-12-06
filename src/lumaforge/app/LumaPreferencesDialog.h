// LumaForge's preferences (REQ-CHAT-20261206-013, RES-LUMA-019): theme, units, Advanced Mode,
// the defaults of new designs, folders, computation and logging.
#pragma once

#include "LumaPreferences.h"

#include <QDialog>

#include <memory>

namespace Ui {
class LumaPreferencesDialog;
}

namespace lumaforge {

class LumaPreferencesDialog : public QDialog {
    Q_OBJECT
public:
    explicit LumaPreferencesDialog(const LumaPreferences& preferences, QWidget* parent = nullptr);
    ~LumaPreferencesDialog() override;

    void setPreferences(const LumaPreferences& preferences);
    LumaPreferences preferences() const;
    Ui::LumaPreferencesDialog& ui() { return *ui_; }

private:
    std::unique_ptr<Ui::LumaPreferencesDialog> ui_;
};

}  // namespace lumaforge
