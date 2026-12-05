#include "MatterController.h"

#include "DocumentController.h"

#include "services/Services.h"
#include "visualization/DatasetJson.h"
#include "geometry/TriangleMesh.h"

using nlohmann::json;
using resonant::Result;

namespace {

template <typename T>
Result<T> unwrap(const resonant::services::Outcome<T>& o)
{
    if (!o)
        return Result<T>::failure(o.error().message);
    return o.value();
}

}  // namespace

MatterController::MatterController(DocumentController* document, QObject* parent) : QObject(parent), document_(document)
{
    connect(document_, &DocumentController::projectReplaced, this, &MatterController::modelChanged);
    connect(document_, &DocumentController::documentStateChanged, this, &MatterController::modelChanged);
}

json MatterController::architectures() const
{
    auto r = document_->services().matter.architectures(DocumentController::guiContext());
    return r ? r.value() : json::array();
}

json MatterController::architecture(const QString& id) const
{
    auto r = document_->services().matter.architecture(DocumentController::guiContext(), id.toStdString());
    return r ? r.value() : json::object();
}

Result<json> MatterController::analyze(const QString& architecture, const QString& stack, const QString& analysis, const json& options) const
{
    return unwrap(document_->services().matter.analyze(DocumentController::guiContext(), architecture.toStdString(), stack.toStdString(), analysis.toStdString(), options));
}

Result<json> MatterController::manufacturability(const QString& architecture) const
{
    return unwrap(document_->services().matter.manufacturability(DocumentController::guiContext(), architecture.toStdString()));
}

Result<json> MatterController::explore(const QString& architecture) const
{
    return unwrap(document_->services().matter.explore(DocumentController::guiContext(), architecture.toStdString()));
}

Result<json> MatterController::mechanisms(const QString& from, const QString& to, const QString& architecture) const
{
    return unwrap(document_->services().matter.mechanisms(DocumentController::guiContext(), from.toStdString(), to.toStdString(), architecture.toStdString()));
}

Result<json> MatterController::compare(const json& architectures, const json& analyses) const
{
    json spec{{"architectures", architectures}};
    if (analyses.is_array() && !analyses.empty())
        spec["analyses"] = analyses;
    auto r = document_->services().matter.compare(DocumentController::guiContext(), spec);
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value().result;
}

Result<json> MatterController::duplicate(const QString& architecture, const QString& newId)
{
    auto r = document_->services().matter.duplicateArchitecture(DocumentController::guiContext(), architecture.toStdString(), newId.toStdString(), "");
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value().result;
}

Result<json> MatterController::createPhysicalSystem(const QString& architecture, const QString& stack)
{
    auto r = document_->services().matter.createPhysicalSystem(DocumentController::guiContext(), architecture.toStdString(), stack.toStdString(), json::object());
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value().result;
}

Result<QString> MatterController::report(const QString& architecture, const QString& format) const
{
    auto r = document_->services().matter.report(DocumentController::guiContext(), architecture.toStdString(), format.toStdString());
    if (!r)
        return Result<QString>::failure(r.error().message);
    return QString::fromStdString(r.value());
}

QStringList MatterController::materialIds() const
{
    QStringList out;
    for (const auto& m : document_->project().materials.materials())
        out << QString::fromStdString(m.id().str());
    return out;
}

Result<json> MatterController::setArchitecture(const json& architecture, const QString& description)
{
    auto r = document_->services().matter.setArchitecture(DocumentController::guiContext(), architecture, description.toStdString());
    if (!r)
        return Result<json>::failure(r.error().message);
    emit modelChanged();
    return r.value().result;
}

Result<json> MatterController::viewFields() const
{
    auto r = document_->services().matter.capabilities(DocumentController::guiContext());
    if (!r)
        return Result<json>::failure(r.error().message);
    return r.value().value("viewFields", json::array());
}

