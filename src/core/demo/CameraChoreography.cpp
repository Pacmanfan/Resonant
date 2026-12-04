#include "demo/CameraChoreography.h"

#include "foundation/Transform.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <map>
#include <set>
#include <sstream>

namespace resonant::demo {

using json = nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kMaxPitch = 89.0 * kPi / 180.0;

double rad(double degrees)
{
    return degrees * kPi / 180.0;
}
double deg(double radians)
{
    return radians * 180.0 / kPi;
}
bool isNumber(const json& v)
{
    return v.is_number();
}
bool isVec3(const json& v)
{
    return v.is_array() && v.size() == 3 && std::all_of(v.begin(), v.end(), isNumber);
}
Vec3 vec3(const json& v)
{
    return {v[0].get<double>(), v[1].get<double>(), v[2].get<double>()};
}
json arr(const Vec3& v)
{
    return json::array({v.x(), v.y(), v.z()});
}
std::string num(double v)
{
    std::ostringstream out;
    out << std::setprecision(4) << v;
    return out.str();
}
std::string at(double t)
{
    return "at " + num(t) + " s";
}
double boxRadius(const Aabb& box)
{
    return std::max(0.5 * box.size().norm(), 1e-3);
}
std::string text(const json& p, const char* key)
{
    const auto it = p.find(key);
    return it != p.end() && it->is_string() ? it->get<std::string>() : std::string();
}
double number(const json& p, const char* key, double fallback)
{
    const auto it = p.find(key);
    return it != p.end() && it->is_number() ? it->get<double>() : fallback;
}
// The short way round from a to b.
double turn(double a, double b)
{
    double d = std::fmod(b - a, 2.0 * kPi);
    if (d > kPi)
        d -= 2.0 * kPi;
    else if (d < -kPi)
        d += 2.0 * kPi;
    return d;
}

}  // namespace

// --- the camera ------------------------------------------------------------------------------------

Vec3 CameraState::eye() const
{
    const double cp = std::cos(pitch);
    return target + distance * Vec3(cp * std::cos(yaw), cp * std::sin(yaw), std::sin(pitch));
}

Vec3 CameraState::forward() const
{
    const double cp = std::cos(pitch);
    return -Vec3(cp * std::cos(yaw), cp * std::sin(yaw), std::sin(pitch));
}

Vec3 CameraState::right() const
{
    return forward().cross(Vec3::UnitZ()).normalized();
}

Vec3 CameraState::up() const
{
    return right().cross(forward()).normalized();
}

double CameraState::nearPlane() const
{
    return nearClip > 0.0 ? nearClip : std::max(1e-6, distance * 0.01);
}

bool CameraState::finite() const
{
    return target.allFinite() && std::isfinite(distance) && std::isfinite(yaw) && std::isfinite(pitch) && std::isfinite(fov) && std::isfinite(nearClip);
}

CameraState CameraState::looking(const Vec3& eye, const Vec3& target, double fov, const CameraState& fallback)
{
    CameraState s = fallback;
    s.target = target;
    s.fov = fov;
    const Vec3 d = eye - target;
    const double n = d.norm();
    if (!(n > 1e-12))
        return s;
    s.distance = n;
    const double horizontal = std::hypot(d.x(), d.y());
    if (horizontal > 1e-9 * n)
        s.yaw = std::atan2(d.y(), d.x());
    s.pitch = std::clamp(std::asin(std::clamp(d.z() / n, -1.0, 1.0)), -kMaxPitch, kMaxPitch);
    return s;
}

CameraState CameraState::looking(const Vec3& eye, const Vec3& target, double fov)
{
    return looking(eye, target, fov, CameraState{});
}

json toJson(const CameraState& s)
{
    json j = {{"target", arr(s.target)}, {"distance", s.distance}, {"yaw", deg(s.yaw)}, {"pitch", deg(s.pitch)},
              {"fov", deg(s.fov)},       {"eye", arr(s.eye())}};
    if (s.nearClip > 0.0)
        j["near"] = s.nearClip;
    return j;
}

Result<CameraState> cameraStateFromJson(const json& j, const CameraState& base)
{
    if (!j.is_object())
        return Result<CameraState>::failure("a camera is an object");
    CameraState s = base;
    for (const auto& [key, value] : j.items()) {
        if (key == "eye")
            continue;
        if (key == "target") {
            if (!isVec3(value))
                return Result<CameraState>::failure("a camera's target is [x, y, z]");
            s.target = vec3(value);
            continue;
        }
        if (key != "distance" && key != "yaw" && key != "pitch" && key != "fov" && key != "near")
            return Result<CameraState>::failure("unknown camera field '" + key + "'");
        if (!value.is_number())
            return Result<CameraState>::failure("a camera's " + key + " is a number");
        const double v = value.get<double>();
        if (key == "distance") {
            if (!(v > 0.0))
                return Result<CameraState>::failure("a camera's distance is positive");
            s.distance = v;
        } else if (key == "yaw") {
            s.yaw = rad(v);
        } else if (key == "pitch") {
            if (std::abs(v) > 90.0)
                return Result<CameraState>::failure("a camera's pitch is between -90 and 90 degrees");
            s.pitch = rad(std::clamp(v, -89.0, 89.0));
        } else if (key == "fov") {
            if (!(v >= 1.0 && v <= 170.0))
                return Result<CameraState>::failure("a camera's field of view is between 1 and 170 degrees");
            s.fov = rad(v);
        } else {
            if (!(v > 0.0))
                return Result<CameraState>::failure("a camera's near clipping distance is positive");
            s.nearClip = v;
        }
    }
    return s;
}

// --- easing and interpolation ----------------------------------------------------------------------

const std::vector<std::string>& easingNames()
{
    static const std::vector<std::string> names = {"linear", "ease-in", "ease-out", "ease-in-out", "smooth"};
    return names;
}

const std::vector<std::string>& transitionNames()
{
    static const std::vector<std::string> names = {"cut", "blend", "fly"};
    return names;
}

std::string_view toString(Easing e)
{
    return easingNames()[static_cast<size_t>(e)];
}

std::string_view toString(Transition t)
{
    return transitionNames()[static_cast<size_t>(t)];
}

std::optional<Easing> easingFromName(const std::string& name)
{
    const auto& all = easingNames();
    const auto it = std::find(all.begin(), all.end(), name);
    return it == all.end() ? std::nullopt : std::optional<Easing>(static_cast<Easing>(it - all.begin()));
}

std::optional<Transition> transitionFromName(const std::string& name)
{
    const auto& all = transitionNames();
    const auto it = std::find(all.begin(), all.end(), name);
    return it == all.end() ? std::nullopt : std::optional<Transition>(static_cast<Transition>(it - all.begin()));
}

double ease(Easing e, double s)
{
    s = std::clamp(s, 0.0, 1.0);
    switch (e) {
    case Easing::Linear:
        return s;
    case Easing::EaseIn:
        return s * s * s;
    case Easing::EaseOut: {
        const double r = 1.0 - s;
        return 1.0 - r * r * r;
    }
    case Easing::EaseInOut:
        return s < 0.5 ? 4.0 * s * s * s : 1.0 - std::pow(2.0 - 2.0 * s, 3.0) / 2.0;
    case Easing::Smooth:
        return s * s * s * (s * (6.0 * s - 15.0) + 10.0);
    }
    return s;
}

CameraState interpolate(const CameraState& a, const CameraState& b, double s, Transition t)
{
    s = std::clamp(s, 0.0, 1.0);
    if (t == Transition::Cut)
        return s < 1.0 ? a : b;
    const double fov = (1.0 - s) * a.fov + s * b.fov;
    if (t == Transition::Fly) {
        CameraState r = CameraState::looking((1.0 - s) * a.eye() + s * b.eye(), (1.0 - s) * a.target + s * b.target, fov,
                                             interpolate(a, b, s, Transition::Blend));
        r.nearClip = (1.0 - s) * a.nearClip + s * b.nearClip;
        return r;
    }
    CameraState r;
    r.target = (1.0 - s) * a.target + s * b.target;
    r.distance = a.distance > 0.0 && b.distance > 0.0 ? a.distance * std::pow(b.distance / a.distance, s) : (1.0 - s) * a.distance + s * b.distance;
    r.yaw = a.yaw + s * turn(a.yaw, b.yaw);
    r.pitch = (1.0 - s) * a.pitch + s * b.pitch;
    r.fov = fov;
    r.nearClip = (1.0 - s) * a.nearClip + s * b.nearClip;
    return r;
}

// --- the scene ---------------------------------------------------------------------------------------

double CameraScene::radius() const
{
    return bounds.isValid() ? boxRadius(bounds) : 1.0;
}

const CameraSceneObject* CameraScene::find(const std::string& nameOrId) const
{
    for (const CameraSceneObject& o : objects)
        if (o.name == nameOrId)
            return &o;
    for (const CameraSceneObject& o : objects)
        if (!o.id.empty() && o.id == nameOrId)
            return &o;
    return nullptr;
}

std::optional<Aabb> CameraScene::boxOf(const std::string& reference) const
{
    if (reference == "scene")
        return bounds.isValid() ? std::optional<Aabb>(bounds) : std::nullopt;
    if (reference == "selection")
        return selection.isValid() ? std::optional<Aabb>(selection) : std::nullopt;
    if (reference == "field") {
        const Aabb box = fieldAbove(0.5);
        return box.isValid() ? std::optional<Aabb>(box) : std::nullopt;
    }
    if (const CameraSceneObject* o = find(reference); o && o->box.isValid())
        return o->box;
    return std::nullopt;
}

std::optional<Vec3> CameraScene::fieldPeak() const
{
    const CameraFieldSample* best = nullptr;
    for (const CameraFieldSample& s : field)
        if (s.magnitude > 0.0 && (!best || s.magnitude > best->magnitude))
            best = &s;
    return best ? std::optional<Vec3>(best->position) : std::nullopt;
}

