// Beam metrics, sensitivity and comparison (REQ-CHAT-20261206-005, RES-COPT-028, RES-COPT-029,
// demonstration H): a Gaussian laser beam shaped into uniform fields, measured against the
// unmodified beam. Set RESONANT_OPTICS_OUTPUT to a folder to keep the pictures and reports.
#include "optics/OpticalAnalysis.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <fstream>
#include <map>
#include <memory>

using namespace resonant;
using namespace resonant::optics;
using nlohmann::json;

namespace {

json example(const std::string& name)
{
    std::ifstream f(std::string(RESONANT_SOURCE_DIR) + "/examples/optics/" + name);
    return json::parse(f);
}

std::string examples()
{
    return std::string(RESONANT_SOURCE_DIR) + "/examples/optics";
}

// Demonstration H at preview fidelity with `selected` as its target.
DesignResult designH(const std::string& selected)
{
    json j = example("h-beam-shaping.json");
    j["selected"] = selected;
    j["settings"]["fidelity"] = "preview";
    auto spec = DesignSpec::fromJson(j, examples());
    EXPECT_TRUE(spec) << spec.message();
    auto r = runDesign(spec.value());
    EXPECT_TRUE(r) << r.message();
    if (const char* out = std::getenv("RESONANT_OPTICS_OUTPUT")) {
        EXPECT_TRUE(writeDesignOutputs(r.value(), std::string(out) + "/h-" + selected));
    }
    return r.take();
}

// A map of nx x ny cells over 0.1 x 0.1 m with the given power per cell.
IrradianceMap mapOf(int nx, int ny, const std::function<double(int, int)>& power)
{
    IrradianceMap m;
    m.layout = "grid";
    m.nx = nx;
    m.ny = ny;
    m.width = m.height = 0.1;
    m.power.assign(std::size_t(nx) * ny, 0.0);
    m.cellArea.assign(m.power.size(), m.width * m.height / (nx * ny));
    m.powerSquared.assign(m.power.size(), 0.0);
    m.hits.assign(m.power.size(), 0);
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i) {
            const double p = power(i, j);
            m.power[m.index(i, j)] = p;
            m.powerSquared[m.index(i, j)] = p * p / 1000;  // as if from 1000 equal rays
            m.hits[m.index(i, j)] = p > 0 ? 1000 : 0;
        }
    return m;
}

TargetDistribution uniformTarget(int nx, int ny, int i0, int i1, int j0, int j1)
{
    TargetDistribution t;
    t.nx = nx;
    t.ny = ny;
    t.width = t.height = 0.1;
    t.values.assign(std::size_t(nx) * ny, 0.0);
    t.mask.assign(t.values.size(), 0);
    for (int j = j0; j < j1; ++j)
        for (int i = i0; i < i1; ++i) {
            t.values[std::size_t(j) * nx + i] = 1.0;
            t.mask[std::size_t(j) * nx + i] = 1;
        }
    return t;
}

class OpticsBeam : public ::testing::Test {
protected:
    // Demonstration H: its six illumination fields, designed once for the tests that read them.
    static void SetUpTestSuite()
    {
        for (const char* name : {"uniform-rectangle", "uniform-disc", "ring", "line", "regions", "custom"})
            designs_[name] = std::make_unique<DesignResult>(designH(name));
    }
    static void TearDownTestSuite() { designs_.clear(); }
    static const DesignResult& design(const char* name) { return *designs_.at(name); }
    static std::map<std::string, std::unique_ptr<DesignResult>> designs_;
};
std::map<std::string, std::unique_ptr<DesignResult>> OpticsBeam::designs_;
}  // namespace

TEST(OpticsBeamMetrics, AUniformBeamMeasuresUniform)
{
    // A region of 20 x 10 cells lit evenly at 1 mW a cell, nothing elsewhere.
    const TargetDistribution t = uniformTarget(40, 40, 10, 30, 15, 25);
    const IrradianceMap even = mapOf(40, 40, [](int i, int j) { return i >= 10 && i < 30 && j >= 15 && j < 25 ? 1e-3 : 0.0; });
    const BeamMetrics b = analyseBeam(even, t, 0.25, 1);
    EXPECT_EQ(b.regionCells, 200);
    EXPECT_EQ(b.evaluatedCells, 18 * 8);  // inset by one cell on every side
    EXPECT_NEAR(b.meanIrradiance, 1e-3 / even.cellArea[0], 1e-9);
    EXPECT_NEAR(b.uniformity, 1.0, 1e-12);
    EXPECT_NEAR(b.minOverMax, 1.0, 1e-12);
    EXPECT_NEAR(b.minOverMean, 1.0, 1e-12);
    EXPECT_NEAR(b.rmsDeviation, 0.0, 1e-12);
    EXPECT_NEAR(b.maxDeviation, 0.0, 1e-12);
    EXPECT_NEAR(b.noise, std::sqrt(1e-3), 1e-9);  // 1/sqrt(1000 rays)
    EXPECT_NEAR(b.efficiency, 0.2 / 0.25, 1e-12);
    // Half the evaluated cells at 1, half at 3: mean 2, sigma 1, uniformity 0.5; min/max 1/3.
    const IrradianceMap uneven =
        mapOf(40, 40, [](int i, int j) { return i >= 10 && i < 30 && j >= 15 && j < 25 ? (i < 20 ? 1e-3 : 3e-3) : 0.0; });
    const BeamMetrics u = analyseBeam(uneven, t, 1);
    EXPECT_NEAR(u.uniformity, 0.5, 1e-9);
    EXPECT_NEAR(u.minOverMax, 1.0 / 3, 1e-9);
    EXPECT_NEAR(u.minOverMean, 0.5, 1e-9);
    // Against a uniform target the deviation is the relative spread: |E - mean| / mean = 0.5 in every cell.
    EXPECT_NEAR(u.rmsDeviation, 0.5, 1e-9);
    EXPECT_NEAR(u.maxDeviation, 0.5, 1e-9);
    // Without the inset the edge cells count too.
    EXPECT_EQ(analyseBeam(even, t, 1.0, 0).evaluatedCells, 200);
}

