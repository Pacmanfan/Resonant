// Camera choreography (RES-DEMO-024, REQ-CHAT-20261128-036, ADR-000305): what a demonstration's
// camera does over time, as data and pure mathematics - no Qt, no OpenGL, no clock. A shot is
// planned from a camera step's parameters, the camera as it is and what the scene holds. It gives
// the camera at any time of the shot, the same every time, and it is checked for safety before it
// plays: the eye never inside a solid or so close to one that the near plane cuts it, no extreme
// zoom, the subject kept in view, no turn or zoom faster than the limits. The application plays a
// shot on the wall clock or frame by frame on a recording's frame clock (DemoController with its
// CameraDirector); nothing here depends on a physics module.
#pragma once

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "geometry/TriangleMesh.h"

#include <nlohmann/json.hpp>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::demo {

inline constexpr const char* kCameraBookmarksFormat = "resonant.camera-bookmarks";

// The viewport's camera (render/Camera.h): world Z is up; yaw is the eye's azimuth about Z from +X
// towards +Y and pitch its elevation, in radians here and in degrees in JSON. There is no roll.
struct CameraState {
    Vec3 target = Vec3::Zero();
    double distance = 8.0;              // m, from the eye to the target
    double yaw = -1.0471975511965976;   // -60 degrees, the viewport's default
    double pitch = 0.4363323129985824;  // 25 degrees
    double fov = 0.7853981633974483;    // vertical field of view, 45 degrees
    double nearClip = 0.0;              // m; 0: automatic (1 % of the distance, as the viewport)

    Vec3 eye() const;
    Vec3 forward() const;  // unit, from the eye to the target
    Vec3 right() const;
    Vec3 up() const;
    double nearPlane() const;
    // Every number of it is finite. A camera with a NaN or an infinity is never played, applied or
    // recorded (REQ-CHAT-20261204-001): checkShot refuses a shot that would give one.
    bool finite() const;
    // The camera at `eye` looking at `target` through `fov` (radians); the pitch is kept within +-89
    // degrees. When the two points coincide, `fallback`'s direction and distance are kept.
    static CameraState looking(const Vec3& eye, const Vec3& target, double fov, const CameraState& fallback);
    static CameraState looking(const Vec3& eye, const Vec3& target, double fov);
};
// {target, distance, yaw, pitch, fov (degrees), eye, and near when it is set}.
nlohmann::json toJson(const CameraState& s);
// The same fields (the eye is derived and ignored); missing ones keep `base`.
Result<CameraState> cameraStateFromJson(const nlohmann::json& j, const CameraState& base = {});

// How a move is spread over its time.
enum class Easing { Linear, EaseIn, EaseOut, EaseInOut, Smooth };
// How the camera goes from one keyframe to the next. Cut: it stays, then is at the next key at once
// when that key's time comes. Blend: about the targets - the target on a straight line, the
// direction the short way round, the distance geometrically (so a zoom looks uniform). Fly: the
// eye and the target each on a straight line.
enum class Transition { Cut, Blend, Fly };
const std::vector<std::string>& easingNames();      // linear, ease-in, ease-out, ease-in-out, smooth
const std::vector<std::string>& transitionNames();  // cut, blend, fly
std::string_view toString(Easing e);
std::string_view toString(Transition t);
std::optional<Easing> easingFromName(const std::string& name);
std::optional<Transition> transitionFromName(const std::string& name);
// 0 at 0 and 1 at 1, never decreasing. Smooth (the quintic smootherstep, as the Living Wave
// Engine's camera) also starts and ends with zero speed and acceleration.
double ease(Easing e, double s);
// The camera a fraction s (already eased) of the way from a to b.
CameraState interpolate(const CameraState& a, const CameraState& b, double s, Transition t);

struct CameraKeyframe {
    double time = 0.0;  // s from the start of the shot
    CameraState state;
    Transition transition = Transition::Blend;  // how the camera arrives here from the previous key
    Easing easing = Easing::Smooth;
};

