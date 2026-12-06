// src/core/fabrication: solids, validation, export and the two fabrication workflows
// (REQ-CHAT-20261206-017, RES-LUMA-015).
#include "fabrication/FabricationGeometry.h"
#include "fabrication/MeshExport.h"
#include "fabrication/MeshValidation.h"
#include "fabrication/ReliefSolid.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <limits>

using namespace resonant;
using namespace resonant::fabrication;

namespace {

constexpr double kPi = 3.14159265358979323846;

NamedSolid cube(const Vec3& lo, const Vec3& hi, const std::string& name = "cube")
{
    ReliefGrid g;
    g.xs = {lo.x(), hi.x()};
    g.ys = {lo.y(), hi.y()};
    g.base = lo.z();
    g.fill(ReliefGrid::Cell::Flat, hi.z());
    auto s = buildRelief(g, name);
    EXPECT_TRUE(s) << s.message();
    return s.take();
}

// The heights where the vertical line through (x, y) meets the solid (brute force).
std::vector<double> probe(const NamedSolid& s, double x, double y)
{
    std::vector<double> out;
    for (const auto& t : s.triangles) {
        const Vec3 &a = s.positions[t[0]], &b = s.positions[t[1]], &c = s.positions[t[2]];
        const double d = (b.x() - a.x()) * (c.y() - a.y()) - (c.x() - a.x()) * (b.y() - a.y());
        if (std::abs(d) < 1e-20)
            continue;
        const double u = ((x - a.x()) * (c.y() - a.y()) - (c.x() - a.x()) * (y - a.y())) / d;
        const double v = ((b.x() - a.x()) * (y - a.y()) - (x - a.x()) * (b.y() - a.y())) / d;
        if (u >= -1e-9 && v >= -1e-9 && u + v <= 1 + 1e-9)
            out.push_back(a.z() + u * (b.z() - a.z()) + v * (c.z() - a.z()));
    }
    return out;
}

double nearest(const std::vector<double>& v, double z)
{
    double best = std::numeric_limits<double>::infinity();
    for (double h : v)
        best = std::min(best, std::abs(h - z));
    return best;
}

// A 60 mm x 40 mm plate, 6 mm thick, its front a smooth bump with a tilt (so a wrong flip shows).
PlateOptic bumpOptic(bool frontShaped = true, bool backShaped = false, int nx = 17, int ny = 13)
{
    PlateOptic o;
    o.name = "test-optic";
    o.width = 0.06;
    o.height = 0.04;
    o.thickness = 0.006;
    const double w = o.width, h = o.height;
    const HeightFunction bump = [w, h](double x, double y) {
        return 0.001 * std::cos(kPi * x / w) * std::cos(kPi * y / h) + 0.0004 * x / w + 0.0002 * y / h;
    };
    o.front.nx = o.back.nx = nx;
    o.front.ny = o.back.ny = ny;
    if (frontShaped) {
        o.front.height = bump;
        o.front.flat = false;
    }
    if (backShaped) {
        o.back.height = [w, h](double x, double y) { return 0.0006 * std::cos(kPi * x / w) * std::cos(kPi * y / h) - 0.0003 * y / h; };
        o.back.flat = false;
    }
    return o;
}

}  // namespace