Aabb CameraScene::fieldAbove(double level) const
{
    double peak = 0.0;
    for (const CameraFieldSample& s : field)
        peak = std::max(peak, s.magnitude);
    Aabb box;
    if (!(peak > 0.0))
        return box;
    for (const CameraFieldSample& s : field)
        if (s.magnitude >= level * peak)
            box.extend(s.position);
    return box;
}

// --- bookmarks ---------------------------------------------------------------------------------------

Status CameraBookmark::validate() const
{
    if (id.empty())
        return Status::failure("a camera bookmark needs an id");
    if (id.find_first_of(" \t\n") != std::string::npos)
        return Status::failure("the camera bookmark id '" + id + "' has a space");
    if (fov && !(*fov >= 1.0 && *fov <= 170.0))
        return Status::failure("the camera bookmark '" + id + "': a field of view is between 1 and 170 degrees");
    if (state) {
        if (!subject.empty())
            return Status::failure("the camera bookmark '" + id + "' is either a camera or a view of a subject, not both");
        if (!state->finite())
            return Status::failure("the camera bookmark '" + id + "': its camera is not a number");
        return Status::success();
    }
    if (subject.empty())
        return Status::failure("the camera bookmark '" + id + "' needs a camera or a subject to frame");
    if (!(fill > 0.0 && fill <= 10.0))
        return Status::failure("the camera bookmark '" + id + "': fill is a fraction of the view, above 0 and at most 10");
    if (std::abs(pitch) > 89.0)
        return Status::failure("the camera bookmark '" + id + "': the pitch is between -89 and 89 degrees");
    return Status::success();
}

Result<CameraBookmark> bookmarkFromJson(const json& j)
{
    if (!j.is_object())
        return Result<CameraBookmark>::failure("a camera bookmark is an object");
    static const std::set<std::string> keys = {"id", "name", "description", "subject", "yaw", "pitch", "fill", "fov", "camera"};
    CameraBookmark b;
    for (const auto& [key, value] : j.items()) {
        if (!keys.count(key))
            return Result<CameraBookmark>::failure("unknown camera bookmark field '" + key + "'");
        if ((key == "id" || key == "name" || key == "description" || key == "subject") && !value.is_string())
            return Result<CameraBookmark>::failure("a camera bookmark's " + key + " is text");
        if ((key == "yaw" || key == "pitch" || key == "fill" || key == "fov") && !value.is_number())
            return Result<CameraBookmark>::failure("a camera bookmark's " + key + " is a number");
    }
    b.id = text(j, "id");
    b.name = text(j, "name");
    b.description = text(j, "description");
    b.subject = text(j, "subject");
    b.yaw = number(j, "yaw", b.yaw);
    b.pitch = number(j, "pitch", b.pitch);
    b.fill = number(j, "fill", b.fill);
    if (j.contains("fov"))
        b.fov = j["fov"].get<double>();
    if (j.contains("camera")) {
        auto s = cameraStateFromJson(j["camera"]);
        if (!s)
            return Result<CameraBookmark>::failure("the camera bookmark '" + b.id + "': " + s.message());
        b.state = s.take();
    }
    if (Status s = b.validate(); !s)
        return Result<CameraBookmark>::failure(s.message());
    return b;
}

json toJson(const CameraBookmark& b)
{
    json j = {{"id", b.id}};
    if (!b.name.empty())
        j["name"] = b.name;
    if (!b.description.empty())
        j["description"] = b.description;
    if (b.state) {
        json c = toJson(*b.state);
        c.erase("eye");
        j["camera"] = c;
    } else {
        j["subject"] = b.subject;
        j["yaw"] = b.yaw;
        j["pitch"] = b.pitch;
        j["fill"] = b.fill;
    }
    if (b.fov)
        j["fov"] = *b.fov;
    return j;
}

Result<std::vector<CameraBookmark>> bookmarkLibraryFromJson(const json& doc)
{
    using R = Result<std::vector<CameraBookmark>>;
    if (!doc.is_object() || doc.value("format", std::string()) != kCameraBookmarksFormat)
        return R::failure(std::string("a camera bookmark library has the format ") + kCameraBookmarksFormat);
    if (doc.value("version", 0) != 1)
        return R::failure("a camera bookmark library is version 1");
    const auto list = doc.find("bookmarks");
    if (list == doc.end() || !list->is_array())
        return R::failure("a camera bookmark library has a list of bookmarks");
    std::vector<CameraBookmark> out;
    std::set<std::string> ids;
    for (const json& entry : *list) {
        auto b = bookmarkFromJson(entry);
        if (!b)
            return R::failure(b.message());
        if (!ids.insert(b.value().id).second)
            return R::failure("the camera bookmark '" + b.value().id + "' is defined twice");
        out.push_back(b.take());
    }
    return out;
}

json bookmarkLibraryToJson(const std::vector<CameraBookmark>& bookmarks)
{
    json list = json::array();
    for (const CameraBookmark& b : bookmarks)
        list.push_back(toJson(b));
    return {{"format", kCameraBookmarksFormat}, {"version", 1}, {"bookmarks", list}};
}

const std::vector<std::string>& standardBookmarks()
{
    static const std::vector<std::string> ids = {"overview", "front", "side", "top", "isometric", "close-up", "field"};
    return ids;
}

double framingDistance(double radius, double fill, double fov)
{
    return radius / (std::max(fill, 1e-9) * std::sin(0.5 * fov));
}

Result<CameraState> resolveBookmark(const CameraBookmark& b, const CameraScene& scene, const CameraState& current, const std::string& subject)
{
    if (b.state) {
        CameraState s = *b.state;
        if (b.fov)
            s.fov = rad(*b.fov);
        return s;
    }
    const std::string reference = subject.empty() ? b.subject : subject;
    const auto box = scene.boxOf(reference);
    if (!box) {
        const std::string why = reference == "selection" ? "nothing is selected"
                                : reference == "field"   ? "no field is shown"
                                : reference == "scene"   ? "the scene shows nothing"
                                                         : "the scene has no object '" + reference + "'";
        return Result<CameraState>::failure("the camera bookmark '" + b.id + "' frames the " + reference + ", and " + why);
    }
    CameraState s = current;
    if (b.fov)
        s.fov = rad(*b.fov);
    s.yaw = rad(b.yaw);
    s.pitch = rad(std::clamp(b.pitch, -89.0, 89.0));
    s.target = box->center();
    s.distance = framingDistance(boxRadius(*box), b.fill, s.fov);
    return s;
}

const CameraBookmark* findBookmark(const std::vector<CameraBookmark>& bookmarks, const std::string& id)
{
    // The last definition wins: a sequence's own or the user's bookmark replaces a bundled one of the same id.
    for (auto it = bookmarks.rbegin(); it != bookmarks.rend(); ++it)
        if (it->id == id)
            return &*it;
    return nullptr;
}

// --- safety ------------------------------------------------------------------------------------------

std::string_view toString(SafetyMode m)
{
    switch (m) {
    case SafetyMode::Correct:
        return "correct";
    case SafetyMode::Check:
        return "check";
    case SafetyMode::Off:
        return "off";
    }
    return "correct";
}

Result<CameraSafety> safetyFromJson(const json& j, CameraSafety s)
{
    using R = Result<CameraSafety>;
    if (j.is_null())
        return s;
    if (!j.is_object())
        return R::failure("the camera's safety is an object");
    static const std::set<std::string> numbers = {"minDistance", "maxDistance", "minFov", "maxFov", "clearance", "margin", "minFill", "maxTurnRate", "maxZoomRate"};
    for (const auto& [key, value] : j.items()) {
        if (key == "mode") {
            const std::string m = value.is_string() ? value.get<std::string>() : std::string();
            if (m == "correct")
                s.mode = SafetyMode::Correct;
            else if (m == "check")
                s.mode = SafetyMode::Check;
            else if (m == "off")
                s.mode = SafetyMode::Off;
            else
                return R::failure("the camera's safety mode is correct, check or off");
        } else if (key == "avoid") {
            if (!value.is_array() || !std::all_of(value.begin(), value.end(), [](const json& v) { return v.is_string() && !v.get<std::string>().empty(); }))
                return R::failure("the camera's safety avoids a list of object names");
            s.avoid = value.get<std::vector<std::string>>();
        } else if (key == "subject") {
            if (!(value.is_string() && !value.get<std::string>().empty()) && !isVec3(value))
                return R::failure("the camera's subject is a reference (scene, selection, field, an object) or [x, y, z]");
            s.subject = value;
        } else if (numbers.count(key)) {
            if (!value.is_number())
                return R::failure("the camera's safety " + key + " is a number");
            const double v = value.get<double>();
            if ((key == "minDistance" || key == "maxDistance" || key == "maxTurnRate" || key == "maxZoomRate") && !(v > 0.0))
                return R::failure("the camera's safety " + key + " is positive");
            if ((key == "minFov" || key == "maxFov") && !(v >= 1.0 && v <= 170.0))
                return R::failure("the camera's safety " + key + " is between 1 and 170 degrees");
            if (key == "clearance" && !(v >= 0.0))
                return R::failure("the camera's safety clearance is zero or more");
            if (key == "margin" && !(v >= 0.0 && v < 1.0))
                return R::failure("the camera's safety margin is a fraction from 0 to below 1");
            if (key == "minFill" && !(v >= 0.0 && v < 1.0))
                return R::failure("the camera's safety minFill is a fraction from 0 to below 1");
            if (key == "minDistance")
                s.minDistance = v;
            else if (key == "maxDistance")
                s.maxDistance = v;
            else if (key == "minFov")
                s.minFov = v;
            else if (key == "maxFov")
                s.maxFov = v;
            else if (key == "clearance")
                s.clearance = v;
            else if (key == "margin")
                s.margin = v;
            else if (key == "minFill")
                s.minFill = v;
            else if (key == "maxTurnRate")
                s.maxTurnRate = v;
            else
                s.maxZoomRate = v;
        } else {
            return R::failure("unknown camera safety field '" + key + "'");
        }
    }
    if (s.minDistance && s.maxDistance && !(*s.minDistance < *s.maxDistance))
        return R::failure("the camera's minDistance is below its maxDistance");
    if (!(s.minFov < s.maxFov))
        return R::failure("the camera's minFov is below its maxFov");
    return s;
}

