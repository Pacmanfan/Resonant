#include "LumaProjectController.h"

#include "foundation/Log.h"

namespace lumaforge {

using nlohmann::json;

LumaProjectController::LumaProjectController(QObject* parent) : QObject(parent) {}

QString LumaProjectController::displayName() const
{
    if (!hasProject())
        return {};
    return QString::fromStdString(project().info.name) + (modified() ? QStringLiteral(" *") : QString());
}

json LumaProjectController::call(const std::string& operation, const json& arguments)
{
    const std::uint64_t before = service_.changeCount();
    const bool hadProject = service_.hasProject();
    const std::string idBefore = hadProject ? service_.project().info.id : std::string();
    json reply = service_.call(operation, arguments);
    if (!reply.value("ok", false)) {
        lastError_ = QString::fromStdString(reply["error"].value("message", std::string("the operation failed")));
        resonant::logWarning("lumaforge", operation + ": " + lastError_.toStdString());
        emit failed(lastError_);
        return nullptr;
    }
    lastError_.clear();
    if (service_.changeCount() != before) {
        const std::string idAfter = service_.hasProject() ? service_.project().info.id : std::string();
        if (hadProject != service_.hasProject() || idBefore != idAfter || operation == "project.open" || operation == "project.new" ||
            operation == "examples.open")
            emit projectReplaced();
        emit changed();
    }
    return reply["result"];
}

bool LumaProjectController::newProject(const QString& name)
{
    return !call("project.new", {{"name", name.toStdString()}}).is_null();
}

bool LumaProjectController::openProject(const QString& path)
{
    return !call("project.open", {{"path", path.toStdString()}}).is_null();
}

bool LumaProjectController::openExample(const QString& id)
{
    return !call("examples.open", {{"id", id.toStdString()}}).is_null();
}

bool LumaProjectController::save(const QString& path, bool folder)
{
    json args = {{"folder", folder}};
    if (!path.isEmpty())
        args["path"] = path.toStdString();
    return !call("project.save", args).is_null();
}

bool LumaProjectController::duplicate()
{
    return !call("project.duplicate").is_null();
}

void LumaProjectController::close()
{
    call("project.close");
}

}  // namespace lumaforge
