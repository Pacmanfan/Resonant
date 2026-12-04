// Camera poses and paths between them: pure mathematics (no OpenGL, no
// clock), so a path gives the same camera for the same parameter every time.
//
// A path is a list of keys on a parameter axis (seconds of playback, or
// simulated time: the caller decides and says). Between two keys the pose is
// blended with an ease-in/ease-out curve, so the camera comes to rest at each
// key instead of moving at constant speed through it; a key can be repeated
// later to hold the view.
#pragma once

#include "Camera.h"

#include <vector>

namespace resonant::render {

struct CameraPose {
    Vec3 target = Vec3::Zero();
    double distance = 8.0;
    double yaw = 0.0;    // rad
    double pitch = 0.0;  // rad

    static CameraPose of(const Camera& camera);
    // Every number is finite. A pose with a NaN or an infinity is never applied: applyTo() leaves the
    // camera as it was and returns false (REQ-CHAT-20261204-001).
    bool finite() const;
    bool applyTo(Camera& camera) const;
};

// 0 at 0, 1 at 1, zero first and second derivative at both ends.
double smootherStep(double s);

// The pose a fraction s of the way from a to b (s is NOT eased here). The yaw
// turns the short way round; the distance is blended geometrically, so a zoom
// looks uniform.
CameraPose blend(const CameraPose& a, const CameraPose& b, double s);

class CameraPath {
public:
    struct Key {
        double at = 0.0;
        CameraPose pose;
    };

    // Keys may be added in any order; two keys at the same parameter keep the later one.
    void add(double at, const CameraPose& pose);
    bool empty() const { return keys_.empty(); }
    const std::vector<Key>& keys() const { return keys_; }
    double start() const { return keys_.empty() ? 0.0 : keys_.front().at; }
    double end() const { return keys_.empty() ? 0.0 : keys_.back().at; }
    // The pose at a parameter: the first key before the start, the last after the end.
    CameraPose at(double parameter) const;

private:
    std::vector<Key> keys_;
};

}  // namespace resonant::render