json toJson(const CameraSafety& s)
{
    json j = {{"mode", std::string(toString(s.mode))}, {"minFov", s.minFov},   {"maxFov", s.maxFov},          {"margin", s.margin},
              {"minFill", s.minFill},                  {"maxTurnRate", s.maxTurnRate}, {"maxZoomRate", s.maxZoomRate}};
    if (s.minDistance)
        j["minDistance"] = *s.minDistance;
    if (s.maxDistance)
        j["maxDistance"] = *s.maxDistance;
    if (s.clearance)
        j["clearance"] = *s.clearance;
    if (!s.avoid.empty())
        j["avoid"] = s.avoid;
    if (!s.subject.is_null())
        j["subject"] = s.subject;
    return j;
}

namespace {

struct Limits {
    double minDistance, maxDistance, minFov, maxFov, clearance;
};
Limits limitsOf(const CameraScene& scene, const CameraSafety& safety)
{
    const double r = scene.radius();
    return {safety.minDistance.value_or(0.005 * r), safety.maxDistance.value_or(50.0 * r), rad(safety.minFov), rad(safety.maxFov),
            safety.clearance.value_or(0.01 * r)};
}

bool avoided(const CameraSceneObject& o, const CameraSafety& safety)
{
    if (!o.solid)
        return false;
    return safety.avoid.empty() || std::find(safety.avoid.begin(), safety.avoid.end(), o.name) != safety.avoid.end() ||
           std::find(safety.avoid.begin(), safety.avoid.end(), o.id) != safety.avoid.end();
}

bool inBox(const Aabb& box, const Vec3& p, double grow)
{
    return (p.array() >= box.min.array() - grow).all() && (p.array() <= box.max.array() + grow).all();
}

double boxDistance(const Aabb& box, const Vec3& p)
{
    const Vec3 d = (box.min - p).cwiseMax(p - box.max).cwiseMax(Vec3::Zero());
    return d.norm();
}

// The closest point of triangle abc to p (Ericson, Real-Time Collision Detection, 5.1.5).
Vec3 closestOnTriangle(const Vec3& p, const Vec3& a, const Vec3& b, const Vec3& c)
{
    const Vec3 ab = b - a, ac = c - a, ap = p - a;
    const double d1 = ab.dot(ap), d2 = ac.dot(ap);
    if (d1 <= 0.0 && d2 <= 0.0)
        return a;
    const Vec3 bp = p - b;
    const double d3 = ab.dot(bp), d4 = ac.dot(bp);
    if (d3 >= 0.0 && d4 <= d3)
        return b;
    const double vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0 && d1 >= 0.0 && d3 <= 0.0)
        return a + (d1 / (d1 - d3)) * ab;
    const Vec3 cp = p - c;
    const double d5 = ab.dot(cp), d6 = ac.dot(cp);
    if (d6 >= 0.0 && d5 <= d6)
        return c;
    const double vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0 && d2 >= 0.0 && d6 <= 0.0)
        return a + (d2 / (d2 - d6)) * ac;
    const double va = d3 * d6 - d5 * d4;
    if (va <= 0.0 && (d4 - d3) >= 0.0 && (d5 - d6) >= 0.0)
        return b + ((d4 - d3) / ((d4 - d3) + (d5 - d6))) * (c - b);
    const double denom = 1.0 / (va + vb + vc);
    return a + ab * (vb * denom) + ac * (vc * denom);
}

// Inside a closed surface (ray parity) and the distance to it.
struct SurfaceTest {
    bool inside = false;
    double gap = std::numeric_limits<double>::infinity();
};
SurfaceTest testSurface(const CameraSceneObject& o, const Vec3& p)
{
    SurfaceTest r;
    if (!o.mesh || o.mesh->empty()) {
        r.inside = inBox(o.box, p, 0.0);
        r.gap = r.inside ? 0.0 : boxDistance(o.box, p);
        return r;
    }
    const TriangleMesh& m = *o.mesh;
    const Vec3 dir = Vec3(0.5432, 0.6123, 0.5748).normalized();  // not along an axis: misses edges of boxes
    int crossings = 0;
    for (size_t t = 0; t + 2 < m.indices.size(); t += 3) {
        const Vec3 a = transformPoint(o.model, m.positions[m.indices[t]].cast<double>());
        const Vec3 b = transformPoint(o.model, m.positions[m.indices[t + 1]].cast<double>());
        const Vec3 c = transformPoint(o.model, m.positions[m.indices[t + 2]].cast<double>());
        r.gap = std::min(r.gap, (closestOnTriangle(p, a, b, c) - p).norm());
        // Moller-Trumbore, both faces.
        const Vec3 e1 = b - a, e2 = c - a, h = dir.cross(e2);
        const double det = e1.dot(h);
        if (std::abs(det) < 1e-18)
            continue;
        const double f = 1.0 / det;
        const Vec3 s = p - a;
        const double u = f * s.dot(h);
        if (u < 0.0 || u > 1.0)
            continue;
        const Vec3 q = s.cross(e1);
        const double v = f * dir.dot(q);
        if (v < 0.0 || u + v > 1.0)
            continue;
        if (f * e2.dot(q) > 0.0)
            ++crossings;
    }
    r.inside = crossings % 2 == 1;
    if (r.inside)
        r.gap = 0.0;
    return r;
}

// The solid the eye is in or too close to (the clearance, or the near plane would cut it), if any.
struct Blocking {
    const CameraSceneObject* object = nullptr;
    bool inside = false;
    double gap = std::numeric_limits<double>::infinity();  // to the nearest avoided solid near the eye
};
Blocking blocking(const CameraState& s, const CameraScene& scene, const CameraSafety& safety, double clearance)
{
    Blocking b;
    const Vec3 eye = s.eye();
    const double keep = std::max(clearance, 1.5 * s.nearPlane());
    for (const CameraSceneObject& o : scene.objects) {
        // Measured near a solid (within four times what is kept from it), so the closest approach is reported.
        if (!avoided(o, safety) || !o.box.isValid() || !inBox(o.box, eye, 4.0 * keep))
            continue;
        const SurfaceTest t = testSurface(o, eye);
        b.gap = std::min(b.gap, t.gap);
        if (!b.object && (t.inside || t.gap < keep)) {
            b.object = &o;
            b.inside = t.inside;
        }
    }
    return b;
}

void note(std::vector<std::string>* notes, std::string text)
{
    if (notes)
        notes->push_back(std::move(text));
}

}  // namespace

CameraState holdSafe(const CameraState& s, const CameraScene& scene, const CameraSafety& safety, std::vector<std::string>* notes)
{
    if (safety.mode != SafetyMode::Correct)
        return s;
    const Limits l = limitsOf(scene, safety);
    CameraState c = s;
    if (c.fov < l.minFov || c.fov > l.maxFov) {
        c.fov = std::clamp(c.fov, l.minFov, l.maxFov);
        note(notes, "field of view held at " + num(deg(c.fov)) + " degrees");
    }
    if (c.distance < l.minDistance || c.distance > l.maxDistance) {
        c.distance = std::clamp(c.distance, l.minDistance, l.maxDistance);
        note(notes, "distance held at " + num(c.distance) + " m (no extreme zoom)");
    }
    Blocking b = blocking(c, scene, safety, l.clearance);
    if (!b.object)
        return c;
    const std::string name = b.object->name.empty() ? b.object->id : b.object->name;
    // Pulled back along the line of sight to the nearest distance at which the eye is clear of every
    // solid: out with growing steps until clear, then the boundary found by bisection, so the held
    // camera moves continuously while the unheld one goes on into the solid.
    double blocked = c.distance, step = std::max(l.clearance, 1e-6 * scene.radius());
    CameraState probe = c;
    bool clear = false;
    for (int k = 0; k < 120 && probe.distance < l.maxDistance; ++k) {
        probe.distance = std::min(blocked + step, l.maxDistance);
        if (!blocking(probe, scene, safety, l.clearance).object) {
            clear = true;
            break;
        }
        blocked = probe.distance;
        step *= 1.5;
    }
    if (clear) {
        double free = probe.distance;
        for (int k = 0; k < 48 && free - blocked > 1e-12 * scene.radius(); ++k) {
            probe.distance = 0.5 * (blocked + free);
            if (blocking(probe, scene, safety, l.clearance).object)
                blocked = probe.distance;
            else
                free = probe.distance;
        }
        c.distance = free;
    } else {
        c.distance = probe.distance;  // still blocked at the farthest distance allowed: the check refuses it
    }
    note(notes, "pulled back out of " + name);
    return c;
}

// --- paths -------------------------------------------------------------------------------------------

struct CameraPathModel {
    std::string kind;  // orbit, circular, elliptical, linear, spline, waypoints, follow
    // circular and elliptical
    Vec3 centre = Vec3::Zero();
    double a = 1.0, b = 1.0, rotation = 0.0, height = 0.0, start = 0.0, sweep = 2.0 * kPi;
    // orbit
    double yaw0 = 0.0, pitch0 = 0.0, pitch1 = 0.0, dist0 = 1.0, dist1 = 1.0;
    Vec3 targetFrom = Vec3::Zero(), targetTo = Vec3::Zero();
    // the curves (linear, spline, waypoints: the eye; follow: the target), sampled densely with their arc length
    std::vector<Vec3> points;  // as given
    std::vector<Vec3> dense;
    std::vector<double> length;  // cumulative, along dense
    std::vector<Vec3> targets;   // linear: where it looks at the start and the end
    Vec3 offset = Vec3::Zero();  // follow: the eye minus the target
    enum class Look { Focus, Ahead, Targets } look = Look::Focus;
    Vec3 focus = Vec3::Zero();
    double fov0 = 0.0, fov1 = 0.0, nearClip = 0.0;
    CameraState fallback;
    json description = json::object();