TEST(FabricationSolids, AReliefIsClosedAndItsVolumeIsItsColumns)
{
    ReliefGrid g;
    g.xs = {0.0, 0.01, 0.02, 0.03};
    g.ys = {0.0, 0.01, 0.02, 0.03};
    g.base = 0.0;
    g.fill(ReliefGrid::Cell::Flat, 0.005);
    g.set(1, 0, ReliefGrid::Cell::Surface);
    g.set(0, 2, ReliefGrid::Cell::Empty);
    g.set(2, 1, ReliefGrid::Cell::Flat, 0.008);
    g.surface = [](double x, double y) { return 0.001 + 10.0 * x * y; };
    auto s = buildRelief(g, "relief");
    ASSERT_TRUE(s) << s.message();
    const MeshReport r = validateSolid(s.value());
    EXPECT_TRUE(r.valid()) << nlohmann::json(r.problems()).dump();
    EXPECT_EQ(r.shells, 1u);
    EXPECT_EQ(r.selfIntersections, 0u);
    // The columns: six flat cells at 5 mm, one at 8 mm, the surface cell as its two triangles.
    const double a = 1e-4;
    const auto f = [&](double x, double y) { return g.surface(x, y); };
    const double surfaceCell =
        a / 2 * (f(0.01, 0) + f(0.02, 0) + f(0.02, 0.01)) / 3 + a / 2 * (f(0.01, 0) + f(0.02, 0.01) + f(0.01, 0.01)) / 3;
    EXPECT_NEAR(r.volume, 6 * a * 0.005 + a * 0.008 + surfaceCell, 1e-15);
    // The surface's values at the nodes are vertices.
    for (double x : {0.01, 0.02})
        for (double y : {0.0, 0.01})
            EXPECT_LT(nearest(probe(s.value(), x, y), f(x, y)), 1e-15);
}

TEST(FabricationSolids, CrossingTopsAndBadGridsAreRefused)
{
    ReliefGrid g;
    g.xs = {0.0, 0.01, 0.02};
    g.ys = {0.0, 0.01};
    g.fill(ReliefGrid::Cell::Flat, 0.005);
    // Along the shared edge x = 0.01 the surface rises from 2 mm to 12 mm through the flat 5 mm.
    g.set(1, 0, ReliefGrid::Cell::Surface);
    g.surface = [](double, double y) { return 0.002 + y; };
    auto c = buildRelief(g, "cross");
    ASSERT_FALSE(c);
    EXPECT_NE(c.message().find("cross"), std::string::npos);
    ReliefGrid bad = g;
    bad.xs = {0.0, 0.0, 0.02};
    EXPECT_FALSE(buildRelief(bad, "bad"));
    ReliefGrid empty = g;
    empty.fill(ReliefGrid::Cell::Empty);
    EXPECT_FALSE(buildRelief(empty, "empty"));
    ReliefGrid low = g;
    low.fill(ReliefGrid::Cell::Flat, 0.0);
    EXPECT_FALSE(buildRelief(low, "low"));
    // Two cells meeting only at a corner: four walls on one edge.
    ReliefGrid diagonal;
    diagonal.xs = {0.0, 0.01, 0.02};
    diagonal.ys = {0.0, 0.01, 0.02};
    diagonal.fill(ReliefGrid::Cell::Empty);
    diagonal.set(0, 0, ReliefGrid::Cell::Flat, 0.005);
    diagonal.set(1, 1, ReliefGrid::Cell::Flat, 0.005);
    auto d = buildRelief(diagonal, "diagonal");
    ASSERT_FALSE(d);
    EXPECT_NE(d.message().find("manifold"), std::string::npos);
}

TEST(FabricationSolids, ASlabJoinsTwoFacesSampledOnDifferentGrids)
{
    SlabFace top{evenLines(-0.02, 0.02, 12), evenLines(-0.01, 0.01, 6), [](double x, double y) { return 0.004 + 2.0 * x * x + 0.1 * y; }};
    SlabFace bottom{evenLines(-0.02, 0.02, 3), evenLines(-0.01, 0.01, 2), [](double, double) { return -0.001; }};
    auto s = buildSlab(top, bottom, "slab");
    ASSERT_TRUE(s) << s.message();
    const MeshReport r = validateSolid(s.value());
    EXPECT_TRUE(r.valid()) << nlohmann::json(r.problems()).dump();
    // Volume: the integral of (top - bottom) over 40 x 20 mm, up to the facets' chord (2 x^2 is
    // curved along x: 12 cells).
    const double exact = 0.04 * 0.02 * 0.005 + 2.0 * 0.02 * (2 * 0.02 * 0.02 * 0.02 / 3);
    EXPECT_NEAR(r.volume, exact, 2e-3 * exact);
    SlabFace crossing = bottom;
    crossing.height = [](double, double) { return 0.01; };
    EXPECT_FALSE(buildSlab(top, crossing, "crossing"));
}

