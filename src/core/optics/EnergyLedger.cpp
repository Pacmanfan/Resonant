#include "optics/EnergyLedger.h"

namespace resonant::optics {

using nlohmann::json;

void EnergyLedger::add(const EnergyLedger& other)
{
    incident += other.incident;
    for (const auto& [k, v] : other.onTarget)
        onTarget[k] += v;
    for (const auto& [k, v] : other.absorbedInMedium)
        absorbedInMedium[k] += v;
    for (const auto& [k, v] : other.absorbedAtSurface)
        absorbedAtSurface[k] += v;
    escapedForward += other.escapedForward;
    escapedBackward += other.escapedBackward;
    truncated += other.truncated;
    lost += other.lost;
    for (const auto& [k, f] : other.interfaces) {
        InterfaceFlow& t = interfaces[k];
        t.incident += f.incident;
        t.reflected += f.reflected;
        t.transmitted += f.transmitted;
        t.absorbed += f.absorbed;
        t.events += f.events;
        t.totalInternalReflections += f.totalInternalReflections;
    }
}

double EnergyLedger::totalOnTarget() const
{
    double t = 0;
    for (const auto& [k, v] : onTarget)
        t += v;
    return t;
}

double EnergyLedger::totalAbsorbed() const
{
    double t = 0;
    for (const auto& [k, v] : absorbedInMedium)
        t += v;
    for (const auto& [k, v] : absorbedAtSurface)
        t += v;
    return t;
}

double EnergyLedger::accounted() const
{
    return totalOnTarget() + totalAbsorbed() + escapedForward + escapedBackward + truncated + lost;
}

json EnergyLedger::toJson() const
{
    json flows = json::object();
    for (const auto& [k, f] : interfaces)
        flows[k] = {{"incident", f.incident},
                    {"reflected", f.reflected},
                    {"transmitted", f.transmitted},
                    {"absorbed", f.absorbed},
                    {"events", f.events},
                    {"totalInternalReflections", f.totalInternalReflections}};
    return {{"incident", incident},
            {"onTarget", onTarget},
            {"absorbedInMedium", absorbedInMedium},
            {"absorbedAtSurface", absorbedAtSurface},
            {"escapedForward", escapedForward},
            {"escapedBackward", escapedBackward},
            {"truncated", truncated},
            {"lost", lost},
            {"accounted", accounted()},
            {"closure", closure()},
            {"relativeClosure", incident > 0 ? closure() / incident : 0.0},
            {"interfaceFlows", flows},
            {"statement",
             "every emitted watt to where it ends; escaped forward or backward is relative to the emitted direction; interface flows are "
             "sums over events"}};
}

}  // namespace resonant::optics
