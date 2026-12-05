// Tests for the Matter Fabricator Studio's model and service (REQ-CHAT-20261130-018, Prompt 40 stage 8;
// RES-VMF-050..055; docs/physics/MATTER_FABRICATOR_STUDIO.md).

#include "coupling/AcousticAssembly.h"
#include "coupling/BowlWater.h"
#include "coupling/MatterFabricator.h"
#include "coupling/TrappingField.h"
#include "visualization/DerivedQuantities.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"
#include "services/Services.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

using namespace resonant;
using namespace resonant::coupling;
using namespace resonant::services;
using nlohmann::json;
namespace vis = resonant::visualization;

namespace {

const vis::FieldDataset* fieldOf(const MatterRun& run, const std::string& id)
{
    for (const auto& [i, d] : run.fields)
        if (i == id)
            return d.get();
    return nullptr;
}

const vis::ParticleDataset* particlesOf(const MatterRun& run, const std::string& id)
{
    for (const auto& [i, d] : run.particles)
        if (i == id)
            return d.get();
    return nullptr;
}

bool hasLayer(const MatterRun& run, vis::Technique technique, const std::string& dataset)
{
    return std::any_of(run.layers.begin(), run.layers.end(), [&](const vis::Layer& l) { return l.technique == technique && l.dataset == dataset; });
}

double quantityOf(const json& summary, const std::string& name)
{
    for (const json& q : summary["quantities"])
        if (q["name"] == name)
            return q["value"].get<double>();
    ADD_FAILURE() << "no quantity '" << name << "' in the summary";
    return std::nan("");
}

// A small Chladni experiment (fast): 300 grains for 4 s, 5 frames.
MatterExperiment smallChladni()
{
    MatterExperiment e = defaultMatterExperiment(MatterExperimentKind::Chladni);
    e.parameters = {{"grains", {{"count", 300}}}, {"playback", {{"duration", 4.0}, {"frames", 5}, {"gridPoints", 61}}}};
    return e;
}

}  // namespace

