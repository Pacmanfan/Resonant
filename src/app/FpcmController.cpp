#include "FpcmController.h"

#include "DocumentController.h"
#include "SceneDatasets.h"

#include "geometry/Geometry.h"
#include "geometry/TriangleMesh.h"
#include "scene/Scene.h"
#include "services/Services.h"

#include <algorithm>
#include <cmath>

using nlohmann::json;
using resonant::Result;
using resonant::Status;

FpcmController::FpcmController(DocumentController* document, QObject* parent) : QObject(parent), document_(document)
{
    connect(document_, &DocumentController::projectReplaced, this, &FpcmController::modelChanged);
    connect(document_, &DocumentController::documentStateChanged, this, &FpcmController::modelChanged);
}

json FpcmController::catalog() const
{
    auto c = document_->services().fpcm.catalog(DocumentController::guiContext());
    return c ? c.value() : json::object();
}

json FpcmController::workspace() const
{
    auto w = document_->services().fpcm.workspace(DocumentController::guiContext());
    return w ? w.value() : json::object();
}

Result<json> FpcmController::evaluate(const json& request) const
{
    auto r = document_->services().fpcm.evaluate(DocumentController::guiContext(), request);
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value();
}

Result<QString> FpcmController::edit(const json& request)
{
    auto m = document_->services().fpcm.edit(DocumentController::guiContext(), request);
    if (!m)
        return Result<QString>::failure(m.error().message);
    emit modelChanged();
    return QString::fromStdString(request.value("operation", std::string()));
}

Result<QString> FpcmController::start(const json& request)
{
    auto j = document_->services().fpcm.start(DocumentController::guiContext(), request);
    if (!j)
        return Result<QString>::failure(j.error().message);
    return QString::fromStdString(j.value().id);
}

json FpcmController::job(const QString& id) const
{
    auto v = document_->services().jobs.get(DocumentController::guiContext(), id.toStdString());
    if (!v)
        return {{"state", "unknown"}, {"error", v.error().message}};
    json out{{"state", v.value().state}, {"progress", v.value().progress}, {"resultIds", v.value().resultIds}};
    if (v.value().error)
        out["error"] = v.value().error->message;
    return out;
}

Result<json> FpcmController::result(const QString& resultId) const
{
    auto r = document_->services().fpcm.result(DocumentController::guiContext(), resultId.toStdString());
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value();
}

Status FpcmController::cancel(const QString& id)
{
    auto v = document_->services().jobs.cancel(DocumentController::guiContext(), id.toStdString());
    return v ? Status::success() : Status::failure(v.error().message);
}

Result<QStringList> FpcmController::showInViewport(const json& scene, const QString& show)
{
    // Region datasets are built in the region's frame, plate datasets in the plate's (RES-FPCM-031). In the
    // viewport they lie where the region is: the region's frame at its scene object's lower corner, the
    // plate's at the region's place on it, lifted just above the object's top so the object does not hide
    // them (the plate's wave was inside the plate, the cells on its face: S showed neither).
    SceneItemPlacer placer;
    const json placement = scene.value("placement", json::object());
    const std::string objectId = placement.value("object", std::string());
    const resonant::SceneObject* object = objectId.empty() ? nullptr : document_->scene().find(resonant::Id(objectId));
    if (object && object->state.geometry) {
        const resonant::Aabb box = object->state.geometry->tessellate().bounds();
        if (box.isValid()) {
            const resonant::Mat4 world = document_->scene().worldMatrix(*object);
            // The viewport draws a field layer a little behind its depth (its contour lines stay in front), by
            // up to about a pixel's depth: seen at a slant that is more than a tenth of a millimetre over a
            // device of tens of centimetres. A hundredth of the object's footprint keeps it in front.
            const double lift = std::max({0.2 * box.size().z(), 0.01 * std::hypot(box.size().x(), box.size().y()), 5e-5});
            std::optional<resonant::Vec3> plate;
            if (placement.contains("plateOrigin")) {
                const json& o = placement["plateOrigin"];
                plate = resonant::Vec3(o.at(0).get<double>(), o.at(1).get<double>(), o.at(2).get<double>());
            }
            placer = [=](const json& item) -> std::optional<SceneItemPlacement> {
                const bool onPlate = item.value("domain", std::string()) == "wave";
                if (onPlate && !plate)
                    return std::nullopt;
                // A plate's datasets lie over the whole plate, so over the region's object too.
                const resonant::Vec3 origin = onPlate ? resonant::Vec3(box.min.x() + plate->x(), box.min.y() + plate->y(), box.max.z() + lift)
                                                      : resonant::Vec3(box.min.x(), box.min.y(), box.min.z() + lift);
                resonant::Mat4 frame = resonant::Mat4::Identity();
                frame.block<3, 1>(0, 3) = origin;
                return SceneItemPlacement{world * frame, std::string(onPlate ? "on the plate around" : "on") + " the scene object '" + objectId + "', just above its top"};
            };
        }
    }
    return showSceneInViewport(visualization_, QStringLiteral("fpcm"), scene, show, placer);
}
