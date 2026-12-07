// Microstructure geometry (REQ-CHAT-20261206-023, RES-OFAB-006): inspection of levelled and
// continuous reliefs, and every export read back by an independent reader: the 16-bit height map
// and its 8-bit level masks decoded by stb_image (the core library's decoder), the CSV parsed,
// the mesh validated as a closed solid whose top passes through every sample.
#include "fabrication/MeshValidation.h"
#include "fabrication/ReliefExport.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>

// stb_image is compiled into the core library (optics/ImageFile.cpp); its C declarations:
extern "C" {
unsigned short* stbi_load_16_from_memory(const unsigned char* buffer, int len, int* x, int* y, int* channels, int desired);
unsigned char* stbi_load_from_memory(const unsigned char* buffer, int len, int* x, int* y, int* channels, int desired);
void stbi_image_free(void* data);
}

using namespace resonant;
using namespace resonant::fabrication;

namespace {

// A binary grating along x: `raised` samples of every `period` at `depth`, the rest at 0.
MicroRelief binaryGrating(std::size_t nx, std::size_t ny, double dx, std::size_t period, std::size_t raised, double depth)
{
    MicroRelief r;
    r.nx = nx;
    r.ny = ny;
    r.dx = r.dy = dx;
    r.levels = {0.0, depth};
    r.height.resize(nx * ny);
    for (std::size_t j = 0; j < ny; ++j)
        for (std::size_t i = 0; i < nx; ++i)
            r.height[i + nx * j] = i % period < raised ? depth : 0.0;
    return r;
}

std::string readAll(const std::filesystem::path& p)
{
    std::ifstream in(p, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

std::filesystem::path scratch(const std::string& name)
{
    const auto dir = std::filesystem::path(testing::TempDir()) / ("resonant-micro-relief-" + name);
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    return dir;
}

}  // namespace

// A binary grating of 3 raised and 5 lowered samples: its features, gaps, depth and steps.
TEST(MicroRelief, InspectionFindsTheNarrowestFeatureAndGap)
{
    const MicroRelief r = binaryGrating(64, 16, 1e-6, 8, 3, 0.6e-6);
    ASSERT_TRUE(validateRelief(r));
    const ReliefInspection in = inspectRelief(r);
    EXPECT_NEAR(in.depth, 0.6e-6, 1e-18);
    EXPECT_EQ(in.levelCount, 2u);
    EXPECT_NEAR(in.smallestFeature, 3e-6, 1e-15);
    EXPECT_NEAR(in.smallestGap, 5e-6, 1e-15);
    EXPECT_NEAR(in.largestStep, 0.6e-6, 1e-18);
    EXPECT_TRUE(in.stepped);
    EXPECT_NEAR(in.maxSlope, std::atan(0.6), 1e-12);
    EXPECT_NEAR(in.samplesPerFeature, 3.0, 1e-12);
    EXPECT_NEAR(in.width, 64e-6, 1e-15);
    EXPECT_NE(in.summary.find("2 levels"), std::string::npos) << in.summary;

    // A four-level staircase of 2 samples a step: every level's run is 2 samples wide.
    MicroRelief stairs = r;
    stairs.levels = {0.0, 0.1e-6, 0.2e-6, 0.3e-6};
    for (std::size_t j = 0; j < stairs.ny; ++j)
        for (std::size_t i = 0; i < stairs.nx; ++i)
            stairs.height[i + stairs.nx * j] = 0.1e-6 * static_cast<double>((i / 2) % 4);
    const ReliefInspection s = inspectRelief(stairs);
    EXPECT_EQ(s.levelCount, 4u);
    EXPECT_NEAR(s.smallestFeature, 2e-6, 1e-15);
    EXPECT_NEAR(s.smallestGap, 2e-6, 1e-15);
    EXPECT_NEAR(s.largestStep, 0.3e-6, 1e-18);  // the fall from the top of one period to the next

    // A continuous sinusoid split at its mid-depth: half a period up, half down; no step.
    MicroRelief wave = r;
    wave.levels.clear();
    for (std::size_t j = 0; j < wave.ny; ++j)
        for (std::size_t i = 0; i < wave.nx; ++i)
            wave.height[i + wave.nx * j] = 0.5e-6 * (1.0 + std::sin(2.0 * 3.141592653589793 * (static_cast<double>(i) + 0.5) / 16.0));
    const ReliefInspection w = inspectRelief(wave);
    EXPECT_EQ(w.levelCount, 0u);
    EXPECT_NEAR(w.smallestFeature, 8e-6, 1e-15);
    EXPECT_NEAR(w.smallestGap, 8e-6, 1e-15);
    EXPECT_FALSE(w.stepped);
}

TEST(MicroRelief, MalformedReliefsAreRefusedAndSnappingKeepsTheLevels)
{
    MicroRelief r = binaryGrating(8, 8, 1e-6, 4, 2, 1e-6);
    r.height.pop_back();
    EXPECT_FALSE(validateRelief(r));
    r = binaryGrating(8, 8, 1e-6, 4, 2, 1e-6);
    r.dx = 0.0;
    EXPECT_FALSE(validateRelief(r));
    r = binaryGrating(8, 8, 1e-6, 4, 2, 1e-6);
    r.height[3] = std::nan("");
    EXPECT_FALSE(validateRelief(r));
    r = binaryGrating(8, 8, 1e-6, 4, 2, 1e-6);
    r.levels = {1e-6, 0.0};
    EXPECT_FALSE(validateRelief(r));

    MicroRelief ramp = binaryGrating(8, 2, 1e-6, 4, 2, 1e-6);
    ramp.levels.clear();
    for (std::size_t i = 0; i < 8; ++i)
        ramp.height[i] = ramp.height[i + 8] = 0.1e-6 * static_cast<double>(i);
    double change = 0.0;
    const MicroRelief snapped = snapToLevels(ramp, {0.6e-6, 0.0, 0.3e-6}, &change);
    EXPECT_EQ(snapped.levels, (std::vector<double>{0.0, 0.3e-6, 0.6e-6}));
    const std::vector<double> expected = {0.0, 0.0, 0.3e-6, 0.3e-6, 0.3e-6, 0.6e-6, 0.6e-6, 0.6e-6};
    for (std::size_t i = 0; i < 8; ++i)
        EXPECT_NEAR(snapped.height[i], expected[i], 1e-18) << i;
    EXPECT_NEAR(change, 0.1e-6, 1e-18);
}

// The 16-bit height map decodes (stb_image) to the heights within half a grey step, the image's
// top row being the highest y; the sidecar states the scale.
TEST(MicroRelief, TheHeightMapPngCarriesTheHeightsAndItsScale)
{
    MicroRelief r;
    r.nx = 300;  // more than 65535 bytes of image data: several stored deflate blocks
    r.ny = 120;
    r.dx = 0.5e-6;
    r.dy = 0.25e-6;
    r.name = "test-relief";
    r.height.resize(r.nx * r.ny);
    for (std::size_t j = 0; j < r.ny; ++j)
        for (std::size_t i = 0; i < r.nx; ++i)
            r.height[i + r.nx * j] = 0.2e-6 + 1e-6 * std::fabs(std::sin(0.013 * static_cast<double>(i * i) + 0.05 * static_cast<double>(j)));
    const auto dir = scratch("png");
    auto sidecar = writeHeightMapPng(r, dir / "relief.png");
    ASSERT_TRUE(sidecar) << sidecar.message();
    const nlohmann::json& s = sidecar.value();
    EXPECT_EQ(s["width"], 300);
    EXPECT_EQ(s["height"], 120);
    EXPECT_EQ(s["units"], "m");
    EXPECT_DOUBLE_EQ(s["pitchX"].get<double>(), 0.5e-6);
    EXPECT_DOUBLE_EQ(s["pitchY"].get<double>(), 0.25e-6);
    const double zero = s["zeroHeight"].get<double>(), step = s["heightPerStep"].get<double>();
    EXPECT_LE(s["largestQuantizationError"].get<double>(), 0.5 * step * (1.0 + 1e-9));
    EXPECT_EQ(nlohmann::json::parse(readAll(dir / "relief.png.json")), s);

    const std::string bytes = readAll(dir / "relief.png");
    int w = 0, h = 0, channels = 0;
    unsigned short* pixels = stbi_load_16_from_memory(reinterpret_cast<const unsigned char*>(bytes.data()), static_cast<int>(bytes.size()),
                                                      &w, &h, &channels, 1);
    ASSERT_NE(pixels, nullptr);
    EXPECT_EQ(w, 300);
    EXPECT_EQ(h, 120);
    EXPECT_EQ(channels, 1);
    double worst = 0.0;
    for (std::size_t row = 0; row < r.ny; ++row)
        for (std::size_t i = 0; i < r.nx; ++i) {
            const double decoded = zero + step * pixels[i + r.nx * row];
            worst = std::max(worst, std::abs(decoded - r.at(i, r.ny - 1 - row)));
        }
    stbi_image_free(pixels);
    EXPECT_LE(worst, 0.5 * step * (1.0 + 1e-9));
    EXPECT_GT(step, 0.0);
}

// One 8-bit mask per level above the lowest, white where the relief reaches it.
TEST(MicroRelief, LevelMasksAreTheLayersOfTheRelief)
{
    MicroRelief r = binaryGrating(16, 6, 1e-6, 8, 3, 0.3e-6);
    r.levels = {0.0, 0.1e-6, 0.2e-6, 0.3e-6};
    for (std::size_t j = 0; j < r.ny; ++j)
        for (std::size_t i = 0; i < r.nx; ++i)
            r.height[i + r.nx * j] = 0.1e-6 * static_cast<double>((i + j) % 4);
    const auto dir = scratch("masks");
    auto masks = writeLevelMasks(r, dir, "grating");
    ASSERT_TRUE(masks) << masks.message();
    ASSERT_EQ(masks.value().size(), 3u);
    for (std::size_t k = 1; k <= 3; ++k) {
        EXPECT_EQ(masks.value()[k - 1].filename(), "grating-level-" + std::to_string(k) + ".png");
        const std::string bytes = readAll(masks.value()[k - 1]);
        int w = 0, h = 0, channels = 0;
        unsigned char* pixels =
            stbi_load_from_memory(reinterpret_cast<const unsigned char*>(bytes.data()), static_cast<int>(bytes.size()), &w, &h, &channels, 1);
        ASSERT_NE(pixels, nullptr);
        ASSERT_EQ(w, 16);
        ASSERT_EQ(h, 6);
        for (std::size_t row = 0; row < r.ny; ++row)
            for (std::size_t i = 0; i < r.nx; ++i) {
                const std::size_t j = r.ny - 1 - row;
                EXPECT_EQ(pixels[i + r.nx * row], (i + j) % 4 >= k ? 255 : 0) << k << " " << i << " " << j;
            }
        stbi_image_free(pixels);
    }
    MicroRelief continuous = r;
    continuous.levels.clear();
    EXPECT_FALSE(writeLevelMasks(continuous, dir, "none"));
}

TEST(MicroRelief, TheCsvCarriesEveryHeight)
{
    MicroRelief r = binaryGrating(12, 5, 2e-6, 4, 1, 0.7e-6);
    r.height[7] = 0.123456789e-6;
    const auto dir = scratch("csv");
    ASSERT_TRUE(writeHeightCsv(r, dir / "relief.csv"));
    std::istringstream in(readAll(dir / "relief.csv"));
    std::string line;
    std::getline(in, line);
    EXPECT_EQ(line.rfind("# relief: heights in metres; 12 columns x 5 rows", 0), 0u) << line;
    for (std::size_t row = 0; row < r.ny; ++row) {
        ASSERT_TRUE(std::getline(in, line));
        std::istringstream cells(line);
        std::string cell;
        std::size_t i = 0;
        while (std::getline(cells, cell, ','))
            EXPECT_NEAR(std::stod(cell), r.at(i++, r.ny - 1 - row), 1e-15);
        EXPECT_EQ(i, r.nx);
    }
}

// The mesh is a closed, valid solid whose top passes through every sample's height; its volume
// is the base plus the bilinear (two triangles a cell) integral of the heights.
TEST(MicroRelief, TheMeshIsAClosedSolidThroughEverySample)
{
    MicroRelief r = binaryGrating(24, 10, 1e-6, 6, 2, 0.5e-6);
    for (std::size_t k = 0; k < r.height.size(); ++k)
        r.height[k] += 0.05e-6 * static_cast<double>(k % 5);
    r.levels.clear();
    auto solid = reliefSolid(r, 2e-6);
    ASSERT_TRUE(solid) << solid.message();
    const MeshReport report = validateSolid(solid.value());
    EXPECT_TRUE(report.valid()) << nlohmann::json(report.problems()).dump();
    EXPECT_EQ(report.shells, 1u);
    const double lowest = *std::min_element(r.height.begin(), r.height.end());
    EXPECT_NEAR(report.min.z(), lowest - 2e-6, 1e-15);
    EXPECT_NEAR(report.min.x(), r.x(0), 1e-15);
    EXPECT_NEAR(report.max.x(), r.x(r.nx - 1), 1e-15);
    // Every sample is a vertex of the top.
    for (std::size_t j = 0; j < r.ny; ++j)
        for (std::size_t i = 0; i < r.nx; ++i) {
            double best = 1.0;
            for (const Vec3& p : solid.value().positions)
                if (std::abs(p.x() - r.x(i)) < 1e-12 && std::abs(p.y() - r.y(j)) < 1e-12)
                    best = std::min(best, std::abs(p.z() - r.at(i, j)));
            EXPECT_LT(best, 1e-15) << i << " " << j;
        }
    // The volume: each cell's two triangles (split along the (i, j)-(i+1, j+1) diagonal) as prisms
    // down to the base.
    double volume = 0.0;
    const double base = lowest - 2e-6;
    for (std::size_t j = 0; j + 1 < r.ny; ++j)
        for (std::size_t i = 0; i + 1 < r.nx; ++i)
            volume += r.dx * r.dy / 6.0 * (2.0 * r.at(i, j) + r.at(i + 1, j) + 2.0 * r.at(i + 1, j + 1) + r.at(i, j + 1) - 6.0 * base);
    EXPECT_NEAR(report.volume, volume, 1e-24);

    EXPECT_FALSE(reliefSolid(r, 0.0));
    MicroRelief huge = r;
    huge.nx = 1025;
    huge.height.assign(huge.nx * huge.ny, 0.0);
    EXPECT_FALSE(reliefSolid(huge, 1e-6));
}
