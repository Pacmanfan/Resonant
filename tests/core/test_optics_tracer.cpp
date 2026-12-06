// The forward tracer (REQ-CHAT-20261206-002, RES-COPT-003, RES-COPT-005, RES-COPT-006): closed
// forms for irradiance and transmission, a ledger that closes, determinism for any number of
// threads, and the scene format.
#include "optics/Interface.h"
#include "optics/OpticsJob.h"
#include "optics/Tracer.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::optics;
using nlohmann::json;

namespace {
constexpr double kPi = 3.14159265358979323846;

json screen(double z, double size, int cells, bool absorbs = true)
{
    return {{"id", "screen"},
            {"surface", {{"shape", "plane"}, {"center", {0, 0, z}}, {"normal", {0, 0, -1}}, {"up", {0, 1, 0}}, {"width", size}, {"height", size}}},
            {"nx", cells},
            {"ny", cells},
            {"absorbs", absorbs}};
}

json beam(double size, double power = 1.0, double wavelength = 550e-9)
{
    return {{"id", "beam"},
            {"kind", "directional"},
            {"power", power},
            {"spectrum", wavelength},
            {"position", {0, 0, -0.1}},
            {"direction", {0, 0, 1}},
            {"aperture", {{"shape", "rectangle"}, {"width", size}, {"height", size}}}};
}

CompiledScene compiled(const json& j)
{
    auto scene = OpticalScene::fromJson(j);
    EXPECT_TRUE(scene) << scene.message();
    auto c = compile(scene.value());
    EXPECT_TRUE(c) << c.message();
    return c.take();
}

void expectClosed(const EnergyLedger& l)
{
    EXPECT_GT(l.incident, 0.0);
    EXPECT_NEAR(l.closure(), 0.0, 1e-12 * l.incident);
    for (double v : {l.escapedForward, l.escapedBackward, l.truncated, l.lost})
        EXPECT_GE(v, 0.0);
}
}  // namespace

TEST(OpticsTracer, AUniformBeamLightsTheScreenUniformly)
{
    const CompiledScene scene = compiled({{"ambient", "vacuum"},
                                          {"sources", {beam(0.1)}},
                                          {"targets", {screen(0.4, 0.1, 16)}},
                                          {"settings", {{"rays", 200000}, {"seed", 3}}}});
    const TraceResult r = trace(scene);
    const IrradianceMap* m = r.map("screen");
    ASSERT_NE(m, nullptr);
    EXPECT_NEAR(m->total(), 1.0, 1e-9);
    for (std::size_t c = 0; c < m->cells(); ++c)
        EXPECT_NEAR(m->irradiance(c), 100.0, 3.0) << c;  // 1 W over 0.01 m^2
    EXPECT_NEAR(m->mean(), 100.0, 1e-6);
    expectClosed(r.ledger);
    EXPECT_NEAR(r.ledger.onTarget.at("screen"), 1.0, 1e-9);
}

TEST(OpticsTracer, APointSourceFollowsTheInverseSquareAndCosineCubedLaws)
{
    // Isotropic, 4 pi W: 1 W/sr. A screen at h below: E = I cos^3(theta) / h^2, and the screen
    // takes I times its solid angle.
    const double h = 0.1, size = 0.4;
    json point = {{"id", "lamp"}, {"kind", "point"}, {"power", 4 * kPi}, {"position", {0, 0, 0}}, {"direction", {0, 0, 1}}};
    const CompiledScene scene = compiled({{"ambient", "vacuum"},
                                          {"sources", {point}},
                                          {"targets", {screen(h, size, 32)}},
                                          {"settings", {{"rays", 2000000}, {"seed", 5}}}});
    const TraceResult r = trace(scene);
    const IrradianceMap& m = *r.map("screen");
    const double a = size / 2;
    const double omega = 4 * std::atan(a * a / (h * std::sqrt(h * h + 2 * a * a)));
    EXPECT_NEAR(m.total(), omega, 3e-3 * omega);
    // Cell by cell, against the law integrated over the cell.
    double worst = 0;
    for (int j = 0; j < m.ny; ++j)
        for (int i = 0; i < m.nx; ++i) {
            double expected = 0;
            const double dx = size / m.nx;
            for (int b = 0; b < 4; ++b)
                for (int c = 0; c < 4; ++c) {
                    const double x = -a + (i + (c + 0.5) / 4) * dx, y = -a + (j + (b + 0.5) / 4) * dx;
                    const double cosT = h / std::sqrt(x * x + y * y + h * h);
                    expected += std::pow(cosT, 3) / (h * h) / 16;
                }
            const std::size_t cell = m.index(i, j);
            const double sigma = m.relativeError(cell);
            worst = std::max(worst, std::abs(m.irradiance(cell) / expected - 1) / std::max(sigma, 1e-3));
        }
    EXPECT_LT(worst, 5.0);  // every cell within five standard errors (quasi-random rays do better)
    expectClosed(r.ledger);
    EXPECT_NEAR(r.ledger.escapedForward + r.ledger.escapedBackward, 4 * kPi - m.total(), 1e-9);
}