    double total() const { return length.empty() ? 0.0 : length.back(); }
    // A point at fraction u of the curve's length, and the direction of travel there.
    std::pair<Vec3, Vec3> curve(double u) const
    {
        if (dense.size() < 2)
            return {dense.empty() ? Vec3::Zero() : dense.front(), Vec3::UnitX()};
        const double want = std::clamp(u, 0.0, 1.0) * total();
        size_t i = static_cast<size_t>(std::upper_bound(length.begin(), length.end(), want) - length.begin());
        i = std::clamp<size_t>(i, 1, dense.size() - 1);
        const double span = length[i] - length[i - 1];
        const double f = span > 0.0 ? (want - length[i - 1]) / span : 0.0;
        Vec3 dir = dense[i] - dense[i - 1];
        if (dir.norm() <= 0.0)
            dir = Vec3::UnitX();
        return {dense[i - 1] + f * (dense[i] - dense[i - 1]), dir.normalized()};
    }
    void measure()
    {
        length.assign(dense.size(), 0.0);
        for (size_t i = 1; i < dense.size(); ++i)
            length[i] = length[i - 1] + (dense[i] - dense[i - 1]).norm();
    }

    CameraState at(double u) const
    {
        u = std::clamp(u, 0.0, 1.0);
        const double fov = (1.0 - u) * fov0 + u * fov1;
        Vec3 eye = Vec3::Zero(), target = focus;
        if (kind == "orbit") {
            const double yaw = yaw0 + u * sweep, pitch = (1.0 - u) * pitch0 + u * pitch1;
            const double dist = dist0 > 0.0 && dist1 > 0.0 ? dist0 * std::pow(dist1 / dist0, u) : (1.0 - u) * dist0 + u * dist1;
            const double cp = std::cos(pitch);
            eye = centre + dist * Vec3(cp * std::cos(yaw), cp * std::sin(yaw), std::sin(pitch));
            target = (1.0 - u) * targetFrom + u * targetTo;
        } else if (kind == "circular" || kind == "elliptical") {
            const double phi = start + u * sweep;
            const Vec3 local(a * std::cos(phi), b * std::sin(phi), 0.0);
            const double cr = std::cos(rotation), sr = std::sin(rotation);
            eye = centre + Vec3(cr * local.x() - sr * local.y(), sr * local.x() + cr * local.y(), height);
        } else if (kind == "follow") {
            target = curve(u).first;
            eye = target + offset;
        } else {
            const auto [p, dir] = curve(u);
            eye = p;
            if (look == Look::Ahead)
                target = eye + std::max(0.1 * total(), 1e-6) * dir;
            else if (look == Look::Targets && targets.size() == 2)
                target = (1.0 - u) * targets[0] + u * targets[1];
        }
        CameraState s = CameraState::looking(eye, target, fov, fallback);
        s.nearClip = nearClip;
        return s;
    }
};

namespace {

// Centripetal Catmull-Rom through every point, sampled densely.
std::vector<Vec3> catmullRom(const std::vector<Vec3>& p, int perSpan = 48)
{
    std::vector<Vec3> out;
    if (p.size() < 2)
        return p;
    const size_t n = p.size();
    const auto point = [&](long i) -> Vec3 {
        if (i < 0)
            return 2.0 * p[0] - p[1];
        if (i >= static_cast<long>(n))
            return 2.0 * p[n - 1] - p[n - 2];
        return p[static_cast<size_t>(i)];
    };
    const auto knot = [](double t, const Vec3& a, const Vec3& b) { return t + std::max(std::sqrt((b - a).norm()), 1e-9); };
    for (size_t s = 0; s + 1 < n; ++s) {
        const Vec3 p0 = point(static_cast<long>(s) - 1), p1 = point(static_cast<long>(s)), p2 = point(static_cast<long>(s) + 1),
                   p3 = point(static_cast<long>(s) + 2);
        const double t0 = 0.0, t1 = knot(t0, p0, p1), t2 = knot(t1, p1, p2), t3 = knot(t2, p2, p3);
        for (int k = (s == 0 ? 0 : 1); k <= perSpan; ++k) {
            const double t = t1 + (t2 - t1) * k / perSpan;
            const Vec3 a1 = (t1 - t) / (t1 - t0) * p0 + (t - t0) / (t1 - t0) * p1;
            const Vec3 a2 = (t2 - t) / (t2 - t1) * p1 + (t - t1) / (t2 - t1) * p2;
            const Vec3 a3 = (t3 - t) / (t3 - t2) * p2 + (t - t2) / (t3 - t2) * p3;
            const Vec3 b1 = (t2 - t) / (t2 - t0) * a1 + (t - t0) / (t2 - t0) * a2;
            const Vec3 b2 = (t3 - t) / (t3 - t1) * a2 + (t - t1) / (t3 - t1) * a3;
            out.push_back((t2 - t) / (t2 - t1) * b1 + (t - t1) / (t2 - t1) * b2);
        }
    }
    return out;
}

const std::set<std::string>& classicKeys()
{
    static const std::set<std::string> keys = {"preset", "yaw", "pitch", "distance", "zoom", "target", "grid", "axes"};
    return keys;
}

const std::set<std::string>& poseKeys()
{
    static const std::set<std::string> keys = {"preset", "yaw", "pitch", "distance", "zoom", "target", "fov", "position", "near",
                                               "bookmark", "object", "region", "feature", "level", "fill"};
    return keys;
}

const std::vector<std::string>& shotOps()
{
    static const std::vector<std::string> ops = {"move", "orbit", "pan", "zoom", "dolly", "focus", "bookmark", "keyframes", "path", "fly", "track"};
    return ops;
}

const std::vector<std::string>& pathKinds()
{
    static const std::vector<std::string> kinds = {"circular", "elliptical", "linear", "spline", "waypoints", "follow"};
    return kinds;
}

std::string inferredOp(const json& p)
{
    if (p.contains("op"))
        return p["op"].get<std::string>();
    if (p.contains("keys"))
        return "keyframes";
    if (p.contains("path"))
        return "path";
    if (p.contains("through"))
        return "fly";
    if (p.contains("targets"))
        return "track";
    if (p.contains("bookmark"))
        return "bookmark";
    if (p.contains("object") || p.contains("region") || p.contains("feature"))
        return "focus";
    return "move";
}

Status checkReference(const json& v, const std::string& what)
{
    if (!(v.is_string() && !v.get<std::string>().empty()) && !isVec3(v))
        return Status::failure("the camera's " + what + " is [x, y, z] or a reference (an object, scene, selection or field)");
    return Status::success();
}

Status checkPose(const json& p, bool keyframe)
{
    static const std::set<std::string> presets = {"front", "top", "right", "side", "iso", "reset", "frame-all", "frame-selection"};
    for (const auto& [key, value] : p.items()) {
        if (key == "preset" && (!value.is_string() || !presets.count(value.get<std::string>())))
            return Status::failure("unknown camera preset '" + (value.is_string() ? value.get<std::string>() : value.dump()) + "'");
        if ((key == "yaw" || key == "pitch" || key == "distance" || key == "zoom" || key == "fov" || key == "near" || key == "level" ||
             key == "fill" || key == "time") &&
            !value.is_number())
            return Status::failure("the camera's " + key + " is a number");
        if ((key == "distance" || key == "zoom" || key == "near" || key == "fill") && !(value.get<double>() > 0.0))
            return Status::failure("the camera's " + key + " is positive");
        if (key == "pitch" && std::abs(value.get<double>()) > 90.0)
            return Status::failure("the camera's pitch is between -90 and 90 degrees");
        if (key == "fov" && !(value.get<double>() >= 1.0 && value.get<double>() <= 170.0))
            return Status::failure("the camera's field of view is between 1 and 170 degrees");
        if (key == "level" && !(value.get<double>() > 0.0 && value.get<double>() <= 1.0))
            return Status::failure("the camera's level is a fraction of the field's peak, above 0 and at most 1");
        if (key == "fill" && value.get<double>() > 10.0)
            return Status::failure("the camera's fill is at most 10 (the subject ten times the view)");
        if ((key == "target" || key == "position") && !isVec3(value))
            return Status::failure("the camera's " + key + " is [x, y, z]");
        if ((key == "bookmark" || key == "object") && !(value.is_string() && !value.get<std::string>().empty()))
            return Status::failure("the camera's " + key + " is a name");
        if (key == "region") {
            const bool box = value.is_object() && value.size() == 2 && value.contains("min") && value.contains("max") && isVec3(value["min"]) &&
                             isVec3(value["max"]);
            if (!(value.is_string() && !value.get<std::string>().empty()) && !box)
                return Status::failure("the camera's region is a reference (an object, scene, selection or field) or {min: [x, y, z], max: [x, y, z]}");
        }
        if (key == "feature" && !(value.is_string() && (value.get<std::string>() == "peak" || value.get<std::string>() == "above")))
            return Status::failure("the camera's feature is peak (the field's maximum) or above (where the field is above a level of its peak)");
        if (keyframe && key == "time" && value.get<double>() < 0.0)
            return Status::failure("a camera keyframe's time is zero or more");
    }
    if (p.contains("level") && !(p.contains("feature") && p["feature"] == "above"))
        return Status::failure("the camera's level goes with feature above");
    int focus = static_cast<int>(p.contains("object")) + static_cast<int>(p.contains("region")) + static_cast<int>(p.contains("feature"));
    if (focus > 1)
        return Status::failure("the camera focuses on one of: an object, a region or a field feature");
    return Status::success();
}

Status checkPath(const json& path)
{
    if (!path.is_object())
        return Status::failure("a camera path is an object");
    const std::string kind = text(path, "kind");
    if (std::find(pathKinds().begin(), pathKinds().end(), kind) == pathKinds().end())
        return Status::failure("a camera path's kind is circular, elliptical, linear, spline, waypoints or follow");
    static const std::map<std::string, std::set<std::string>> fields = {
        {"circular", {"centre", "radius", "height", "start", "sweep", "focus"}},
        {"elliptical", {"centre", "radii", "rotation", "height", "start", "sweep", "focus"}},
        {"linear", {"from", "to", "focus", "targets"}},
        {"spline", {"points", "focus"}},
        {"waypoints", {"points", "focus"}},
        {"follow", {"targets", "object", "offset"}}};
    const std::set<std::string>& own = fields.at(kind);
    for (const auto& [key, value] : path.items()) {
        if (key == "kind")
            continue;
        if (key == "relativeTo") {
            if (!(value.is_string() && !value.get<std::string>().empty()))
                return Status::failure("a camera path is relative to an object, the scene or the selection");
            continue;
        }
        if (key == "fov") {
            if (!value.is_number() || !(value.get<double>() >= 1.0 && value.get<double>() <= 170.0))
                return Status::failure("a camera path's field of view is between 1 and 170 degrees");
            continue;
        }
        if (!own.count(key))
            return Status::failure("a " + kind + " camera path has no field '" + key + "'");
        if ((key == "centre" || key == "from" || key == "to" || key == "offset") && !isVec3(value))
            return Status::failure("a camera path's " + key + " is [x, y, z]");
        if ((key == "radius" || key == "height" || key == "start" || key == "sweep" || key == "rotation") && !value.is_number())
            return Status::failure("a camera path's " + key + " is a number");
        if (key == "radius" && !(value.get<double>() > 0.0))
            return Status::failure("a camera path's radius is positive");
        if (key == "sweep" && value.get<double>() == 0.0)
            return Status::failure("a camera path's sweep is not zero");
        if (key == "radii" && !(value.is_array() && value.size() == 2 && value[0].is_number() && value[1].is_number() && value[0].get<double>() > 0.0 &&
                                value[1].get<double>() > 0.0))
            return Status::failure("an elliptical camera path's radii are [a, b], both positive");
        if (key == "points" || key == "targets") {
            const size_t least = kind == "linear" ? 2 : 2;
            if (!value.is_array() || value.size() < least || !std::all_of(value.begin(), value.end(), isVec3))
                return Status::failure("a camera path's " + key + " are at least two points [x, y, z]");
            if (kind == "linear" && value.size() != 2)
                return Status::failure("a linear camera path looks at two targets, at its start and at its end");
        }
        if (key == "focus" && !(value.is_string() && value.get<std::string>() == "ahead"))
            if (Status s = checkReference(value, "path's focus"); !s)
                return s;
        if (key == "object" && !(value.is_string() && !value.get<std::string>().empty()))
            return Status::failure("a following camera path follows an object by name");
    }
    if (kind == "elliptical" && !path.contains("radii"))
        return Status::failure("an elliptical camera path needs its radii");
    if (kind == "linear" && !path.contains("to"))
        return Status::failure("a linear camera path needs where it goes (to)");
    if ((kind == "spline" || kind == "waypoints") && !path.contains("points"))
        return Status::failure("a " + kind + " camera path needs its points");
    if (kind == "follow" && path.contains("targets") == path.contains("object"))
        return Status::failure("a following camera path follows either targets or an object");
    if (kind == "linear" && path.contains("focus") && path.contains("targets"))
        return Status::failure("a linear camera path looks at a focus or at targets, not both");
    return Status::success();
}

}  // namespace