TEST(FabricationValidation, OpenMisorientedNonManifoldAndSelfIntersectingMeshesAreFound)
{
    const NamedSolid good = cube(Vec3(0, 0, 0), Vec3(0.01, 0.02, 0.03));
    const MeshReport ok = validateSolid(good);
    EXPECT_TRUE(ok.valid());
    EXPECT_NEAR(ok.volume, 0.01 * 0.02 * 0.03, 1e-15);
    EXPECT_EQ(ok.triangles, 12u);
    EXPECT_EQ(ok.vertices, 8u);

    NamedSolid open = good;
    open.triangles.pop_back();
    const MeshReport o = validateSolid(open);
    EXPECT_FALSE(o.closed());
    EXPECT_EQ(o.boundaryEdges, 3u);

    NamedSolid flipped = good;
    std::swap(flipped.triangles[0][1], flipped.triangles[0][2]);
    const MeshReport f = validateSolid(flipped);
    EXPECT_GT(f.misorientedEdges, 0u);
    EXPECT_FALSE(f.valid());

    NamedSolid inverted = good;
    for (auto& t : inverted.triangles)
        std::swap(t[1], t[2]);
    const MeshReport inv = validateSolid(inverted);
    EXPECT_TRUE(inv.closed());
    EXPECT_LT(inv.volume, 0);
    EXPECT_FALSE(inv.valid());

    NamedSolid doubled = good;
    doubled.triangles.push_back(good.triangles[0]);
    EXPECT_GT(validateSolid(doubled).nonManifoldEdges, 0u);

    // Two overlapping boxes in one solid: closed and manifold, but crossing.
    NamedSolid two = good;
    const NamedSolid other = cube(Vec3(0.005, 0.005, 0.005), Vec3(0.02, 0.03, 0.04));
    const auto offset = std::uint32_t(two.positions.size());
    two.positions.insert(two.positions.end(), other.positions.begin(), other.positions.end());
    for (auto t : other.triangles)
        two.triangles.push_back({t[0] + offset, t[1] + offset, t[2] + offset});
    const MeshReport x = validateSolid(two);
    EXPECT_TRUE(x.closed());
    EXPECT_EQ(x.shells, 2u);
    EXPECT_GT(x.selfIntersections, 0u);
    EXPECT_FALSE(x.valid());
    // Apart, they are two valid shells.
    NamedSolid apart = good;
    const NamedSolid far = cube(Vec3(0.05, 0, 0), Vec3(0.06, 0.01, 0.01));
    const auto o2 = std::uint32_t(apart.positions.size());
    apart.positions.insert(apart.positions.end(), far.positions.begin(), far.positions.end());
    for (auto t : far.triangles)
        apart.triangles.push_back({t[0] + o2, t[1] + o2, t[2] + o2});
    const MeshReport y = validateSolid(apart);
    EXPECT_TRUE(y.valid());
    EXPECT_EQ(y.shells, 2u);
}