TEST(OpticsTracer, AFlatPlateTransmitsWhatTheIncoherentSumOfItsReflectionsGives)
{
    // Normal incidence on a lossless slab: T = (1 - R) / (1 + R) = 2n / (n^2 + 1) with every
    // reflection followed.
    const double n = 1.5;
    const CompiledScene scene = compiled({{"ambient", "vacuum"},
                                          {"media", {{{"id", "glass"}, {"n", n}, {"k", 0.0}}}},
                                          {"elements", {{{"type", "plate"}, {"id", "slab"}, {"medium", "glass"}, {"center", {0, 0, 0.1}},
                                                         {"normal", {0, 0, 1}}, {"width", 0.2}, {"height", 0.2}, {"thickness", 0.01}}}},
                                          {"sources", {beam(0.05)}},
                                          {"targets", {screen(0.3, 0.2, 8)}},
                                          {"settings", {{"rays", 20000}, {"minRelativePower", 1e-12}, {"maxDepth", 60}}}});
    const TraceResult r = trace(scene);
    const double T = 2 * n / (n * n + 1);
    EXPECT_NEAR(r.ledger.onTarget.at("screen"), T, 1e-9);
    EXPECT_NEAR(r.ledger.escapedBackward, 1 - T, 1e-9);
    EXPECT_LT(r.ledger.truncated, 1e-10);
    EXPECT_DOUBLE_EQ(r.ledger.lost, 0.0);
    expectClosed(r.ledger);
    const InterfaceFlow& entry = r.ledger.interfaces.at("slab.back");  // the beam enters through the -w face
    EXPECT_NEAR(entry.reflected / entry.incident, 0.04, 1e-9);
}

TEST(OpticsTracer, TheLedgerClosesWithAbsorptionMetalAndTruncation)
{
    json scene = {{"ambient", "air"},
                  {"media", {{{"id", "tinted"}, {"n", 1.5}, {"k", 2e-7}}}},
                  {"elements",
                   {{{"type", "plate"}, {"id", "filter"}, {"medium", "tinted"}, {"center", {0, 0, 0.05}}, {"width", 0.2}, {"height", 0.2},
                     {"thickness", 0.01}},
                    {{"type", "mirror"}, {"id", "fold"}, {"coating", "aluminium"},
                     {"surface", {{"shape", "plane"}, {"center", {0, 0, 0.2}}, {"normal", {0.0, -std::sqrt(0.5), -std::sqrt(0.5)}}, {"width", 0.2},
                                  {"height", 0.3}}}},
                    {{"type", "absorber"}, {"id", "dump"},
                     {"surface", {{"shape", "plane"}, {"center", {0, -0.2, 0.2}}, {"normal", {0, 1, 0}}, {"width", 0.1}, {"height", 0.1}}}}}},
                  {"sources", {beam(0.04, 2.0)}},
                  {"targets", json::array()},
                  {"settings", {{"rays", 30000}, {"minRelativePower", 1e-3}}}};
    const TraceResult r = trace(compiled(scene));
    expectClosed(r.ledger);
    EXPECT_NEAR(r.ledger.incident, 2.0, 1e-12);
    EXPECT_GT(r.ledger.absorbedInMedium.at("tinted"), 0.0);
    EXPECT_GT(r.ledger.absorbedAtSurface.at("fold"), 0.0);
    EXPECT_GT(r.ledger.absorbedAtSurface.at("dump"), 1.5);
    EXPECT_GT(r.ledger.truncated, 0.0);
    // Beer-Lambert in the filter, a = exp(-4 pi k d / lambda) a pass: the entering power is
    // absorbed on the first pass and on the passes after one and two internal reflections (the
    // third is below the truncation threshold).
    const CompiledScene c = compiled(scene);
    const double nAir = c.media[0].index(550e-9).real();
    const double R = fresnel(1.0, nAir, 1.5).reflectance;
    const double a = std::exp(-4 * kPi * 2e-7 / 550e-9 * 0.01);
    const double entering = 2.0 * (1 - R);
    EXPECT_NEAR(r.ledger.absorbedInMedium.at("tinted"), entering * (1 - a) * (1 + a * R + a * a * R * R), 1e-9);
}