namespace {

using resonant::Vec3;

std::vector<Vec3> points(const json& flat)
{
    std::vector<Vec3> out;
    for (size_t i = 0; i + 2 < flat.size(); i += 3)
        out.emplace_back(flat[i].get<double>(), flat[i + 1].get<double>(), flat[i + 2].get<double>());
    return out;
}

Eigen::Vector4f regionColour(size_t k, float alpha)
{
    // A qualitative palette: regions are categories, not values.
    static const float palette[][3] = {{0.55f, 0.63f, 0.80f}, {0.90f, 0.62f, 0.35f}, {0.52f, 0.76f, 0.52f}, {0.84f, 0.52f, 0.60f},
                                       {0.65f, 0.55f, 0.82f}, {0.80f, 0.76f, 0.42f}, {0.45f, 0.75f, 0.78f}, {0.72f, 0.72f, 0.72f}};
    const auto& c = palette[k % 8];
    return {c[0], c[1], c[2], alpha};
}

Eigen::Vector4f interfaceColour(const std::string& model)
{
    if (model == "perfect-bonding")
        return {0.35f, 0.85f, 0.45f, 1.0f};
    if (model == "finite-stiffness")
        return {0.98f, 0.62f, 0.20f, 1.0f};
    if (model == "sliding")
        return {0.30f, 0.60f, 1.00f, 1.0f};
    if (model == "frictional-contact")
        return {0.95f, 0.30f, 0.30f, 1.0f};
    return {0.85f, 0.85f, 0.85f, 1.0f};
}

}  // namespace

Result<std::vector<std::pair<std::string, std::shared_ptr<const resonant::visualization::FieldDataset>>>>
MatterController::visualizationDatasets(const QString& architecture, const json& options, json& report) const
{
    using Sets = std::vector<std::pair<std::string, std::shared_ptr<const resonant::visualization::FieldDataset>>>;
    json asked = options;
    asked["datasets"] = true;
    auto r = document_->services().matter.evaluate(DocumentController::guiContext(), architecture.toStdString(), "visualization", asked);
    if (!r)
        return Result<Sets>::failure(r.error().message);
    Sets sets;
    for (const json& d : r.value().value("data", json::array())) {
        auto dataset = resonant::visualization::fieldDatasetFromJson(d.at("dataset"));
        if (!dataset)
            return Result<Sets>::failure("the dataset " + d.value("id", std::string()) + " could not be read: " + dataset.message());
        sets.emplace_back(d.value("id", std::string()), std::make_shared<const resonant::visualization::FieldDataset>(std::move(dataset.value())));
    }
    report = r.value();
    report.erase("data");
    return sets;
}

Result<json> MatterController::evaluate(const QString& architecture, const QString& operation, const json& options) const
{
    return unwrap(document_->services().matter.evaluate(DocumentController::guiContext(), architecture.toStdString(), operation.toStdString(), options));
}

