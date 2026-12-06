// LumaForge's physical geometry (REQ-CHAT-20261206-017, RES-LUMA-015): the project's optic as the
// fabrication subsystem's input, both workflows, export and its record in the project.
//
// The mapping is checked against the optical engine itself: rays are intersected with the
// engine's compiled faces of the plate, and the geometry's faces must be where the engine's
// surfaces are, so a sign or orientation mistake in the mapping fails here.
#include "DesignWorkflow.h"
#include "LumaFabrication.h"
#include "LumaForgeService.h"
#include "LumaProject.h"
#include "LumaScene.h"
#include "SimulationRecord.h"

#include "fabrication/MeshExport.h"
#include "fabrication/MeshValidation.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <set>
#include <sstream>

namespace fs = std::filesystem;

using namespace lumaforge;
using nlohmann::json;
namespace fab = resonant::fabrication;
namespace optics = resonant::optics;

namespace {

struct FabricationTempDir {
    fs::path path;
    FabricationTempDir()
    {
        path = fs::temp_directory_path() / ("lumaforge-fabrication-" + std::to_string(::testing::UnitTest::GetInstance()->random_seed()) + "-" +
                                            ::testing::UnitTest::GetInstance()->current_test_info()->name());
        fs::remove_all(path);
        fs::create_directories(path);
    }
    ~FabricationTempDir()
    {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

json ok(const json& reply)
{
    EXPECT_TRUE(reply.value("ok", false)) << reply.dump();
    return reply.value("result", json());
}

// A height field's heights: a smooth bump with a tilt, `amplitude` m.
json bumpField(int nx, int ny, double amplitude, double tilt)
{
    json heights = json::array();
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i) {
            const double x = double(i) / (nx - 1) - 0.5, y = double(j) / (ny - 1) - 0.5;
            heights.push_back(amplitude * std::cos(M_PI * x) * std::cos(M_PI * y) + tilt * x + 0.3 * tilt * y);
        }
    return {{"shape", "height-field"}, {"nx", nx}, {"ny", ny}, {"heights", heights}};
}

// A new project in `service` whose plate has the given faces (null: flat).
void shapePlate(LumaForgeService& service, const json& front, const json& back)
{
    json assembly = ok(service.call("assembly.get"))["assembly"];
    ASSERT_TRUE(assembly.is_object()) << assembly.dump();
    json& plate = assembly["components"][0];
    if (!front.is_null())
        plate["front"] = front;
    if (!back.is_null())
        plate["back"] = back;
    ok(service.call("assembly.set", {{"assembly", assembly}}));
}

double nearestVertex(const fab::NamedSolid& solid, const Vec3& p)
{
    double best = std::numeric_limits<double>::infinity();
    for (const Vec3& q : solid.positions)
        best = std::min(best, (q - p).norm());
    return best;
}

Vec3 apply(const double m[4][4], const Vec3& p)
{
    return {m[0][0] * p.x() + m[0][1] * p.y() + m[0][2] * p.z() + m[0][3], m[1][0] * p.x() + m[1][1] * p.y() + m[1][2] * p.z() + m[1][3],
            m[2][0] * p.x() + m[2][1] * p.y() + m[2][2] * p.z() + m[2][3]};
}

std::set<std::string> roles(const fab::FabricationResult& r)
{
    std::set<std::string> out;
    for (const auto& s : r.solids)
        out.insert(s.role);
    return out;
}

}  // namespace

TEST(LumaFabrication, TheBlankBecomesAMoldAndSaysItIsTheBlank)
{
    LumaProject p = LumaProject::create("Blank mold");
    p.fabrication.workflow = "negative-mold";
    auto g = generateGeometry(p);
    ASSERT_TRUE(g) << g.message();
    const GeneratedGeometry& geometry = g.value();
    EXPECT_TRUE(geometry.source.blank);
    EXPECT_EQ(geometry.result.workflow, "negative-mold");
    EXPECT_EQ(roles(geometry.result), (std::set<std::string>{"optic", "mold"}));
    EXPECT_TRUE(geometry.result.geometryValid());
    for (const auto& s : geometry.result.solids) {
        EXPECT_TRUE(s.mesh.valid()) << s.role << " " << s.mesh.toJson().dump();
        EXPECT_TRUE(s.mesh.selfIntersectionsChecked) << s.role;
    }
    // The optic is the blank plate of the design's size.
    auto blank = blankAssembly(p);
    ASSERT_TRUE(blank);
    const optics::AssemblyComponent& plate = blank.value().components.front();
    const fab::DerivedSolid* optic = geometry.result.find("optic");
    ASSERT_NE(optic, nullptr);
    EXPECT_NEAR(optic->mesh.max.x() - optic->mesh.min.x(), plate.width, 1e-12);
    EXPECT_NEAR(optic->mesh.max.y() - optic->mesh.min.y(), plate.height, 1e-12);
    EXPECT_NEAR(optic->mesh.max.z() - optic->mesh.min.z(), plate.thickness, 1e-12);
    EXPECT_NEAR(optic->mesh.volume, plate.width * plate.height * plate.thickness, 1e-12);

    const json summary = geometry.summary();
    EXPECT_TRUE(summary.value("blank", false));
    EXPECT_NE(summary["notes"].dump().find("does not form your image"), std::string::npos) << summary["notes"].dump();
    EXPECT_NE(summary["notes"].dump().find("refractive index"), std::string::npos);
    EXPECT_NE(summary["surfaceWarnings"].dump().find("A valid mesh is not an optically adequate surface"), std::string::npos);
    const json report = geometry.report(p);
    EXPECT_EQ(report.value("format", std::string()), "resonant.fabrication-report");
    EXPECT_EQ(report["project"].value("id", std::string()), p.info.id);
    EXPECT_TRUE(report["design"].value("blank", false));
    EXPECT_EQ(report.value("application", std::string()), "LumaForge");
}

TEST(LumaFabrication, TheGeometrysFacesAreWhereTheEnginesSurfacesAre)
{
    LumaForgeService service;
    ok(service.call("project.new", {{"name", "Two shaped faces"}}));
    // An asymmetric back face: a mistake in its frame (its x runs the other way) shows here.
    shapePlate(service, bumpField(9, 7, 0.0008, 0.0003), bumpField(6, 5, 0.0004, 0.0005));
    const LumaProject& p = service.project();
    auto source = fabricationSource(p);
    ASSERT_TRUE(source) << source.message();
    EXPECT_FALSE(source.value().blank);
    const fab::PlateOptic& optic = source.value().optic;
    EXPECT_FALSE(optic.front.flat);
    EXPECT_FALSE(optic.back.flat);

    // The engine's own faces of the plate, as the forward simulation traces them.
    auto prepared = prepareSimulation(p);
    ASSERT_TRUE(prepared) << prepared.message();
    const optics::OpticalBoundary* front = nullptr;
    const optics::OpticalBoundary* back = nullptr;
    for (const auto& b : prepared.value().compiled.boundaries) {
        if (b.id == source.value().componentId + ".front")
            front = &b;
        if (b.id == source.value().componentId + ".back")
            back = &b;
    }
    ASSERT_NE(front, nullptr);
    ASSERT_NE(back, nullptr);
    auto assembly = projectAssembly(p);
    ASSERT_TRUE(assembly);
    const optics::AssemblyComponent& plate = *assembly.value().find(source.value().componentId);
    const Vec3 w = plate.axis.normalized(), u = front->surface.axes().col(0), v = front->surface.axes().col(1);
    // A face's point over plate (x, y), as the engine defines it: the face's own frame (its
    // centre, its axes) and its height field (HeightField::at) at the face-local coordinates.
    const auto enginePoint = [&](const optics::OpticalSurface& face, double x, double y) {
        const Vec3 local = face.toLocal(plate.position + x * u + y * v);
        return face.toWorld(Vec3(local.x(), local.y(), face.field().at(local.x(), local.y())));
    };
    int checked = 0;
    for (int j = 0; j <= 12; ++j)
        for (int i = 0; i <= 16; ++i) {
            const double x = (double(i) / 16 - 0.5) * optic.width, y = (double(j) / 12 - 0.5) * optic.height;
            const Vec3 onFront = enginePoint(front->surface, x, y), onBack = enginePoint(back->surface, x, y);
            EXPECT_NEAR((onFront - plate.position).dot(u), x, 1e-12);
            EXPECT_NEAR((onBack - plate.position).dot(u), x, 1e-12);
            EXPECT_NEAR((onFront - plate.position).dot(w), optic.top(x, y), 1e-12) << x << " " << y;
            EXPECT_NEAR((onBack - plate.position).dot(w), optic.bottom(x, y), 1e-12) << x << " " << y;
            ++checked;
        }
    // The faces' surfaces are the forward simulation's: a ray along the axis meets the front where
    // the geometry's top is (at the design's nodes, inside the engine's bounds).
    for (int j = 1; j < 6; ++j)
        for (int i = 1; i < 8; ++i) {
            const double x = (double(i) / 8 - 0.5) * optic.width, y = (double(j) / 6 - 0.5) * optic.height;
            auto hit = front->surface.intersect(plate.position + x * u + y * v + 0.05 * w, -w, 0.0, 1.0);
            ASSERT_TRUE(hit) << x << " " << y;
            EXPECT_NEAR((hit->point - plate.position).dot(w), optic.top(x, y), 1e-9) << x << " " << y;
        }
    EXPECT_EQ(checked, 221);

    // Both faces shaped: the direct mold is refused with the reason; the master makes it.
    LumaProject copy = p;
    copy.fabrication.workflow = "negative-mold";
    auto refused = generateGeometry(copy);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("positive-master"), std::string::npos) << refused.message();
    copy.fabrication.workflow = "positive-master";
    auto g = generateGeometry(copy);
    ASSERT_TRUE(g) << g.message();
    EXPECT_TRUE(g.value().result.geometryValid());
    EXPECT_TRUE(roles(g.value().result).count("parting-plate"));