TEST(OpticsTracer, TotalInternalReflectionReflectsEverything)
{
    // Light inside glass meets a glass-to-air surface at 60 degrees (critical angle ~41 deg).
    json src = beam(0.01);
    src["direction"] = {std::sin(kPi / 3), 0.0, std::cos(kPi / 3)};
    src["position"] = {0, 0, -0.05};
    const TraceResult r = trace(compiled({{"ambient", "glass"},
                                           {"media", {{{"id", "glass"}, {"n", 1.5}, {"k", 0.0}}}},  // lossless
                                           {"elements",
                                            {{{"type", "surface"}, {"id", "face"}, {"front", "air"}, {"back", "glass"},
                                              {"surface", {{"shape", "plane"}, {"center", {0, 0, 0}}, {"width", 1.0}, {"height", 1.0}}}}}},
                                           {"sources", {src}},
                                           {"settings", {{"rays", 1000}}}}));
    const InterfaceFlow& f = r.ledger.interfaces.at("face");
    EXPECT_EQ(f.totalInternalReflections, 1000u);
    EXPECT_DOUBLE_EQ(f.transmitted, 0.0);
    EXPECT_NEAR(f.reflected, 1.0, 1e-12);
    EXPECT_NEAR(r.ledger.escapedForward, 1.0, 1e-12);  // reflected at 60 deg: still forward of the emitted direction
    expectClosed(r.ledger);
}

TEST(OpticsTracer, APlanoConvexLensFocusesAtItsBackFocalLength)
{
    // N-BK7, R = 51.5 mm on the light's side, flat back, 5 mm thick: f = R / (n - 1) and
    // BFL = f (1 - (n - 1) t / (n R)). A 2 mm beam keeps spherical aberration small.
    const double R = 0.0515, t = 0.005;
    const CompiledScene scene = compiled({{"ambient", "vacuum"},
                                          {"elements",
                                           {{{"type", "lens"}, {"id", "lens"}, {"medium", "n-bk7"}, {"center", {0, 0, 0}}, {"axis", {0, 0, -1}},
                                             {"diameter", 0.025}, {"thickness", t}, {"frontRadius", R}, {"backRadius", 0.0}}}},
                                          {"sources", {beam(0.002, 1.0, 587.56e-9)}},
                                          {"settings", {{"rays", 400}, {"recordPaths", 400}, {"minRelativePower", 0.5}}}});
    const TraceResult r = trace(scene);
    const double n = scene.media[std::size_t(scene.medium("n-bk7"))].index(587.56e-9).real();
    const double f = R / (n - 1), bfl = f * (1 - (n - 1) * t / (n * R));
    double sum = 0;
    int count = 0;
    for (const PathSegment& s : r.paths)
        if (s.end == 'e' && s.to.z() > s.from.z()) {
            const Vec3 d = (s.to - s.from).normalized();
            const double radial = std::hypot(s.from.x(), s.from.y());
            const double slope = (s.from.x() * d.x() + s.from.y() * d.y()) / radial;  // toward the axis: < 0
            if (radial < 1e-6 || slope >= 0)
                continue;
            sum += s.from.z() + radial / -slope * d.z();  // where it crosses the axis
            ++count;
        }
    ASSERT_GT(count, 300);
    EXPECT_NEAR(sum / count - 0.5 * t, bfl, 2e-4);  // the flat back is at z = t/2
}

TEST(OpticsTracer, TheResultIsTheSameForAnyNumberOfThreads)
{
    json j = {{"ambient", "air"},
              {"elements", {{{"type", "plate"}, {"id", "p"}, {"medium", "pmma"}, {"center", {0, 0, 0.05}}, {"width", 0.1}, {"height", 0.1},
                             {"thickness", 0.008}, {"front", {{"shape", "height-field"}, {"nx", 5}, {"ny", 5},
                                                              {"heights", {0, 1e-4, 2e-4, 1e-4, 0, 1e-4, 3e-4, 4e-4, 3e-4, 1e-4, 2e-4, 4e-4, 6e-4,
                                                                           4e-4, 2e-4, 1e-4, 3e-4, 4e-4, 3e-4, 1e-4, 0, 1e-4, 2e-4, 1e-4, 0}}}}}}},
              {"sources", {beam(0.08)}},
              {"targets", {screen(0.3, 0.12, 24)}},
              {"settings", {{"rays", 60000}, {"seed", 11}, {"recordPaths", 50}}}};
    CompiledScene scene = compiled(j);
    scene.settings.threads = 1;
    const TraceResult one = trace(scene);
    scene.settings.threads = 8;
    const TraceResult eight = trace(scene);
    EXPECT_EQ(one.maps[0].power, eight.maps[0].power);
    EXPECT_EQ(one.maps[0].hits, eight.maps[0].hits);
    EXPECT_EQ(one.ledger.toJson(), eight.ledger.toJson());
    EXPECT_EQ(one.paths.size(), eight.paths.size());
    expectClosed(one.ledger);
    EXPECT_DOUBLE_EQ(one.ledger.lost, 0.0);
    // Another seed: other samples, the same physics within the sampling error.
    scene.settings.seed = 12;
    const TraceResult other = trace(scene);
    EXPECT_NE(one.maps[0].power, other.maps[0].power);
    EXPECT_NEAR(other.ledger.onTarget.at("screen"), one.ledger.onTarget.at("screen"), 1e-3);
}