TEST(FabricationExport, EveryFormatReadsBackAsTheSameClosedSolid)
{
    auto optic = bumpOptic();
    FabricationOptions options;
    options.subdivisions = 1;
    auto result = generateFabrication(optic, options);
    ASSERT_TRUE(result) << result.message();
    const NamedSolid& mold = result.value().find("mold")->solid;
    const MeshReport original = validateSolid(mold);
    ASSERT_TRUE(original.valid());
    const auto dir = std::filesystem::path(testing::TempDir()) / "resonant-fabrication-export";
    std::filesystem::create_directories(dir);
    for (const MeshFormatInfo& f : meshFormats()) {
        SCOPED_TRACE(f.id);
        const auto path = dir / ("mold-" + f.id + "." + f.extension);
        ExportHeader header;
        header.title = "test mold";
        ASSERT_TRUE(writeMeshFile(path, {mold}, f.format, header));
        auto back = readMeshFile(path, f.format);
        ASSERT_TRUE(back) << back.message();
        ASSERT_EQ(back.value().size(), 1u);
        const NamedSolid& s = back.value().front();
        EXPECT_EQ(s.triangles.size(), mold.triangles.size());
        if (f.format != MeshFormat::StlBinary) {
            EXPECT_EQ(s.name, mold.name);
        }
        // Binary STL holds 32-bit floats in millimetres; the others 10 significant digits.
        ValidationOptions v;
        v.weldTolerance = f.format == MeshFormat::StlBinary ? 1e-8 : 1e-10;
        const MeshReport r = validateSolid(s, v);
        EXPECT_TRUE(r.valid()) << nlohmann::json(r.problems()).dump();
        EXPECT_EQ(r.vertices, original.vertices);
        EXPECT_NEAR(r.volume, original.volume, (f.format == MeshFormat::StlBinary ? 1e-6 : 1e-9) * original.volume);
        EXPECT_NEAR((r.max - original.max).norm(), 0.0, 1e-8);
    }
    // Several solids in one file keep their names (ASCII STL, OBJ, 3MF, STEP).
    const NamedSolid a = cube(Vec3(0, 0, 0), Vec3(0.01, 0.01, 0.01), "first"), b = cube(Vec3(0.02, 0, 0), Vec3(0.03, 0.01, 0.01), "second");
    for (MeshFormat f : {MeshFormat::StlAscii, MeshFormat::Obj, MeshFormat::ThreeMf, MeshFormat::Step}) {
        auto bytes = writeMesh({a, b}, f);
        ASSERT_TRUE(bytes);
        auto back = readMesh(bytes.value(), f);
        ASSERT_TRUE(back) << back.message();
        ASSERT_EQ(back.value().size(), 2u);
        EXPECT_EQ(back.value()[0].name, "first");
        EXPECT_EQ(back.value()[1].name, "second");
    }
    // 3MF is a ZIP holding the core model in millimetres.
    auto three = writeMesh({a}, MeshFormat::ThreeMf);
    ASSERT_TRUE(three);
    EXPECT_EQ(three.value().substr(0, 2), "PK");
    EXPECT_FALSE(writeMesh({}, MeshFormat::Obj));
    NamedSolid broken = a;
    broken.triangles.push_back({0, 1, 99});
    EXPECT_FALSE(writeMesh({broken}, MeshFormat::StlBinary));
    std::filesystem::remove_all(dir);
}

