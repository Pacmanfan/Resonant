// The cinematic camera (RES-DEMO-024, REQ-CHAT-20261128-036, ADR-000305): easing and
// transitions, keyframes, every camera operation, the paths, bookmarks, and the camera's safety -
// the eye kept out of solids and inside its zoom limits, the subject kept in view, no turn or zoom
// faster than the limits, never an abrupt start unless asked. Pure mathematics: no window, no
// clock; every expectation is computed independently from the geometry of the case.
#include "demo/CameraChoreography.h"
#include "demo/Demo.h"
#include "geometry/Geometry.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>

using namespace resonant;
using namespace resonant::demo;
using json = nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;
const std::filesystem::path kSource = RESONANT_SOURCE_DIR;

double rad(double d)
{
    return d * kPi / 180.0;
}

// A camera looking at the origin from 4 m, 30 degrees up, from the -Y side.
CameraState start()
{
    CameraState s;
    s.target = Vec3::Zero();
    s.distance = 4.0;
    s.yaw = rad(-90.0);
    s.pitch = rad(30.0);
    s.fov = rad(45.0);
    return s;
}

// A scene with one solid 1 m cube centred at (2, 0, 0.5), named "Block", and a field peaking at (0.5, 0.5, 0).
std::shared_ptr<CameraScene> sceneWithBlock()
{
    auto scene = std::make_shared<CameraScene>();
    Geometry box = Geometry::create("box").take();
    CameraSceneObject block;
    block.name = "Block";
    block.id = "obj-block";
    block.type = "geometry";
    block.mesh = std::make_shared<TriangleMesh>(box.tessellate());
    const Aabb local = block.mesh->bounds();
    // Scaled to a 1 m cube and moved so it is centred at (2, 0, 0.5).
    const Vec3 size = local.size();
    Mat4 model = Mat4::Identity();
    for (int i = 0; i < 3; ++i)
        model(i, i) = 1.0 / size[i];
    const Vec3 centre = local.center().cwiseQuotient(size);
    model.block<3, 1>(0, 3) = Vec3(2.0, 0.0, 0.5) - centre;
    block.model = model;
    block.box.extend(Vec3(1.5, -0.5, 0.0));
    block.box.extend(Vec3(2.5, 0.5, 1.0));
    scene->objects.push_back(block);
    scene->bounds = block.box;
    scene->bounds.extend(Vec3(-1.0, -1.0, 0.0));
    for (int i = 0; i <= 10; ++i)
        for (int j = 0; j <= 10; ++j) {
            const Vec3 p(i * 0.1, j * 0.1, 0.0);
            scene->field.push_back({p, std::exp(-((p - Vec3(0.5, 0.5, 0.0)).squaredNorm()) / 0.02)});
        }
    scene->aspect = 16.0 / 9.0;
    return scene;
}

std::vector<CameraBookmark> bundledBookmarks()
{
    auto b = bookmarkLibraryFromJson(json::parse(std::ifstream(kSource / "demos" / "cameras" / "bookmarks.json")));
    EXPECT_TRUE(b.ok()) << b.message();
    return b.ok() ? b.take() : std::vector<CameraBookmark>{};
}

CameraShot plan(const json& p, const CameraState& current = start(), std::shared_ptr<CameraScene> scene = sceneWithBlock())
{
    CameraPlanContext ctx{current, scene, bundledBookmarks()};
    auto shot = planCameraShot(p, ctx);
    EXPECT_TRUE(shot.ok()) << p.dump() << ": " << shot.message();
    return shot.ok() ? shot.take() : CameraShot{};
}

std::string planError(const json& p, const CameraState& current = start(), std::shared_ptr<CameraScene> scene = sceneWithBlock())
{
    CameraPlanContext ctx{current, scene, bundledBookmarks()};
    auto shot = planCameraShot(p, ctx);
    return shot.ok() ? std::string() : shot.message();
}

void expectNear(const Vec3& a, const Vec3& b, double tol, const std::string& what)
{
    EXPECT_LT((a - b).norm(), tol) << what << ": (" << a.transpose() << ") vs (" << b.transpose() << ")";
}

std::string joined(const std::vector<std::string>& lines)
{
    std::string out;
    for (const std::string& l : lines)
        out += l + "\n";
    return out;
}

}  // namespace

TEST(DemoCamera, EasingsRestAtTheirEndsAndInterpolationTakesTheShortWay)
{
    for (const std::string& name : easingNames()) {
        SCOPED_TRACE(name);
        const Easing e = *easingFromName(name);
        EXPECT_DOUBLE_EQ(ease(e, 0.0), 0.0);
        EXPECT_DOUBLE_EQ(ease(e, 1.0), 1.0);
        double previous = 0.0;
        for (int k = 1; k <= 100; ++k) {
            const double v = ease(e, k / 100.0);
            EXPECT_GE(v, previous - 1e-15);  // never goes back
            previous = v;
        }
        EXPECT_EQ(toString(e), name);
    }
    // Smooth starts and ends at rest; ease-in-out is symmetric about the middle.
    EXPECT_LT(ease(Easing::Smooth, 1e-3) / 1e-3, 1e-4);
    EXPECT_LT((1.0 - ease(Easing::Smooth, 1.0 - 1e-3)) / 1e-3, 1e-4);
    EXPECT_NEAR(ease(Easing::EaseInOut, 0.3) + ease(Easing::EaseInOut, 0.7), 1.0, 1e-12);
    EXPECT_NEAR(ease(Easing::Linear, 0.37), 0.37, 1e-15);

    CameraState a = start(), b = start();
    a.yaw = rad(170.0);
    b.yaw = rad(-170.0);
    b.distance = 16.0;
    b.fov = rad(30.0);
    const CameraState m = interpolate(a, b, 0.5, Transition::Blend);
    EXPECT_NEAR(std::cos(m.yaw), -1.0, 1e-12) << "through 180 degrees, not through 0";
    EXPECT_NEAR(m.distance, 8.0, 1e-12) << "the distance blends geometrically: sqrt(4 * 16)";
    EXPECT_NEAR(m.fov, rad(37.5), 1e-12);
    // Fly: the eye on the straight line between the two eyes.
    const CameraState f = interpolate(a, b, 0.25, Transition::Fly);
    expectNear(f.eye(), 0.75 * a.eye() + 0.25 * b.eye(), 1e-9, "fly eye");
    // Cut: the first until the end, then the second.
    EXPECT_EQ(interpolate(a, b, 0.999, Transition::Cut).distance, a.distance);
    EXPECT_EQ(interpolate(a, b, 1.0, Transition::Cut).distance, b.distance);
    // The camera looking from an eye at a target puts the eye back where it was.
    const CameraState l = CameraState::looking(Vec3(1.0, 2.0, 3.0), Vec3(-1.0, 0.5, 0.0), rad(50.0));
    expectNear(l.eye(), Vec3(1.0, 2.0, 3.0), 1e-12, "looking");
    expectNear(l.forward(), (Vec3(-1.0, 0.5, 0.0) - Vec3(1.0, 2.0, 3.0)).normalized(), 1e-12, "forward");
}