TEST(OpticsTracer, ScenesRoundTripThroughJsonAndBadOnesAreRefused)
{
    const json j = {{"format", "resonant.optical-scene"},
                    {"version", 1},
                    {"ambient", "air"},
                    {"elements", {{{"type", "lens"}, {"id", "l"}, {"medium", "n-bk7"}, {"frontRadius", 0.05}, {"backRadius", 0.05}}}},
                    {"sources", {beam(0.01), {{"id", "sun"}, {"kind", "sun"}, {"power", 3.0}, {"aperture", {{"width", 0.02}}}}}},
                    {"targets", {screen(0.2, 0.05, 10)}},
                    {"settings", {{"fidelity", "preview"}, {"seed", 9}}}};
    auto scene = OpticalScene::fromJson(j);
    ASSERT_TRUE(scene) << scene.message();
    auto again = OpticalScene::fromJson(scene.value().toJson());
    ASSERT_TRUE(again) << again.message();
    EXPECT_EQ(again.value().toJson(), scene.value().toJson());
    EXPECT_EQ(again.value().settings.effectiveRays(), fidelityPreset(Fidelity::Preview).rays);

    auto refused = [&](json bad) {
        auto s = OpticalScene::fromJson(bad);
        if (!s)
            return true;
        return !compile(s.value());
    };
    json bad = j;
    bad["elements"][0]["medium"] = "unobtainium";
    EXPECT_TRUE(refused(bad));
    bad = j;
    bad["elements"][0]["frontRadius"] = 0.005;  // smaller than the half-diameter
    EXPECT_TRUE(refused(bad));
    bad = j;
    bad["elements"] = {{{"type", "plate"}, {"thickness", 0.001}, {"front", {{"shape", "height-field"}, {"nx", 2}, {"ny", 2}, {"heights", {-0.002, -0.002, -0.002, -0.002}}}}}};
    EXPECT_TRUE(refused(bad));  // the faces cross
    bad = j;
    bad["sources"] = json::array();
    EXPECT_TRUE(refused(bad));
    bad = j;
    bad["settings"]["fidelity"] = "ultra";
    EXPECT_TRUE(refused(bad));
    bad = j;
    bad["format"] = "something-else";
    EXPECT_TRUE(refused(bad));
}

TEST(OpticsTracer, EveryResultStatesItsModelFidelitySeedAndUncertainty)
{
    const CompiledScene scene = compiled({{"ambient", "air"},
                                          {"sources", {beam(0.05)}},
                                          {"targets", {screen(0.2, 0.06, 8)}},
                                          {"settings", {{"fidelity", "preview"}, {"rays", 5000}, {"seed", 21}}}});
    const json s = trace(scene).summary(scene);
    EXPECT_EQ(s.at("statement"), geometricOpticsStatement());
    EXPECT_EQ(s.at("fidelity"), "preview");
    EXPECT_EQ(s.at("seed"), 21);
    EXPECT_EQ(s.at("rays"), 5000);
    EXPECT_TRUE(s.at("targets")[0].contains("relativeErrorBrightestTenth"));
    EXPECT_NEAR(s.at("ledger").at("relativeClosure").get<double>(), 0.0, 1e-12);
    EXPECT_FALSE(s.at("sources")[0].at("model").get<std::string>().empty());
    EXPECT_EQ(s.at("media")[0].at("id"), "air");
}

TEST(OpticsTracer, ATraceRunsAsACancellableJob)
{
    struct Context : JobContext {
        bool cancel = false;
        double last = 0;
        bool cancelRequested() const override { return cancel; }
        void reportProgress(double fraction, std::string_view) override { last = fraction; }
    };
    CompiledScene scene = compiled({{"ambient", "vacuum"}, {"sources", {beam(0.05)}}, {"targets", {screen(0.2, 0.06, 8)}},
                                    {"settings", {{"rays", 50000}}}});
    OpticsTraceJob job(scene, "trace");
    Context ok;
    EXPECT_EQ(job.run(ok).kind, JobEnd::Kind::Completed);
    ASSERT_NE(job.result(), nullptr);
    EXPECT_DOUBLE_EQ(ok.last, 1.0);
    OpticsTraceJob stopped(scene, "trace");
    Context cancel;
    cancel.cancel = true;
    EXPECT_EQ(stopped.run(cancel).kind, JobEnd::Kind::Cancelled);
    EXPECT_EQ(stopped.result(), nullptr);
}