// What a shot is planned against: the scene's structures and the field on show.
struct CameraSceneObject {
    std::string name, id, type;
    Aabb box;                                  // world bounds
    std::shared_ptr<const TriangleMesh> mesh;  // its surface, placed by `model`; null: the box is the solid
    Mat4 model = Mat4::Identity();
    bool solid = true;  // a structure the eye stays out of (regions and markers are not)
};
struct CameraFieldSample {
    Vec3 position = Vec3::Zero();
    double magnitude = 0.0;
};
struct CameraScene {
    Aabb bounds;     // everything visible
    Aabb selection;  // the selected objects
    std::vector<CameraSceneObject> objects;
    std::vector<CameraFieldSample> field;  // the field on show, by magnitude
    std::string fieldName;
    double aspect = 16.0 / 9.0;  // the viewport's width over its height

    double radius() const;  // half the bounds' diagonal; 1 m without bounds
    const CameraSceneObject* find(const std::string& nameOrId) const;
    // A subject by reference: "scene", "selection", "field" (the samples at or above half the
    // field's peak) or an object's name or id. Empty: there is no such subject here.
    std::optional<Aabb> boxOf(const std::string& reference) const;
    std::optional<Vec3> fieldPeak() const;
    Aabb fieldAbove(double level) const;  // the samples at or above `level` times the peak
};

// A saved camera (RES-DEMO-024). Relative: a direction and how much of the view a subject fills, so
// it frames that subject in any project (the standard views). Absolute: a camera as it was saved.
struct CameraBookmark {
    std::string id, name, description;
    std::string subject;               // relative: scene, selection, field or an object's name; empty: absolute
    double yaw = -60.0, pitch = 25.0;  // degrees (relative)
    double fill = 0.9;                 // relative: the fraction of the view's height the subject's bounding sphere fills
    std::optional<double> fov;         // degrees
    std::optional<CameraState> state;  // absolute
    std::string origin;                // where it comes from: bundled, user or sequence (not stored)
    Status validate() const;
};
Result<CameraBookmark> bookmarkFromJson(const nlohmann::json& j);
nlohmann::json toJson(const CameraBookmark& b);
// A bookmark library file: {format: resonant.camera-bookmarks, version: 1, bookmarks: [...]}.
Result<std::vector<CameraBookmark>> bookmarkLibraryFromJson(const nlohmann::json& doc);
nlohmann::json bookmarkLibraryToJson(const std::vector<CameraBookmark>& bookmarks);
// The views the bundled library has (demos/cameras/bookmarks.json): overview, front, side, top,
// isometric, close-up, field.
const std::vector<std::string>& standardBookmarks();
// The camera a bookmark gives in this scene, from the current one (whose field of view it keeps
// unless it has its own). A relative bookmark's subject can be replaced (`subject` not empty).
Result<CameraState> resolveBookmark(const CameraBookmark& b, const CameraScene& scene, const CameraState& current,
                                    const std::string& subject = {});
// The distance at which a sphere of `radius` fills `fill` of the view's height through `fov`.
// With fill 1/1.1 it is the viewport's own framing (Frame All).
double framingDistance(double radius, double fill, double fov);

// What keeps a shot safe (RES-DEMO-024). Correct: the camera is kept inside the zoom and field of
// view limits and pulled back out of solids, and a shot that still loses its subject or turns or
// zooms too fast is refused. Check: anything outside the limits refuses the shot. Off: nothing is
// checked (asked for explicitly).
enum class SafetyMode { Correct, Check, Off };
struct CameraSafety {
    SafetyMode mode = SafetyMode::Correct;
    std::optional<double> minDistance, maxDistance;  // m; default 0.5 % and 50 times the scene's radius
    double minFov = 5.0, maxFov = 120.0;             // degrees
    std::optional<double> clearance;                 // m kept between the eye and a solid; default 1 % of the scene's radius
    std::vector<std::string> avoid;                  // the solids the eye stays out of; empty: every solid
    nlohmann::json subject;                          // what stays in view: null, the shot's focus; a reference or [x, y, z]
    double margin = 0.05;                            // of the half-view kept between the subject's centre and the edge
    double minFill = 0.02;                           // the subject's apparent size below which it is lost
    double maxTurnRate = 90.0;                       // degrees per second of the view's direction
    double maxZoomRate = 2.0794415416798357;         // e-folds per second of the framing (8 times in a second)
};
Result<CameraSafety> safetyFromJson(const nlohmann::json& j, CameraSafety base = {});
nlohmann::json toJson(const CameraSafety& s);
std::string_view toString(SafetyMode m);

