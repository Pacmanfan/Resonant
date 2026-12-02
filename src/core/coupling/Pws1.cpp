#include "coupling/Pws1.h"

#include "accounting/Conservation.h"
#include "accounting/ControlVolume.h"
#include "coupling/ProgrammableEnergy.h"
#include "coupling/ProgrammableSceneSync.h"
#include "coupling/ProgrammableTransitions.h"
#include "coupling/ProgrammableWaves.h"
#include "foundation/Version.h"
#include "manipulators/Helmholtz.h"
#include "mechanics/Analyses.h"
#include "mechanics/ElasticMaterial.h"
#include "programmable/ConfigurationCheck.h"
#include "programmable/Configurations.h"
#include "programmable/Connectivity.h"
#include "programmable/Serialization.h"
#include "programmable/StructureDesign.h"
#include "programmable/TransitionPlanning.h"
#include "project/Project.h"

#include <cmath>
#include <numbers>

namespace resonant::coupling {

using namespace programmable;
using nlohmann::json;

namespace {

constexpr double kW = 0.04;               // m: the channels' inner side
constexpr double kS = kW * kW;            // m^2
constexpr double kWall = 0.002;           // m: the channels' wall
constexpr double kPlate = 0.002;          // m: the gate plates' thickness
constexpr double kAluminum = 2700.0;      // kg/m^3 (the example library's aluminum)
constexpr double kSteel = 7850.0;         // kg/m^3 (the example library's steel)

programmable::Component channel(const std::string& id, const Vec3& from, const Vec3& to)
{
    programmable::Component c;
    c.id = id;
    c.name = id;
    c.kind = ComponentKind::Channel;
    const Vec3 d = to - from;
    c.shape = {ShapeKind::Box, Vec3(d.norm() / 2, kW / 2, kW / 2), 0, 0};
    c.frame.position = (from + to) / 2;
    c.frame.rotation = Vec3(0, 0, std::atan2(d.y(), d.x()));
    c.material = {"library", "mat-aluminum", "", "the channel's walls"};
    c.mass.mass = kAluminum * 4 * kW * kWall * d.norm();  // four walls of the stated thickness
    return c;
}

programmable::Component resonator(const std::string& id, const Vec3& mouth)
{
    programmable::Component r;
    r.id = id;
    r.name = id;
    r.kind = ComponentKind::Resonator;
    r.frame.position = mouth;
    r.parameters = {{"neckRadius", {0.006, "m"}}, {"neckLength", {0.01, "m"}}, {"cavityRadius", {0.02, "m"}}, {"cavityLength", {0.03, "m"}}};
    r.stowMechanism = "covers";
    return r;
}

json waveSettingsJson(const WaveSettings& w)
{
    json p = json::array();
    for (const WavePort& x : w.ports)
        p.push_back({{"id", x.id}, {"channel", x.channel}, {"end", x.end}, {"kind", x.kind}, {"amplitude", x.amplitude}});
    return {{"ports", p}, {"wallLosses", w.wallLosses}};
}

}  // namespace

Structure pws1Structure()
{
    Structure s = makeStructure(kPws1Id, "PWS-1 Programmable Acoustic Wave Structure");
    s.description = "A square 40 mm aluminum waveguide on a frame on rubber mounts: an inlet, a junction, a through branch with a sliding "
                    "steel gate and three side Helmholtz resonators under solenoid covers, and a side branch with a sliding steel gate. "
                    "Illustrative dimensions and actuator characteristics (stated, not of a built device); air at 20 degC.";
    const json drive{{"maxForce", 20.0}, {"maxSpeed", 0.1}, {"maxAcceleration", 1.0}, {"efficiency", 0.6}, {"holdingPower", 0.5}, {"standbyPower", 0.2}};
    auto ok = [](const auto& r) {
        if (!r.ok())
            throw std::runtime_error(r.message());
    };
    try {
        ok(addMechanism(s, {"through-drive", "Through-gate drive", MechanismKind::Actuator, "linear", drive, "a linear actuator (stated characteristic)"}));
        ok(addMechanism(s, {"side-drive", "Side-gate drive", MechanismKind::Actuator, "linear", drive, "a linear actuator (stated characteristic)"}));
        ok(addMechanism(s, {"covers", "Resonator covers", MechanismKind::Actuator, "switch",
                            {{"switchTime", 0.05}, {"switchEnergy", 0.1}, {"holdingPower", 0.0}, {"standbyPower", 0.1}},
                            "bistable solenoid covers over the resonators' necks"}));
        programmable::Component frame;
        frame.id = "frame";
        frame.name = "Frame";
        frame.mass.mass = 2.0;
        ok(addComponent(s, frame));
        Connection mount;
        mount.id = "mount";
        mount.a = "frame";
        mount.b = kGround;
        mount.states = {{"rubber", Engagement::Compliant, 2.0e4, 5.0, 0, "the frame stands on rubber mounts"}};
        ok(addConnection(s, mount));
        const std::vector<std::pair<std::string, std::pair<Vec3, Vec3>>> channels{
            {"inlet", {Vec3(-0.3, 0, 0), Vec3(0, 0, 0)}},        {"through-a", {Vec3(0, 0, 0), Vec3(0.05, 0, 0)}},
            {"through-1", {Vec3(0.05, 0, 0), Vec3(0.15, 0, 0)}}, {"through-2", {Vec3(0.15, 0, 0), Vec3(0.25, 0, 0)}},
            {"through-3", {Vec3(0.25, 0, 0), Vec3(0.35, 0, 0)}}, {"through-4", {Vec3(0.35, 0, 0), Vec3(0.45, 0, 0)}},
            {"side-a", {Vec3(0, 0, 0), Vec3(0, 0.05, 0)}},       {"side-b", {Vec3(0, 0.05, 0), Vec3(0, 0.45, 0)}}};
        for (const auto& [id, ends] : channels) {
            programmable::Component c = channel(id, ends.first, ends.second);
            ok(addComponent(s, c));
            Connection fixed;
            fixed.id = "mounted-" + id;
            fixed.a = id;
            fixed.b = "frame";
            fixed.pointB = c.frame.position;
            fixed.states = {{"bolted", Engagement::Rigid, 0, 0, 0, "bolted to the frame"}};
            ok(addConnection(s, fixed));
        }
        for (int i = 0; i < 3; ++i)
            ok(addComponent(s, resonator("resonator-" + std::to_string(i + 1), Vec3(0.15 + 0.1 * i, 0, 0))));
        auto gate = [&](const std::string& id, const Vec3& at, const Vec3& across, double angle, const std::string& driveId,
                        const std::string& upstream, const std::string& downstream) {
            programmable::Component plate;
            plate.id = id + "-plate";
            plate.name = id + " plate";
            plate.shape = {ShapeKind::Box, Vec3(kPlate / 2, kW / 2, kW / 2), 0, 0};
            plate.mass.mass = kSteel * kPlate * kW * kW;
            plate.material = {"library", "mat-steel", "", "the gate plate"};
            ok(addComponent(s, plate));
            Joint slide;
            slide.id = id + "-slide";
            slide.kind = JointKind::Prismatic;
            slide.parent = "frame";
            slide.child = plate.id;
            slide.anchor.position = at - across * kW;  // withdrawn beside the channel at q = 0
            slide.anchor.rotation = Vec3(0, 0, angle);
            slide.axis = Vec3::UnitY();
            slide.lower = 0;
            slide.upper = kW;
            slide.friction = 0.2;
            slide.mechanism = driveId;
            ok(addJoint(s, slide));
            programmable::Component aperture;
            aperture.id = id;
            aperture.name = id;
            aperture.kind = ComponentKind::Aperture;
            aperture.frame.position = at;
            aperture.frame.rotation = Vec3(0, 0, angle);
            // The plate covers the square channel as it slides in: the open area is S - W q.
            aperture.parameters = {{"openArea", {kS, "m^2", slide.id, -kW}}, {"thickness", {kPlate, "m"}}};
            ok(addComponent(s, aperture));
            for (const std::string& c : {upstream, downstream})
                ok(addAllowance(s, {plate.id, c, "the gate slides through the channel's wall"}));
        };
        gate("through-gate", Vec3(0.05, 0, 0), Vec3::UnitY(), 0.0, "through-drive", "through-a", "through-1");
        gate("side-gate", Vec3(0, 0.05, 0), -Vec3::UnitX(), std::numbers::pi / 2, "side-drive", "side-a", "side-b");
        for (std::size_t i = 0; i < channels.size(); ++i)
            for (std::size_t k = i + 1; k < channels.size(); ++k)
                ok(addAllowance(s, {channels[i].first, channels[k].first, "joined channels"}));
        auto state = [&](double through, double side, bool open) {
            ConfigurationState st = s.current;
            st.joints["through-gate-slide"] = through;
            st.joints["side-gate-slide"] = side;
            st.stowed.clear();
            if (!open)
                for (int i = 0; i < 3; ++i)
                    st.stowed.insert("resonator-" + std::to_string(i + 1));
            return st;
        };
        ok(defineConfiguration(s, {"direct", "A: direct transmission", "a relatively unobstructed path to the through exit", state(0, kW, false), 0}));
        ok(defineConfiguration(s, {"attenuate", "B: resonant attenuation", "the resonators' interaction reduces transmission around their resonance",
                                   state(0, kW, true), 0}));
        ok(defineConfiguration(s, {"redirect", "C: redirected propagation", "the propagation path changed to the side exit", state(kW, 0, false), 0}));
        ok(restoreConfiguration(s, "direct", "reference"));
    } catch (const std::exception& e) {
        s.description += " [construction failed: " + std::string(e.what()) + "]";
    }
    return s;
}

std::unique_ptr<Project> pws1Project()
{
    auto project = Project::createNew("PWS-1 Programmable Acoustic Wave Structure");
    Structure s = pws1Structure();
    if (syncScene(*project, s, s.current).ok())
        (void)storeStructure(*project, s);
    return project;
}

Result<json> pws1Study(const Structure& s, const MaterialLibrary& materials, const Pws1Settings& settings)
{
    using R = Result<json>;
    for (const char* id : {"direct", "attenuate", "redirect"})
        if (!s.configuration(id))
            return R::failure(std::string("PWS-1 needs its configuration ") + id);
    WaveSettings wave;
    wave.ports = {{"source", "inlet", 0, "source", settings.sourceAmplitude}, {"through", "through-4", 1, "anechoic", 0}, {"side", "side-b", 1, "anechoic", 0}};
    std::vector<double> frequencies;
    for (int i = 0; i < settings.frequencies; ++i)
        frequencies.push_back(settings.bandLowHz + (settings.bandHighHz - settings.bandLowHz) * i / (settings.frequencies - 1));
    // The resonators' lumped resonance (the same model the network uses).
    manipulators::HelmholtzSpec h;
    const programmable::Component* r1 = s.component("resonator-1");
    h.neckRadius = parameterValue(*r1, "neckRadius", s.current);
    h.neckLength = parameterValue(*r1, "neckLength", s.current);
    h.cavityRadius = parameterValue(*r1, "cavityRadius", s.current);
    h.cavityLength = parameterValue(*r1, "cavityLength", s.current);
    h.radiationLoss = false;
    auto helmholtz = manipulators::analyzeHelmholtz(h);
    if (!helmholtz)
        return R::failure(helmholtz.message());
    const double f0 = helmholtz.value().frequencyHz;
    const Material* steelRecord = materials.find(Id("mat-steel"));
    if (!steelRecord)
        return R::failure("the library has no mat-steel for the gate plates");
    auto steel = mechanics::elasticMaterialOf(*steelRecord);
    if (!steel)
        return R::failure(steel.message());

    json out;
    out["id"] = "pws-1-study";
    out["structure"] = s.id;
    out["resonance"] = {{"model", manipulators::kHelmholtzModelId}, {"frequencyHz", f0}, {"quality", helmholtz.value().quality},
                        {"note", "the lumped resonance of each side resonator, without free-field radiation (the duct is its outside)"}};
    json configurations = json::array();
    std::map<std::string, std::map<std::string, double>> bandOf;
    for (const char* id : {"direct", "attenuate", "redirect"}) {
        const Configuration& c = *s.configuration(id);
        json cfg{{"id", id}, {"name", c.name}, {"intent", c.intent}};
        auto poses = worldPoses(s, c.state);
        if (!poses)
            return R::failure(poses.message());
        json geometry = json::object();
        for (const char* comp : {"through-gate-plate", "side-gate-plate"}) {
            const Vec3 p = poses.value().at(comp).topRightCorner<3, 1>();
            geometry[comp] = {p.x(), p.y(), p.z()};
        }
        cfg["geometry"] = {{"gatePlates", geometry}, {"geometryRevision", geometryRevision(s, c.state)},
                           {"jointCoordinates", c.state.joints}, {"sealedResonators", c.state.stowed}};
        auto graph = connectivity(s, c.state);
        if (graph)
            cfg["connectivity"] = toJson(analyzeTopology(graph.value()));
        cfg["materials"] = {{"channels", "mat-aluminum"}, {"gatePlates", "mat-steel"}, {"materialRevision", materialRevision(s, c.state)}};
        auto model = waveModel(s, c.state, wave);
        if (!model)
            return R::failure(std::string(id) + ": " + model.message());
        cfg["boundaryConditions"] = {{"ports", waveSettingsJson(wave)["ports"]}, {"notes", model.value().notes}, {"mount", "the frame on rubber mounts, 20 kN/m, 5 N s/m"}};
        auto response = waveResponse(s, c.state, wave, frequencies);
        if (!response)
            return R::failure(std::string(id) + ": " + response.message());
        const WaveResponse& w = response.value();
        json band = json::object();
        for (const auto& [port, list] : w.transmission) {
            double sum = 0.0;
            for (double x : list)
                sum += x;
            band[port] = sum / static_cast<double>(list.size());
            bandOf[id][port] = sum / static_cast<double>(list.size());
        }
        double reflected = 0.0, absorbed = 0.0, residual = 0.0;
        for (std::size_t k = 0; k < w.frequenciesHz.size(); ++k) {
            reflected += w.reflection[k] / static_cast<double>(w.frequenciesHz.size());
            absorbed += w.absorption[k] / static_cast<double>(w.frequenciesHz.size());
            residual = std::max(residual, std::abs(w.residual[k]));
        }
        auto atF0 = waveResponse(s, c.state, wave, {f0});
        json resonance = json::object();
        if (atF0)
            for (const auto& [port, list] : atF0.value().transmission)
                resonance[port] = list.front();
        cfg["wave"] = {{"fidelity", w.fidelity},          {"bandHz", {settings.bandLowHz, settings.bandHighHz}},
                       {"bandTransmission", band},         {"bandReflection", reflected},
                       {"bandAbsorption", absorbed},       {"transmissionAtResonance", resonance},
                       {"largestResidual", residual},      {"cutoffHz", w.cutoffHz},
                       {"curves", {{"frequenciesHz", w.frequenciesHz}, {"transmission", w.transmission}, {"reflection", w.reflection}}}};
        if (std::string(id) == "attenuate") {
            auto cell = cellDispersion(s, c.state, {"resonator-1", "through-1", 0.1}, wave, {f0}, 2.0 * settings.bandHighHz);
            if (cell) {
                json gaps = json::array();
                for (const auto& g : cell.value().gaps)
                    gaps.push_back({g.lowerHz, g.upperHz});
                cfg["cellStopBands"] = {{"gaps", gaps}, {"approximation", cell.value().approximation}};
            }
        }
        // The energy of an operating interval at the resonance.
        auto ledger = waveOperatingLedger(s, id, wave, f0, settings.operatingSeconds);
        if (ledger) {
            json flows = json::object();
            for (const accounting::Exchange& x : ledger.value().exchanges)
                flows[x.id] = x.amount;
            const accounting::Report report = accounting::evaluate(ledger.value(), accounting::wholeSystem(ledger.value()), accounting::Tolerances{});
            cfg["energy"] = {{"frequencyHz", f0}, {"seconds", settings.operatingSeconds}, {"flows", flows},
                             {"firstLaw", report.checks.empty() ? std::string() : std::string(accounting::toString(report.checks.front().status))}};
        }
        // The closed gate's plate under the pressure across it: a strip of the plate's width, simply
        // supported in its guide over the channel's width, uniformly loaded (frame model).
        json plates = json::array();
        for (const auto& [gateId, plateId] : std::vector<std::pair<std::string, std::string>>{{"through-gate", "through-gate-plate"}, {"side-gate", "side-gate-plate"}}) {
            if (model.value().apertureArea.at(gateId) > 0)
                continue;
            const acoustics::Aperture* ap = nullptr;
            for (const acoustics::Aperture& a : model.value().network.apertures)
                if (a.id == gateId)
                    ap = &a;
            if (!ap)
                continue;
            double dp = 0.0, at = 0.0;
            for (double f : frequencies) {
                auto pt = acoustics::solveNetwork(model.value().network, f);
                if (!pt)
                    continue;
                const double d = std::abs(pt.value().pressure[static_cast<std::size_t>(ap->a)] - pt.value().pressure[static_cast<std::size_t>(ap->b)]);
                if (d > dp) {
                    dp = d;
                    at = f;
                }
            }
            mechanics::StructuralModel strip;
            strip.kind = mechanics::ElementKind::Frame;
            strip.materials.push_back(steel.value());
            mechanics::Section sec;
            sec.area = kW * kPlate;
            sec.iy = kW * kPlate * kPlate * kPlate / 12;  // bending through the thickness
            sec.iz = kPlate * kW * kW * kW / 12;
            const double a = std::max(kW, kPlate), b = std::min(kW, kPlate);
            sec.torsion = a * b * b * b * (1.0 / 3 - 0.21 * (b / a) * (1 - std::pow(b / a, 4) / 12));
            sec.polar = sec.iy + sec.iz;
            sec.cy = kW / 2;
            sec.cz = kPlate / 2;
            strip.sections.push_back(sec);
            const int n = 10;
            for (int i = 0; i <= n; ++i)
                strip.nodes.push_back(Vec3(kW * i / n, 0, 0));
            for (int i = 0; i < n; ++i) {
                mechanics::Element e;
                e.nodes[0] = i;
                e.nodes[1] = i + 1;
                e.up = Vec3::UnitY();
                strip.elements.push_back(e);
            }
            strip.fixed.assign(strip.nodes.size(), 0);
            for (auto& f : strip.fixed)
                f |= (1u << 1) | (1u << 3) | (1u << 5);  // bending in the x-z plane only
            strip.fixed[0] |= 0x7;                           // pinned
            strip.fixed[static_cast<std::size_t>(n)] |= 0x6; // a roller along the guide
            const mechanics::SystemMatrices sys = mechanics::assemble(strip);
            Eigen::VectorXd pattern = Eigen::VectorXd::Zero(static_cast<Eigen::Index>(strip.dofCount()));
            for (int i = 0; i <= n; ++i)
                pattern(static_cast<Eigen::Index>(strip.dof(static_cast<std::size_t>(i), 2))) = (i == 0 || i == n ? 0.5 : 1.0) / n;
            mechanics::ForceInput load;
            load.pattern = pattern;
            load.amplitude = dp * kW * kW;  // the peak pressure difference over the plate's face
            auto st = mechanics::solveStatic(strip, sys, {load});
            auto modes = mechanics::solveModal(strip, sys, 1);
            if (!st)
                continue;
            double stress = 0.0;
            for (const mechanics::Element& e : strip.elements)
                stress = std::max(stress, mechanics::elementStress(strip, e, st.value().displacement).maxNormal);
            const double f1 = modes && !modes.value().modes.empty() ? modes.value().modes.front().frequencyHz : 0.0;
            plates.push_back({{"gate", gateId},
                              {"peakPressureDifference", dp},
                              {"atHz", at},
                              {"deflection", st.value().maxTranslation},
                              {"stress", stress},
                              {"firstBendingHz", f1},
                              {"model", "finite-element frame strip (Euler-Bernoulli), simply supported over the channel's width, uniform load"},
                              {"note", f1 > settings.bandHighHz ? "its first bending frequency lies above the band" : "its first bending frequency lies in or below the band"}});
        }
        cfg["structure"] = {{"closedGatePlates", plates}};
        const HoldingCost hold = holdingCost(s, c.state);
        cfg["holdingPower"] = hold.total();
        cfg["limitations"] = {"plane waves below the channels' first cross mode", "lumped resonators", "illustrative dimensions and actuator data",
                              "a simulation: nothing has been measured"};
        configurations.push_back(std::move(cfg));
    }
    out["configurations"] = configurations;
    // The transitions A -> B -> C -> A.
    json transitions = json::array();
    for (const auto& [from, to] : std::vector<std::pair<std::string, std::string>>{{"direct", "attenuate"}, {"attenuate", "redirect"}, {"redirect", "direct"}}) {
        auto plan = planTransition(s, from, to);
        if (!plan)
            return R::failure(plan.message());
        auto t = simulateTransition(s, plan.value());
        if (!t)
            return R::failure(t.message());
        const TransitionResult& r = t.value();
        const double delay = std::isfinite(r.completionTime) ? std::max(0.0, r.completionTime - plan.value().motionEnd) : 0.0;
        json change = json::object();
        for (const auto& [port, v] : bandOf[to])
            change[port] = {{"before", bandOf[from][port]}, {"after", v}};
        transitions.push_back({{"from", from},
                               {"to", to},
                               {"feasible", r.feasible},
                               {"reasons", r.reasons},
                               {"fidelity", r.fidelity},
                               {"duration", plan.value().duration + delay},
                               {"actuatorWork", r.energy.actuatorWork},
                               {"electricalInput", r.energy.electricalInput},
                               {"switchingEnergy", r.energy.switchingEnergy},
                               {"energy", r.energy.electricalInput + r.energy.switchingEnergy},
                               {"residual", r.energy.residual},
                               {"mount", {{"computed", r.mount.computed}, {"peakDisplacement", r.mount.peakDisplacement},
                                          {"residualEnergy", r.mount.residualEnergy}, {"note", r.mount.note}}},
                               {"waveChange", change},
                               {"limitations", r.limitations}});
    }
    out["transitions"] = transitions;
    // Can the structure reach every configuration under its modelled constraints?
    bool reachable = true;
    for (const json& t : transitions)
        reachable = reachable && t["feasible"].get<bool>();
    out["reachable"] = reachable;
    json revisions = json::object();
    for (const Configuration& c : s.configurations)
        revisions[c.id] = {{"geometry", geometryRevision(s, c.state)}, {"material", materialRevision(s, c.state)}, {"topology", topologyRevision(s, c.state)}};
    out["manifest"] = {{"application", kApplicationName},
                       {"version", kApplicationVersion},
                       {"schemaVersion", kSchemaVersion},
                       {"designKey", designKey(s)},
                       {"designRevision", s.revision},
                       {"revisions", revisions},
                       {"settings",
                        {{"sourceAmplitude", settings.sourceAmplitude},
                         {"bandHz", {settings.bandLowHz, settings.bandHighHz}},
                         {"frequencies", settings.frequencies},
                         {"operatingSeconds", settings.operatingSeconds}}},
                       {"wave", waveSettingsJson(wave)},
                       {"models",
                        {"acoustics.duct-network (plane-wave network)", "manipulators.helmholtz (lumped)", "programmable.transition (rigid bodies)",
                         "mechanics.frame (Euler-Bernoulli)", "accounting (first law)"}},
                       {"provenance", "computed; illustrative design; no measurement"}};
    return out;
}

}  // namespace resonant::coupling
