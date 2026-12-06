// The energy harvester in the visualization engine (Prompt 33 stage 6, REQ-CHAT-20261128-119; RES-REH-035, -036): every
// domain's datasets from one steady solution, valid on the data model, the linked views reading the same state.

#include "coupling/HarvesterVisualization.h"
#include "visualization/ColorMap.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <set>

using namespace resonant;
using namespace resonant::coupling;

TEST(HarvesterScene, EveryDomainIsTheDevicesOwnSolutionOnOneFrequency)
{
    const HarvesterDevice d = HarvesterDevice::reference();
    HarvesterSceneOptions o;
    o.startHz = 180.0;
    o.endHz = 260.0;
    o.points = 81;
    o.gridSamples = 21;
    o.transientDuration = 0.1;
    o.transientSamples = 200;
    auto scene = harvesterScene(d, o);
    ASSERT_TRUE(scene.ok()) << scene.message();
    const BellScene& s = scene.value();
    const std::vector<std::string> domains = s.domains();
    for (const char* dom : {"acoustic", "mechanical", "piezoelectric", "electrical", "energy"})
        EXPECT_NE(std::find(domains.begin(), domains.end(), dom), domains.end()) << dom;
    for (const auto& item : s.items)
        EXPECT_TRUE(item.dataset.validate().ok()) << item.id << ": " << item.dataset.validate().message();
    // One state: the scene's frequency is the response's power resonance, and the beam's tip is the solution's tip.
    auto fr = harvesterFrequencyResponse(d, 180.0, 260.0, 81);
    ASSERT_TRUE(fr.ok());
    EXPECT_NEAR(s.frequency, fr.value().powerResonance, 1e-9);
    auto r = solveHarvesterHarmonic(d, s.frequency);
    ASSERT_TRUE(r.ok());
    const BellSceneItem* deflection = s.find("mechanical.deflection");
    ASSERT_NE(deflection, nullptr);
    const auto& values = deflection->dataset.frames.front().components.front();
    EXPECT_NEAR(std::abs(values.value(values.size() - 1)), std::abs(r.value().resonators.front().tipDisplacement),
                1e-9 * std::abs(r.value().resonators.front().tipDisplacement));
    // The energy-flow data: each stage's input as the chain has it.
    const BellSceneItem* inputs = s.find("energy.stage_input");
    ASSERT_NE(inputs, nullptr);
    EXPECT_NEAR(inputs->dataset.frames.front().components.front().real(0), r.value().apertureWork, 1e-15);
    EXPECT_NE(s.find("acoustic.pressure"), nullptr);
    EXPECT_NE(s.find("acoustic.collector"), nullptr);
    EXPECT_NE(s.find("electrical.load_power_time"), nullptr);
}

namespace {

constexpr double kPi = 3.14159265358979323846;
const Complex kJ(0.0, 1.0);

HarvesterSceneOptions small()
{
    HarvesterSceneOptions o;
    o.startHz = 180.0;
    o.endHz = 260.0;
    o.points = 41;
    o.gridSamples = 21;
    o.loadPoints = 11;
    return o;
}

Complex at(const BellSceneItem& item, size_t i, size_t component = 0)
{
    return item.dataset.frames.front().components[component].value(i);
}

double integral(const BellSceneItem& item, const std::vector<double>& s)
{
    double sum = 0.0;
    for (size_t i = 1; i < s.size(); ++i)
        sum += 0.5 * (at(item, i).real() + at(item, i - 1).real()) * (s[i] - s[i - 1]);
    return sum;
}

std::vector<double> axisValues(const BellSceneItem& item)
{
    std::vector<double> v;
    for (size_t i = 0; i < item.dataset.geometry->axis.count; ++i)
        v.push_back(item.dataset.geometry->axis.at(i));
    return v;
}

}  // namespace