TEST(MatterFabricator, TheWorkspaceIsKeptInTheProjectAndReadBack)
{
    // Every kind has its defaults; an experiment stores only what differs from them.
    for (MatterExperimentKind k : {MatterExperimentKind::Chladni, MatterExperimentKind::Bowl, MatterExperimentKind::Sculptor, MatterExperimentKind::Assembly}) {
        const MatterExperiment e = defaultMatterExperiment(k);
        EXPECT_EQ(e.effectiveParameters(), matterExperimentDefaults(k));
        auto back = MatterExperiment::fromJson(e.toJson());
        ASSERT_TRUE(back) << back.message();
        EXPECT_EQ(back.value().toJson(), e.toJson());
    }
    MatterExperiment chladni = smallChladni();
    EXPECT_EQ(chladni.effectiveParameters()["grains"]["count"], 300);
    EXPECT_EQ(chladni.effectiveParameters()["grains"]["diameter"], 3e-4);  // the default kept
    // The target kinds of the object-design view, each to its positions.
    const auto count = [](const json& j) {
        auto t = TargetDesign::fromJson(j);
        EXPECT_TRUE(t) << t.message();
        return t ? t.value().target().value().positions.size() : 0u;
    };
    EXPECT_EQ(count({{"id", "l"}, {"kind", "line"}, {"count", 3}, {"length", 0.012}}), 3u);
    EXPECT_EQ(count({{"id", "r"}, {"kind", "ring"}, {"count", 4}, {"radius", 0.004}}), 4u);
    EXPECT_EQ(count({{"id", "s"}, {"kind", "square-lattice"}, {"columns", 2}, {"rows", 3}, {"spacing", 0.005}}), 6u);
    EXPECT_EQ(count({{"id", "g"}, {"kind", "grid"}, {"columns", 2}, {"rows", 2}, {"layers", 2}, {"spacing", 0.006}}), 8u);
    EXPECT_EQ(count({{"id", "o"}, {"kind", "object"}, {"positions", {{0.0, 0.0, 0.0}, {0.005, 0.0, 0.002}}}}), 2u);
    // What cannot be built is refused, with the reason.
    EXPECT_FALSE(TargetDesign::fromJson({{"kind", "spiral"}}));
    EXPECT_FALSE(TargetDesign::fromJson({{"kind", "object"}, {"positions", json::array()}}));
    EXPECT_FALSE(TargetDesign::fromJson({{"kind", "line"}, {"tolerance", 0.0}}));
    EXPECT_FALSE(MatterExperiment::fromJson({{"id", "x"}, {"kind", "volcano"}}));
    // The workspace through the project's file.
    MatterFabricatorWorkspace w;
    ASSERT_TRUE(w.put(chladni));
    ASSERT_TRUE(w.put(TargetDesign::fromJson({{"id", "cube"}, {"name", "cube"}, {"kind", "grid"}, {"spacing", 0.0086}}).value()));
    EXPECT_FALSE(w.put(MatterExperiment{}));  // no id
    auto project = Project::createNew("fabricator");
    storeMatterFabricatorWorkspace(*project, w);
    auto reloaded = deserializeProject(serializeProject(*project));
    ASSERT_TRUE(reloaded) << reloaded.message();
    auto back = matterFabricatorWorkspaceOf(*reloaded.value().project);
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().toJson(), w.toJson());
    EXPECT_EQ(back.value().toJson()["format"], kMatterFabricatorFormat);
    // An empty workspace leaves no extension behind; an unknown format is refused.
    storeMatterFabricatorWorkspace(*project, MatterFabricatorWorkspace{});
    EXPECT_FALSE(project->extensions.contains(kMatterFabricatorExtension));
    project->extensions[kMatterFabricatorExtension] = {{"format", "something else"}};
    EXPECT_FALSE(matterFabricatorWorkspaceOf(*project));
    // The catalog: the four kinds, the materials with mechanical properties (the example library's and bell bronze).
    const json catalog = matterFabricatorCatalog(nullptr);
    EXPECT_EQ(catalog["kinds"].size(), 4u);
    const auto materials = catalog["materials"].get<std::vector<std::string>>();
    EXPECT_NE(std::find(materials.begin(), materials.end(), "Steel"), materials.end());
    EXPECT_NE(std::find(materials.begin(), materials.end(), "bell bronze"), materials.end());
}