TEST(FabricationWorkflows, TheNegativeMoldCarriesTheOpticsFaceExactlyAtItsSamples)
{
    const PlateOptic optic = bumpOptic();
    FabricationOptions options;
    options.subdivisions = 2;
    auto result = generateFabrication(optic, options);
    ASSERT_TRUE(result) << result.message();
    const FabricationResult& r = result.value();
    ASSERT_EQ(r.solids.size(), 2u);
    EXPECT_TRUE(r.geometryValid()) << nlohmann::json(r.geometryWarnings).dump();
    const DerivedSolid& mold = *r.find("mold");
    const DerivedSolid& positive = *r.find("optic");
    EXPECT_TRUE(mold.mesh.valid());
    EXPECT_TRUE(positive.mesh.valid());
    EXPECT_EQ(mold.mesh.selfIntersections, 0u);

    // The traceability: every design sample of the front face found, at zero deviation.
    ASSERT_EQ(mold.surfaces.size(), 1u);
    const SurfaceTrace& t = mold.surfaces.front();
    EXPECT_EQ(t.face, "front");
    EXPECT_EQ(t.nodes, 17u * 13u);
    EXPECT_EQ(t.nodesFound, t.nodes);
    EXPECT_LT(t.nodeDeviation, 1e-12);
    EXPECT_EQ(t.samplesFound, t.samples);
    EXPECT_GT(t.samplingDeviation, 0.0);
    // Independently of the placement used to build it: the front face faces down, turned over
    // about x (mold y = -plate y); the floor's lowest point sits on the 4 mm base.
    // The lowest point of the floor is the front's highest over the mesh's lines (2 per design cell).
    double frontMax = -1;
    for (double y : evenLines(-0.02, 0.02, 24))
        for (double x : evenLines(-0.03, 0.03, 32))
            frontMax = std::max(frontMax, optic.front.at(x, y));
    for (const auto& [x, y] : std::vector<std::pair<double, double>>{{0.0, 0.0}, {0.0075, 0.005}, {-0.0225, 0.01}, {0.015, -0.015}}) {
        const double expected = options.moldBase + (frontMax - optic.front.at(x, -y));
        EXPECT_LT(nearest(probe(mold.solid, x, y), expected), 1e-12) << x << ", " << y;
    }
    // The resin's surface: the back face, flat, at the fill level = base + the optic's full thickness.
    const double fill = r.figures["fillLevel"].get<double>();
    EXPECT_NEAR(fill, options.moldBase + frontMax + optic.thickness, 1e-12);
    // Mold volume: the block, less the cavity (the optic's volume), less the channels, plus the posts.
    const auto size = r.figures["moldSize"];
    const double outX = size[0].get<double>() / 2, outY = size[1].get<double>() / 2;
    const double channels = 2 * (outX - 0.03) * options.channelWidth * options.channelDepth;
    const double posts = 4 * options.postSize * options.postSize * options.postHeight;
    const double expectedVolume = 4 * outX * outY * fill - positive.mesh.volume - channels + posts;
    EXPECT_NEAR(mold.mesh.volume, expectedVolume, 2e-4 * expectedVolume);
    EXPECT_NEAR(r.figures["resinVolume"].get<double>(), positive.mesh.volume, 1e-15);
    // The positive optic: both faces traced, at zero deviation at the samples.
    ASSERT_EQ(positive.surfaces.size(), 2u);
    for (const auto& s : positive.surfaces) {
        EXPECT_EQ(s.nodesFound, s.nodes);
        EXPECT_LT(s.nodeDeviation, 1e-12);
    }
    EXPECT_EQ(r.steps.size(), 4u);
    EXPECT_FALSE(r.surfaceWarnings.empty());
    EXPECT_NE(r.surfaceWarnings.back().find("not an optically adequate surface"), std::string::npos);
}

TEST(FabricationWorkflows, FinerMeshesFollowTheDesignSurfaceMoreCloselyAndCoarseOnesAreReported)
{
    const PlateOptic optic = bumpOptic(true, false, 9, 7);
    FabricationOptions coarse;
    coarse.subdivisions = 1;
    coarse.checkSelfIntersections = false;
    FabricationOptions fine = coarse;
    fine.subdivisions = 4;
    auto a = generateFabrication(optic, coarse);
    auto b = generateFabrication(optic, fine);
    ASSERT_TRUE(a && b);
    const double da = a.value().find("mold")->surfaces[0].samplingDeviation, db = b.value().find("mold")->surfaces[0].samplingDeviation;
    // The chord error of a smooth surface falls as the square of the cell size: 16 times here.
    EXPECT_LT(db, da / 8);
    EXPECT_GT(da, coarse.surfaceTolerance);
    bool reported = false;
    for (const auto& w : a.value().surfaceWarnings)
        reported = reported || w.find("resolution is insufficient") != std::string::npos;
    EXPECT_TRUE(reported);
}