// --- planning ----------------------------------------------------------------------------------------

bool isCameraShot(const json& p)
{
    if (!p.is_object())
        return false;
    for (const auto& [key, value] : p.items())
        if (!classicKeys().count(key))
            return true;
    return false;
}

Status validateCameraShot(const json& p)
{
    if (!p.is_object())
        return Status::failure("a camera description is an object");
    static const std::set<std::string> shotOnly = {"op", "seconds", "transition", "easing", "safety", "keys", "path", "through", "look", "around",
                                                   "degrees", "by", "offset", "factor", "targets", "lead"};
    for (const auto& [key, value] : p.items())
        if (!poseKeys().count(key) && !shotOnly.count(key) && key != "grid" && key != "axes")
            return Status::failure("unknown camera parameter '" + key + "'");
    if (p.contains("op")) {
        const std::string op = p["op"].is_string() ? p["op"].get<std::string>() : std::string();
        if (std::find(shotOps().begin(), shotOps().end(), op) == shotOps().end())
            return Status::failure("unknown camera operation '" + (p["op"].is_string() ? op : p["op"].dump()) +
                                   "' (move, orbit, pan, zoom, dolly, focus, bookmark, keyframes, path, fly, track)");
    }
    for (const char* key : {"grid", "axes"})
        if (p.contains(key) && !p[key].is_boolean())
            return Status::failure(std::string("the camera's ") + key + " is true or false");
    for (const char* key : {"seconds", "lead"})
        if (p.contains(key) && (!p[key].is_number() || p[key].get<double>() < 0.0 || p[key].get<double>() > 3600.0))
            return Status::failure(std::string("the camera's ") + key + " is a time from 0 to 3600 s");
    if (p.contains("transition") && !(p["transition"].is_string() && transitionFromName(p["transition"].get<std::string>())))
        return Status::failure("the camera's transition is cut, blend or fly");
    if (p.contains("easing") && !(p["easing"].is_string() && easingFromName(p["easing"].get<std::string>())))
        return Status::failure("the camera's easing is linear, ease-in, ease-out, ease-in-out or smooth");
    if (p.contains("safety"))
        if (auto s = safetyFromJson(p["safety"]); !s)
            return Status::failure(s.message());
    json pose = json::object();
    for (const auto& [key, value] : p.items())
        if (poseKeys().count(key))
            pose[key] = value;
    if (Status s = checkPose(pose, false); !s)
        return s;
    const std::string op = inferredOp(p);
    const bool cut = p.value("transition", std::string()) == "cut";
    const double seconds = number(p, "seconds", -1.0);
    if (p.contains("around"))
        if (Status s = checkReference(p["around"], "orbit's centre"); !s)
            return s;
    if (p.contains("degrees") && !p["degrees"].is_number())
        return Status::failure("the camera's degrees is a number");
    if (p.contains("by") && !(p["by"].is_array() && p["by"].size() == 2 && p["by"][0].is_number() && p["by"][1].is_number()))
        return Status::failure("the camera's pan by is [right, up], as fractions of the view's height");
    if (p.contains("offset") && !isVec3(p["offset"]))
        return Status::failure("the camera's offset is [x, y, z]");
    if (p.contains("factor") && !(p["factor"].is_number() && p["factor"].get<double>() > 0.0))
        return Status::failure("the camera's factor is positive");
    if (p.contains("targets") && !(p["targets"].is_array() && !p["targets"].empty() && std::all_of(p["targets"].begin(), p["targets"].end(), isVec3)))
        return Status::failure("the camera's targets are points [x, y, z]");
    if (p.contains("through") && !(p["through"].is_array() && p["through"].size() >= 2 && std::all_of(p["through"].begin(), p["through"].end(), isVec3)))
        return Status::failure("a fly-through passes through at least two points [x, y, z]");
    if (p.contains("look") && !(p["look"].is_string() && p["look"].get<std::string>() == "ahead"))
        if (Status s = checkReference(p["look"], "look"); !s)
            return s;
    if (p.contains("path"))
        if (Status s = checkPath(p["path"]); !s)
            return s;
    // What belongs to which operation.
    static const std::map<std::string, std::set<std::string>> only = {{"around", {"orbit"}},  {"degrees", {"orbit"}},
                                                                     {"by", {"pan"}},         {"offset", {"pan"}},
                                                                     {"factor", {"zoom", "dolly"}}, {"keys", {"keyframes"}},
                                                                     {"path", {"path"}},      {"through", {"fly"}},
                                                                     {"look", {"fly"}},       {"targets", {"track"}},
                                                                     {"lead", {"path", "fly", "track"}}};
    for (const auto& [key, ops] : only)
        if (p.contains(key) && !ops.count(op))
            return Status::failure("the camera's " + key + " belongs to " + (ops.size() == 1 ? "the " + *ops.begin() + " operation" : "another operation") +
                                   ", not to " + op);
    if ((op == "orbit" && !(seconds > 0.0) && !cut) || ((op == "path" || op == "fly" || op == "track") && !(seconds > 0.0)))
        return Status::failure("a camera " + op + " takes time: give it seconds");
    if ((op == "path" || op == "fly" || op == "track") && cut && p.contains("lead"))
        return Status::failure("a camera " + op + " starts with a lead-in or with a cut, not both");
    if (op == "pan" && p.contains("by") == p.contains("offset"))
        return Status::failure("a camera pan moves by [right, up] or by an offset [x, y, z]");
    if (op == "zoom" && !p.contains("factor") && !p.contains("fov"))
        return Status::failure("a camera zoom changes the field of view by a factor or to a fov");
    if (op == "dolly" && !p.contains("factor") && !p.contains("distance"))
        return Status::failure("a camera dolly moves by a factor or to a distance");
    if (op == "path" && !p.contains("path"))
        return Status::failure("a camera path operation needs its path");
    if (op == "fly" && !p.contains("through"))
        return Status::failure("a fly-through needs the points it passes through");
    if (op == "track" && !p.contains("targets") && !p.contains("object"))
        return Status::failure("a camera track follows targets or an object");
    if (op == "bookmark" && !p.contains("bookmark"))
        return Status::failure("a camera bookmark operation names its bookmark");
    if (op == "focus" && !p.contains("object") && !p.contains("region") && !p.contains("feature"))
        return Status::failure("a camera focus names an object, a region or a field feature");
    if (op == "keyframes") {
        if (!p.contains("keys") || !p["keys"].is_array() || p["keys"].empty())
            return Status::failure("a camera keyframe track needs its keys");
        if (p.contains("seconds"))
            return Status::failure("a keyframe track lasts until its last key: it takes no seconds");
        double last = -1.0;
        for (const json& k : p["keys"]) {
            if (!k.is_object())
                return Status::failure("a camera keyframe is an object");
            for (const auto& [key, value] : k.items())
                if (!poseKeys().count(key) && key != "time" && key != "transition" && key != "easing")
                    return Status::failure("unknown camera keyframe field '" + key + "'");
            if (!k.contains("time"))
                return Status::failure("a camera keyframe has a time");
            if (Status s = checkPose(k, true); !s)
                return s;
            const double t = k["time"].get<double>();
            if (t <= last)
                return Status::failure("camera keyframes are in order of time, each after the one before");
            last = t;
            if (k.contains("transition") && !(k["transition"].is_string() && transitionFromName(k["transition"].get<std::string>())))
                return Status::failure("a camera keyframe's transition is cut, blend or fly");
            if (k.contains("easing") && !(k["easing"].is_string() && easingFromName(k["easing"].get<std::string>())))
                return Status::failure("a camera keyframe's easing is linear, ease-in, ease-out, ease-in-out or smooth");
        }
        if (last > 3600.0)
            return Status::failure("a camera keyframe track lasts at most 3600 s");
    }
    return Status::success();
}

