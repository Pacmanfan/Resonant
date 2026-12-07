#include "OpticsController.h"

#include "DocumentController.h"
#include "ViewportWidget.h"
#include "VisualizationWorkspace.h"

#include "coupling/OpticsVisualization.h"
#include "foundation/Units.h"
#include "services/Services.h"

#include <algorithm>
#include <cmath>

using nlohmann::json;
using resonant::Result;
using resonant::Status;

OpticsController::OpticsController(DocumentController* document, QObject* parent) : QObject(parent), document_(document)
{
    connect(document_, &DocumentController::projectReplaced, this, &OpticsController::modelChanged);
    connect(document_, &DocumentController::documentStateChanged, this, &OpticsController::modelChanged);
}

OpticsController::~OpticsController() = default;

json OpticsController::catalog() const
{
    auto c = document_->services().optics.catalog(DocumentController::guiContext());
    return c ? c.value() : json::object();
}

json OpticsController::scenes() const
{
    auto s = document_->services().optics.scenes(DocumentController::guiContext());
    return s ? s.value() : json{{"scenes", json::array()}};
}

Result<json> OpticsController::scene(const QString& name) const
{
    auto s = document_->services().optics.scene(DocumentController::guiContext(), name.toStdString());
    if (!s)
        return Result<json>::failure(s.error().message);
    return s.value();
}

Status OpticsController::keepExample(const QString& name, const QString& example, const QString& selected)
{
    json source{{"example", example.toStdString()}};
    if (!selected.isEmpty())
        source["selected"] = selected.toStdString();
    return setScene(name, source);
}

Status OpticsController::setScene(const QString& name, const json& source)
{
    auto m = document_->services().optics.setScene(DocumentController::guiContext(), name.toStdString(), source);
    if (!m)
        return Status::failure(m.error().message);
    emit modelChanged();
    return Status::success();
}

Status OpticsController::setScenePart(const QString& name, const QString& part, const json& value)
{
    auto m = document_->services().optics.setScenePart(DocumentController::guiContext(), name.toStdString(), part.toStdString(), value);
    if (!m)
        return Status::failure(m.error().message);
    emit modelChanged();
    return Status::success();
}

Status OpticsController::deleteScene(const QString& name)
{
    auto m = document_->services().optics.deleteScene(DocumentController::guiContext(), name.toStdString());
    if (!m)
        return Status::failure(m.error().message);
    emit modelChanged();
    return Status::success();
}

Result<json> OpticsController::parameters(const QString& name) const
{
    auto s = scene(name);
    if (!s)
        return s;
    return resonant::coupling::opticsDesignParameters(s.value()["document"]);
}

Status OpticsController::setParameters(const QString& name, const json& parameters)
{
    auto s = scene(name);
    if (!s)
        return Status::failure(s.message());
    auto changed = resonant::coupling::withOpticsDesignParameters(s.value()["document"], parameters);
    if (!changed)
        return Status::failure(changed.message());
    // The whole document again, with the folder its files are read from: one undoable step, validated by the service.
    return setScene(name, {{"document", changed.value()}, {"baseDirectory", s.value().value("baseDirectory", std::string())}});
}

Result<json> OpticsController::evaluate(const json& request) const
{
    auto r = document_->services().optics.evaluate(DocumentController::guiContext(), request);
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value();
}

Result<QString> OpticsController::start(const json& request)
{
    auto j = document_->services().optics.start(DocumentController::guiContext(), request);
    if (!j)
        return Result<QString>::failure(j.error().message);
    return QString::fromStdString(j.value().id);
}

json OpticsController::job(const QString& id) const
{
    auto v = document_->services().jobs.get(DocumentController::guiContext(), id.toStdString());
    if (!v)
        return {{"state", "unknown"}, {"error", v.error().message}};
    json out{{"state", v.value().state}, {"progress", v.value().progress}, {"phase", v.value().phase}, {"resultIds", v.value().resultIds}};
    if (v.value().error)
        out["error"] = v.value().error->message;
    return out;
}