TEST(DemoCamera, KeyframesCarryEveryFieldTheirTransitionAndEasing)
{
    const json p = {{"keys",
                     {{{"time", 2.0}, {"position", {0.0, -6.0, 0.0}}, {"target", {0.0, 0.0, 0.0}}, {"fov", 60.0}},
                      {{"time", 5.0}, {"yaw", 0.0}, {"pitch", 10.0}, {"distance", 3.0}, {"target", {1.0, 0.0, 0.0}}, {"easing", "linear"}},
                      {{"time", 6.0}, {"bookmark", "top"}, {"transition", "cut"}},
                      {{"time", 8.0}, {"near", 0.05}, {"transition", "fly"}}}},
                    {"safety", {{"mode", "off"}}}};
    const CameraShot shot = plan(p);
    EXPECT_EQ(shot.op, "keyframes");
    EXPECT_DOUBLE_EQ(shot.seconds, 8.0);
    // At each key's time the camera is exactly the key.
    expectNear(shot.at(0.0).eye(), start().eye(), 1e-12, "the start is the camera as it was");
    const CameraState k1 = shot.at(2.0);
    expectNear(k1.eye(), Vec3(0.0, -6.0, 0.0), 1e-9, "key 1 position");
    EXPECT_NEAR(k1.fov, rad(60.0), 1e-12);
    EXPECT_NEAR(k1.distance, 6.0, 1e-9);
    const CameraState k2 = shot.at(5.0);
    EXPECT_NEAR(k2.yaw, 0.0, 1e-12);
    EXPECT_NEAR(k2.pitch, rad(10.0), 1e-12);
    EXPECT_NEAR(k2.distance, 3.0, 1e-12);
    expectNear(k2.target, Vec3(1.0, 0.0, 0.0), 1e-12, "key 2 target");
    // Between key 1 and key 2 (linear easing): the distance a third of the way, geometrically.
    EXPECT_NEAR(shot.at(3.0).distance, 6.0 * std::pow(3.0 / 6.0, 1.0 / 3.0), 1e-9);
    // Key 3 is reached by a cut: key 2 holds until 6 s, then the top view at once.
    EXPECT_NEAR(shot.at(5.9).distance, 3.0, 1e-12);
    const CameraState top = shot.at(6.0);
    EXPECT_NEAR(top.pitch, rad(89.0), 1e-12);
    EXPECT_NEAR(top.yaw, rad(-90.0), 1e-12);
    // Key 4 flies (eye and target on straight lines) and sets the near clipping plane.
    EXPECT_NEAR(shot.at(8.0).nearClip, 0.05, 1e-12);
    EXPECT_NEAR(shot.end().nearPlane(), 0.05, 1e-12);
    // The smooth default easing: at the middle of key 0 -> 1 the blend is halfway.
    const CameraState mid = shot.at(1.0);
    EXPECT_NEAR(mid.fov, 0.5 * (rad(45.0) + rad(60.0)), 1e-12);
    // Described for the manifest.
    const json d = shot.describe();
    EXPECT_EQ(d["segments"].size(), 4u);
    EXPECT_EQ(d["segments"][2]["transition"], "cut");
    EXPECT_EQ(d["segments"][1]["easing"], "linear");
}

