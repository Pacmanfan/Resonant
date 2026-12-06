#include "optics/OpticalAssembly.h"

#include <cmath>
#include <set>

namespace resonant::optics {

using nlohmann::json;

namespace {

json arr(const Vec3& v)
{
    return json::array({v.x(), v.y(), v.z()});
}

Result<Vec3> readVec(const json& j, const char* key, const Vec3& fallback)
{
    if (!j.contains(key))
        return fallback;
    const json& a = j.at(key);
    if (!a.is_array() || a.size() != 3 || !a[0].is_number() || !a[1].is_number() || !a[2].is_number())
        return Result<Vec3>::failure(std::string("'") + key + "' must be [x, y, z]");
    return Vec3(a[0].get<double>(), a[1].get<double>(), a[2].get<double>());
}

bool positive(double v)
{
    return std::isfinite(v) && v > 0.0;
}

}  // namespace

json AssemblyFace::toJson() const
{
    if (isFlat())
        return {{"shape", "flat"}};
    return {{"shape", "height-field"}, {"nx", field.nx}, {"ny", field.ny}, {"heights", field.z}};
}

Result<AssemblyFace> AssemblyFace::fromJson(const json& j, double width, double height)
{
    using R = Result<AssemblyFace>;
    AssemblyFace f;
    f.field = HeightField::flat(2, 2, width, height);
    if (j.is_null() || (j.is_object() && j.empty()))
        return f;
    if (!j.is_object())
        return R::failure("a face is an object");
    f.shape = j.value("shape", std::string("flat"));
    if (f.shape == "flat")
        return f;
    if (f.shape != "height-field")
        return R::failure("a face is flat or a height-field");
    f.field.nx = j.value("nx", 2);
    f.field.ny = j.value("ny", 2);
    f.field.width = width;
    f.field.height = height;
    if (f.field.nx < 2 || f.field.ny < 2 || f.field.nx > 4097 || f.field.ny > 4097)
        return R::failure("a height-field face has 2 to 4097 nodes per side");
    f.field.z = j.value("heights", std::vector<double>());
    if (f.field.z.size() != std::size_t(f.field.nx) * std::size_t(f.field.ny))
        return R::failure("a height-field face's heights must number nx * ny");
    for (double z : f.field.z)
        if (!std::isfinite(z))
            return R::failure("a height-field face's heights must be finite");
    return f;
}

Status AssemblyComponent::validate() const
{
    const std::string who = "component '" + id + "': ";
    if (id.empty())
        return Status::failure("a component needs an id");
    if (kind != "plate" && kind != "lens" && kind != "mirror" && kind != "absorber")
        return Status::failure(who + "a component is a plate, a lens, a mirror or an absorber");
    if (!position.allFinite() || !axis.allFinite() || !up.allFinite() || axis.norm() < 1e-12 || up.norm() < 1e-12)
        return Status::failure(who + "it needs a finite position, axis and up vector");
    if (axis.normalized().cross(up.normalized()).norm() < 1e-9)
        return Status::failure(who + "its up vector must not be parallel to its axis");
    if (kind == "lens") {
        if (!positive(diameter) || !positive(thickness))
            return Status::failure(who + "a lens needs a positive diameter and thickness");
        return Status::success();
    }
    if (!positive(width) || !positive(height))
        return Status::failure(who + "it needs a positive width and height");
    if (kind == "plate") {
        if (!positive(thickness))
            return Status::failure(who + "a plate needs a positive thickness");
        const double low = (front.isFlat() ? 0.0 : front.field.minZ()) + (back.isFlat() ? 0.0 : back.field.minZ());
        if (thickness + low <= 0.0)
            return Status::failure(who + "its faces cross (thickness + lowest heights <= 0)");
    }
    if (material.empty() && kind != "absorber")
        return Status::failure(who + "it needs a material");
    return Status::success();
}

json AssemblyComponent::element() const
{
    const Vec3 w = axis.normalized();
    if (kind == "plate")
        return {{"type", "plate"}, {"id", id}, {"name", name}, {"medium", material}, {"center", arr(position)}, {"normal", arr(w)},
                {"up", arr(up)}, {"width", width}, {"height", height}, {"thickness", thickness}, {"front", front.toJson()},
                {"back", back.toJson()}};
    if (kind == "lens")
        return {{"type", "lens"}, {"id", id}, {"name", name}, {"medium", material}, {"center", arr(position)}, {"axis", arr(w)},
                {"up", arr(up)}, {"diameter", diameter}, {"thickness", thickness}, {"frontRadius", frontRadius}, {"backRadius", backRadius}};
    HeightField field = front.field;
    field.width = width;
    field.height = height;
    const OpticalSurface surface = front.isFlat() ? OpticalSurface::plane(position, w, up, width, height)
                                                  : OpticalSurface::heightField(position, w, up, field);
    json e = {{"type", kind}, {"id", id}, {"name", name}, {"surface", surface.toJson()}};
    if (kind == "mirror") {
        e["coating"] = material;
        e["twoSided"] = twoSided;
    }
    return e;
}

json AssemblyComponent::toJson() const
{
    json j = {{"id", id},         {"name", name},           {"kind", kind},       {"material", material},
              {"position", arr(position)}, {"axis", arr(axis)}, {"up", arr(up)}};
    if (kind == "lens") {
        j["diameter"] = diameter;
        j["thickness"] = thickness;
        j["frontRadius"] = frontRadius;
        j["backRadius"] = backRadius;
        return j;
    }
    j["width"] = width;
    j["height"] = height;
    if (kind == "plate") {
        j["thickness"] = thickness;
        j["back"] = back.toJson();
    }
    if (kind != "absorber")
        j["front"] = front.toJson();
    if (kind == "mirror")
        j["twoSided"] = twoSided;
    return j;
}

Result<AssemblyComponent> AssemblyComponent::fromJson(const json& j)
{
    using R = Result<AssemblyComponent>;
    if (!j.is_object())
        return R::failure("a component is an object");
    AssemblyComponent c;
    try {
        c.id = j.value("id", c.id);
        c.name = j.value("name", c.id);
        c.kind = j.value("kind", c.kind);
        c.material = j.value("material", c.kind == "mirror" ? std::string("aluminium") : c.kind == "absorber" ? std::string() : c.material);
        auto p = readVec(j, "position", c.position);
        auto a = readVec(j, "axis", c.axis);
        auto u = readVec(j, "up", c.up);
        if (!p || !a || !u)
            return R::failure("component '" + c.id + "': " + (!p ? p.message() : !a ? a.message() : u.message()));
        c.position = p.value();
        c.axis = a.value();
        c.up = u.value();
        c.width = j.value("width", c.width);
        c.height = j.value("height", c.width);
        c.thickness = j.value("thickness", c.thickness);
        c.diameter = j.value("diameter", c.diameter);
        c.frontRadius = j.value("frontRadius", 0.0);
        c.backRadius = j.value("backRadius", 0.0);
        c.twoSided = j.value("twoSided", false);
    } catch (const json::exception& e) {
        return R::failure("component '" + c.id + "': " + e.what());
    }
    auto f = AssemblyFace::fromJson(j.value("front", json::object()), c.width, c.height);
    if (!f)
        return R::failure("component '" + c.id + "': front face: " + f.message());
    auto b = AssemblyFace::fromJson(j.value("back", json::object()), c.width, c.height);
    if (!b)
        return R::failure("component '" + c.id + "': back face: " + b.message());
    c.front = f.take();
    c.back = b.take();
    if (Status s = c.validate(); !s)
        return R::failure(s.message());
    return c;
}

Status OpticalAssembly::validate() const
{
    std::set<std::string> ids;
    for (const AssemblyComponent& c : components) {
        if (Status s = c.validate(); !s)
            return s;
        if (!ids.insert(c.id).second)
            return Status::failure("two components are named '" + c.id + "'");
    }
    return Status::success();
}

const AssemblyComponent* OpticalAssembly::find(const std::string& componentId) const
{
    for (const AssemblyComponent& c : components)
        if (c.id == componentId)
            return &c;
    return nullptr;
}

AssemblyComponent* OpticalAssembly::find(const std::string& componentId)
{
    for (AssemblyComponent& c : components)
        if (c.id == componentId)
            return &c;
    return nullptr;
}

void OpticalAssembly::addTo(OpticalScene& scene) const
{
    for (const AssemblyComponent& c : components)
        scene.elements.push_back(c.element());
}

json OpticalAssembly::toJson() const
{
    json list = json::array();
    for (const AssemblyComponent& c : components)
        list.push_back(c.toJson());
    return {{"id", id}, {"name", name}, {"components", list}};
}

Result<OpticalAssembly> OpticalAssembly::fromJson(const json& j)
{
    using R = Result<OpticalAssembly>;
    if (!j.is_object())
        return R::failure("an assembly is an object");
    OpticalAssembly a;
    a.id = j.value("id", a.id);
    a.name = j.value("name", a.id);
    const json list = j.value("components", json::array());
    if (!list.is_array())
        return R::failure("an assembly's components are a list");
    for (const json& c : list) {
        auto component = AssemblyComponent::fromJson(c);
        if (!component)
            return R::failure(component.message());
        a.components.push_back(component.take());
    }
    if (Status s = a.validate(); !s)
        return R::failure(s.message());
    return a;
}

}  // namespace resonant::optics