    // The exported optic carries the engine's surface: at the front field's nodes its vertices
    // are the engine's heights, placed by the trace's transform.
    const fab::DerivedSolid* derived = g.value().result.find("optic");
    ASSERT_NE(derived, nullptr);
    const fab::SurfaceTrace* frontTrace = nullptr;
    for (const auto& t : derived->surfaces)
        if (t.face == "front")
            frontTrace = &t;
    ASSERT_NE(frontTrace, nullptr);
    // Exact at the design's samples; between them the mesh's planes depart from the interpolated
    // surface (a coarse 9 x 7 design over 0.1 m here), which is measured and reported.
    EXPECT_LE(frontTrace->nodeDeviation, 1e-9);
    EXPECT_GT(frontTrace->samplingDeviation, frontTrace->tolerance) << frontTrace->toJson().dump();
    EXPECT_FALSE(frontTrace->withinTolerance());
    EXPECT_NE(json(g.value().result.surfaceWarnings).dump().find("resolution is insufficient"), std::string::npos);
    for (int j = 0; j < 7; ++j)
        for (int i = 0; i < 9; ++i) {
            const double x = (double(i) / 8 - 0.5) * optic.width, y = (double(j) / 6 - 0.5) * optic.height;
            const Vec3 local(x, y, (enginePoint(front->surface, x, y) - plate.position).dot(w));
            EXPECT_LE(nearestVertex(derived->solid, apply(frontTrace->transform, local)), 1e-9) << x << " " << y;
        }
}