TEST_F(OpticsBeam, BeamMetricsAddUp)
{
    for (const auto& [name, d] : designs_) {
        const IrradianceMap map = *d->finalTrace.map(d->spec.target.id);
        const double emitted = d->finalTrace.ledger.incident;
        const BeamMetrics b = analyseBeam(map, d->target, emitted);
        EXPECT_NEAR(b.inRegion + b.outsideRegion, b.onTarget, 1e-12) << name;
        EXPECT_NEAR(b.onTarget + b.missedTarget, emitted, 1e-9 * emitted) << name;
        EXPECT_NEAR(b.onTarget, map.total(), 1e-12) << name;
        EXPECT_NEAR(b.efficiency, b.inRegion / emitted, 1e-12) << name;
        EXPECT_LE(b.efficiency, 1.0) << name;
        // The power on the target is what the ledger says the target received.
        EXPECT_NEAR(b.onTarget, d->finalTrace.ledger.onTarget.at(d->spec.target.id), 1e-9) << name;
        EXPECT_LE(b.minIrradiance, b.meanIrradiance) << name;
        EXPECT_LE(b.meanIrradiance, b.maxIrradiance) << name;
        EXPECT_GT(b.evaluatedCells, 0) << name;
        const json j = b.toJson();
        EXPECT_TRUE(j.contains("outsideRegion")) << name;
    }
}

TEST_F(OpticsBeam, TheShapedBeamIsMoreUniformThanTheUnmodifiedBeam)
{
    // Demonstration H's acceptance: six illumination fields from one Gaussian beam, each measured in
    // the forward simulation against the unmodified beam (the flat plate). The uniform fields are
    // measured by their uniformity; the ramp ("custom") by its deviation from the wanted shape.
    const std::map<std::string, double> leastUniformity = {
        {"uniform-rectangle", 0.9}, {"uniform-disc", 0.9}, {"ring", 0.6}, {"line", 0.75}, {"regions", 0.7}};
    for (const auto& [name, d] : designs_) {
        const double emitted = d->finalTrace.ledger.incident;
        const BeamMetrics before = analyseBeam(*d->initialTrace.map(d->spec.target.id), d->target, emitted);
        const BeamMetrics after = analyseBeam(*d->finalTrace.map(d->spec.target.id), d->target, emitted);
        if (const auto u = leastUniformity.find(name); u != leastUniformity.end()) {
            EXPECT_GT(after.uniformity, u->second) << name << " " << after.toJson().dump();
            EXPECT_GT(after.uniformity, before.uniformity + 0.3) << name;
        } else {
            EXPECT_LT(after.rmsDeviation, 0.1) << name << " " << after.toJson().dump();
        }
        EXPECT_LT(after.rmsDeviation, 0.5 * before.rmsDeviation) << name;
        // Most of the beam lands in the region. (The unmodified beam, 30 mm across, already lies inside
        // the larger regions: what it lacks there is uniformity, not efficiency.)
        EXPECT_GT(after.efficiency, 0.75) << name << " " << after.toJson().dump();
        // The cells hold enough rays that an independent-sample error bound stays small.
        EXPECT_LT(after.noise, 0.2) << name;
    }
}

