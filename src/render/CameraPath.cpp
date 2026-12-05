#include "CameraPath.h"

#include <algorithm>
#include <cmath>

namespace resonant::render {

namespace {
constexpr double kPi = 3.14159265358979323846;
}

CameraPose CameraPose::of(const Camera& camera)
{
    return {camera.target, camera.distance, camera.yaw, camera.pitch};
}

bool CameraPose::finite() const
{
    return target.allFinite() && std::isfinite(distance) && std::isfinite(yaw) && std::isfinite(pitch);
}

bool CameraPose::applyTo(Camera& camera) const
{
    if (!finite())
        return false;
    camera.target = target;
    camera.distance = distance;
    camera.yaw = yaw;
    camera.pitch = pitch;
    return true;
}

double smootherStep(double s)
{
    s = std::clamp(s, 0.0, 1.0);
    return s * s * s * (s * (6.0 * s - 15.0) + 10.0);
}

CameraPose blend(const CameraPose& a, const CameraPose& b, double s)
{
    s = std::clamp(s, 0.0, 1.0);
    CameraPose p;
    p.target = (1.0 - s) * a.target + s * b.target;
    p.distance = a.distance > 0.0 && b.distance > 0.0 ? a.distance * std::pow(b.distance / a.distance, s)
                                                      : (1.0 - s) * a.distance + s * b.distance;
    double turn = std::fmod(b.yaw - a.yaw, 2.0 * kPi);
    if (turn > kPi)
        turn -= 2.0 * kPi;
    else if (turn < -kPi)
        turn += 2.0 * kPi;
    p.yaw = a.yaw + s * turn;
    p.pitch = (1.0 - s) * a.pitch + s * b.pitch;
    return p;
}

void CameraPath::add(double at, const CameraPose& pose)
{
    const auto place = std::lower_bound(keys_.begin(), keys_.end(), at, [](const Key& key, double value) { return key.at < value; });
    if (place != keys_.end() && place->at == at)
        place->pose = pose;
    else
        keys_.insert(place, Key{at, pose});
}

CameraPose CameraPath::at(double parameter) const
{
    if (keys_.empty())
        return {};
    if (parameter <= keys_.front().at)
        return keys_.front().pose;
    if (parameter >= keys_.back().at)
        return keys_.back().pose;
    const auto next = std::upper_bound(keys_.begin(), keys_.end(), parameter, [](double value, const Key& key) { return value < key.at; });
    const Key& a = *(next - 1);
    const Key& b = *next;
    return blend(a.pose, b.pose, smootherStep((parameter - a.at) / (b.at - a.at)));
}

}  // namespace resonant::render