Result<json> MatterController::showView(const QString& architecture, const QString& stack, const QString& field, const json& options,
                                        const MatterViewLayers& layers)
{
    auto r = document_->services().matter.materialView(DocumentController::guiContext(), architecture.toStdString(), stack.toStdString(), field.toStdString(), options);
    if (!r)
        return Result<json>::failure(r.error().message);
    json view = r.value();
    const bool hasField = view.contains("field") && layers.field;
    // Placement: beside the scene, along x, at its floor and centred across it.
    Vec3 offset = Vec3::Zero();
    if (sceneBounds_) {
        const resonant::Aabb scene = sceneBounds_();
        if (scene.isValid()) {
            const double size = view.value("size", 0.0);
            const double gap = 0.25 * std::max(size, (scene.max - scene.min).maxCoeff());
            offset = Vec3(scene.max.x() + gap, 0.5 * (scene.min.y() + scene.max.y()), scene.min.z());
            view["notes"].push_back("drawn beside the scene, shifted by (" + std::to_string(offset.x()) + ", " + std::to_string(offset.y()) + ", " +
                                    std::to_string(offset.z()) + ") m from the stack's own frame");
        }
    }
    resonant::Aabb bounds;
    viewItems_.clear();
    viewLines_.clear();
    viewMesh_.reset();
    if (layers.regions) {
        size_t k = 0;
        for (const json& region : view["regions"]) {
            auto p = points(region["positions"]);
            for (Vec3& x : p) {
                x += offset;
                bounds.extend(x);
            }
            const json& t = region["triangles"];
            const json outer = region.value("outer", json::array());
            auto mesh = std::make_shared<resonant::TriangleMesh>();
            for (size_t i = 0; i + 2 < t.size(); i += 3) {
                // With a field on the surface: only the boundaries between regions (inside the body).
                if (hasField && i / 3 < outer.size() && outer[i / 3].get<int>() != 0)
                    continue;
                const Vec3 a = p[t[i].get<size_t>()], b = p[t[i + 1].get<size_t>()], c = p[t[i + 2].get<size_t>()];
                const Vec3 n = (b - a).cross(c - a).normalized();
                mesh->addTriangle(mesh->addVertex(a, n), mesh->addVertex(b, n), mesh->addVertex(c, n));
            }
            resonant::render::DrawItem item;
            item.mesh = mesh;
            item.color = regionColour(k++, hasField ? std::min(layers.opacity, 0.35f) : layers.opacity);
            viewItems_.push_back(item);
        }
    }
    const auto addLines = [&](const json& list, const Eigen::Vector4f& colour) {
        for (const json& l : list)
            viewLines_.push_back({Vec3(l[0].get<double>(), l[1].get<double>(), l[2].get<double>()) + offset,
                                  Vec3(l[3].get<double>(), l[4].get<double>(), l[5].get<double>()) + offset, colour});
    };
    if (layers.layerBoundaries)
        addLines(view["layerBoundaries"], Eigen::Vector4f(0.95f, 0.95f, 0.95f, 1.0f));
    if (layers.interfaces)
        for (const json& i : view["interfaces"])
            addLines(i["outline"], interfaceColour(i.value("mechanical", std::string())));
    if (layers.directions)
        for (const json& d : view["directions"]) {
            const Vec3 at = Vec3(d["at"][0].get<double>(), d["at"][1].get<double>(), d["at"][2].get<double>()) + offset;
            const Vec3 dir(d["direction"][0].get<double>(), d["direction"][1].get<double>(), d["direction"][2].get<double>());
            viewLines_.push_back({at - 0.5 * dir, at + 0.5 * dir, Eigen::Vector4f(1.0f, 0.86f, 0.2f, 1.0f)});
        }
    if (hasField) {
        const json& f = view["field"];
        auto mesh = std::make_shared<resonant::render::ScalarMesh>();
        auto p = points(f["positions"]);
        for (Vec3& x : p) {
            x += offset;
            bounds.extend(x);
        }
        const json& t = f["triangles"];
        mesh->normals.assign(p.size(), Eigen::Vector3f::Zero());
        for (size_t i = 0; i < p.size(); ++i) {
            mesh->positions.push_back(p[i].cast<float>());
            mesh->values.push_back(f["values"][i].get<float>());
        }
        for (size_t i = 0; i + 2 < t.size(); i += 3) {
            const std::uint32_t a = t[i].get<std::uint32_t>(), b = t[i + 1].get<std::uint32_t>(), c = t[i + 2].get<std::uint32_t>();
            const Eigen::Vector3f n = (mesh->positions[b] - mesh->positions[a]).cross(mesh->positions[c] - mesh->positions[a]);
            for (std::uint32_t v : {a, b, c})
                mesh->normals[v] += n;
            mesh->indices.insert(mesh->indices.end(), {a, b, c});
        }
        for (auto& n : mesh->normals)
            n = n.norm() > 0 ? Eigen::Vector3f(n.normalized()) : Eigen::Vector3f::UnitZ();
        mesh->minimum = static_cast<float>(f["minimum"].get<double>());
        mesh->scale = static_cast<float>(f["maximum"].get<double>());
        if (!(mesh->scale > mesh->minimum))
            mesh->scale = mesh->minimum + std::max(1e-12f, std::abs(mesh->minimum) * 1e-6f);
        viewMesh_ = mesh;
    }
    emit viewChanged();
    if (bounds.isValid())
        emit frameRequested(bounds);
    return view;
}

void MatterController::clearView()
{
    viewItems_.clear();
    viewLines_.clear();
    viewMesh_.reset();
    emit viewChanged();
}

Result<MatterCadFile> MatterController::exportCad(const QString& architecture, const QString& stack, const QString& format, const json& options) const
{
    auto r = document_->services().matter.exportCad(DocumentController::guiContext(), architecture.toStdString(), stack.toStdString(), format.toStdString(), options);
    if (!r)
        return Result<MatterCadFile>::failure(r.error().message);
    MatterCadFile out;
    out.content = QString::fromStdString(r.value().content);
    out.extension = QString::fromStdString(r.value().fileExtension);
    for (const auto& n : r.value().notes)
        out.notes << QString::fromStdString(n);
    return out;
}