struct CameraPathModel;  // a path for the eye and what it looks at (CameraChoreography.cpp)

// One stretch of a shot: a blend between two cameras, or a path.
struct CameraSegment {
    double t0 = 0.0, t1 = 0.0;
    Easing easing = Easing::Smooth;
    Transition transition = Transition::Blend;
    CameraState from, to;                          // a blend
    std::shared_ptr<const CameraPathModel> path;   // or a path
};

// A planned camera movement: the camera at every time of the shot.
struct CameraShot {
    std::string op;          // what the step asked for (move, orbit, pan, zoom, dolly, focus, bookmark, keyframes, path, fly, track)
    double seconds = 0.0;    // 0: a cut
    CameraState initial;     // the camera when the shot was planned
    std::vector<CameraSegment> segments;
    CameraSafety safety;
    std::shared_ptr<const CameraScene> scene;  // what the safety holds the camera against
    std::optional<Vec3> subjectCentre;         // what must stay in view, when there is something
    double subjectRadius = 0.0;
    std::string subjectName;
    nlohmann::json plan = nlohmann::json::object();  // what was planned, as asked (for the manifest)

    // The camera t seconds into the shot (clamped to the shot), held by the safety.
    CameraState at(double t) const;
    CameraState end() const { return at(seconds); }
    CameraState raw(double t) const;  // before the safety
    nlohmann::json describe() const;  // the plan, the keys or path, the subject, the safety and the end
};

// What the safety found in a shot, sampled at least 60 times a second.
struct CameraSafetyReport {
    bool ok = true;
    int samples = 0;
    std::vector<std::string> corrections;  // what was held (once per kind, with its first time)
    std::vector<std::string> violations;   // what refuses the shot
    double turnRate = 0.0, zoomRate = 0.0; // the fastest turn (degrees/s) and zoom (e-folds/s) between samples
    double minClearance = -1.0;            // the closest the eye came to a solid's surface (m); -1: never near one
    nlohmann::json toJson() const;
};
CameraSafetyReport checkShot(const CameraShot& shot);
// The camera held inside the limits and out of the solids (Correct mode), as `at` plays it. `notes`
// collects what was held.
CameraState holdSafe(const CameraState& s, const CameraScene& scene, const CameraSafety& safety, std::vector<std::string>* notes = nullptr);

// A camera step that only sets a pose (preset, yaw, pitch, distance, zoom, target, grid, axes) is
// applied at once, as it always was (a cut). Any other camera parameter makes it a shot.
bool isCameraShot(const nlohmann::json& p);
// A shot's parameters checked without a scene (before a run): the names, types, ranges and the
// combinations that make sense.
Status validateCameraShot(const nlohmann::json& p);
// About how long a shot's parameters take, without planning it (a recording's estimate of its frames).
double plannedSeconds(const nlohmann::json& p);
struct CameraPlanContext {
    CameraState current;
    std::shared_ptr<const CameraScene> scene;
    std::vector<CameraBookmark> bookmarks;
};
const CameraBookmark* findBookmark(const std::vector<CameraBookmark>& bookmarks, const std::string& id);
Result<CameraShot> planCameraShot(const nlohmann::json& p, const CameraPlanContext& context);

}  // namespace resonant::demo