TEST_F(OpticsBeam, SensitivitySweepsChangeOneParameter)
{
    const DesignResult& d = design("uniform-rectangle");
    // The relief scaled: 1 is the design itself (the same trace), 0 the flat plate.
    auto relief = sweepSensitivity(d, "relief", {0.0, 0.5, 1.0});
    ASSERT_TRUE(relief) << relief.message();
    ASSERT_EQ(relief.value().points.size(), 3u);
    EXPECT_NEAR(relief.value().points[2].metrics.ncc, d.finalMetrics.ncc, 1e-9);
    EXPECT_NEAR(relief.value().points[0].metrics.ncc, d.initialMetrics.ncc, 0.02);
    EXPECT_GT(relief.value().points[2].beam.uniformity, relief.value().points[1].beam.uniformity);
    // The source turned by a few degrees moves the field off the target.
    auto direction = sweepSensitivity(d, "direction", {0.0, 2.0});
    ASSERT_TRUE(direction) << direction.message();
    EXPECT_NEAR(direction.value().points[0].metrics.ncc, d.finalMetrics.ncc, 1e-9);
    EXPECT_LT(direction.value().points[1].metrics.ncc, direction.value().points[0].metrics.ncc - 0.05);
    // A longer or shorter throw changes the field's size; the design's own distance is best.
    auto distance = sweepSensitivity(d, "distance", {0.3, 0.4, 0.5});
    ASSERT_TRUE(distance) << distance.message();
    EXPECT_GT(distance.value().points[1].metrics.ncc, distance.value().points[0].metrics.ncc);
    EXPECT_GT(distance.value().points[1].metrics.ncc, distance.value().points[2].metrics.ncc);
    // A different index bends the light differently; a different wavelength, by dispersion, a little.
    auto index = sweepSensitivity(d, "index", {1.40, 1.60});
    ASSERT_TRUE(index) << index.message();
    for (const SensitivityPoint& p : index.value().points)
        EXPECT_LT(p.metrics.ncc, d.finalMetrics.ncc);
    auto wavelength = sweepSensitivity(d, "wavelength", {450e-9, 650e-9});
    ASSERT_TRUE(wavelength) << wavelength.message();
    EXPECT_GT(wavelength.value().points[0].metrics.ncc, 0.8 * d.finalMetrics.ncc);
    // The angular extent: a diverging beam blurs the field's edges.
    auto extent = sweepSensitivity(d, "angular-extent", {0.0, 0.02});
    ASSERT_TRUE(extent) << extent.message();
    EXPECT_LT(extent.value().points[1].metrics.ncc, extent.value().points[0].metrics.ncc);
    // The source moved across the beam.
    auto position = sweepSensitivity(d, "position", {0.0, 0.005});
    ASSERT_TRUE(position) << position.message();
    EXPECT_LT(position.value().points[1].metrics.ncc, position.value().points[0].metrics.ncc);
    // Fewer rays: noisier, the same picture.
    auto rays = sweepSensitivity(d, "rays", {20000, 200000});
    ASSERT_TRUE(rays) << rays.message();
    EXPECT_GT(rays.value().points[0].beam.noise, rays.value().points[1].beam.noise);
    const json j = rays.value().toJson();
    EXPECT_EQ(j.at("parameter"), "rays");
    EXPECT_EQ(j.at("points").size(), 2u);
    // An unknown parameter, or no values, is refused.
    EXPECT_FALSE(sweepSensitivity(d, "colour", {1.0}));
    EXPECT_FALSE(sweepSensitivity(d, "relief", {}));
    EXPECT_FALSE(sweepSensitivity(d, "index", {0.5}));
    EXPECT_EQ(sensitivityParameters().size(), 8u);
}

TEST_F(OpticsBeam, ComparisonsShareOneScale)
{
    const DesignResult& d = design("uniform-disc");
    const Raster before = d.initialRaster(), after = d.finalRaster();
    const Raster T = d.target.raster();
    auto c = compareOnOneScale({{"unmodified beam", before}, {"shaped beam", after}}, &T, d.target.mask);
    ASSERT_TRUE(c) << c.message();
    const Comparison& cmp = c.value();
    double peakAll = 0;
    for (const Raster* r : {&before, &after})
        for (double v : r->v)
            peakAll = std::max(peakAll, v);
    EXPECT_DOUBLE_EQ(cmp.scale, peakAll);
    // One scale: the brightest cell of all is 1; the other picture keeps its ratio to it.
    double top = 0;
    for (const ComparedResult& r : cmp.results)
        for (double v : r.scaled.v)
            top = std::max(top, v);
    EXPECT_DOUBLE_EQ(top, 1.0);
    EXPECT_NEAR(cmp.results[0].scaled.v[0] * cmp.scale, before.v[0], 1e-15);
    // The Gaussian's peak is higher than the shaped field's: the unmodified beam sets the scale.
    EXPECT_GT(cmp.results[0].peak, cmp.results[1].peak);
    EXPECT_TRUE(cmp.results[1].compared);
    EXPECT_GT(cmp.results[1].metrics.ncc, cmp.results[0].metrics.ncc);
    // Written as heat maps on that scale, with the numbers.
    const std::filesystem::path folder = std::filesystem::path(RESONANT_SOURCE_DIR) / "tmp" / "test-optics-comparison";
    ASSERT_TRUE(writeComparison(cmp, folder.string()));
    EXPECT_TRUE(std::filesystem::exists(folder / "unmodified-beam.png"));
    EXPECT_TRUE(std::filesystem::exists(folder / "shaped-beam.png"));
    EXPECT_TRUE(std::filesystem::exists(folder / "comparison.json"));
    std::filesystem::remove_all(folder);
    // Results on different grids are not put on one scale.
    EXPECT_FALSE(compareOnOneScale({{"a", Raster(4, 4)}, {"b", Raster(5, 4)}}));
}