double plannedSeconds(const json& p)
{
    if (!isCameraShot(p))
        return 0.0;
    const std::string op = inferredOp(p);
    if (p.value("transition", std::string()) == "cut" && op != "path" && op != "fly" && op != "track")
        return 0.0;
    if (op == "keyframes") {
        double last = 0.0;
        const json keys = p.value("keys", json::array());
        for (const json& k : keys)
            last = std::max(last, number(k, "time", 0.0));
        return last;
    }
    const bool timed = op == "orbit" || op == "path" || op == "fly" || op == "track";
    return number(p, "seconds", timed ? 0.0 : 2.0) + number(p, "lead", 0.0);  // a path's cut is to its start only
}

namespace {

struct Subject {
    std::optional<Vec3> centre;
    double radius = 0.0;
    std::string name;
};

Result<Aabb> boxFor(const json& reference, const CameraScene& scene)
{
    if (reference.is_object()) {
        Aabb box;
        box.extend(vec3(reference["min"]));
        box.extend(vec3(reference["max"]));
        return box;
    }
    const std::string name = reference.get<std::string>();
    if (auto box = scene.boxOf(name))
        return *box;
    if (name == "selection")
        return Result<Aabb>::failure("nothing is selected");
    if (name == "field")
        return Result<Aabb>::failure("no field is shown");
    if (name == "scene")
        return Result<Aabb>::failure("the scene shows nothing");
    return Result<Aabb>::failure("the scene has no object '" + name + "'");
}

// A point or a reference: its centre (and its box when it has one).
Result<std::pair<Vec3, std::optional<Aabb>>> pointFor(const json& v, const CameraScene& scene)
{
    using R = Result<std::pair<Vec3, std::optional<Aabb>>>;
    if (isVec3(v))
        return std::pair<Vec3, std::optional<Aabb>>{vec3(v), std::nullopt};
    auto box = boxFor(v, scene);
    if (!box)
        return R::failure(box.message());
    return std::pair<Vec3, std::optional<Aabb>>{box.value().center(), box.value()};
}

void frameBox(CameraState& s, const Aabb& box)
{
    // As the viewport's Frame All (render::Camera::frame).
    s.target = box.center();
    s.distance = std::clamp(boxRadius(box) / std::sin(0.5 * s.fov) * 1.1, 1e-4, 1e7);
}

// The camera a pose description gives, from `base`.
Result<CameraState> resolvePose(const json& p, const CameraState& base, const CameraPlanContext& ctx, Subject* subject)
{
    using R = Result<CameraState>;
    const CameraScene& scene = *ctx.scene;
    CameraState s = base;
    const CameraBookmark* bookmark = nullptr;
    if (p.contains("bookmark")) {
        const std::string id = p["bookmark"].get<std::string>();
        bookmark = findBookmark(ctx.bookmarks, id);
        if (!bookmark)
            return R::failure("there is no camera bookmark '" + id + "'");
        // The step may frame the bookmark's view through another lens or tighter: its own fov and fill.
        CameraBookmark b = *bookmark;
        if (p.contains("fov"))
            b.fov = p["fov"].get<double>();
        if (p.contains("fill"))
            b.fill = p["fill"].get<double>();
        auto r = resolveBookmark(b, scene, s, text(p, "object"));
        if (!r)
            return R::failure(r.message());
        s = r.take();
        if (subject && !bookmark->state) {
            const std::string ref = p.contains("object") ? text(p, "object") : bookmark->subject;
            if (auto box = scene.boxOf(ref))
                *subject = {box->center(), boxRadius(*box), ref};
        }
    }
    if (p.contains("preset")) {
        const std::string preset = p["preset"].get<std::string>();
        if (preset == "front") {
            s.yaw = -kPi / 2.0;
            s.pitch = 0.0;
        } else if (preset == "top") {
            s.yaw = -kPi / 2.0;
            s.pitch = rad(89.0);
        } else if (preset == "right" || preset == "side") {
            s.yaw = 0.0;
            s.pitch = 0.0;
        } else if (preset == "iso" || preset == "reset") {
            s = CameraState{};
        } else if (preset == "frame-all" || preset == "frame-selection") {
            const Aabb& box = preset == "frame-selection" && scene.selection.isValid() ? scene.selection : scene.bounds;
            if (box.isValid())
                frameBox(s, box);
            else
                s = CameraState{};
        }
    }
    const double fill = number(p, "fill", 0.9);
    if (p.contains("fov"))
        s.fov = rad(p["fov"].get<double>());
    if ((p.contains("object") && !bookmark) || p.contains("region")) {
        auto box = boxFor(p.contains("object") ? p["object"] : p["region"], scene);
        if (!box)
            return R::failure(box.message());
        s.target = box.value().center();
        s.distance = framingDistance(boxRadius(box.value()), fill, s.fov);
        if (subject)
            *subject = {s.target, boxRadius(box.value()), p.contains("object") ? text(p, "object") : (p["region"].is_string() ? text(p, "region") : "region")};
    } else if (p.contains("feature")) {
        if (scene.field.empty())
            return R::failure("no field is shown, so there is no field feature to focus on");
        const std::string feature = p["feature"].get<std::string>();
        const auto peak = scene.fieldPeak();
        if (!peak)
            return R::failure("the field shown is zero everywhere: it has no feature");
        if (feature == "peak") {
            s.target = *peak;
            if (p.contains("fill"))
                s.distance = framingDistance(boxRadius(scene.fieldAbove(0.5)), fill, s.fov);
            if (subject)
                *subject = {*peak, 0.0, "the field's peak"};
        } else {
            const Aabb box = scene.fieldAbove(number(p, "level", 0.5));
            s.target = box.center();
            s.distance = framingDistance(boxRadius(box), fill, s.fov);
            if (subject)
                *subject = {s.target, boxRadius(box), "the field above " + num(number(p, "level", 0.5)) + " of its peak"};
        }
    }
    if (p.contains("yaw"))
        s.yaw = rad(p["yaw"].get<double>());
    if (p.contains("pitch"))
        s.pitch = rad(std::clamp(p["pitch"].get<double>(), -89.0, 89.0));
    if (p.contains("distance"))
        s.distance = p["distance"].get<double>();
    if (p.contains("zoom"))
        s.distance *= p["zoom"].get<double>();
    if (p.contains("target"))
        s.target = vec3(p["target"]);
    if (p.contains("near"))
        s.nearClip = p["near"].get<double>();
    if (p.contains("position"))
        s = CameraState::looking(vec3(p["position"]), s.target, s.fov, s);
    return s;
}

// Geometry-relative paths: positions about a subject's centre, lengths in its bounding radius.
struct Frame {
    Vec3 origin = Vec3::Zero();
    double scale = 1.0;
    Vec3 point(const json& v) const { return origin + scale * vec3(v); }
    double length(double v) const { return scale * v; }
};

Result<std::shared_ptr<CameraPathModel>> buildPath(const json& path, const CameraState& current, const CameraPlanContext& ctx, Subject& subject)
{
    using R = Result<std::shared_ptr<CameraPathModel>>;
    const CameraScene& scene = *ctx.scene;
    auto m = std::make_shared<CameraPathModel>();
    m->kind = text(path, "kind");
    m->fallback = current;
    m->fov0 = current.fov;
    m->fov1 = path.contains("fov") ? rad(path["fov"].get<double>()) : current.fov;
    m->nearClip = current.nearClip;
    m->description = path;
    Frame f;
    bool relative = false;
    if (path.contains("relativeTo")) {
        auto box = boxFor(path["relativeTo"], scene);
        if (!box)
            return R::failure("the camera path is relative to " + text(path, "relativeTo") + ": " + box.message());
        f = {box.value().center(), boxRadius(box.value())};
        relative = true;
        subject = {box.value().center(), boxRadius(box.value()), text(path, "relativeTo")};
    }
    // What it looks at: a point, a reference (its centre), ahead, or by default the camera's target (the subject's centre
    // when relative).
    m->focus = relative ? f.origin : current.target;
    if (path.contains("focus")) {
        const json& focus = path["focus"];
        if (focus.is_string() && focus.get<std::string>() == "ahead") {
            m->look = CameraPathModel::Look::Ahead;
        } else if (isVec3(focus)) {
            m->focus = f.point(focus);
            subject = {m->focus, 0.0, "the path's focus"};
        } else {
            auto at = pointFor(focus, scene);
            if (!at)
                return R::failure("the camera path's focus: " + at.message());
            m->focus = at.value().first;
            subject = {m->focus, at.value().second ? boxRadius(*at.value().second) : 0.0, text(path, "focus")};
        }
    }
    const Vec3 eye = current.eye();
    if (m->kind == "circular" || m->kind == "elliptical") {
        m->centre = path.contains("centre") ? f.point(path["centre"]) : (relative ? f.origin : current.target);
        const Vec3 d = eye - m->centre;
        const double horizontal = std::hypot(d.x(), d.y());
        if (m->kind == "circular") {
            m->a = m->b = path.contains("radius") ? f.length(path["radius"].get<double>()) : (horizontal > 1e-9 ? horizontal : current.distance);
        } else {
            m->a = f.length(path["radii"][0].get<double>());
            m->b = f.length(path["radii"][1].get<double>());
            m->rotation = rad(number(path, "rotation", 0.0));
        }
        m->height = path.contains("height") ? f.length(path["height"].get<double>()) : d.z();
        m->start = path.contains("start") ? rad(path["start"].get<double>()) : std::atan2(d.y(), d.x()) - m->rotation;
        m->sweep = rad(number(path, "sweep", 360.0));
        if (!path.contains("focus") && !relative)
            subject = {m->centre, 0.0, "the path's centre"};
        if (!path.contains("focus"))
            m->focus = m->centre;
    } else if (m->kind == "linear") {
        m->points = {path.contains("from") ? f.point(path["from"]) : eye, f.point(path["to"])};
        m->dense = m->points;
        if (path.contains("targets")) {
            m->look = CameraPathModel::Look::Targets;
            m->targets = {f.point(path["targets"][0]), f.point(path["targets"][1])};
        }
    } else if (m->kind == "spline" || m->kind == "waypoints") {
        for (const json& v : path["points"])
            m->points.push_back(f.point(v));
        m->dense = m->kind == "spline" ? catmullRom(m->points) : m->points;
    } else {  // follow
        if (path.contains("object")) {
            auto box = boxFor(path["object"], scene);
            if (!box)
                return R::failure("the camera follows " + text(path, "object") + ": " + box.message());
            m->points = {current.target, box.value().center()};
            subject = {box.value().center(), boxRadius(box.value()), text(path, "object")};
        } else {
            for (const json& v : path["targets"])
                m->points.push_back(f.point(v));
        }
        m->dense = m->points.size() > 2 ? catmullRom(m->points) : m->points;
        m->offset = path.contains("offset") ? Vec3(f.scale * vec3(path["offset"])) : Vec3(eye - current.target);
    }
    m->measure();
    if ((m->kind == "linear" || m->kind == "spline" || m->kind == "waypoints") && !(m->total() > 0.0))
        return R::failure("the camera path has no length: its points coincide");
    return R(m);
}

}  // namespace