TEST(HarvesterScene, TheLinkedViewsReadOneStateAcrossTheDomains)
{
    // Quantities of different domains computed separately agree on the one steady state: the air's velocity with the
    // standing wave by hand, the electrode's charge with the load current, the strain energy with the beam's elastic
    // energy, the destinations of the sound's work with the work.
    const HarvesterDevice d = HarvesterDevice::reference();
    auto scene = harvesterScene(d, small());
    ASSERT_TRUE(scene.ok()) << scene.message();
    const BellScene& s = scene.value();
    auto solved = solveHarvesterHarmonic(d, s.frequency);
    ASSERT_TRUE(solved.ok());
    const auto& r = solved.value();
    const double f = s.frequency, w = 2.0 * kPi * f, rho = d.system.medium.density, c = d.system.medium.soundSpeed, k = w / c;
    const double A = d.system.source.amplitude;
    const Vec3 normal = d.system.resonator.normal.normalized(), axis = d.system.resonator.axis.normalized();
    const Vec3 centre = d.system.resonator.faceCentre();
    const Complex Q = -r.apertureVolumeVelocity;
    auto simple = [&](double dist) { return kJ * w * rho * Q * std::exp(-kJ * k * dist) / (2.0 * kPi * dist); };
    // The standing wave in front of the wall: normal incidence, 2 A cos(k d), and the aperture's simple source.
    const BellSceneItem* line = s.find("acoustic.standing_wave");
    ASSERT_NE(line, nullptr);
    const auto dist = axisValues(*line);
    for (size_t i = 0; i < dist.size(); i += 10)
        EXPECT_NEAR(std::abs(at(*line, i) - simple(dist[i])), std::abs(2.0 * A * std::cos(k * dist[i])), 1e-4 * 2.0 * A) << dist[i];
    // The velocity at the plane's edge, half way out: -grad p / (j omega rho) of the standing wave, the simple source's removed.
    const BellSceneItem* velocity = s.find("acoustic.velocity");
    ASSERT_NE(velocity, nullptr);
    const auto& grid = velocity->dataset.geometry->grid;
    const int n = grid.nu, iv = n / 2;
    const size_t idx = size_t(n) * size_t(iv);  // iu = 0
    const Vec3 x = grid.origin + double(iv) / (n - 1) * grid.axisV;
    const double dn = (x - centre).dot(normal), dr = (x - centre).norm();
    const Complex vs = -(simple(dr) * (-kJ * k - 1.0 / dr)) * ((x - centre).dot(normal) / dr) / (kJ * w * rho);
    const Complex vn = at(*velocity, idx, 0) * normal.x() + at(*velocity, idx, 1) * normal.y() + at(*velocity, idx, 2) * normal.z();
    EXPECT_NEAR(std::abs(vn - vs), 2.0 * A * std::abs(std::sin(k * dn)) / (rho * c), 2e-3 * 2.0 * A / (rho * c));
    const Complex vu = at(*velocity, idx, 0) * axis.x() + at(*velocity, idx, 1) * axis.y() + at(*velocity, idx, 2) * axis.z();
    const Complex vsu = -(simple(dr) * (-kJ * k - 1.0 / dr)) * ((x - centre).dot(axis) / dr) / (kJ * w * rho);
    EXPECT_NEAR(std::abs(vu - vsu), 0.0, 2e-3 * 2.0 * A / (rho * c));  // a normally incident wave has no lateral velocity
    // The electrode's free charge: j omega times its integral over the electrode is the current into the load.
    const BellSceneItem* D3 = s.find("piezoelectric.electric_displacement");
    ASSERT_NE(D3, nullptr);
    const auto along = axisValues(*D3);
    Complex charge = 0.0;
    for (size_t i = 1; i < along.size(); ++i)
        charge += 0.5 * (at(*D3, i) + at(*D3, i - 1)) * (along[i] - along[i - 1]) * d.system.resonator.width;
    EXPECT_NEAR(std::abs(kJ * w * charge), std::abs(r.resonators.front().current), 0.02 * std::abs(r.resonators.front().current));
    // The strain energy along the beam against the solution's elastic energy.
    const BellSceneItem* energy = s.find("mechanical.strain_energy");
    ASSERT_NE(energy, nullptr);
    EXPECT_NEAR(integral(*energy, axisValues(*energy)), r.resonators.front().elastic, 0.02 * r.resonators.front().elastic);
    // Where the work goes adds up to the work.
    const BellSceneItem* where = s.find("energy.destinations");
    ASSERT_NE(where, nullptr);
    double total = 0.0;
    for (size_t i = 0; i < where->dataset.tupleCount(); ++i)
        total += at(*where, i).real();
    EXPECT_NEAR(total, r.apertureWork, 1e-9 * r.apertureWork);
    // The cutaway names its parts; the beam's deformed geometry is the deflection.
    const BellSceneItem* cut = s.find("device.cutaway");
    ASSERT_NE(cut, nullptr);
    EXPECT_TRUE(std::find(cut->dataset.categories.begin(), cut->dataset.categories.end(), "Helmholtz cavity (air)") != cut->dataset.categories.end());
    const auto electrode = std::find(cut->dataset.categories.begin(), cut->dataset.categories.end(), "electrode");
    ASSERT_TRUE(electrode != cut->dataset.categories.end());
    // Every cell is a surface (a colour map draws only triangles and quadrilaterals), the electrode's too.
    const auto& cells = cut->dataset.geometry->mesh;
    size_t electrodeCells = 0;
    for (size_t c = 0; c < cells.types.size(); ++c) {
        EXPECT_EQ(cells.types[c], visualization::CellType::Quad) << "cell " << c;
        if (at(*cut, c).real() == double(electrode - cut->dataset.categories.begin()))
            ++electrodeCells;
    }
    EXPECT_EQ(electrodeCells, 1u);
    // The wall lies beside each part at its radius, its inner edge along the normal: it does not cut into the cavity
    // (it was one slanted cell from the neck's radius at the face to the cavity's at the bottom).
    const auto wall = std::find(cut->dataset.categories.begin(), cut->dataset.categories.end(), "rigid wall");
    ASSERT_TRUE(wall != cut->dataset.categories.end());
    size_t wallCells = 0;
    for (size_t c = 0; c < cells.types.size(); ++c) {
        if (at(*cut, c).real() != double(wall - cut->dataset.categories.begin()))
            continue;
        ++wallCells;
        std::vector<double> u;
        for (int e = 0; e < 4; ++e)
            u.push_back(std::abs(((*cells.points)[cells.node(c, e)] - centre).dot(axis)));
        std::sort(u.begin(), u.end());
        EXPECT_NEAR(u[0], u[1], 1e-12) << "wall cell " << c;
    }
    EXPECT_EQ(wallCells, 6u);  // beside the neck, the cavity and the beam, on either side
    const BellSceneItem* beam = s.find("mechanical.beam_displacement");
    ASSERT_NE(beam, nullptr);
    const size_t tip = beam->dataset.tupleCount() - 1;
    const Complex tipNormal = at(*beam, tip, 0) * normal.x() + at(*beam, tip, 1) * normal.y() + at(*beam, tip, 2) * normal.z();
    EXPECT_NEAR(std::abs(tipNormal - r.resonators.front().tipDisplacement), 0.0, 1e-9 * std::abs(r.resonators.front().tipDisplacement));
}