TEST(MatterFabricator, TheChladniPlateRunsItsModelAndGivesItsDatasets)
{
    const MatterExperiment e = smallChladni();
    MatterFabricatorWorkspace w;
    auto modes = chladniPlateModes(e, nullptr, 6);
    ASSERT_TRUE(modes) << modes.message();
    ASSERT_GE(modes.value().size(), 5u);
    auto r = runMatterExperiment(e, w, nullptr);
    ASSERT_TRUE(r) << r.message();
    const MatterRun& run = r.value();
    std::printf("Chladni: mode 5 at %.2f Hz, largest Gamma %.1f, %zu fields, %zu particle sets, %zu layers, span %.1f s (%.2f s)\n",
                modes.value()[4], quantityOf(run.summary, "largest peak acceleration / g"), run.fields.size(), run.particles.size(),
                run.layers.size(), run.endTime, run.seconds);
    // The drive is the plate model's fifth mode, the force scaled to the stated 60 g.
    EXPECT_DOUBLE_EQ(quantityOf(run.summary, "drive frequency"), modes.value()[4]);
    EXPECT_NEAR(quantityOf(run.summary, "largest peak acceleration / g"), 60.0, 1e-6 * 60.0);
    // The grains are the Chladni model's own (simulated).
    const vis::ParticleDataset* grains = particlesOf(run, "fabricator/chladni/grains");
    ASSERT_NE(grains, nullptr);
    EXPECT_EQ(grains->frames.size(), 6u);  // the start and one frame after each of the 5 steps
    EXPECT_EQ(grains->frames.front().count, 300u);
    EXPECT_EQ(grains->representation, "grain");
    EXPECT_TRUE(grains->simulated);
    // The colour map's peak acceleration is omega^2 |W| / g of the deflection, sample by sample, and masked off the plate.
    const vis::FieldDataset* gamma = fieldOf(run, "fabricator/chladni/acceleration");
    const vis::FieldDataset* w2 = fieldOf(run, "fabricator/chladni/deflection");
    ASSERT_TRUE(gamma && w2);
    const double omega = 2 * vis::kPi * modes.value()[4];
    double largest = 0.0;
    for (std::size_t i = 0; i < gamma->tupleCount(); ++i)
        if (gamma->valid(i)) {
            EXPECT_NEAR(gamma->real(0, i), omega * omega * w2->real(0, i) / 9.80665, 1e-9 * std::max(1.0, gamma->real(0, i)));
            largest = std::max(largest, gamma->real(0, i));
        }
    EXPECT_NEAR(largest, 60.0, 3.0);  // the grid's samples, against the model's largest
    // Drawn as a colour map, the quiet band's edge (one g), the outline and the grains.
    EXPECT_TRUE(hasLayer(run, vis::Technique::ColorMap, "fabricator/chladni/acceleration"));
    EXPECT_TRUE(hasLayer(run, vis::Technique::Contours, "fabricator/chladni/acceleration"));
    EXPECT_TRUE(hasLayer(run, vis::Technique::Geometry, "fabricator/chladni/outline"));
    EXPECT_TRUE(hasLayer(run, vis::Technique::Particles, "fabricator/chladni/grains"));
    EXPECT_DOUBLE_EQ(run.endTime, 4.0);
    EXPECT_FALSE(run.summary["notCalculated"].empty());
    // Seen from above; the grains drawn enlarged (a three-hundredth of the plate's 0.3 m side), and the layer says so.
    EXPECT_EQ(run.camera, "top");
    for (const auto& l : run.layers)
        if (l.technique == vis::Technique::Particles) {
            EXPECT_DOUBLE_EQ(l.glyphScale, 0.3 / 300.0);
            EXPECT_NE(l.name.find("drawn 7 times their size"), std::string::npos) << l.name;
        }
    // What cannot be stated is refused: a free plate without support, an unknown material.
    MatterExperiment floating = e;
    floating.parameters["plate"] = {{"edge", "free"}};
    EXPECT_FALSE(runMatterExperiment(floating, w, nullptr));
    MatterExperiment unknown = e;
    unknown.parameters["material"] = "unobtainium";
    auto refused = runMatterExperiment(unknown, w, nullptr);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("unobtainium"), std::string::npos) << refused.message();
}

