// The GUI's one route to LumaForge's operations (REQ-CHAT-20261206-013, RES-LUMA-018): every
// change the windows make goes through LumaForgeService::call, the same JSON operation the
// automation interface will call, and is announced to the windows by `changed`.
#pragma once

#include "LumaForgeService.h"

#include <QObject>
#include <QString>

namespace lumaforge {

class LumaProjectController : public QObject {
    Q_OBJECT
public:
    explicit LumaProjectController(QObject* parent = nullptr);

    LumaForgeService& service() { return service_; }
    const LumaForgeService& service() const { return service_; }
    bool hasProject() const { return service_.hasProject(); }
    const LumaProject& project() const { return service_.project(); }
    QString path() const { return QString::fromStdString(service_.path().string()); }
    bool modified() const { return service_.modified(); }
    // "Name" or "Name *" when changed since the last save.
    QString displayName() const;

    // Calls an operation; on failure emits `failed` with the message and returns a null result.
    nlohmann::json call(const std::string& operation, const nlohmann::json& arguments = nlohmann::json::object());
    QString lastError() const { return lastError_; }

    bool newProject(const QString& name = {});
    bool openProject(const QString& path);
    bool openExample(const QString& id);
    // Saves as a .lumaforge package (or a folder when `folder`); an empty path saves where it was saved.
    bool save(const QString& path = {}, bool folder = false);
    bool duplicate();
    void close();

signals:
    void changed();                 // any change of the open project or its state
    void projectReplaced();         // a different project was opened, created or closed
    void failed(const QString& message);

private:
    LumaForgeService service_;
    QString lastError_;
};

}  // namespace lumaforge