TEST(FabricationWorkflows, TheMoldTurnsTheShapedFaceDownAndRefusesTwoShapedFaces)
{
    // Back shaped: no turn, the back face is the floor.
    auto back = generateFabrication(bumpOptic(false, true), {});
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().find("mold")->surfaces[0].face, "back");
    EXPECT_EQ(back.value().find("mold")->surfaces[0].transform[1][1], 1.0);
    auto front = generateFabrication(bumpOptic(true, false), {});
    ASSERT_TRUE(front);
    EXPECT_EQ(front.value().find("mold")->surfaces[0].transform[1][1], -1.0);
    // Two shaped faces: a one-part mold cannot hold them; the reason names the alternative.
    auto both = generateFabrication(bumpOptic(true, true), {});
    ASSERT_FALSE(both);
    EXPECT_NE(both.message().find("positive-master"), std::string::npos);
    // A flat blank still makes a mold (a flat cavity).
    auto blank = generateFabrication(bumpOptic(false, false), {});
    ASSERT_TRUE(blank) << blank.message();
    EXPECT_TRUE(blank.value().geometryValid());
}

TEST(FabricationWorkflows, ThePositiveMasterStandsOnItsBaseInsideItsMoldBox)
{
    const PlateOptic optic = bumpOptic();
    FabricationOptions o;
    o.workflow = "positive-master";
    o.registrationKeys = true;
    o.checkSelfIntersections = true;
    auto result = generateFabrication(optic, o);
    ASSERT_TRUE(result) << result.message();
    const FabricationResult& r = result.value();
    EXPECT_TRUE(r.geometryValid()) << nlohmann::json(r.geometryWarnings).dump();
    const DerivedSolid& master = *r.find("master");
    const DerivedSolid& box = *r.find("mold-box");
    const DerivedSolid& positive = *r.find("optic");
    ASSERT_EQ(master.surfaces.size(), 1u);
    EXPECT_EQ(master.surfaces[0].face, "front");
    EXPECT_EQ(master.surfaces[0].nodesFound, master.surfaces[0].nodes);
    EXPECT_LT(master.surfaces[0].nodeDeviation, 1e-12);
    // The master's volume: the optic standing on the support base, plus four keys.
    const double base = (0.06 + 2 * o.supportMargin) * (0.04 + 2 * o.supportMargin) * o.supportThickness;
    const double keys = 4 * o.keySize * o.keySize * o.keyHeight;
    EXPECT_NEAR(master.mesh.volume, positive.mesh.volume + base + keys, 1e-4 * master.mesh.volume);
    // The mold box: a tray whose rim is boxCover above the master's top.
    EXPECT_TRUE(box.mesh.valid());
    EXPECT_NEAR(box.mesh.max.z(), o.boxFloor + master.mesh.max.z() + o.boxCover, 1e-12);
    const auto interior = r.figures["moldBoxInterior"];
    const double silicone = interior[0].get<double>() * interior[1].get<double>() * interior[2].get<double>() - master.mesh.volume;
    EXPECT_NEAR(r.figures["siliconeVolume"].get<double>(), silicone, 1e-12);

    // Two shaped faces: the master is the optic itself, with a parting plate at its mid-plane.
    auto both = generateFabrication(bumpOptic(true, true), o);
    ASSERT_TRUE(both) << both.message();
    EXPECT_TRUE(both.value().geometryValid()) << nlohmann::json(both.value().geometryWarnings).dump();
    ASSERT_NE(both.value().find("parting-plate"), nullptr);
    EXPECT_EQ(both.value().find("master")->surfaces.size(), 2u);
    EXPECT_TRUE(both.value().figures.contains("partingPlaneHeight"));
}