TEST(MatterFabricator, TheBowlShowsTheComputedWaterSurface)
{
    MatterExperiment e = defaultMatterExperiment(MatterExperimentKind::Bowl);
    e.parameters = {{"bowl", {{"elementsAlong", 12}, {"elementsAround", 32}}}, {"playback", {{"frames", 9}, {"gridPoints", 41}}}};
    auto r = runMatterExperiment(e, MatterFabricatorWorkspace{}, nullptr);
    ASSERT_TRUE(r) << r.message();
    const MatterRun& run = r.value();
    // The same bowl and water directly.
    SingingBowl bowl = SingingBowl::reference();
    bowl.elementsAlong = 12;
    bowl.elementsAround = 32;
    BowlWaterSettings s;
    s.fillDepth = 0.04;
    auto direct = bowlWater(bowl, s);
    ASSERT_TRUE(direct) << direct.message();
    const double onset = std::min(direct.value().faradayOnsetRim, direct.value().steepnessOnsetRim);
    std::printf("Bowl: wet %.2f Hz, onset %.3e m, rim %.3e m, waterline %.3e m, %.2f s\n", quantityOf(run.summary, "frequency with water"), onset,
                quantityOf(run.summary, "rim amplitude"), quantityOf(run.summary, "waterline amplitude"), run.seconds);
    EXPECT_NEAR(quantityOf(run.summary, "frequency with water"), direct.value().driven.wetFrequency, 1e-9 * direct.value().driven.wetFrequency);
    EXPECT_NEAR(quantityOf(run.summary, "rim amplitude"), 0.8 * onset, 1e-9 * onset);  // 0.8 of the first onset
    // The surface: X_w eta_n(r) cos(n theta) at the frames' phases; its largest value over a period at the
    // waterline (theta = 0) is the waterline amplitude times |eta_n(R)|.
    const vis::FieldDataset* surface = fieldOf(run, "fabricator/bowl/surface");
    ASSERT_NE(surface, nullptr);
    EXPECT_EQ(surface->frameCount(), 9u);
    const auto& grid = surface->geometry->grid;
    double largest = 0.0;
    size_t edge = 0;
    for (int i = 0; i < grid.nu; ++i)
        if (surface->valid(grid.index(i, grid.nv / 2, 0)))
            edge = grid.index(i, grid.nv / 2, 0);  // the last valid sample along +x through the centre
    for (std::size_t f = 0; f < surface->frameCount(); ++f)
        largest = std::max(largest, std::abs(surface->real(f, edge)));
    const double x = surface->geometry->position(edge).x();
    std::printf("  surface at x = %.2f mm: largest %.3e m\n", x * 1e3, largest);
    EXPECT_GT(largest, 0.0);
    EXPECT_LE(largest, quantityOf(run.summary, "waterline amplitude") * 3.0);
    EXPECT_TRUE(hasLayer(run, vis::Technique::ColorMap, "fabricator/bowl/surface"));
    EXPECT_TRUE(hasLayer(run, vis::Technique::Geometry, "fabricator/bowl/wall"));
    // Droplets are not drawn: the summary says they are not calculated.
    EXPECT_NE(run.summary["notCalculated"].dump().find("droplets"), std::string::npos);
}