TEST(LumaFabrication, BothWorkflowsFollowTheProjectsOptions)
{
    LumaForgeService service;
    ok(service.call("project.new", {{"name", "Options"}}));
    shapePlate(service, bumpField(17, 13, 0.0012, 0.0), nullptr);
    LumaProject p = service.project();

    p.fabrication.workflow = "negative-mold";
    p.fabrication.advanced = {{"subdivisions", 1}};
    auto coarse = generateGeometry(p);
    ASSERT_TRUE(coarse) << coarse.message();
    p.fabrication.advanced = {{"subdivisions", 4}, {"shrinkage", 0.01}, {"moldWall", 0.008}};
    auto fine = generateGeometry(p);
    ASSERT_TRUE(fine) << fine.message();
    EXPECT_EQ(fine.value().options.subdivisions, 4);
    EXPECT_GT(fine.value().result.find("mold")->mesh.triangles, 4 * coarse.value().result.find("mold")->mesh.triangles / 2);
    EXPECT_NEAR(fine.value().result.scale, 1.0 / 0.99, 1e-12);
    EXPECT_NE(json(fine.value().result.intendedChanges).dump().find("Shrinkage"), std::string::npos);
    EXPECT_TRUE(fine.value().result.geometryValid());
    // Finer meshes follow the surface more closely between the design's samples.
    auto deviation = [](const GeneratedGeometry& g) {
        double worst = 0;
        for (const auto& t : g.result.find("optic")->surfaces)
            worst = std::max(worst, t.samplingDeviation);
        return worst;
    };
    EXPECT_LT(deviation(fine.value()), deviation(coarse.value()));

    p.fabrication.workflow = "positive-master";
    p.fabrication.advanced = {{"registrationKeys", true}, {"moldBox", true}};
    auto master = generateGeometry(p);
    ASSERT_TRUE(master) << master.message();
    EXPECT_EQ(roles(master.value().result), (std::set<std::string>{"optic", "master", "mold-box"}));
    EXPECT_TRUE(master.value().result.geometryValid());
    EXPECT_TRUE(master.value().result.figures.contains("siliconeVolume"));

    // Overrides from the caller, and refusals.
    auto overridden = generateGeometry(p, {{"workflow", "negative-mold"}, {"options", {{"coverPosts", false}}}});
    ASSERT_TRUE(overridden) << overridden.message();
    EXPECT_EQ(overridden.value().result.workflow, "negative-mold");
    EXPECT_FALSE(overridden.value().options.coverPosts);
    EXPECT_FALSE(generateGeometry(p, {{"options", {{"noSuchOption", 1}}}}));
    EXPECT_FALSE(generateGeometry(p, {{"workflow", "carve-it"}}));
    EXPECT_FALSE(generateGeometry(p, {{"component", "nothing"}}));

    // A mirror is not a refractive plate: refused with the reason.
    LumaProject mirror = LumaProject::create("Mirror");
    mirror.projection.preset = "reflective";
    mirror.design.material = "aluminium";
    auto refused = fabricationSource(mirror);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("mirror"), std::string::npos) << refused.message();
}

