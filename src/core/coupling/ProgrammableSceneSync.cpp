#include "coupling/ProgrammableSceneSync.h"

#include "geometry/Geometry.h"
#include "programmable/Configurations.h"
#include "project/Project.h"
#include "scene/SceneObject.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace resonant::coupling {

using namespace programmable;

namespace {

// Z-Y-X Euler angles of R = Rz(z) Ry(y) Rx(x) (foundation/Transform's convention).
Vec3 eulerZYX(const Mat3& r)
{
    const double y = std::asin(std::clamp(-r(2, 0), -1.0, 1.0));
    const double x = std::atan2(r(2, 1), r(2, 2));
    const double z = std::atan2(r(1, 0), r(0, 0));
    return {x, y, z};
}

Result<Geometry> geometryOf(const Shape& s)
{
    auto set = [](Geometry& g, const char* key, double v) { return g.setParameter(key, v); };
    switch (s.kind) {
    case ShapeKind::Box: {
        auto g = Geometry::create("box");
        if (!g)
            return g;
        if (!set(g.value(), "width", 2 * s.halfExtents.x()) || !set(g.value(), "depth", 2 * s.halfExtents.y())
            || !set(g.value(), "height", 2 * s.halfExtents.z()))
            return Result<Geometry>::failure("the box's dimensions are out of the geometry kind's range");
        return g;
    }
    case ShapeKind::Sphere: {
        auto g = Geometry::create("sphere");
        if (!g || !set(g.value(), "radius", s.radius))
            return Result<Geometry>::failure("the sphere's radius is out of range");
        return g;
    }
    case ShapeKind::Cylinder:
    case ShapeKind::Capsule: {
        auto g = Geometry::create("cylinder");
        const double h = s.kind == ShapeKind::Capsule ? s.length + 2 * s.radius : s.length;
        if (!g || !set(g.value(), "radius", s.radius) || !set(g.value(), "height", h))
            return Result<Geometry>::failure("the cylinder's dimensions are out of range");
        return g;
    }
    case ShapeKind::None: break;
    }
    return Result<Geometry>::failure("no shape");
}

}  // namespace

Status syncScene(Project& project, Structure& s, const ConfigurationState& state)
{
    auto poses = worldPoses(s, state);
    if (!poses)
        return Status::failure(poses.message());
    // The structure's group: found by the first component's recorded object's parent, else new.
    Id groupId;
    for (const programmable::Component& c : s.components)
        if (!c.sceneObject.empty())
            if (const SceneObject* o = project.scene.find(Id(c.sceneObject)); o && o->parent() && !project.scene.isRoot(*o->parent())) {
                groupId = o->parent()->id();
                break;
            }
    if (groupId.isNull()) {
        auto group = std::make_unique<SceneObject>(Id::generate(), object_types::Group);
        group->state.name = (s.name.empty() ? s.id : s.name) + " (programmable structure)";
        auto inserted = project.scene.insert(std::move(group));
        if (!inserted)
            return Status::failure(inserted.message());
        groupId = inserted.value()->id();
    }
    for (programmable::Component& c : s.components) {
        if (c.shape.kind == ShapeKind::None)
            continue;
        auto g = geometryOf(c.shape);
        if (!g)
            return Status::failure(c.id + ": " + g.message());
        const Mat4& pose = poses.value().at(c.id);
        Mat3 r = pose.topLeftCorner<3, 3>();
        if (c.shape.kind == ShapeKind::Cylinder || c.shape.kind == ShapeKind::Capsule)
            r = r * Eigen::AngleAxisd(std::numbers::pi / 2, Vec3::UnitY()).toRotationMatrix();  // the kind's axis is z, the shape's x
        ObjectState st;
        st.name = (c.name.empty() ? c.id : c.name) + (c.shape.kind == ShapeKind::Capsule ? " (capsule shown as a cylinder)" : "")
                  + (state.stowed.count(c.id) ? " [stowed]" : "");
        st.local.position = pose.topRightCorner<3, 1>();
        st.local.rotation = eulerZYX(r);
        st.geometry = g.take();
        SceneObject* existing = c.sceneObject.empty() ? nullptr : project.scene.find(Id(c.sceneObject));
        if (existing) {
            st.materialId = existing->state.materialId;
            if (Status set = project.scene.setState(existing->id(), st); !set)
                return set;
        } else {
            auto object = std::make_unique<SceneObject>(Id::generate(), object_types::Geometry);
            object->state = st;
            auto inserted = project.scene.insert(std::move(object), groupId);
            if (!inserted)
                return Status::failure(inserted.message());
            c.sceneObject = inserted.value()->id().str();
        }
    }
    return Status::success();
}

}  // namespace resonant::coupling
