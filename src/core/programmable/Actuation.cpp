#include "programmable/Actuation.h"

#include <cmath>

namespace resonant::programmable {

using nlohmann::json;

Result<ActuatorCharacteristic> actuatorCharacteristic(const Mechanism& m)
{
    using R = Result<ActuatorCharacteristic>;
    if (m.kind != MechanismKind::Actuator)
        return R::failure(m.id + ": a " + toString(m.kind) + " mechanism has no actuator model (its changes are idealized)");
    ActuatorCharacteristic a;
    a.mechanism = m.id;
    if (m.actuatorModel == "linear")
        a.kind = ActuatorKind::Linear;
    else if (m.actuatorModel == "rotary")
        a.kind = ActuatorKind::Rotary;
    else if (m.actuatorModel == "switch")
        a.kind = ActuatorKind::Switch;
    else
        return R::failure(m.id + ": the actuator model \"" + m.actuatorModel + "\" is not linear, rotary or switch");
    const json& p = m.parameters;
    auto read = [&](const char* key, double& into, bool required, double lower, double upper, bool lowerOpen) -> Status {
        if (!p.contains(key)) {
            if (required)
                return Status::failure(m.id + ": the " + m.actuatorModel + " actuator states no " + key);
            return Status::success();
        }
        if (!p.at(key).is_number())
            return Status::failure(m.id + ": " + key + " is not a number");
        into = p.at(key).get<double>();
        if (!std::isfinite(into) || into > upper || (lowerOpen ? into <= lower : into < lower))
            return Status::failure(m.id + ": " + key + " is out of range");
        return Status::success();
    };
    const double inf = std::numeric_limits<double>::infinity();
    const bool drive = a.kind != ActuatorKind::Switch;
    for (Status st : {read("maxForce", a.maxForce, drive, 0, inf, true), read("maxSpeed", a.maxSpeed, drive, 0, inf, true),
                      read("maxAcceleration", a.maxAcceleration, drive, 0, inf, true),
                      read("continuousForce", a.continuousForce, false, 0, inf, false),
                      read("efficiency", a.efficiency, drive, 0, 1, true), read("regeneration", a.regeneration, false, 0, 1, false),
                      read("holdingPower", a.holdingPower, false, 0, inf, false), read("standbyPower", a.standbyPower, false, 0, inf, false),
                      read("timeConstant", a.timeConstant, false, 0, inf, false), read("backlash", a.backlash, false, 0, inf, false),
                      read("switchTime", a.switchTime, !drive, 0, inf, false), read("switchEnergy", a.switchEnergy, !drive, 0, inf, false)})
        if (!st)
            return R::failure(st.message());
    return a;
}

control::ActuatorModel commandModel(const ActuatorCharacteristic& a, const Joint& joint, double initial)
{
    control::ActuatorModel m;
    m.name = a.mechanism;
    m.unit = a.motionUnit();
    m.minimum = joint.lower;
    m.maximum = joint.upper;
    m.rateLimit = a.maxSpeed;
    m.timeConstant = a.timeConstant;
    m.backlash = a.backlash;
    m.holdingPower = 0.0;  // the transition accounts for holding power itself, with the electrical input
    m.initial = initial;
    return m;
}

}  // namespace resonant::programmable