TEST(HarvesterScene, EveryStyleGivesEveryDatasetAPhysicalMeaning)
{
    // The four styles change how a dataset is drawn, never what it means: every dataset of the scenes of three
    // collectors (with a structure, a locally resonant channel and a run) has an encoding in every style.
    HarvesterDevice duct = HarvesterDevice::reference();
    auto baffle = withHarvesterStage(duct, HarvesterStage::Collection, {{"kind", "baffle"}});
    ASSERT_TRUE(baffle.ok());
    auto channel = withHarvesterStage(baffle.value(), HarvesterStage::Structure, {{"kind", "duct"}, {"parameters", {{"radius", 0.02}, {"length", 0.38}}}});
    ASSERT_TRUE(channel.ok()) << channel.message();
    auto cells = withHarvesterStage(baffle.value(), HarvesterStage::Structure,
                                    {{"kind", "resonator-duct"},
                                     {"parameters",
                                      {{"radius", 0.02},
                                       {"spacing", 0.05},
                                       {"cells", 3},
                                       {"resonator", {{"neckRadius", 0.004}, {"neckLength", 0.006}, {"cavityRadius", 0.015}, {"cavityLength", 0.03}}}}}});
    ASSERT_TRUE(cells.ok()) << cells.message();
    const auto& styles = harvesterPresentationStyles();
    ASSERT_EQ(styles.size(), 4u);
    std::set<std::string> ids;
    for (const auto& st : styles)
        ids.insert(st.id);
    EXPECT_EQ(ids, (std::set<std::string>{"engineering", "analytical", "material-science", "cinematic"}));
    HarvesterSceneOptions o = small();
    o.transientDuration = 0.05;
    o.transientSamples = 100;
    for (const HarvesterDevice& dev : {HarvesterDevice::reference(), channel.value(), cells.value()}) {
        auto scene = harvesterScene(dev, o);
        ASSERT_TRUE(scene.ok()) << dev.structure.kind << ": " << scene.message();
        for (const auto& st : styles)
            for (const auto& item : scene.value().items) {
                auto e = harvesterEncoding(st, item);
                ASSERT_TRUE(e.ok()) << st.id << ": " << e.message();
                EXPECT_FALSE(e.value().meaning.empty());
                EXPECT_FALSE(e.value().encoding.empty());
                // A coloured kind names a colour map of the visualization engine of the matching kind.
                const std::string kind = e.value().kind;
                if (kind == "diverging" || kind == "sequential" || kind == "categories") {
                    const visualization::ColorMap* map = visualization::findColorMap(e.value().colourMap);
                    ASSERT_NE(map, nullptr) << st.id << " " << kind << " " << e.value().colourMap;
                    EXPECT_EQ(map->kind, kind == "diverging"    ? visualization::ColorMapKind::Diverging
                                         : kind == "sequential" ? visualization::ColorMapKind::Sequential
                                                                : visualization::ColorMapKind::Qualitative)
                        << st.id << " " << item.id;
                } else {
                    EXPECT_TRUE(e.value().colourMap.empty()) << item.id;
                }
            }
        if (dev.structure.kind != "none") {
            EXPECT_NE(scene.value().find("acoustic.channel_concentration"), nullptr) << dev.structure.kind;
            EXPECT_EQ(scene.value().find("acoustic.unit_cell_attenuation") != nullptr, dev.structure.kind == "resonator-duct");
        }
    }
    // A lossless duct passes the power on unchanged along its length.
    auto ductScene = harvesterScene(channel.value(), small());
    ASSERT_TRUE(ductScene.ok());
    const BellSceneItem* flux = ductScene.value().find("acoustic.channel_flux");
    ASSERT_NE(flux, nullptr);
    const double first = at(*flux, 0).real();
    for (size_t i = 0; i < flux->dataset.tupleCount(); ++i)
        EXPECT_NEAR(at(*flux, i).real(), first, 1e-9 * std::abs(first));
    // A dataset without a meaning is refused, not drawn with a default.
    BellSceneItem unknown;
    unknown.id = "acoustic.something-else";
    EXPECT_FALSE(harvesterEncoding(styles.front(), unknown).ok());
    // The cinematic style magnifies the deflection and says so.
    const HarvesterPresentationStyle* cinematic = harvesterPresentationStyle("cinematic");
    ASSERT_NE(cinematic, nullptr);
    EXPECT_EQ(cinematic->background, "dark");
    EXPECT_NE(cinematic->deformation.find("factor"), std::string::npos);
}

