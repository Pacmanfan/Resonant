// Shared fixtures of the programmable-structure tests (REQ-CHAT-20261128-138 and later): a
// reconfigurable waveguide - an inlet, a junction, a through branch with a gate and three side
// resonators under covers, and a side branch with a gate - with its three configurations
// (direct transmission, resonant attenuation, redirection). Each gate's plate slides across its
// square channel; the aperture's open area follows the plate (S - W q).
#pragma once

#include "coupling/ProgrammableWaves.h"
#include "programmable/Configurations.h"
#include "programmable/StructureDesign.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>
#include <string>
#include <vector>

namespace programmable_fixture {

using namespace resonant;
using namespace resonant::programmable;
using nlohmann::json;

inline constexpr double W = 0.04;      // the square channels' side, m
inline constexpr double S = W * W;     // their cross-section, m^2

inline programmable::Component channel(const std::string& id, const Vec3& from, const Vec3& to)
{
    programmable::Component c;
    c.id = id;
    c.kind = ComponentKind::Channel;
    const Vec3 d = to - from;
    c.shape = {ShapeKind::Box, Vec3(d.norm() / 2, W / 2, W / 2), 0, 0};
    c.frame.position = (from + to) / 2;
    c.frame.rotation = Vec3(0, 0, std::atan2(d.y(), d.x()));
    return c;
}

inline programmable::Component resonator(const std::string& id, const Vec3& mouth)
{
    programmable::Component r;
    r.id = id;
    r.kind = ComponentKind::Resonator;
    r.frame.position = mouth;
    r.parameters = {{"neckRadius", {0.006, "m"}}, {"neckLength", {0.01, "m"}}, {"cavityRadius", {0.02, "m"}}, {"cavityLength", {0.03, "m"}}};
    r.stowMechanism = "covers";
    return r;
}

// An inlet, a junction, a through branch with a gate and three side resonators under covers,
// and a side branch with a gate. Each gate's plate slides across its channel (0.04 m of travel
// closes it): the aperture's open area is S - W q, a linear law of the rectangular channel.
inline Structure waveguide()
{
    Structure s = makeStructure("router", "Reconfigurable waveguide");
    const json gateDrive{{"maxForce", 20.0}, {"maxSpeed", 0.1}, {"maxAcceleration", 1.0}, {"efficiency", 0.6}};
    EXPECT_TRUE(addMechanism(s, {"through-drive", "Through gate drive", MechanismKind::Actuator, "linear", gateDrive, ""}).ok());
    EXPECT_TRUE(addMechanism(s, {"side-drive", "Side gate drive", MechanismKind::Actuator, "linear", gateDrive, ""}).ok());
    EXPECT_TRUE(addMechanism(s, {"covers", "Resonator covers", MechanismKind::Actuator, "switch", {{"switchTime", 0.05}, {"switchEnergy", 0.1}}, ""}).ok());
    EXPECT_TRUE(addComponent(s, channel("inlet", Vec3(-0.3, 0, 0), Vec3(0, 0, 0))).ok());
    EXPECT_TRUE(addComponent(s, channel("through-a", Vec3(0, 0, 0), Vec3(0.05, 0, 0))).ok());
    for (int i = 0; i < 4; ++i)
        EXPECT_TRUE(addComponent(s, channel("through-" + std::to_string(i + 1), Vec3(0.05 + 0.1 * i, 0, 0), Vec3(0.15 + 0.1 * i, 0, 0))).ok());
    EXPECT_TRUE(addComponent(s, channel("side-a", Vec3(0, 0, 0), Vec3(0, 0.05, 0))).ok());
    EXPECT_TRUE(addComponent(s, channel("side-b", Vec3(0, 0.05, 0), Vec3(0, 0.45, 0))).ok());
    for (int i = 0; i < 3; ++i)
        EXPECT_TRUE(addComponent(s, resonator("resonator-" + std::to_string(i + 1), Vec3(0.15 + 0.1 * i, 0, 0))).ok());
    auto gate = [&](const std::string& id, const Vec3& at, const Vec3& across, double angle, const std::string& drive) {
        programmable::Component plate;
        plate.id = id + "-plate";
        plate.shape = {ShapeKind::Box, Vec3(0.001, W / 2, W / 2), 0, 0};
        plate.mass.mass = 0.05;
        EXPECT_TRUE(addComponent(s, plate).ok());
        Joint slide;
        slide.id = id + "-slide";
        slide.kind = JointKind::Prismatic;
        slide.parent = programmable::kGround;
        slide.child = plate.id;
        slide.anchor.position = at - across * W;  // withdrawn beside the channel at q = 0
        slide.anchor.rotation = Vec3(0, 0, angle);
        slide.axis = Vec3::UnitY();
        slide.lower = 0;
        slide.upper = W;
        slide.mechanism = drive;
        EXPECT_TRUE(addJoint(s, slide).ok());
        programmable::Component aperture;
        aperture.id = id;
        aperture.kind = ComponentKind::Aperture;
        aperture.frame.position = at;
        aperture.frame.rotation = Vec3(0, 0, angle);
        aperture.parameters = {{"openArea", {S, "m^2", slide.id, -W}}, {"thickness", {0.002, "m"}}};
        EXPECT_TRUE(addComponent(s, aperture).ok());
        for (const std::string& c : {std::string(id == "through-gate" ? "through-a" : "side-a"), std::string(id == "through-gate" ? "through-1" : "side-b")})
            EXPECT_TRUE(addAllowance(s, {plate.id, c, "the gate slides through the channel's wall"}).ok());
    };
    gate("through-gate", Vec3(0.05, 0, 0), Vec3::UnitY(), 0.0, "through-drive");
    gate("side-gate", Vec3(0, 0.05, 0), -Vec3::UnitX(), std::numbers::pi / 2, "side-drive");
    // Channels meeting at a junction share their ends.
    const std::vector<std::string> names{"inlet", "through-a", "through-1", "through-2", "through-3", "through-4", "side-a", "side-b"};
    for (std::size_t i = 0; i < names.size(); ++i)
        for (std::size_t k = i + 1; k < names.size(); ++k)
            EXPECT_TRUE(addAllowance(s, {names[i], names[k], "joined channels"}).ok());
    auto state = [&](double through, double side, bool resonators) {
        ConfigurationState st = s.current;
        st.joints["through-gate-slide"] = through;
        st.joints["side-gate-slide"] = side;
        st.stowed.clear();
        if (!resonators)
            for (int i = 0; i < 3; ++i)
                st.stowed.insert("resonator-" + std::to_string(i + 1));
        return st;
    };
    EXPECT_TRUE(defineConfiguration(s, {"direct", "A: direct transmission", "an unobstructed path", state(0, W, false), 0}).ok());
    EXPECT_TRUE(defineConfiguration(s, {"attenuate", "B: resonant attenuation", "resonators open", state(0, W, true), 0}).ok());
    EXPECT_TRUE(defineConfiguration(s, {"redirect", "C: redirected", "the side path", state(W, 0, false), 0}).ok());
    return s;
}

inline coupling::WaveSettings ports()
{
    coupling::WaveSettings w;
    w.ports = {{"source", "inlet", 0, "source", 1.0}, {"through", "through-4", 1, "anechoic", 0}, {"side", "side-b", 1, "anechoic", 0}};
    return w;
}


inline std::vector<double> band(double from, double to, int n)
{
    std::vector<double> f;
    for (int i = 0; i < n; ++i)
        f.push_back(from + (to - from) * i / (n - 1));
    return f;
}

}  // namespace programmable_fixture