Result<CameraShot> planCameraShot(const json& p, const CameraPlanContext& context)
{
    using R = Result<CameraShot>;
    if (Status s = validateCameraShot(p); !s)
        return R::failure(s.message());
    CameraPlanContext ctx = context;
    if (!ctx.scene)
        ctx.scene = std::make_shared<CameraScene>();
    CameraShot shot;
    shot.op = inferredOp(p);
    shot.initial = ctx.current;
    shot.scene = ctx.scene;
    shot.plan = p;
    auto safety = safetyFromJson(p.value("safety", json()));
    if (!safety)
        return R::failure(safety.message());
    shot.safety = safety.take();
    const Transition transition = transitionFromName(p.value("transition", std::string("blend"))).value_or(Transition::Blend);
    const Easing easing = easingFromName(p.value("easing", std::string("smooth"))).value_or(Easing::Smooth);
    const bool cut = transition == Transition::Cut;
    const CameraState& current = ctx.current;
    Subject subject;
    const std::string& op = shot.op;

    if (op == "move" || op == "focus" || op == "bookmark" || op == "pan" || op == "zoom" || op == "dolly") {
        auto end = resolvePose(p, current, ctx, &subject);
        if (!end)
            return R::failure(end.message());
        CameraState e = end.take();
        if (op == "pan") {
            Vec3 offset = Vec3::Zero();
            if (p.contains("offset")) {
                offset = vec3(p["offset"]);
            } else {
                const double height = 2.0 * e.distance * std::tan(0.5 * e.fov);
                offset = (p["by"][0].get<double>() * height) * e.right() + (p["by"][1].get<double>() * height) * e.up();
            }
            e.target += offset;
        } else if (op == "zoom" && p.contains("factor")) {
            e.fov = 2.0 * std::atan(std::tan(0.5 * e.fov) / p["factor"].get<double>());
        } else if (op == "dolly" && p.contains("factor")) {
            e.distance /= p["factor"].get<double>();
        }
        shot.seconds = cut ? 0.0 : number(p, "seconds", 2.0);
        shot.segments.push_back({0.0, shot.seconds, easing, shot.seconds > 0.0 ? transition : Transition::Cut, current, e, nullptr});
    } else if (op == "keyframes") {
        CameraState previous = current;
        double t0 = 0.0;
        for (const json& k : p["keys"]) {
            auto state = resolvePose(k, previous, ctx, &subject);
            if (!state)
                return R::failure("camera keyframe at " + num(k["time"].get<double>()) + " s: " + state.message());
            const double t1 = k["time"].get<double>();
            const Transition kt = transitionFromName(k.value("transition", std::string(toString(transition)))).value_or(transition);
            const Easing ke = easingFromName(k.value("easing", std::string(toString(easing)))).value_or(easing);
            shot.segments.push_back({t0, t1, ke, t1 > t0 ? kt : Transition::Cut, previous, state.value(), nullptr});
            previous = state.take();
            t0 = t1;
        }
        shot.seconds = t0;
    } else if (op == "orbit") {
        auto model = std::make_shared<CameraPathModel>();
        model->kind = "orbit";
        model->fallback = current;
        Vec3 centre = current.target;
        if (p.contains("around")) {
            auto at = pointFor(p["around"], *ctx.scene);
            if (!at)
                return R::failure("the orbit's centre: " + at.message());
            centre = at.value().first;
            subject = {centre, at.value().second ? boxRadius(*at.value().second) : 0.0, p["around"].is_string() ? text(p, "around") : "the orbit's centre"};
        } else {
            subject = {centre, 0.0, "the orbit's centre"};
        }
        const Vec3 d = current.eye() - centre;
        const double n = d.norm();
        model->centre = centre;
        model->yaw0 = n > 1e-12 && std::hypot(d.x(), d.y()) > 1e-9 * n ? std::atan2(d.y(), d.x()) : current.yaw;
        model->pitch0 = n > 1e-12 ? std::asin(std::clamp(d.z() / n, -1.0, 1.0)) : current.pitch;
        model->pitch1 = p.contains("pitch") ? rad(std::clamp(p["pitch"].get<double>(), -89.0, 89.0)) : model->pitch0;
        model->dist0 = n > 1e-12 ? n : current.distance;
        model->dist1 = p.contains("distance") ? p["distance"].get<double>() : model->dist0;
        model->sweep = rad(number(p, "degrees", 360.0));
        model->targetFrom = current.target;
        model->targetTo = centre;
        model->fov0 = current.fov;
        model->fov1 = p.contains("fov") ? rad(p["fov"].get<double>()) : current.fov;
        model->nearClip = p.contains("near") ? p["near"].get<double>() : current.nearClip;
        model->description = {{"kind", "orbit"}, {"centre", arr(centre)}, {"degrees", deg(model->sweep)}};
        shot.seconds = cut ? 0.0 : p["seconds"].get<double>();
        shot.segments.push_back({0.0, shot.seconds, easing, cut ? Transition::Cut : Transition::Blend, current, model->at(1.0), model});
    } else {  // path, fly, track
        json path;
        if (op == "path") {
            path = p["path"];
        } else if (op == "fly") {
            path = {{"kind", "spline"}, {"points", p["through"]}, {"focus", p.value("look", json("ahead"))}};
        } else if (p.contains("targets")) {
            json targets = p["targets"];
            if (targets.size() == 1)
                targets.insert(targets.begin(), arr(current.target));
            path = {{"kind", "follow"}, {"targets", targets}};
        } else {
            path = {{"kind", "follow"}, {"object", p["object"]}};
        }
        auto model = buildPath(path, current, ctx, subject);
        if (!model)
            return R::failure(model.message());
        const auto m = model.take();
        const double lead = number(p, "lead", 0.0);
        const double seconds = p["seconds"].get<double>();  // a cut is to the path's start; the path takes its time
        if (lead > 0.0)
            shot.segments.push_back({0.0, lead, Easing::Smooth, Transition::Blend, current, m->at(0.0), nullptr});
        else if (cut)
            shot.segments.push_back({0.0, 0.0, Easing::Linear, Transition::Cut, current, m->at(0.0), nullptr});
        shot.segments.push_back({lead, lead + seconds, easing, Transition::Blend, m->at(0.0), m->at(1.0), m});
        shot.seconds = lead + seconds;
    }

    // What must stay in view: the safety's subject when it names one, else the shot's own focus (a fly-through looking
    // ahead has none unless one is named).
    if (!shot.safety.subject.is_null()) {
        auto at = pointFor(shot.safety.subject, *ctx.scene);
        if (!at)
            return R::failure("the camera's subject: " + at.message());
        subject = {at.value().first, at.value().second ? boxRadius(*at.value().second) : 0.0,
                   shot.safety.subject.is_string() ? shot.safety.subject.get<std::string>() : "the subject"};
    }
    shot.subjectCentre = subject.centre;
    shot.subjectRadius = subject.radius;
    shot.subjectName = subject.name;
    // The zoom limits never pull the camera away from where the shot starts: a camera already closer or
    // farther (or through a wider or narrower lens) than the limits is a limit of this shot.
    if (shot.safety.mode != SafetyMode::Off) {
        const Limits l = limitsOf(*ctx.scene, shot.safety);
        if (current.distance < l.minDistance)
            shot.safety.minDistance = current.distance;
        if (current.distance > l.maxDistance)
            shot.safety.maxDistance = current.distance;
        shot.safety.minFov = std::min(shot.safety.minFov, deg(current.fov));
        shot.safety.maxFov = std::max(shot.safety.maxFov, deg(current.fov));
    }
    return shot;
}