TEST(LumaFabrication, AnExportIsWrittenReadBackAndRecordedInTheProject)
{
    FabricationTempDir dir;
    LumaForgeService service;
    ok(service.call("project.new", {{"name", "Lumen Mark"}}));
    shapePlate(service, bumpField(9, 9, 0.0006, 0.0002), nullptr);
    ok(service.call("workflow.update", {{"stage", 6}, {"settings", {{"workflow", "negative-mold"}}}}));
    auto g = service.generateGeometry();
    ASSERT_TRUE(g) << g.message();

    ExportRequest request;
    request.directory = (dir.path / "out").string();
    request.formats = {"stl-binary", "stl-ascii", "obj", "ply", "3mf", "step"};
    auto entry = service.recordExport(g.value(), request);
    ASSERT_TRUE(entry) << entry.message();
    const json& e = entry.value();
    EXPECT_EQ(e.value("workflow", std::string()), "negative-mold");
    EXPECT_FALSE(e.value("blank", true));
    EXPECT_TRUE(e.value("geometryValid", false));
    ASSERT_EQ(e["files"].size(), 2u * 6u + 1u);
    for (const json& f : e["files"]) {
        const fs::path path = dir.path / "out" / f.value("name", std::string());
        ASSERT_TRUE(fs::exists(path)) << path;
        EXPECT_EQ(fs::file_size(path), f.value("bytes", std::size_t(0))) << path;
        if (f.value("role", std::string()) == "report")
            continue;
        EXPECT_TRUE(f.value("readBack", false));
        // Read the file from disk independently: the same closed solid.
        const auto format = fab::meshFormatFromId(f.value("format", std::string()));
        ASSERT_TRUE(format);
        auto solids = fab::readMeshFile(path, *format);
        ASSERT_TRUE(solids) << solids.message();
        ASSERT_EQ(solids.value().size(), 1u);
        fab::ValidationOptions v;
        v.weldTolerance = *format == fab::MeshFormat::StlBinary ? 1e-8 : 1e-10;
        const fab::MeshReport r = fab::validateSolid(solids.value().front(), v);
        EXPECT_TRUE(r.valid()) << path << " " << r.toJson().dump();
        const fab::DerivedSolid* original = g.value().result.find(f.value("role", std::string()));
        ASSERT_NE(original, nullptr);
        EXPECT_NEAR(r.volume, original->mesh.volume, 1e-6 * original->mesh.volume) << path;
    }
    // The report on disk and in the project.
    std::ifstream in(dir.path / "out" / "lumen-mark-fabrication-report.json");
    std::stringstream text;
    text << in.rdbuf();
    const json report = json::parse(text.str());
    EXPECT_EQ(report.value("format", std::string()), "resonant.fabrication-report");
    EXPECT_EQ(report["export"]["files"].size(), 12u);
    EXPECT_NE(report.dump().find("The optical design is authoritative"), std::string::npos) << report.value("statement", std::string());
    const json fromProject = ok(service.call("fabrication.report"));
    EXPECT_EQ(fromProject, report);
    ASSERT_EQ(service.project().exports.size(), 1u);
    EXPECT_TRUE(service.modified());

    // Step 6 is complete with an export of a design (not of the blank).
    const WorkflowStatus status = evaluateWorkflow(service.project());
    EXPECT_TRUE(status.stages[5].complete);
    EXPECT_NE(status.stages[5].summary.find("designed optic"), std::string::npos) << status.stages[5].summary;

    // Saved and opened again: the export and its report are kept.
    const std::string saved = (dir.path / "mark.lumaforge").string();
    ok(service.call("project.save", {{"path", saved}}));
    LumaForgeService reopened;
    ok(reopened.call("project.open", {{"path", saved}}));
    EXPECT_EQ(ok(reopened.call("fabrication.exports")).size(), 1u);
    EXPECT_EQ(ok(reopened.call("fabrication.report")), report);

    // Geometry from an earlier design is not exported.
    shapePlate(service, bumpField(9, 9, 0.0003, 0.0), nullptr);
    auto stale = service.recordExport(g.value(), request);
    ASSERT_FALSE(stale);
    EXPECT_NE(stale.message().find("generate it again"), std::string::npos);
}