TEST(MatterFabricator, TheSculptorAndTheAssemblyMoveParticlesInTheComputedField)
{
    // The sculptor: three beads captured into a line and reconfigured into a ring.
    MatterExperiment sculptor = defaultMatterExperiment(MatterExperimentKind::Sculptor);
    sculptor.parameters = {{"program", {{"moveTime", 0.15}, {"reconfigureTime", 0.15}}}, {"field", {{"points", 31}, {"frames", 12}}}};
    auto r = runMatterExperiment(sculptor, MatterFabricatorWorkspace{}, nullptr);
    ASSERT_TRUE(r) << r.message();
    const MatterRun& run = r.value();
    std::printf("Sculptor: placed %.0f of %.0f, largest error %.4f mm, reconfigured %.0f (%.4f mm), %zu field frames, %.1f s\n",
                quantityOf(run.summary, "placed within the tolerance"), quantityOf(run.summary, "particles"),
                1e3 * quantityOf(run.summary, "largest position error"), quantityOf(run.summary, "placed after the reconfiguration"),
                1e3 * quantityOf(run.summary, "largest error after the reconfiguration"), fieldOf(run, "fabricator/sculptor/pressure")->frameCount(),
                run.seconds);
    EXPECT_EQ(quantityOf(run.summary, "placed within the tolerance"), 3.0);
    EXPECT_EQ(quantityOf(run.summary, "placed after the reconfiguration"), 3.0);
    ASSERT_TRUE(run.assembly);
    // The particles are the integrated trajectories (never placed): they start where the run drew them.
    const vis::ParticleDataset* beads = particlesOf(run, "fabricator/sculptor/particles");
    ASSERT_NE(beads, nullptr);
    for (std::size_t i = 0; i < run.assembly->initial.size(); ++i)
        EXPECT_EQ(beads->position(0, i), run.assembly->initial[i]);
    // The pressure on the plane is the field of the drive designed then: at the hold, the goal's drive, recomputed.
    const vis::FieldDataset* pressure = fieldOf(run, "fabricator/sculptor/pressure");
    const vis::FieldDataset* force = fieldOf(run, "fabricator/sculptor/force");
    ASSERT_TRUE(pressure && force);
    EXPECT_EQ(force->layout.rank, 1);
    double holdStart = 0.0;
    for (const auto& [name, at] : run.marks)
        if (name == "hold")
            holdStart = at;
    std::size_t frame = 0;
    for (std::size_t f = 0; f < pressure->frameCount(); ++f)
        if (pressure->frames[f].time <= holdStart + 1e-12)
            frame = f;
    ASSERT_NEAR(pressure->frames[frame].time, holdStart, 1e-12);
    const auto& schedule = *run.assembly->schedule;
    const auto& held = *schedule.fields[schedule.indexAt(holdStart)];
    auto model = RadiationForceModel::create(expandedPolystyreneBead(0.5e-3), airCarrier(), 40e3);
    ASSERT_TRUE(model);
    const std::size_t k = pressure->geometry->grid.index(15, 15, 0);
    const RadiationSample sample = model.value().sample(held, pressure->geometry->position(k));
    EXPECT_NEAR(pressure->real(frame, k), std::sqrt(2.0 * sample.meanSquarePressure), 1e-12 * pressure->real(frame, k));
    EXPECT_NEAR(force->real(frame, k, 2), sample.force.z(), 1e-12 * std::max(1e-12, std::abs(sample.force.z())));
    EXPECT_TRUE(hasLayer(run, vis::Technique::Glyphs, "fabricator/sculptor/force"));
    EXPECT_TRUE(hasLayer(run, vis::Technique::Particles, "fabricator/sculptor/particles"));
    EXPECT_TRUE(hasLayer(run, vis::Technique::Geometry, "fabricator/sculptor/targets"));
    EXPECT_TRUE(hasLayer(run, vis::Technique::Geometry, "fabricator/sculptor/reconfigured"));
    EXPECT_EQ(run.summary["record"]["consolidation"]["mechanism"], "none modelled");
    // Facing the x-z plane the field is drawn on; the beads drawn at their size.
    EXPECT_EQ(run.camera, "front");
    for (const auto& l : run.layers)
        if (l.technique == vis::Technique::Particles)
            EXPECT_DOUBLE_EQ(l.glyphScale, 0.5e-3);
    // The assembly: a target design of the workspace by name; without one it is refused.
    MatterExperiment assembly = defaultMatterExperiment(MatterExperimentKind::Assembly);
    assembly.parameters = {{"target", "pair"}, {"program", {{"moveTime", 0.15}}}, {"field", {{"points", 21}, {"frames", 4}}}};
    MatterFabricatorWorkspace w;
    auto missing = runMatterExperiment(assembly, w, nullptr);
    ASSERT_FALSE(missing);
    EXPECT_NE(missing.message().find("no target design 'pair'"), std::string::npos) << missing.message();
    ASSERT_TRUE(w.put(TargetDesign::fromJson({{"id", "pair"}, {"name", "pair"}, {"kind", "object"}, {"positions", {{-0.003, 0.0, 0.001}, {0.003, 0.0, -0.001}}}}).value()));
    auto a = runMatterExperiment(assembly, w, nullptr);
    ASSERT_TRUE(a) << a.message();
    std::printf("Assembly of the pair: placed %.0f, largest error %.4f mm, time %.1f ms, energy %.4e J\n", quantityOf(a.value().summary, "placed within the tolerance"),
                1e3 * quantityOf(a.value().summary, "largest position error"), 1e3 * quantityOf(a.value().summary, "assembly time"),
                quantityOf(a.value().summary, "control energy"));
    EXPECT_EQ(quantityOf(a.value().summary, "placed within the tolerance"), 2.0);
    EXPECT_EQ(a.value().summary["title"], "Three-dimensional assembly");
}