TEST(HarvesterScene, AnInstantIsEveryDomainAtOnePhaseOrTime)
{
    // A selected phase of the steady state: each value is Re(X e^{j phase}) of the one solution; over a period the
    // instantaneous powers average to the solution's time-averaged ones. A selected time of a run: the record's values.
    const HarvesterDevice d = HarvesterDevice::reference();
    auto solved = solveHarvesterHarmonic(d, 0.0);
    ASSERT_TRUE(solved.ok());
    const auto& r = solved.value();
    double load = 0.0, work = 0.0;
    const int phases = 64;
    for (int i = 0; i < phases; ++i) {
        const HarvesterInstant x = harvesterInstant(d, r, 2.0 * kPi * i / phases);
        load += x.find("load_power")->value / phases;
        work += x.find("aperture_power")->value / phases;
        EXPECT_NEAR(x.find("tip_displacement")->value, std::real(r.resonators.front().tipDisplacement * std::exp(kJ * x.phase)), 1e-18);
        EXPECT_EQ(x.find("load_power")->average, r.loadPower);
    }
    EXPECT_NEAR(load, r.loadPower, 1e-9 * r.loadPower);
    EXPECT_NEAR(work, r.apertureWork, 1e-9 * r.apertureWork);
    const HarvesterInstant quarter = harvesterInstant(d, r, 0.5 * kPi);
    EXPECT_NEAR(quarter.time, 0.25 / r.frequency, 1e-15);
    EXPECT_EQ(quarter.device, d.id);
    EXPECT_EQ(quarter.revision, d.revision);
    // A run: at a sample its values; the load's energy up to the end.
    HarvesterTransientOptions t;
    t.duration = 0.05;
    t.samples = 100;
    auto run = solveHarvesterTransient(d, t);
    ASSERT_TRUE(run.ok()) << run.message();
    const auto& x = run.value();
    auto mid = harvesterInstant(d, x, x.time[50]);
    ASSERT_TRUE(mid.ok()) << mid.message();
    EXPECT_NEAR(mid.value().find("voltage")->value, x.voltage[50], 1e-12);
    auto last = harvesterInstant(d, x, x.time.back());
    ASSERT_TRUE(last.ok());
    double energy = 0.0;
    for (size_t i = 1; i < x.time.size(); ++i)
        energy += 0.5 * (x.loadPower[i] + x.loadPower[i - 1]) * (x.time[i] - x.time[i - 1]);
    EXPECT_NEAR(last.value().find("load_energy")->value, energy, 1e-12 * energy);
    EXPECT_NEAR(energy, x.useful, 0.02 * x.useful);  // the record's integral against the run's own accounting
    EXPECT_FALSE(harvesterInstant(d, x, x.time.back() + 1.0).ok());
}