TEST(DemoCamera, EveryOperationIsPlannedFromTheCameraAsItIs)
{
    const CameraState s = start();
    // Orbit: a full turn about the target comes back to the start; halfway the eye is opposite.
    {
        const CameraShot orbit = plan({{"op", "orbit"}, {"degrees", 360.0}, {"seconds", 8.0}});
        expectNear(orbit.end().eye(), s.eye(), 1e-9, "a full orbit");
        const Vec3 half = orbit.raw(4.0).eye();
        expectNear(half, Vec3(-s.eye().x(), -s.eye().y(), s.eye().z()), 1e-9, "halfway round");
        for (double t = 0.0; t <= 8.0; t += 0.5)
            EXPECT_NEAR((orbit.at(t).eye() - Vec3::Zero()).norm(), 4.0, 1e-9) << t;
    }
    // Orbit about another centre: the target turns to it while the eye goes round it.
    {
        const CameraShot orbit = plan({{"op", "orbit"}, {"degrees", 90.0}, {"around", "Block"}, {"seconds", 6.0}, {"pitch", 20.0}});
        expectNear(orbit.end().target, Vec3(2.0, 0.0, 0.5), 1e-9, "orbit target");
        EXPECT_EQ(orbit.subjectName, "Block");
    }
    // Pan: the target and the eye move by a fraction of the view's height, to the right.
    {
        const CameraShot pan = plan({{"op", "pan"}, {"by", {0.25, 0.0}}, {"seconds", 3.0}});
        const double height = 2.0 * s.distance * std::tan(0.5 * s.fov);
        expectNear(pan.end().target, s.target + 0.25 * height * s.right(), 1e-9, "pan");
        EXPECT_NEAR(pan.end().distance, s.distance, 1e-12);
        const CameraShot world = plan({{"op", "pan"}, {"offset", {0.0, 0.0, 0.5}}, {"seconds", 3.0}});
        expectNear(world.end().target, Vec3(0.0, 0.0, 0.5), 1e-12, "pan by an offset");
    }
    // Zoom changes the lens (twice the magnification halves tan(fov / 2)); dolly the distance.
    {
        const CameraShot zoom = plan({{"op", "zoom"}, {"factor", 2.0}, {"seconds", 2.0}});
        EXPECT_NEAR(std::tan(0.5 * zoom.end().fov), 0.5 * std::tan(0.5 * s.fov), 1e-12);
        EXPECT_NEAR(zoom.end().distance, s.distance, 1e-12);
        const CameraShot dolly = plan({{"op", "dolly"}, {"factor", 2.0}, {"seconds", 2.0}});
        EXPECT_NEAR(dolly.end().distance, 2.0, 1e-12);
        EXPECT_NEAR(dolly.end().fov, s.fov, 1e-12);
        EXPECT_NEAR(plan({{"op", "dolly"}, {"distance", 3.0}}).end().distance, 3.0, 1e-12);
    }
    // Focus on an object: its centre, framed to fill 0.9 of the view's height (the sphere through its corners).
    {
        const CameraShot focus = plan({{"op", "focus"}, {"object", "Block"}});
        EXPECT_DOUBLE_EQ(focus.seconds, 2.0) << "a move lasts two seconds unless told";
        const double radius = 0.5 * std::sqrt(3.0);
        expectNear(focus.end().target, Vec3(2.0, 0.0, 0.5), 1e-12, "focus target");
        EXPECT_NEAR(focus.end().distance, radius / (0.9 * std::sin(0.5 * s.fov)), 1e-9);
        EXPECT_NEAR(focus.end().yaw, s.yaw, 1e-12) << "the direction is kept";
        // A region given as a box, filling half the view.
        const CameraShot region = plan({{"region", {{"min", {0.0, 0.0, 0.0}}, {"max", {2.0, 0.0, 0.0}}}}, {"fill", 0.5}});
        expectNear(region.end().target, Vec3(1.0, 0.0, 0.0), 1e-12, "region");
        EXPECT_NEAR(region.end().distance, 1.0 / (0.5 * std::sin(0.5 * s.fov)), 1e-9);
        // The field's peak, and where the field is above half its peak (a disc of radius sqrt(0.02 ln 2) about the peak).
        const CameraShot peak = plan({{"feature", "peak"}});
        expectNear(peak.end().target, Vec3(0.5, 0.5, 0.0), 1e-12, "peak");
        EXPECT_NEAR(peak.end().distance, s.distance, 1e-12);
        const CameraShot above = plan({{"feature", "above"}, {"level", 0.5}});
        expectNear(above.end().target, Vec3(0.5, 0.5, 0.0), 1e-9, "above half");
        // The samples at or above half: on the 0.1 m grid, those within 0.1177 m of the peak: a box 0.2 m wide.
        EXPECT_NEAR(above.end().distance, 0.5 * std::sqrt(0.08) / (0.9 * std::sin(0.5 * s.fov)), 1e-9);
    }
    // A cut is asked for: no time.
    EXPECT_DOUBLE_EQ(plan({{"bookmark", "front"}, {"transition", "cut"}}).seconds, 0.0);
    // Tracking: the target follows points while the eye keeps its offset.
    {
        const CameraShot track = plan({{"op", "track"}, {"targets", {{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, {1.0, 1.0, 0.0}}}, {"seconds", 6.0}});
        const Vec3 offset = s.eye() - s.target;
        for (double t = 0.0; t <= 6.0; t += 1.0)
            expectNear(track.at(t).eye() - track.at(t).target, offset, 1e-9, "track offset");
        expectNear(track.end().target, Vec3(1.0, 1.0, 0.0), 1e-9, "track end");
    }
    // Missing subjects are refused with the reason.
    EXPECT_NE(planError({{"op", "focus"}, {"object", "Nothing"}}).find("no object 'Nothing'"), std::string::npos);
    EXPECT_NE(planError({{"bookmark", "close-up"}}).find("nothing is selected"), std::string::npos);
    EXPECT_NE(planError({{"bookmark", "no-such"}}).find("no camera bookmark 'no-such'"), std::string::npos);
    auto empty = std::make_shared<CameraScene>();
    EXPECT_NE(planError({{"feature", "peak"}}, start(), empty).find("no field is shown"), std::string::npos);
}

TEST(DemoCamera, PathsAreFollowedWhileTheirFocalTargetIsKept)
{
    const CameraState s = start();
    // Circular: about a centre at a radius and height, looking at the centre all the way.
    {
        const CameraShot c = plan({{"op", "path"}, {"seconds", 10.0}, {"lead", 2.0},
                                   {"path", {{"kind", "circular"}, {"centre", {1.0, 1.0, 0.0}}, {"radius", 2.0}, {"height", 1.0}, {"start", 0.0}, {"sweep", 180.0}}}});
        EXPECT_DOUBLE_EQ(c.seconds, 12.0);
        expectNear(c.raw(2.0).eye(), Vec3(3.0, 1.0, 1.0), 1e-9, "circle start");
        expectNear(c.raw(12.0).eye(), Vec3(-1.0, 1.0, 1.0), 1e-9, "circle end");
        for (double t = 2.0; t <= 12.0; t += 0.5) {
            const CameraState at = c.raw(t);
            const Vec3 e = at.eye();
            EXPECT_NEAR(std::hypot(e.x() - 1.0, e.y() - 1.0), 2.0, 1e-9) << t;
            EXPECT_NEAR(e.z(), 1.0, 1e-9) << t;
            expectNear(at.target, Vec3(1.0, 1.0, 0.0), 1e-9, "the focal target is kept");
        }
        // The lead-in blends from the camera as it was.
        expectNear(c.raw(0.0).eye(), s.eye(), 1e-12, "lead-in start");
    }
    // Elliptical: semi-axes along the rotated axes.
    {
        const CameraShot e = plan({{"op", "path"}, {"seconds", 4.0}, {"transition", "cut"},
                                   {"path", {{"kind", "elliptical"}, {"centre", {0.0, 0.0, 0.0}}, {"radii", {3.0, 1.0}}, {"rotation", 90.0}, {"height", 0.0}, {"start", 0.0}, {"sweep", 90.0}}}});
        expectNear(e.raw(0.0).eye(), Vec3(0.0, 3.0, 0.0), 1e-9, "ellipse major axis along +Y");
        expectNear(e.raw(4.0).eye(), Vec3(-1.0, 0.0, 0.0), 1e-9, "ellipse minor axis along -X");
    }
    // Linear: from the camera's eye to a point, looking at targets that move with it.
    {
        const CameraShot l = plan({{"op", "path"}, {"seconds", 4.0}, {"easing", "linear"},
                                   {"path", {{"kind", "linear"}, {"to", {0.0, -2.0, 2.0}}, {"targets", {{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}}}}}});
        expectNear(l.raw(2.0).eye(), 0.5 * (s.eye() + Vec3(0.0, -2.0, 2.0)), 1e-9, "linear middle");
        expectNear(l.raw(2.0).target, Vec3(0.5, 0.0, 0.0), 1e-9, "linear target");
    }
    // Spline: through every point; waypoints: straight stretches at an even speed.
    {
        const json points = {{0.0, -4.0, 2.0}, {3.0, -3.0, 2.0}, {4.0, 0.0, 1.0}, {3.0, 3.0, 2.0}};
        const CameraShot sp = plan({{"op", "path"}, {"seconds", 6.0}, {"lead", 1.0}, {"path", {{"kind", "spline"}, {"points", points}}}});
        for (const json& pt : points) {
            const Vec3 want(pt[0].get<double>(), pt[1].get<double>(), pt[2].get<double>());
            double best = 1e9;
            for (int k = 0; k <= 6000; ++k)
                best = std::min(best, (sp.raw(1.0 + 6.0 * k / 6000.0).eye() - want).norm());
            EXPECT_LT(best, 2e-3) << "the spline passes through " << pt.dump();
        }
        const CameraShot wp = plan({{"op", "path"}, {"seconds", 4.0}, {"easing", "linear"}, {"lead", 1.0},
                                    {"path", {{"kind", "waypoints"}, {"points", {{0.0, -4.0, 2.0}, {3.0, -4.0, 2.0}, {3.0, -3.0, 2.0}}}}}});
        // 4 m in all: after 3 of the 4 seconds the eye is 3 m along, at the corner.
        expectNear(wp.raw(4.0).eye(), Vec3(3.0, -4.0, 2.0), 1e-9, "waypoint corner");
        expectNear(wp.raw(5.0).eye(), Vec3(3.0, -3.0, 2.0), 1e-9, "last waypoint");
        expectNear(wp.raw(3.0).target, Vec3::Zero(), 1e-12, "it keeps looking at the target");
    }
    // A fly-through looks ahead, along the way it travels.
    {
        const CameraShot fly = plan({{"op", "fly"}, {"through", {{0.0, -4.0, 2.0}, {4.0, -4.0, 2.0}}}, {"seconds", 4.0}, {"lead", 1.0}});
        expectNear(fly.raw(3.0).forward(), Vec3(1.0, 0.0, 0.0), 1e-6, "looking ahead");
    }
    // Geometry-relative: about Block's centre, lengths in its bounding radius (sqrt(3) / 2).
    {
        const CameraShot r = plan({{"op", "path"}, {"seconds", 8.0}, {"transition", "cut"},
                                   {"path", {{"kind", "circular"}, {"relativeTo", "Block"}, {"radius", 3.0}, {"height", 1.0}, {"start", -90.0}}}});
        const double unit = 0.5 * std::sqrt(3.0);
        expectNear(r.raw(0.0).eye(), Vec3(2.0, -3.0 * unit, 0.5 + unit), 1e-9, "relative circle");
        expectNear(r.raw(3.0).target, Vec3(2.0, 0.0, 0.5), 1e-9, "relative focus: Block's centre");
        EXPECT_EQ(r.subjectName, "Block");
    }
    // Follow an object: the target goes to it, the eye keeps its offset.
    {
        const CameraShot f = plan({{"op", "path"}, {"seconds", 3.0}, {"path", {{"kind", "follow"}, {"object", "Block"}}}});
        expectNear(f.end().target, Vec3(2.0, 0.0, 0.5), 1e-9, "follow");
        expectNear(f.end().eye() - f.end().target, s.eye() - s.target, 1e-9, "follow offset");
    }
}

TEST(DemoCamera, BookmarksFrameTheirSubjectInAnySceneAndAreReusable)
{
    const std::vector<CameraBookmark> library = bundledBookmarks();
    for (const std::string& id : standardBookmarks())
        EXPECT_NE(findBookmark(library, id), nullptr) << id;
    // The bundled library is what the demonstrations load.
    EXPECT_EQ(loadDemoLibrary(kSource).bookmarks.size(), library.size());
    // A relative bookmark frames the subject from its direction: Frame All's distance with fill 1 / 1.1.
    auto scene = sceneWithBlock();
    CameraBookmark front = *findBookmark(library, "front");
    front.fill = 1.0 / 1.1;
    const CameraState f = resolveBookmark(front, *scene, start()).take();
    EXPECT_NEAR(f.yaw, rad(-90.0), 1e-12);
    EXPECT_NEAR(f.pitch, 0.0, 1e-12);
    expectNear(f.target, scene->bounds.center(), 1e-12, "front target");
    const double radius = 0.5 * scene->bounds.size().norm();
    EXPECT_NEAR(f.distance, radius / std::sin(0.5 * f.fov) * 1.1, 1e-9) << "the viewport's Frame All";
    // The same bookmark in another scene frames that scene: reusable across demonstrations.
    auto other = std::make_shared<CameraScene>();
    other->bounds.extend(Vec3(10.0, 10.0, 10.0));
    other->bounds.extend(Vec3(12.0, 10.0, 10.0));
    expectNear(resolveBookmark(front, *other, start()).take().target, Vec3(11.0, 10.0, 10.0), 1e-12, "another scene");
    // Close-up of another subject from the same direction.
    const CameraShot close = plan({{"bookmark", "close-up"}, {"object", "Block"}, {"transition", "cut"}});
    expectNear(close.end().target, Vec3(2.0, 0.0, 0.5), 1e-12, "close-up of Block");
    EXPECT_NEAR(close.end().yaw, rad(-60.0), 1e-12);
    // Field-focused frames the field above half its peak.
    const CameraShot field = plan({{"bookmark", "field"}, {"transition", "cut"}});
    expectNear(field.end().target, Vec3(0.5, 0.5, 0.0), 1e-9, "field bookmark");
    // An absolute bookmark (a saved view) round-trips through JSON and through a library file.
    CameraBookmark saved;
    saved.id = "my-view";
    saved.name = "My view";
    saved.state = start();
    saved.state->fov = rad(30.0);
    saved.state->nearClip = 0.02;
    const json doc = bookmarkLibraryToJson({saved});
    const auto back = bookmarkLibraryFromJson(doc);
    ASSERT_TRUE(back.ok()) << back.message();
    const CameraState restored = resolveBookmark(back.value().front(), CameraScene{}, CameraState{}).take();
    expectNear(restored.eye(), start().eye(), 1e-9, "saved view");
    EXPECT_NEAR(restored.fov, rad(30.0), 1e-12);
    EXPECT_NEAR(restored.nearClip, 0.02, 1e-12);
    // A later definition of an id wins (a sequence's own replaces a bundled one).
    std::vector<CameraBookmark> both = library;
    CameraBookmark mine = saved;
    mine.id = "front";
    both.push_back(mine);
    EXPECT_TRUE(findBookmark(both, "front")->state.has_value());
    // Broken libraries are refused with the reason.
    EXPECT_FALSE(bookmarkLibraryFromJson({{"format", kCameraBookmarksFormat}, {"version", 1}, {"bookmarks", {{{"id", "a"}, {"subject", "scene"}}, {{"id", "a"}, {"subject", "scene"}}}}}).ok());
    EXPECT_FALSE(bookmarkFromJson({{"id", "x"}}).ok());  // neither a camera nor a subject
    EXPECT_FALSE(bookmarkFromJson({{"id", "x"}, {"subject", "scene"}, {"fill", 0.0}}).ok());
    EXPECT_FALSE(bookmarkFromJson({{"id", "x y"}, {"subject", "scene"}}).ok());
    EXPECT_FALSE(bookmarkLibraryFromJson({{"format", "other"}, {"version", 1}, {"bookmarks", json::array()}}).ok());
    // A sequence's own bookmarks are kept with it, and a bundled sequence naming an unknown one does not load.
    const json sequence = {{"format", kSequenceFormat}, {"version", 1}, {"id", "s"},
                           {"bookmarks", {{{"id", "hero"}, {"subject", "scene"}, {"yaw", 10}, {"pitch", 5}}}},
                           {"steps", {{{"id", "a"}, {"action", "camera"}, {"params", {{"bookmark", "hero"}}}}}}};
    auto s = sequenceFromJson(sequence);
    ASSERT_TRUE(s.ok()) << s.message();
    ASSERT_EQ(s.value().bookmarks.size(), 1u);
    EXPECT_EQ(s.value().bookmarks.front().origin, "sequence");
    EXPECT_EQ(toJson(s.value())["bookmarks"][0]["id"], "hero");
}

TEST(DemoCamera, SafetyKeepsTheEyeOutOfSolidsAndTheZoomWithinItsLimits)
{
    auto scene = sceneWithBlock();
    const double clearance = 0.01 * scene->radius();
    // Moving in on Block's centre from the -X side: the eye would end 0.2 m from its centre, inside it.
    CameraState looking = start();
    looking.target = Vec3(2.0, 0.0, 0.5);
    looking.yaw = kPi;
    looking.pitch = 0.0;
    looking.distance = 2.0;  // the eye at (0, 0, 0.5), outside
    const json into = {{"op", "dolly"}, {"distance", 0.2}, {"seconds", 4.0}};
    const CameraShot corrected = plan(into, looking, scene);
    const CameraSafetyReport ok = checkShot(corrected);
    EXPECT_TRUE(ok.ok) << joined(ok.violations);
    EXPECT_NE(joined(ok.corrections).find("pulled back out of Block"), std::string::npos) << joined(ok.corrections);
    // Held at the face, the clearance away (the near plane, 1 % of 0.5 m, reaches less far), and never inside.
    EXPECT_NEAR(corrected.end().eye().x(), 1.5 - clearance, 1e-9) << corrected.end().eye().transpose();
    EXPECT_NEAR(ok.minClearance, clearance, 1e-9);
    double previous = corrected.at(0.0).distance;
    for (double t = 0.0; t <= 4.0; t += 0.01) {
        const CameraState at = corrected.at(t);
        const Vec3 e = at.eye();
        const bool inside = (e.array() > Vec3(1.5, -0.5, 0.0).array()).all() && (e.array() < Vec3(2.5, 0.5, 1.0).array()).all();
        EXPECT_FALSE(inside) << "the eye is inside Block at " << t << " s";
        EXPECT_LE(at.distance, previous + 1e-9) << "the held camera stops (to the precision of its boundary search); it never jumps back, " << t;
        previous = at.distance;
    }
    // In check mode the same shot is refused: it would be clipped, then it enters Block.
    json strict = into;
    strict["safety"] = {{"mode", "check"}};
    const CameraSafetyReport refused = checkShot(plan(strict, looking, scene));
    EXPECT_FALSE(refused.ok);
    EXPECT_NE(joined(refused.violations).find("of Block"), std::string::npos) << joined(refused.violations);
    json deep = {{"op", "dolly"}, {"distance", 0.2}, {"seconds", 4.0}, {"safety", {{"mode", "check"}, {"clearance", 0.0}}}};
    EXPECT_NE(joined(checkShot(plan(deep, looking, scene)).violations).find("enters Block"), std::string::npos);
    // Avoiding only other objects lets it in (the configurable list of structures).
    json others = strict;
    others["safety"]["avoid"] = {"Something else"};
    EXPECT_TRUE(checkShot(plan(others, looking, scene)).ok);
    // Too close to a face: the near plane would cut it.
    json close = {{"op", "dolly"}, {"distance", 0.501}, {"seconds", 4.0}, {"safety", {{"mode", "check"}, {"clearance", 0.01}}}};
    const CameraSafetyReport clipped = checkShot(plan(close, looking, scene));
    EXPECT_NE(joined(clipped.violations).find("would be clipped"), std::string::npos) << joined(clipped.violations);
    // Passing through Block is pulled to its far side at once: a jump the rates refuse, so the author sees it.
    CameraState beside = looking;
    beside.target = Vec3(0.0, 0.0, 0.5);
    beside.yaw = 0.0;
    beside.distance = 1.0;  // the eye at (1, 0, 0.5); moving it to (1.7, 0, 0.5) would cross Block's -X face
    const CameraSafetyReport through = checkShot(plan({{"op", "dolly"}, {"distance", 1.7}, {"seconds", 4.0}}, beside, scene));
    EXPECT_FALSE(through.ok);
    EXPECT_NE(joined(through.violations).find("the framing changes"), std::string::npos) << joined(through.violations);
    // Extreme zoom: held at the limits in correct mode, refused in check mode.
    const CameraShot zoomed = plan({{"op", "dolly"}, {"factor", 10000.0}, {"seconds", 30.0}});
    EXPECT_NEAR(zoomed.end().distance, 0.005 * scene->radius(), 1e-12);
    EXPECT_NE(joined(checkShot(zoomed).corrections).find("distance held"), std::string::npos);
    const CameraSafetyReport tooFar = checkShot(plan({{"op", "dolly"}, {"factor", 0.001}, {"seconds", 60.0}, {"safety", {{"mode", "check"}}}}));
    EXPECT_NE(joined(tooFar.violations).find("extreme zoom"), std::string::npos) << joined(tooFar.violations);
    const CameraShot lens = plan({{"op", "zoom"}, {"fov", 150.0}, {"seconds", 3.0}});
    EXPECT_NEAR(lens.end().fov, rad(120.0), 1e-12);
    const CameraShot limits = plan({{"op", "zoom"}, {"fov", 150.0}, {"seconds", 3.0}, {"safety", {{"maxFov", 160.0}}}});
    EXPECT_NEAR(limits.end().fov, rad(150.0), 1e-12) << "configurable framing limits";
    // The limits never pull the camera away from where it starts.
    CameraState far = start();
    far.distance = 500.0;
    const CameraShot fromFar = plan({{"op", "orbit"}, {"degrees", 10.0}, {"seconds", 5.0}}, far, scene);
    EXPECT_NEAR(fromFar.at(0.0).distance, 500.0, 1e-9);
    // Off is asked for, and then nothing is checked.
    EXPECT_TRUE(checkShot(plan({{"op", "dolly"}, {"distance", 1.7}, {"seconds", 4.0}, {"safety", {{"mode", "off"}}}}, looking, scene)).ok);
}

TEST(DemoCamera, ALostSubjectAFastMoveOrAnAbruptStartIsRefused)
{
    // Panning the subject out of the view.
    const CameraSafetyReport lost = checkShot(plan({{"op", "pan"}, {"by", {2.0, 0.0}}, {"seconds", 30.0}, {"safety", {{"subject", "Block"}}}}));
    EXPECT_FALSE(lost.ok);
    EXPECT_NE(joined(lost.violations).find("loses Block"), std::string::npos) << joined(lost.violations);
    // Turning faster than 90 degrees/s: a full orbit in two seconds peaks near 290 degrees/s; half of one in eight seconds stays under.
    const CameraSafetyReport fast = checkShot(plan({{"op", "orbit"}, {"degrees", 360.0}, {"seconds", 2.0}}));
    EXPECT_FALSE(fast.ok);
    EXPECT_NE(joined(fast.violations).find("turns at"), std::string::npos) << joined(fast.violations);
    EXPECT_NEAR(fast.turnRate, 360.0 / 2.0 * 15.0 / 8.0 * std::cos(rad(30.0)), 3.0);  // the yaw's peak rate times cos(pitch)
    const CameraSafetyReport slow = checkShot(plan({{"op", "orbit"}, {"degrees", 180.0}, {"seconds", 8.0}, {"easing", "ease-in-out"}}));
    EXPECT_TRUE(slow.ok) << joined(slow.violations);
    // The smooth easing's peak speed is 15/8 of the mean: 180 degrees in 8 s turns at most about 42 degrees/s.
    const CameraSafetyReport smooth = checkShot(plan({{"op", "orbit"}, {"degrees", 180.0}, {"seconds", 8.0}}));
    EXPECT_NEAR(smooth.turnRate, 180.0 / 8.0 * 15.0 / 8.0 * std::cos(rad(30.0)), 2.0);
    // Zooming eight-fold in under a second.
    const CameraSafetyReport zoom = checkShot(plan({{"op", "zoom"}, {"factor", 8.0}, {"seconds", 0.5}}));
    EXPECT_NE(joined(zoom.violations).find("the framing changes"), std::string::npos) << joined(zoom.violations);
    // A cut asked for is not a fast move.
    EXPECT_TRUE(checkShot(plan({{"bookmark", "top"}, {"transition", "cut"}})).ok);
    // A path that starts away from the camera needs a lead-in or a cut.
    const json away = {{"op", "path"}, {"seconds", 6.0}, {"path", {{"kind", "linear"}, {"from", {5.0, 5.0, 5.0}}, {"to", {6.0, 5.0, 5.0}}}}};
    const CameraSafetyReport abrupt = checkShot(plan(away));
    EXPECT_NE(joined(abrupt.violations).find("starts away from the camera"), std::string::npos) << joined(abrupt.violations);
    json lead = away;
    lead["lead"] = 3.0;
    EXPECT_TRUE(checkShot(plan(lead)).ok);
    json cut = away;
    cut["transition"] = "cut";
    EXPECT_TRUE(checkShot(plan(cut)).ok);
    // The sampling: at least 60 times a second, and at least 32 samples.
    EXPECT_EQ(checkShot(plan({{"op", "orbit"}, {"degrees", 30.0}, {"seconds", 10.0}})).samples, 601);
    EXPECT_EQ(checkShot(plan({{"op", "orbit"}, {"degrees", 5.0}, {"seconds", 0.25}})).samples, 33);
}

TEST(DemoCamera, ShotParametersAreCheckedBeforeARun)
{
    // The classic pose is not a shot (applied at once, as before); anything else is.
    EXPECT_FALSE(isCameraShot({{"preset", "frame-all"}, {"yaw", -60}, {"pitch", 25}}));
    EXPECT_TRUE(isCameraShot({{"preset", "frame-all"}, {"seconds", 2}}));
    EXPECT_TRUE(isCameraShot({{"bookmark", "top"}}));
    EXPECT_TRUE(validateCameraParams({{"preset", "frame-all"}}).ok());
    const auto refused = [](const json& p, const std::string& why) {
        const Status s = validateCameraParams(p);
        EXPECT_FALSE(s.ok()) << p.dump();
        EXPECT_NE(s.message().find(why), std::string::npos) << p.dump() << ": " << s.message();
    };
    refused({{"op", "spin"}}, "unknown camera operation");
    refused({{"bookmark", "top"}, {"wobble", 1}}, "unknown camera parameter 'wobble'");
    refused({{"op", "orbit"}, {"degrees", 90}}, "takes time");
    refused({{"op", "pan"}, {"seconds", 2}}, "moves by");
    refused({{"op", "zoom"}, {"seconds", 2}}, "factor");
    refused({{"op", "orbit"}, {"seconds", 2}, {"by", {0.1, 0}}}, "belongs to the pan operation");
    refused({{"keys", {{{"time", 2}}, {{"time", 1}}}}}, "in order of time");
    refused({{"keys", {{{"time", 1}}}}, {"seconds", 3}}, "takes no seconds");
    refused({{"keys", {{{"time", 1}, {"spin", 3}}}}}, "unknown camera keyframe field");
    refused({{"op", "path"}, {"seconds", 2}, {"path", {{"kind", "helix"}}}}, "kind");
    refused({{"op", "path"}, {"seconds", 2}, {"path", {{"kind", "elliptical"}}}}, "radii");
    refused({{"op", "path"}, {"seconds", 2}, {"path", {{"kind", "circular"}, {"points", json::array()}}}}, "has no field 'points'");
    refused({{"op", "path"}, {"seconds", 2}, {"path", {{"kind", "spline"}, {"points", {{0, 0, 0}}}}}}, "at least two points");
    refused({{"op", "fly"}, {"seconds", 2}, {"through", {{0, 0, 0}}}}, "at least two points");
    refused({{"feature", "summit"}}, "peak");
    refused({{"region", 3}}, "region");
    refused({{"object", "A"}, {"feature", "peak"}}, "one of");
    refused({{"bookmark", "top"}, {"transition", "jump"}}, "transition");
    refused({{"bookmark", "top"}, {"easing", "bouncy"}}, "easing");
    refused({{"bookmark", "top"}, {"fov", 179}}, "field of view");
    refused({{"bookmark", "top"}, {"safety", {{"mode", "maybe"}}}}, "safety mode");
    refused({{"bookmark", "top"}, {"safety", {{"minFov", 60}, {"maxFov", 30}}}}, "minFov");
    refused({{"bookmark", "top"}, {"seconds", -1}}, "time from 0");
    // A sequence with a broken camera step is refused when it is loaded, with the step named.
    auto s = sequenceFromJson({{"format", kSequenceFormat}, {"version", 1}, {"id", "s"},
                               {"steps", {{{"id", "spin"}, {"action", "camera"}, {"params", {{"op", "orbit"}}}}}}});
    ASSERT_FALSE(s.ok());
    EXPECT_NE(s.message().find("s/spin"), std::string::npos) << s.message();
    // About how long a shot takes, for a recording's frame estimate.
    EXPECT_DOUBLE_EQ(plannedSeconds({{"op", "orbit"}, {"seconds", 6}, {"degrees", 90}}), 6.0);
    EXPECT_DOUBLE_EQ(plannedSeconds({{"bookmark", "top"}}), 2.0);
    EXPECT_DOUBLE_EQ(plannedSeconds({{"bookmark", "top"}, {"transition", "cut"}}), 0.0);
    EXPECT_DOUBLE_EQ(plannedSeconds({{"keys", {{{"time", 1.5}}, {{"time", 4.0}}}}}), 4.0);
    EXPECT_DOUBLE_EQ(plannedSeconds({{"op", "fly"}, {"seconds", 5}, {"lead", 1}, {"through", {{0, 0, 0}, {1, 0, 0}}}}), 6.0);
    EXPECT_DOUBLE_EQ(plannedSeconds({{"preset", "top"}}), 0.0);
}

TEST(DemoCamera, AShotGivesTheSameCameraEveryTimeItIsEvaluated)
{
    const json p = {{"op", "path"}, {"seconds", 7.0}, {"lead", 1.0},
                    {"path", {{"kind", "spline"}, {"points", {{0.0, -4.0, 2.0}, {3.0, -3.0, 2.0}, {4.0, 0.0, 1.0}}}, {"focus", "Block"}}}};
    const CameraShot a = plan(p), b = plan(p);
    for (int k = 0; k <= 160; ++k) {
        const double t = 8.0 * k / 160.0;
        const CameraState x = a.at(t), y = b.at(t);
        EXPECT_EQ(x.eye(), y.eye()) << t;
        EXPECT_EQ(x.target, y.target) << t;
        EXPECT_EQ(x.fov, y.fov) << t;
        EXPECT_EQ(a.at(t).eye(), x.eye()) << "evaluating twice gives the same camera, " << t;
    }
    EXPECT_EQ(a.describe(), b.describe());
}

// A camera that is not a number (a NaN or an infinity in any of its numbers) is never played: a shot that
// gives one is refused in every safety mode, `off` included, and a bookmark never keeps one
// (REQ-CHAT-20261204-001).
TEST(DemoCamera, AShotWhoseCameraIsNotANumberIsRefusedInEverySafetyMode)
{
    const double nan = std::numeric_limits<double>::quiet_NaN();
    EXPECT_TRUE(start().finite());
    for (int field = 0; field < 6; ++field) {
        CameraState s = start();
        if (field == 0)
            s.target.z() = nan;
        else if (field == 1)
            s.distance = nan;
        else if (field == 2)
            s.yaw = std::numeric_limits<double>::infinity();
        else if (field == 3)
            s.pitch = -std::numeric_limits<double>::infinity();
        else if (field == 4)
            s.fov = nan;
        else
            s.nearClip = nan;
        EXPECT_FALSE(s.finite()) << field;
    }
    CameraState broken = start();
    broken.distance = nan;
    for (const char* mode : {"correct", "check", "off"}) {
        const CameraSafetyReport r = checkShot(plan({{"op", "orbit"}, {"degrees", 30.0}, {"seconds", 4.0}, {"safety", {{"mode", mode}}}}, broken));
        EXPECT_FALSE(r.ok) << mode;
        EXPECT_NE(joined(r.violations).find("the camera is not a number at 0 s"), std::string::npos) << mode << ": " << joined(r.violations);
    }
    // From a camera that is a number, the same orbit plays; it gives a number at every time.
    const CameraShot orbit = plan({{"op", "orbit"}, {"degrees", 30.0}, {"seconds", 4.0}});
    EXPECT_TRUE(checkShot(orbit).ok) << joined(checkShot(orbit).violations);
    for (int k = 0; k <= 400; ++k)
        EXPECT_TRUE(orbit.at(4.0 * k / 400.0).finite()) << k;
    // A cut to a bookmark gives the camera a number again.
    const CameraShot cut = plan({{"bookmark", "top"}, {"transition", "cut"}}, broken);
    EXPECT_TRUE(checkShot(cut).ok) << joined(checkShot(cut).violations);
    EXPECT_TRUE(cut.end().finite());
    // A saved camera is a number.
    CameraBookmark mine;
    mine.id = "mine";
    mine.state = broken;
    EXPECT_FALSE(mine.validate().ok());
    EXPECT_NE(mine.validate().message().find("not a number"), std::string::npos) << mine.validate().message();
    mine.state = start();
    EXPECT_TRUE(mine.validate().ok());
}

// Demonstration O narrates each scene of the harvester while the scene is on screen
// (REQ-AUTO-20261206-010, RES-REH-045). A narrated step's line is spoken while the step runs, and the
// unnarrated steps after it run when the line has ended. In its recording, the steps that hid the solids
// and turned the camera side-on came after the standing wave's line: the line played over the grey
// cavity, and the standing wave was on screen for under a second before the channel replaced it. The
// graded layers' and the bending beam's close-ups likewise came after their lines. Each scene's view is
// now set before its line, and nothing changes it until the scene's capture records it.
TEST(DemoCamera, DemonstrationOSetsEachScenesViewBeforeItsLine)
{
    const json steps = json::parse(std::ifstream(kSource / "demos" / "sequences" / "demo-o-energy-harvester.json"))["steps"];
    const auto narrated = [](const json& step) {
        const json n = step.value("narration", json());
        return n.is_string() ? !n.get<std::string>().empty() : n.is_object() && !n.value("text", std::string()).empty();
    };
    const auto changesTheView = [](const json& step) {
        const std::string action = step.value("action", std::string());
        const json params = step.value("params", json::object());
        return action == "camera" || (action == "project-action" && params.value("id", std::string()) == "scene.set");
    };
    int scenes = 0;
    for (std::size_t i = 0; i < steps.size(); ++i) {
        const json& step = steps[i];
        if (step.value("action", std::string()) != "run" || step["params"].value("what", std::string()) != "harvester.scene")
            continue;
        ++scenes;
        EXPECT_TRUE(narrated(step)) << step["id"];
        std::size_t j = i + 1;
        for (; j < steps.size() && steps[j].value("action", std::string()) != "capture"; ++j)
            EXPECT_FALSE(changesTheView(steps[j])) << steps[j]["id"] << " changes the view after the line of " << step["id"];
        EXPECT_LT(j, steps.size()) << step["id"] << " has no capture";
    }
    EXPECT_EQ(scenes, 4);  // the conventional resonator, the channel, the graded substrate, the bending beam
}