CameraState CameraShot::raw(double t) const
{
    if (segments.empty())
        return initial;
    t = std::clamp(t, 0.0, seconds);
    for (const CameraSegment& s : segments) {
        if (t > s.t1)
            continue;
        const double u = s.t1 > s.t0 ? std::clamp((t - s.t0) / (s.t1 - s.t0), 0.0, 1.0) : 1.0;
        if (s.path)
            return s.path->at(ease(s.easing, u));
        if (s.transition == Transition::Cut)
            return t >= s.t1 ? s.to : s.from;
        return interpolate(s.from, s.to, ease(s.easing, u), s.transition);
    }
    const CameraSegment& last = segments.back();
    return last.path ? last.path->at(1.0) : last.to;
}

CameraState CameraShot::at(double t) const
{
    const CameraState r = raw(t);
    return scene && safety.mode == SafetyMode::Correct ? holdSafe(r, *scene, safety) : r;
}

json CameraShot::describe() const
{
    json segs = json::array();
    for (const CameraSegment& s : segments) {
        json j = {{"from", s.t0}, {"to", s.t1}, {"easing", std::string(toString(s.easing))}};
        if (s.path) {
            j["path"] = s.path->description;
        } else {
            j["transition"] = std::string(toString(s.transition));
            j["camera"] = toJson(s.to);
        }
        segs.push_back(j);
    }
    json j = {{"op", op}, {"seconds", seconds}, {"segments", segs}, {"start", toJson(initial)}, {"end", toJson(end())}, {"safety", toJson(safety)}};
    if (subjectCentre)
        j["subject"] = {{"name", subjectName}, {"centre", arr(*subjectCentre)}, {"radius", subjectRadius}};
    return j;
}

json CameraSafetyReport::toJson() const
{
    json j = {{"ok", ok}, {"samples", samples}, {"corrections", corrections}, {"violations", violations}, {"maxTurnRate", turnRate}, {"maxZoomRate", zoomRate}};
    if (minClearance >= 0.0)
        j["minClearance"] = minClearance;
    return j;
}

CameraSafetyReport checkShot(const CameraShot& shot)
{
    CameraSafetyReport report;
    const int n = shot.seconds > 0.0 ? std::max(32, static_cast<int>(std::ceil(shot.seconds * 60.0))) : 0;
    const auto timeOf = [&](int i) { return n > 0 ? shot.seconds * i / n : shot.seconds; };
    // Whatever the safety, a camera that is not a number (a NaN or an infinity anywhere in it) is
    // never played: the shot is refused before it moves anything (REQ-CHAT-20261204-001).
    const auto notANumber = [&](double t) {
        report.violations.push_back("the camera is not a number " + at(t) + ": the shot cannot be played");
        report.ok = false;
    };
    if (shot.safety.mode == SafetyMode::Off) {
        report.corrections.push_back("not checked: the shot's safety is off");
        for (int i = 0; i <= n; ++i)
            if (!shot.at(timeOf(i)).finite()) {
                notANumber(timeOf(i));
                break;
            }
        return report;
    }
    static const CameraScene empty;
    const CameraScene& scene = shot.scene ? *shot.scene : empty;
    const CameraSafety& safety = shot.safety;
    const Limits l = limitsOf(scene, safety);
    const bool correct = safety.mode == SafetyMode::Correct;
    std::set<std::string> seen;
    const auto violation = [&](const std::string& kind, const std::string& message) {
        if (seen.insert("v:" + kind).second)
            report.violations.push_back(message);
    };
    const auto correction = [&](const std::string& message, double t) {
        const std::string kind = message.substr(0, message.find(' ', message.find(' ') + 1));
        if (seen.insert("c:" + kind).second)
            report.corrections.push_back(message + " " + at(t));
    };
    // A shot starts where the camera is: a different start is a cut, and a cut is asked for.
    const bool cutAtStart = !shot.segments.empty() && shot.segments.front().transition == Transition::Cut && shot.segments.front().t1 <= 0.0;
    const CameraState first = shot.raw(0.0);
    const double r = scene.radius();
    if (!cutAtStart && ((first.eye() - shot.initial.eye()).norm() > 1e-6 * r || (first.target - shot.initial.target).norm() > 1e-6 * r ||
                        std::abs(first.fov - shot.initial.fov) > 1e-9))
        violation("start", "the shot starts away from the camera: give it a lead-in (lead, seconds) or ask for a cut (transition cut)");

    report.samples = n + 1;
    CameraState previous;
    double previousT = 0.0;
    bool havePrevious = false;  // a finite sample before this one
    for (int i = 0; i <= n; ++i) {
        const double t = timeOf(i);
        const CameraState raw = shot.raw(t);
        std::vector<std::string> notes;
        const CameraState s = correct ? holdSafe(raw, scene, safety, &notes) : raw;
        if (!s.finite()) {
            // Nothing else can be measured of it (every comparison with a NaN is false).
            if (seen.insert("v:finite").second)
                notANumber(t);
            continue;
        }
        for (const std::string& note : notes)
            correction(note, t);
        // Extreme zoom (refused in check mode; held in correct mode).
        if (s.fov < l.minFov - 1e-12 || s.fov > l.maxFov + 1e-12)
            violation("fov", "the field of view leaves " + num(safety.minFov) + ".." + num(safety.maxFov) + " degrees " + at(t) + " (" + num(deg(s.fov)) + ")");
        if (s.distance < l.minDistance * (1.0 - 1e-12) || s.distance > l.maxDistance * (1.0 + 1e-12))
            violation("distance", "the distance leaves " + num(l.minDistance) + ".." + num(l.maxDistance) + " m " + at(t) + " (" + num(s.distance) +
                                      " m): an extreme zoom");
        // Solids: the eye inside one, or so close that the near plane cuts it.
        const Blocking b = blocking(s, scene, safety, l.clearance);
        if (b.gap < std::numeric_limits<double>::infinity())
            report.minClearance = report.minClearance < 0.0 ? b.gap : std::min(report.minClearance, b.gap);
        if (b.object) {
            const std::string name = b.object->name.empty() ? b.object->id : b.object->name;
            violation(b.inside ? "inside" : "near", b.inside ? "the eye enters " + name + " " + at(t)
                                        : "the eye comes within " + num(b.gap) + " m of " + name + " " + at(t) + ", so it would be clipped");
        }
        // The subject: in view, with a margin, and not shrunk to nothing.
        if (shot.subjectCentre) {
            const Vec3 v = *shot.subjectCentre - s.eye();
            const double depth = v.dot(s.forward());
            const double half = std::tan(0.5 * s.fov) * (1.0 - safety.margin);
            if (depth <= s.nearPlane())
                violation("subject", "the camera loses " + shot.subjectName + " " + at(t) + ": it is behind the camera");
            else if (std::abs(v.dot(s.up())) / depth > half || std::abs(v.dot(s.right())) / depth > half * scene.aspect)
                violation("subject", "the camera loses " + shot.subjectName + " " + at(t) + ": it leaves the view");
            else if (shot.subjectRadius > 0.0 && shot.subjectRadius / depth / std::tan(0.5 * s.fov) < safety.minFill)
                violation("subject", "the camera loses " + shot.subjectName + " " + at(t) + ": it fills less than " + num(safety.minFill) +
                                         " of the view");
        }
        // Rates between samples, except across a cut asked for.
        if (havePrevious) {
            const double dt = t - previousT;
            bool acrossCut = false;
            for (const CameraSegment& seg : shot.segments)
                acrossCut = acrossCut || (seg.transition == Transition::Cut && seg.t1 > previousT && seg.t1 <= t);
            if (!acrossCut && dt > 0.0) {
                const double angle = deg(std::acos(std::clamp(previous.forward().dot(s.forward()), -1.0, 1.0)));
                // The view's direction turns; when the eye moves the scene also sweeps across it (as fast as the eye moves
                // at the target's distance).
                const double sweep = deg(std::atan2((s.eye() - previous.eye()).cross(s.forward()).norm(), std::max(s.distance, 1e-12)));
                const double turnRate = std::max(angle, sweep) / dt;
                const double zoomRate = (std::abs(std::log(s.distance / previous.distance)) +
                                         std::abs(std::log(std::tan(0.5 * s.fov) / std::tan(0.5 * previous.fov)))) /
                                        dt;
                report.turnRate = std::max(report.turnRate, turnRate);
                report.zoomRate = std::max(report.zoomRate, zoomRate);
                if (turnRate > safety.maxTurnRate * (1.0 + 1e-9))
                    violation("turn", "the view turns at " + num(turnRate) + " degrees/s " + at(t) + ", faster than " + num(safety.maxTurnRate) +
                                          ": give it more seconds or ask for a cut");
                if (zoomRate > safety.maxZoomRate * (1.0 + 1e-9))
                    violation("zoom", "the framing changes " + num(std::exp(zoomRate)) + " times in a second " + at(t) + ", faster than " +
                                          num(std::exp(safety.maxZoomRate)) + ": give it more seconds or ask for a cut");
            }
        }
        previous = s;
        previousT = t;
        havePrevious = true;
    }
    report.ok = report.violations.empty();
    return report;
}

}  // namespace resonant::demo