TEST(MatterFabricatorService, StoresExperimentsAndRunsThemByName)
{
    OwnedProjectHost host(Project::createNew("fabricator"), 2);
    Session session{host};
    host.setSession(&session);
    Services& s = session.services();
    const CallContext local{};
    auto catalog = s.matterFabricator.catalog(local);
    ASSERT_TRUE(catalog);
    EXPECT_EQ(catalog.value()["kinds"].size(), 4u);
    MatterExperiment e = smallChladni();
    e.id = "small-plate";
    e.name = "small plate";
    ASSERT_TRUE(s.matterFabricator.setExperiment(local, e.toJson()));
    ASSERT_TRUE(s.matterFabricator.setTarget(local, {{"id", "line"}, {"kind", "line"}, {"count", 3}, {"length", 0.012}}));
    auto w = s.matterFabricator.workspace(local);
    ASSERT_TRUE(w);
    EXPECT_EQ(w.value()["experiments"].size(), 1u);
    EXPECT_EQ(w.value()["targets"].size(), 1u);
    // The changes are undoable.
    ASSERT_TRUE(s.project.undo(local));
    EXPECT_EQ(s.matterFabricator.workspace(local).value()["targets"].size(), 0u);
    ASSERT_TRUE(s.project.redo(local));
    // The plate's modes and a run by name; neither changes the project.
    auto modes = s.matterFabricator.plateModes(local, {{"experiment", "small-plate"}, {"count", 5}});
    ASSERT_TRUE(modes) << modes.error().message;
    EXPECT_EQ(modes.value()["frequencies"].size(), 5u);
    auto run = s.matterFabricator.run(local, {{"experiment", "small-plate"}});
    ASSERT_TRUE(run) << run.error().message;
    EXPECT_EQ(run.value()["title"], "Chladni plate");
    EXPECT_GE(run.value()["datasets"].size(), 3u);
    EXPECT_GE(run.value()["layers"].size(), 4u);
    EXPECT_DOUBLE_EQ(run.value()["playback"]["end"].get<double>(), 4.0);
    EXPECT_FALSE(s.matterFabricator.run(local, {{"experiment", "absent"}}));
    // Refusals: an experiment without an id, a target that cannot be built, deleting what is not there.
    EXPECT_FALSE(s.matterFabricator.setExperiment(local, {{"kind", "chladni"}}));
    EXPECT_FALSE(s.matterFabricator.setTarget(local, {{"id", "x"}, {"kind", "ring"}, {"count", 1}}));
    EXPECT_FALSE(s.matterFabricator.deleteTarget(local, "absent"));
    ASSERT_TRUE(s.matterFabricator.deleteExperiment(local, "small-plate"));
    EXPECT_EQ(s.matterFabricator.workspace(local).value()["experiments"].size(), 0u);
}