TEST(FabricationWorkflows, ShrinkageScalesTheMoldNotTheOpticAndIsListed)
{
    const PlateOptic optic = bumpOptic();
    FabricationOptions o;
    o.shrinkage = 0.02;
    o.checkSelfIntersections = false;
    auto result = generateFabrication(optic, o);
    ASSERT_TRUE(result) << result.message();
    const double k = 1.0 / 0.98;
    EXPECT_NEAR(result.value().scale, k, 1e-12);
    ASSERT_EQ(result.value().intendedChanges.size(), 1u);
    EXPECT_NE(result.value().intendedChanges[0].find("Shrinkage"), std::string::npos);
    const DerivedSolid& positive = *result.value().find("optic");
    EXPECT_NEAR(positive.mesh.max.x() - positive.mesh.min.x(), 0.06, 1e-12);
    const DerivedSolid& mold = *result.value().find("mold");
    EXPECT_NEAR(mold.surfaces[0].transform[0][0], k, 1e-12);
    EXPECT_LT(mold.surfaces[0].nodeDeviation, 1e-12);
    EXPECT_NEAR(result.value().figures["resinVolume"].get<double>(), positive.mesh.volume * k * k * k, 1e-15);
}

TEST(FabricationWorkflows, TheReportAndTheOptionsSayWhatWasDone)
{
    const PlateOptic optic = bumpOptic();
    auto result = generateFabrication(optic, {});
    ASSERT_TRUE(result);
    const nlohmann::json report = result.value().report(optic, {}, "2026-12-06T00:00:00Z");
    EXPECT_EQ(report["format"], "resonant.fabrication-report");
    EXPECT_EQ(report["version"], 1);
    EXPECT_TRUE(report["geometryValid"].get<bool>());
    EXPECT_EQ(report["solids"].size(), 2u);
    EXPECT_EQ(report["solids"][1]["opticalSurfaces"][0]["face"], "front");
    EXPECT_TRUE(report["solids"][1]["opticalSurfaces"][0]["withinTolerance"].is_boolean());
    EXPECT_NE(report["statement"].get<std::string>().find("authoritative"), std::string::npos);

    auto ok = FabricationOptions::fromJson({{"workflow", "positive-master"}, {"subdivisions", 3}, {"moldWall", 0.008}}, {});
    ASSERT_TRUE(ok) << ok.message();
    EXPECT_EQ(ok.value().subdivisions, 3);
    EXPECT_FALSE(FabricationOptions::fromJson({{"wall", 0.008}}, {}));
    EXPECT_FALSE(FabricationOptions::fromJson({{"subdivisions", 0}}, {}));
    EXPECT_FALSE(FabricationOptions::fromJson({{"subdivisions", 2.5}}, {}));
    EXPECT_FALSE(FabricationOptions::fromJson({{"moldBase", -0.001}}, {}));
    EXPECT_FALSE(FabricationOptions::fromJson({{"workflow", "carve"}}, {}));
    PlateOptic thin = optic;
    thin.thickness = 0.0005;  // the bump makes the faces cross
    thin.back.height = [](double, double) { return 0.0; };
    thin.front.height = [](double, double) { return -0.001; };
    EXPECT_FALSE(generateFabrication(thin, {}));
}

TEST(FabricationWorkflows, SteepCavitiesAndThinFeaturesAreWarnedAbout)
{
    PlateOptic steep = bumpOptic(true, false, 33, 13);
    const double w = steep.width;
    steep.front.height = [w](double x, double) { return 0.006 * std::sin(12 * kPi * x / w); };  // up to 77 degrees
    FabricationOptions o;
    o.moldWall = 0.0015;
    o.checkSelfIntersections = false;
    steep.thickness = 0.016;
    auto r = generateFabrication(steep, o);
    ASSERT_TRUE(r) << r.message();
    bool slope = false, wall = false;
    for (const auto& m : r.value().geometryWarnings) {
        slope = slope || m.find("steep") != std::string::npos;
        wall = wall || m.find("rim") != std::string::npos;
    }
    EXPECT_TRUE(slope);
    EXPECT_TRUE(wall);
}