Status OpticsController::cancel(const QString& id)
{
    auto v = document_->services().jobs.cancel(DocumentController::guiContext(), id.toStdString());
    return v ? Status::success() : Status::failure(v.error().message);
}

Result<json> OpticsController::result(const QString& resultId, const json& include) const
{
    auto r = document_->services().optics.result(DocumentController::guiContext(), resultId.toStdString(), include);
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value();
}

Result<std::shared_ptr<const resonant::coupling::OpticsView>> OpticsController::view(const QString& resultId, const QString& which, const json& options) const
{
    using R = Result<std::shared_ptr<const resonant::coupling::OpticsView>>;
    auto v = document_->services().optics.view(DocumentController::guiContext(), resultId.toStdString(), which.toStdString(), options);
    if (!v)
        return R::failure(v.error().message);
    return v.value();
}

Result<json> OpticsController::exportResult(const QString& resultId, const QString& folder, const QStringList& formats)
{
    std::vector<std::string> f;
    for (const QString& s : formats)
        f.push_back(s.toStdString());
    auto r = document_->services().optics.exportResult(DocumentController::guiContext(), resultId.toStdString(), folder.toStdString(), f);
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value();
}

void OpticsController::clearViewport()
{
    if (!visualization_)
        return;
    for (const std::string& id : layers_)
        (void)visualization_->removeLayer(id);  // a layer the user removed meanwhile is gone already
    layers_.clear();
}

Result<QStringList> OpticsController::showInViewport(const resonant::coupling::OpticsView& view)
{
    if (!visualization_)
        return Result<QStringList>::failure("the workspace has no viewport");
    clearViewport();
    for (const auto& [id, d] : view.fields)
        visualization_->registerField(id, d);
    QStringList added;
    for (const auto& layer : view.layers) {
        auto a = visualization_->addLayer(layer);
        if (!a)
            return Result<QStringList>::failure("the layer '" + layer.name + "': " + a.message());
        layers_.push_back(a.value());
        added << QString::fromStdString(a.value());
    }
    if (ViewportWidget* viewport = visualization_->viewport(); viewport && view.bounds.isValid()) {
        if (view.eyeDirection.squaredNorm() > 0) {
            // The eye on the given side of the target. The viewport keeps world Z up on the screen, so its yaw and
            // pitch are found from the direction; looking (nearly) along Z, the yaw instead turns the target's up to
            // the top of the screen.
            const resonant::Vec3 n = view.eyeDirection.normalized();
            const double limit = std::sin(resonant::units::degreesToRadians(89.0));
            auto& camera = viewport->camera();
            camera.pitch = std::asin(std::clamp(n.z(), -limit, limit));
            if (std::abs(n.z()) > 0.999)
                camera.yaw = n.z() < 0 ? std::atan2(view.screenUp.y(), view.screenUp.x()) : std::atan2(-view.screenUp.y(), -view.screenUp.x());
            else
                camera.yaw = std::atan2(n.y(), n.x());
        } else if (view.camera == "top")
            viewport->viewTop();
        else if (view.camera == "front")
            viewport->viewFront();
        else if (view.camera == "right")
            viewport->viewRight();
        else {
            // From the front, to the left and above, so the element, the light and the screen are all in sight.
            viewport->camera().yaw = -0.5 * resonant::units::pi - 0.6;
            viewport->camera().pitch = resonant::units::degreesToRadians(30.0);
        }
        viewport->frameBox(view.bounds);
        // The frame fits the box in the vertical field of view; facing a target in a viewport narrower than it is tall,
        // less is seen across, so the eye moves back until the target fits across as well.
        if (view.eyeDirection.squaredNorm() > 0 && viewport->width() > 0 && viewport->height() > viewport->width())
            viewport->camera().distance *= double(viewport->height()) / double(viewport->width());
    }
    return added;
}