TEST(MatterFabricator, TheVma1ExampleIsTheReferenceStudysCube)
{
    // examples/fabricator/vma-1.resonant states the stage 5 reference study's cube attempt as a Studio experiment:
    // the settings it gives the assembly model are the study's (AcousticAssembly.Vma1AssemblesAnOpenLatticeOrReducesTheCount
    // runs them: the cube is assembled and turned), so the example is not run again here.
    auto loaded = loadProjectFile(std::filesystem::path(RESONANT_SOURCE_DIR) / "examples" / "fabricator" / "vma-1.resonant");
    ASSERT_TRUE(loaded) << loaded.message();
    auto w = matterFabricatorWorkspaceOf(*loaded.value().project);
    ASSERT_TRUE(w) << w.message();
    const MatterExperiment* vma1 = w.value().experiment("vma-1");
    ASSERT_NE(vma1, nullptr);
    auto settings = matterAssemblySettings(*vma1, w.value());
    ASSERT_TRUE(settings) << settings.message();
    const AssemblySettings& a = settings.value();
    const AssemblySettings study = vma1CubeSettings();
    // The arrays: the same 512 elements, frequency, amplitude and medium.
    ASSERT_EQ(a.setup.arrays.size(), study.setup.arrays.size());
    EXPECT_EQ(a.setup.frequencyHz, study.setup.frequencyHz);
    EXPECT_EQ(a.setup.medium.soundSpeed, study.setup.medium.soundSpeed);
    EXPECT_EQ(a.setup.medium.density, study.setup.medium.density);
    for (std::size_t k = 0; k < a.setup.arrays.size(); ++k) {
        const auto& x = a.setup.arrays[k];
        const auto& y = study.setup.arrays[k];
        EXPECT_EQ(x.rows, y.rows);
        EXPECT_EQ(x.columns, y.columns);
        EXPECT_EQ(x.pitch, y.pitch);
        EXPECT_EQ(x.elementRadius, y.elementRadius);
        EXPECT_EQ(x.amplitudePa, y.amplitudePa);
        EXPECT_NEAR((x.centre - y.centre).norm(), 0.0, 1e-12);
        EXPECT_NEAR((x.facing - y.facing).norm(), 0.0, 1e-12);
        const auto ex = x.elementPositions(), ey = y.elementPositions();
        ASSERT_EQ(ex.size(), 256u);
        ASSERT_EQ(ex.size(), ey.size());
        for (std::size_t i = 0; i < ex.size(); ++i)
            EXPECT_NEAR((ex[i] - ey[i]).norm(), 0.0, 1e-12);
    }
    // The beads, the air, the targets (the cube and its eighth of a turn), the start, the region and the program.
    EXPECT_EQ(a.particle.radius, study.particle.radius);
    EXPECT_EQ(a.particle.density, study.particle.density);
    EXPECT_EQ(a.particle.compressibility, study.particle.compressibility);
    EXPECT_EQ(a.fluid.dynamicViscosity, study.fluid.dynamicViscosity);
    EXPECT_EQ(a.target.tolerance, study.target.tolerance);
    ASSERT_EQ(a.target.positions.size(), 8u);
    ASSERT_TRUE(a.reconfigured && study.reconfigured);
    for (std::size_t i = 0; i < 8; ++i) {
        EXPECT_NEAR((a.target.positions[i] - study.target.positions[i]).norm(), 0.0, 1e-9) << i;
        EXPECT_NEAR((a.reconfigured->positions[i] - study.reconfigured->positions[i]).norm(), 0.0, 1e-9) << i;
    }
    EXPECT_NEAR((a.cloudLower - study.cloudLower).norm(), 0.0, 1e-9);
    EXPECT_NEAR((a.cloudUpper - study.cloudUpper).norm(), 0.0, 1e-9);
    EXPECT_NEAR(a.startSeparation, study.startSeparation, 1e-9);
    EXPECT_EQ(a.startDraws, study.startDraws);
    EXPECT_EQ(a.seed, study.seed);
    EXPECT_EQ(a.regionLower, study.regionLower);
    EXPECT_EQ(a.regionUpper, study.regionUpper);
    EXPECT_EQ(a.designDrives, study.designDrives);
    EXPECT_EQ(a.particleCount == 0 ? 8 : a.particleCount, study.particleCount);
    for (const auto& [x, y] : {std::pair{a.captureTime, study.captureTime}, {a.moveTime, study.moveTime}, {a.holdTime, study.holdTime},
                               {a.reconfigureTime, study.reconfigureTime}, {a.rampDownTime, study.rampDownTime}, {a.offTime, study.offTime},
                               {a.updateRate, study.updateRate}})
        EXPECT_EQ(x, y);
}
