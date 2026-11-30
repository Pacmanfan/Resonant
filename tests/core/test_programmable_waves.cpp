// Programmable structures, stage 5 (REQ-CHAT-20261128-137, RES-PGM-027..030): a waveguide
// whose gates and resonator covers route, attenuate or redirect sound; a telescoping resonator
// neck; a reconfigurable unit cell's dispersion against its finite structure.
#include "coupling/ProgrammableWaves.h"
#include "manipulators/Helmholtz.h"
#include "programmable/Configurations.h"
#include "programmable/StructureDesign.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::programmable;
using nlohmann::json;
namespace pg = resonant::programmable;

namespace {

constexpr double W = 0.04;      // the square channels' side, m
constexpr double S = W * W;     // their cross-section, m^2

pg::Component channel(const std::string& id, const Vec3& from, const Vec3& to)
{
    pg::Component c;
    c.id = id;
    c.kind = ComponentKind::Channel;
    const Vec3 d = to - from;
    c.shape = {ShapeKind::Box, Vec3(d.norm() / 2, W / 2, W / 2), 0, 0};
    c.frame.position = (from + to) / 2;
    c.frame.rotation = Vec3(0, 0, std::atan2(d.y(), d.x()));
    return c;
}

pg::Component resonator(const std::string& id, const Vec3& mouth)
{
    pg::Component r;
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
Structure waveguide()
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
        pg::Component plate;
        plate.id = id + "-plate";
        plate.shape = {ShapeKind::Box, Vec3(0.001, W / 2, W / 2), 0, 0};
        plate.mass.mass = 0.05;
        EXPECT_TRUE(addComponent(s, plate).ok());
        Joint slide;
        slide.id = id + "-slide";
        slide.kind = JointKind::Prismatic;
        slide.parent = kGround;
        slide.child = plate.id;
        slide.anchor.position = at - across * W;  // withdrawn beside the channel at q = 0
        slide.anchor.rotation = Vec3(0, 0, angle);
        slide.axis = Vec3::UnitY();
        slide.lower = 0;
        slide.upper = W;
        slide.mechanism = drive;
        EXPECT_TRUE(addJoint(s, slide).ok());
        pg::Component aperture;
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

coupling::WaveSettings ports()
{
    coupling::WaveSettings w;
    w.ports = {{"source", "inlet", 0, "source", 1.0}, {"through", "through-4", 1, "anechoic", 0}, {"side", "side-b", 1, "anechoic", 0}};
    return w;
}

std::vector<double> band(double from, double to, int n)
{
    std::vector<double> f;
    for (int i = 0; i < n; ++i)
        f.push_back(from + (to - from) * i / (n - 1));
    return f;
}

manipulators::HelmholtzSpec helmholtz(double neckLength)
{
    manipulators::HelmholtzSpec h;
    h.neckRadius = 0.006;
    h.neckLength = neckLength;
    h.cavityRadius = 0.02;
    h.cavityLength = 0.03;
    h.radiationLoss = false;
    return h;
}

}  // namespace

TEST(ProgrammableWaves, TheGatesRouteTheSoundAndTheCoversSwitchTheResonators)
{
    const Structure s = waveguide();
    auto cmp = coupling::compareWaveResponses(s, {"direct", "attenuate", "redirect"}, ports(), band(300, 1100, 81), 300, 1100);
    ASSERT_TRUE(cmp.ok()) << cmp.message();
    const coupling::WaveComparison& c = cmp.value();
    EXPECT_EQ(c.dominantPort[0], "through");
    EXPECT_EQ(c.dominantPort[2], "side");
    EXPECT_LT(c.bandTransmission[0].at("side"), 1e-12);    // the closed side gate passes nothing
    EXPECT_LT(c.bandTransmission[2].at("through"), 1e-12);
    // The resonators open: transmission falls around their resonance.
    const double f0 = manipulators::analyzeHelmholtz(helmholtz(0.01)).value().frequencyHz;
    auto at = [&](int config, double f) {
        const coupling::WaveResponse& r = c.responses[static_cast<std::size_t>(config)];
        std::size_t best = 0;
        for (std::size_t k = 0; k < r.frequenciesHz.size(); ++k)
            if (std::abs(r.frequenciesHz[k] - f) < std::abs(r.frequenciesHz[best] - f))
                best = k;
        return r.transmission.at("through")[best];
    };
    EXPECT_LT(at(1, f0), 0.1 * at(0, f0));
    // Energy: everything incident is reflected, transmitted or absorbed (walls, necks, orifices).
    for (const coupling::WaveResponse& r : c.responses)
        for (double x : r.residual)
            EXPECT_LT(std::abs(x), 1e-10);
    for (double a : c.responses[1].absorption)
        EXPECT_GE(a, 0.0);
    // The configurations differ by named physical changes: the gates' open areas through their joints.
    auto diff = compareConfigurations(s, "direct", "redirect");
    ASSERT_TRUE(diff.ok());
    bool openArea = false;
    for (const Difference& d : diff.value().differences)
        openArea = openArea || (d.category == "parameter" && d.item == "through-gate/openArea" && d.mechanisms == std::vector<std::string>{"through-drive"});
    EXPECT_TRUE(openArea);
    EXPECT_TRUE(diff.value().unexplained.empty());
}

TEST(ProgrammableWaves, ATelescopingNeckRetunesTheResonatorItsJointDrives)
{
    // One resonator on a straight channel; its neck lengthened by a sleeve on a prismatic joint.
    Structure s = makeStructure("tuner", "Telescoping resonator");
    ASSERT_TRUE(addMechanism(s, {"sleeve-drive", "Sleeve drive", MechanismKind::Actuator, "linear",
                                 {{"maxForce", 5.0}, {"maxSpeed", 0.01}, {"maxAcceleration", 0.1}, {"efficiency", 0.5}}, ""})
                    .ok());
    ASSERT_TRUE(addMechanism(s, {"covers", "Covers", MechanismKind::Manual, "", json::object(), ""}).ok());
    ASSERT_TRUE(addComponent(s, channel("in", Vec3(-0.2, 0, 0), Vec3(0, 0, 0))).ok());
    ASSERT_TRUE(addComponent(s, channel("out", Vec3(0, 0, 0), Vec3(0.2, 0, 0))).ok());
    pg::Component sleeve;
    sleeve.id = "sleeve";
    ASSERT_TRUE(addComponent(s, sleeve).ok());
    Joint slide;
    slide.id = "sleeve-slide";
    slide.kind = JointKind::Prismatic;
    slide.parent = kGround;
    slide.child = "sleeve";
    slide.axis = Vec3::UnitY();
    slide.upper = 0.02;
    slide.mechanism = "sleeve-drive";
    ASSERT_TRUE(addJoint(s, slide).ok());
    pg::Component r = resonator("r", Vec3::Zero());
    r.parameters["neckLength"] = {0.01, "m", "sleeve-slide", 1.0};  // the sleeve extends the neck one for one
    ASSERT_TRUE(addComponent(s, r).ok());
    ASSERT_TRUE(addAllowance(s, {"in", "out", "joined channels"}).ok());
    coupling::WaveSettings w;
    w.ports = {{"source", "in", 0, "source", 1.0}, {"exit", "out", 1, "anechoic", 0}};
    for (double q : {0.0, 0.01, 0.02}) {
        ConfigurationState st = s.current;
        st.joints["sleeve-slide"] = q;
        EXPECT_DOUBLE_EQ(parameterValue(*s.component("r"), "neckLength", st), 0.01 + q);
        const double f0 = manipulators::analyzeHelmholtz(helmholtz(0.01 + q)).value().frequencyHz;
        auto resp = coupling::waveResponse(s, st, w, band(0.8 * f0, 1.2 * f0, 401));
        ASSERT_TRUE(resp.ok()) << resp.message();
        const auto& t = resp.value().transmission.at("exit");
        const std::size_t minimum = static_cast<std::size_t>(std::min_element(t.begin(), t.end()) - t.begin());
        // The stop of a single shunt is at the lumped resonance (zero reactance).
        EXPECT_NEAR(resp.value().frequenciesHz[minimum], f0, 0.002 * f0) << "q = " << q;
    }
}

TEST(ProgrammableWaves, TheCellsDispersionPredictsTheFiniteStructuresStopBand)
{
    const Structure s = waveguide();
    const coupling::CellSpec cell{"resonator-1", "through-1", 0.1};
    const std::vector<double> f = band(100, 1500, 141);
    auto open = coupling::cellDispersion(s, s.configuration("attenuate")->state, cell, ports(), f, 2000);
    auto sealed = coupling::cellDispersion(s, s.configuration("direct")->state, cell, ports(), f, 2000);
    ASSERT_TRUE(open.ok() && sealed.ok()) << open.message();
    EXPECT_TRUE(open.value().resonatorActive);
    EXPECT_FALSE(sealed.value().resonatorActive);
    EXPECT_TRUE(sealed.value().gaps.empty());
    ASSERT_FALSE(open.value().gaps.empty());
    // The stop band of the resonators surrounds their resonance (with their viscous loss the
    // Bloch wave is attenuated a little below it too): a gap holds 1.02 f0.
    const double f0 = manipulators::analyzeHelmholtz(helmholtz(0.01)).value().frequencyHz;
    const auto holds = std::find_if(open.value().gaps.begin(), open.value().gaps.end(),
                                    [&](const manipulators::DuctGap& g) { return g.lowerHz <= 1.02 * f0 && g.upperHz >= 1.02 * f0; });
    ASSERT_NE(holds, open.value().gaps.end());
    const manipulators::DuctGap gap = *holds;
    EXPECT_LT(open.value().gaps.front().lowerHz, f0);
    EXPECT_NE(open.value().approximation.find("infinite periodic"), std::string::npos);
    // The finite structure (three resonators) transmits less inside the predicted gap than
    // below it - the finite structure checks the periodic prediction, it does not repeat it.
    auto finite = coupling::waveResponse(s, s.configuration("attenuate")->state, ports(), {0.5 * gap.lowerHz, 0.5 * (gap.lowerHz + gap.upperHz)});
    ASSERT_TRUE(finite.ok());
    EXPECT_LT(finite.value().transmission.at("through")[1], 0.2 * finite.value().transmission.at("through")[0]);
}

TEST(ProgrammableWaves, ThePlaneWaveModelStatesItsLimitsAndRefusesWhatItCannotMap)
{
    const Structure s = waveguide();
    auto above = coupling::waveResponse(s, s.configuration("direct")->state, ports(), {5000.0});
    ASSERT_TRUE(above.ok());
    EXPECT_NEAR(above.value().cutoffHz, 343.0 / (2 * W), 1e-9);  // the square channel's (1, 0) mode
    EXPECT_TRUE(std::any_of(above.value().notes.begin(), above.value().notes.end(),
                            [](const std::string& n) { return n.find("first cross mode") != std::string::npos; }));
    // A port on a channel that does not exist, or no source, is refused.
    coupling::WaveSettings none;
    none.ports = {{"exit", "through-4", 1, "anechoic", 0}};
    EXPECT_FALSE(coupling::waveResponse(s, s.configuration("direct")->state, none, {500.0}).ok());
    coupling::WaveSettings wrong = ports();
    wrong.ports.push_back({"x", "nowhere", 0, "anechoic", 0});
    EXPECT_FALSE(coupling::waveResponse(s, s.configuration("direct")->state, wrong, {500.0}).ok());
}