TEST(LumaFabrication, TheServiceOperationsGenerateExportAndRefuseWithReasons)
{
    FabricationTempDir dir;
    LumaForgeService service;
    EXPECT_EQ(service.call("fabrication.generate")["error"]["code"], "failed-precondition");
    ok(service.call("project.new", {{"name", "Service"}}));
    EXPECT_TRUE(ok(service.call("capabilities.get")).value("geometryGeneration", false));

    const json options = ok(service.call("fabrication.options"));
    EXPECT_EQ(options["workflows"], json({"negative-mold", "positive-master"}));
    EXPECT_EQ(options["formats"].size(), 6u);
    EXPECT_EQ(options["options"].value("workflow", std::string()), "negative-mold");
    EXPECT_TRUE(options["defaults"].contains("subdivisions"));

    // Advanced settings are checked when they are set.
    EXPECT_EQ(service.call("workflow.update", {{"stage", 6}, {"settings", {{"advanced", {{"noSuchOption", 1}}}}}})["error"]["code"],
              "invalid-argument");
    EXPECT_EQ(service.call("workflow.update", {{"stage", 6}, {"settings", {{"advanced", {{"workflow", "positive-master"}}}}}})["error"]["code"],
              "invalid-argument");
    EXPECT_EQ(service.call("workflow.update", {{"stage", 6}, {"settings", {{"advanced", {{"subdivisions", 0}}}}}})["error"]["code"],
              "invalid-argument");
    ok(service.call("workflow.update", {{"stage", 6}, {"settings", {{"workflow", "positive-master"}, {"advanced", {{"subdivisions", 3}}}}}}));

    const json summary = ok(service.call("fabrication.generate"));
    EXPECT_EQ(summary.value("workflow", std::string()), "positive-master");
    EXPECT_TRUE(summary.value("blank", false));
    EXPECT_TRUE(summary.value("geometryValid", false));
    EXPECT_EQ(summary["options"].value("subdivisions", 0), 3);
    EXPECT_FALSE(summary["solids"].empty());
    EXPECT_FALSE(summary.contains("triangles")) << "the summary carries no mesh";

    EXPECT_EQ(service.call("fabrication.report")["error"]["code"], "not-found");
    EXPECT_EQ(service.call("fabrication.export")["error"]["code"], "invalid-argument");
    EXPECT_EQ(service.call("fabrication.export", {{"directory", dir.path.string()}, {"formats", {"dwg"}}})["error"]["code"],
              "failed-precondition");
    const json exported = ok(service.call("fabrication.export", {{"directory", dir.path.string()}, {"formats", {"3mf", "step"}}, {"baseName", "Blank Try"}}));
    EXPECT_TRUE(exported["export"].value("blank", false));
    EXPECT_TRUE(fs::exists(dir.path / "blank-try-master.3mf"));
    EXPECT_TRUE(fs::exists(dir.path / "blank-try-master.step"));
    EXPECT_TRUE(fs::exists(dir.path / "blank-try-fabrication-report.json"));
    EXPECT_EQ(ok(service.call("fabrication.exports")).size(), 1u);
    // An export of the blank is kept, but does not complete step 6.
    const WorkflowStatus status = evaluateWorkflow(service.project());
    EXPECT_FALSE(status.stages[5].complete);
    EXPECT_NE(status.stages[5].summary.find("unshaped blank"), std::string::npos) << status.stages[5].summary;
}
