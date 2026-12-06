// Wavelength-dependent optics (REQ-CHAT-20261206-004, RES-COPT-022..024, demonstration E): a
// prism disperses as the Sellmeier formula predicts, a spectrum's bands add up and give the hues
// of the colour-matching functions, and a designed plate's lateral colour follows its medium's
// Abbe number, the screen's size and the picture's deflection. Set RESONANT_OPTICS_OUTPUT to a
// folder to keep the study's pictures and report.
#include "optics/ChromaticAnalysis.h"
#include "optics/SpectralColour.h"
#include "optics/Tracer.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <stdexcept>

using namespace resonant;
using namespace resonant::optics;
using nlohmann::json;

namespace {
constexpr double kPi = 3.14159265358979323846;

json example(const std::string& name)
{
    std::ifstream f(std::string(RESONANT_SOURCE_DIR) + "/examples/optics/" + name);
    return json::parse(f);
}

std::string examples()
{
    return std::string(RESONANT_SOURCE_DIR) + "/examples/optics";
}

// N-BK7 by Schott's Sellmeier coefficients (wavelength in micrometres), independent of the
// library's catalogue.
double sellmeierBk7(double wavelength)
{
    const double l2 = std::pow(wavelength * 1e6, 2);
    const double B[3] = {1.03961212, 0.231792344, 1.01046945}, C[3] = {0.00600069867, 0.0200179144, 103.560653};
    double n2 = 1;
    for (int i = 0; i < 3; ++i)
        n2 += B[i] * l2 / (l2 - C[i]);
    return std::sqrt(n2);
}

// A 30-degree N-BK7 prism: light enters its first face at normal incidence and leaves through
// the second, tilted by the apex angle about y. A screen 0.5 m on.
constexpr double kApex = 30 * kPi / 180;

json prismScene(const json& spectrum, const json& bands = json::array())
{
    const double s = std::sin(kApex), c = std::cos(kApex);
    return {{"ambient", "air"},
            {"elements",
             {{{"type", "surface"}, {"id", "entry"}, {"front", "air"}, {"back", "n-bk7"},
               {"surface", {{"shape", "plane"}, {"center", {0, 0, 0}}, {"normal", {0, 0, -1}}, {"up", {0, 1, 0}}, {"width", 0.03}, {"height", 0.03}}}},
              {{"type", "surface"}, {"id", "exit"}, {"front", "air"}, {"back", "n-bk7"},
               {"surface", {{"shape", "plane"}, {"center", {0, 0, 0.02}}, {"normal", {s, 0, c}}, {"up", {0, 1, 0}}, {"width", 0.03}, {"height", 0.03}}}}}},
            {"sources",
             {{{"id", "beam"}, {"kind", "directional"}, {"power", 1.0}, {"spectrum", spectrum}, {"position", {0, 0, -0.05}},
               {"direction", {0, 0, 1}}, {"aperture", {{"shape", "rectangle"}, {"width", 0.004}, {"height", 0.004}}}}}},
            {"targets",
             {{{"id", "screen"},
               {"surface", {{"shape", "plane"}, {"center", {-0.12, 0, 0.5}}, {"normal", {0, 0, -1}}, {"up", {0, 1, 0}}, {"width", 0.2}, {"height", 0.05}}},
               {"nx", 400},
               {"ny", 10},
               {"absorbs", true},
               {"bands", bands}}}},
            {"settings", {{"rays", 20000}, {"recordPaths", 2000}}}};
}

CompiledScene compiled(const json& j)
{
    auto s = OpticalScene::fromJson(j);
    EXPECT_TRUE(s) << s.message();
    auto c = compile(s.value());
    EXPECT_TRUE(c) << c.message();
    return c.take();
}

// The deviation (rad, toward -x) of the light leaving the prism's second face straight through
// (the fewest interactions: not the ghosts reflected inside the prism).
double deviation(const TraceResult& r)
{
    int depth = 1 << 30;
    for (const PathSegment& s : r.paths)
        if (s.from.z() > 0.0 && s.to.z() > 0.4)  // from the second face to the screen
            depth = std::min(depth, s.depth);
    double sum = 0;
    int count = 0;
    for (const PathSegment& s : r.paths)
        if (s.from.z() > 0.0 && s.to.z() > 0.4 && s.depth == depth) {
            const Vec3 d = (s.to - s.from).normalized();
            sum += std::atan2(-d.x(), d.z());
            ++count;
        }
    EXPECT_GT(count, 100);
    return sum / count;
}

class OpticsSpectral : public ::testing::Test {
protected:
    // Demonstration E's study at preview fidelity, run once for the tests that read it.
    static void SetUpTestSuite()
    {
        json j = example("e-chromatic-caustics.json");
        j["settings"]["corrections"] = 1;
        auto spec = ChromaticStudySpec::fromJson(j, examples());
        ASSERT_TRUE(spec) << spec.message();
        auto r = runChromaticStudy(spec.value(), "preview");
        ASSERT_TRUE(r) << r.message();
        study_ = std::make_unique<ChromaticStudy>(r.take());
        if (const char* out = std::getenv("RESONANT_OPTICS_OUTPUT")) {
            EXPECT_TRUE(writeChromaticStudy(*study_, std::string(out) + "/e-chromatic-caustics"));
        }
    }
    static void TearDownTestSuite() { study_.reset(); }
    static const ChromaticStudyCase& study(const char* id)
    {
        for (const ChromaticStudyCase& c : study_->cases)
            if (c.id == id)
                return c;
        throw std::runtime_error(std::string("no case ") + id);
    }
    static std::unique_ptr<ChromaticStudy> study_;
};
std::unique_ptr<ChromaticStudy> OpticsSpectral::study_;

// How far apart (in cells) the red and the blue parts of a colour picture are: the distance
// between the two channels' centroids. Sampling noise colours single cells but does not move a
// centroid.
double redBlueOffset(const ColorImage& im)
{
    double c[2][3] = {{0, 0, 0}, {0, 0, 0}};
    for (int j = 0; j < im.height; ++j)
        for (int i = 0; i < im.width; ++i)
            for (int k = 0; k < 2; ++k) {
                const double v = im.channel(i, j, k == 0 ? 0 : 2);
                c[k][0] += v;
                c[k][1] += v * (i + 0.5);
                c[k][2] += v * (j + 0.5);
            }
    return std::hypot(c[0][1] / c[0][0] - c[1][1] / c[1][0], c[0][2] / c[0][0] - c[1][2] / c[1][0]);
}
}  // namespace

TEST(OpticsSpectralPhysics, APrismDispersesAsSellmeierPredicts)
{
    double previous = 1e9;
    for (double lambda : {450e-9, 532e-9, 587.56e-9, 630e-9}) {
        SCOPED_TRACE(lambda);
        const CompiledScene scene = compiled(prismScene({{"kind", "monochromatic"}, {"wavelength", lambda}}));
        const double n = scene.media[std::size_t(scene.medium("n-bk7"))].index(lambda).real();
        const double nAir = scene.media[std::size_t(scene.medium("air"))].index(lambda).real();
        // The catalogue's dispersion is Schott's.
        EXPECT_NEAR(n, sellmeierBk7(lambda), 2e-5);
        EXPECT_GT(nAir, 1.0002);
        // Normal incidence on the first face; at the second, n sin(A) = n_air sin(theta).
        const double expected = std::asin(n * std::sin(kApex) / nAir) - kApex;
        const double traced = deviation(trace(scene));
        EXPECT_NEAR(traced, expected, 1e-9);
        // Shorter wavelengths are bent more.
        EXPECT_LT(traced, previous);
        previous = traced;
    }
    // About 0.45 degrees between 450 and 630 nm for this prism.
    const double spread = std::asin(sellmeierBk7(450e-9) * std::sin(kApex)) - std::asin(sellmeierBk7(630e-9) * std::sin(kApex));
    EXPECT_GT(spread * 180 / kPi, 0.4);
    EXPECT_LT(spread * 180 / kPi, 0.5);
}

TEST(OpticsSpectralPhysics, ColourMatchingGivesTheHuesOfSpectralLines)
{
    // The fit's luminance peaks near 555 nm at about 1.
    EXPECT_NEAR(colourMatching(555e-9)[1], 1.0, 0.03);
    EXPECT_LT(colourMatching(450e-9)[1], 0.1);
    EXPECT_LT(colourMatching(380e-9)[1] + colourMatching(780e-9)[1], 1e-3);
    // Blue, green and red lines come out blue, green and red, inside the gamut.
    const std::map<double, int> dominant{{450e-9, 2}, {532e-9, 1}, {630e-9, 0}};
    for (const auto& [lambda, channel] : dominant) {
        const Rgb raw = linearSrgb(colourMatching(lambda));
        EXPECT_LT(std::min({raw[0], raw[1], raw[2]}), 0.0) << lambda;  // spectral lines are outside sRGB
        const Rgb rgb = intoGamut(raw);
        EXPECT_GE(std::min({rgb[0], rgb[1], rgb[2]}), 0.0);
        EXPECT_EQ(int(std::max_element(rgb.begin(), rgb.end()) - rgb.begin()), channel) << lambda;
    }
    // A 6504 K blackbody lies on the Planckian locus near D65's white.
    const Xyz w = spectrumXyz(Spectrum::blackbody(6504.0));
    const double sum = w[0] + w[1] + w[2];
    EXPECT_NEAR(w[0] / sum, 0.3135, 0.006);
    EXPECT_NEAR(w[1] / sum, 0.3236, 0.006);
    // And it is near white in sRGB.
    const Rgb white = linearSrgb(w);
    EXPECT_NEAR(white[0] / white[1], 1.0, 0.1);
    EXPECT_NEAR(white[2] / white[1], 1.0, 0.1);
    // Each band's mean is between its ends' values for a monotonic part of a function.
    const Xyz band = colourMatchingBand(560e-9, 600e-9);
    EXPECT_GT(band[0], colourMatching(560e-9)[0]);
    EXPECT_LT(band[0], colourMatching(600e-9)[0]);
}

TEST(OpticsSpectralPhysics, BandPowersSumToTheTotalAndSpreadAsAPrismSpectrum)
{
    // White light through the prism: four bands of 100 nm cover the source's spectrum.
    const json bands = {{380e-9, 480e-9}, {480e-9, 580e-9}, {580e-9, 680e-9}, {680e-9, 780e-9}};
    const TraceResult r = trace(compiled(prismScene({{"kind", "blackbody"}, {"temperature", 5778.0}}, bands)));
    const IrradianceMap* m = r.map("screen");
    ASSERT_NE(m, nullptr);
    ASSERT_EQ(m->bandPower.size(), 4u);
    double total = 0;
    std::vector<double> centre(4, 0.0), power(4, 0.0);
    for (std::size_t k = 0; k < m->power.size(); ++k) {
        double bandSum = 0;
        for (std::size_t b = 0; b < 4; ++b) {
            bandSum += m->bandPower[b][k];
            power[b] += m->bandPower[b][k];
            centre[b] += m->bandPower[b][k] * double(k % std::size_t(m->nx));
        }
        EXPECT_NEAR(bandSum, m->power[k], 1e-12 * std::max(1.0, m->power[k]));
        total += m->power[k];
    }
    EXPECT_GT(total, 0.8);
    // The bands land in order across the screen: a spectrum.
    for (std::size_t b = 0; b < 4; ++b) {
        ASSERT_GT(power[b], 0.0);
        centre[b] /= power[b];
    }
    const double sign = centre[3] > centre[0] ? 1.0 : -1.0;
    for (std::size_t b = 1; b < 4; ++b)
        EXPECT_GT(sign * (centre[b] - centre[b - 1]), 1.0) << b;
    // Its colour picture runs from blue to red.
    const ColorImage im = colourPicture(*m, spectrumXyz(Spectrum::blackbody(5778.0)));
    auto columnColour = [&](double cell) {
        const int i = std::clamp(int(std::lround(cell)), 0, im.width - 1);
        Rgb c{0, 0, 0};
        for (int j = 0; j < im.height; ++j)
            for (int k = 0; k < 3; ++k)
                c[std::size_t(k)] += im.channel(i, j, k);
        return c;
    };
    const Rgb blue = columnColour(centre[0]), red = columnColour(centre[3]);
    EXPECT_GT(blue[2], blue[0]);
    EXPECT_GT(red[0], red[2]);
}

TEST_F(OpticsSpectral, LateralColourFollowsTheAbbeNumberAndItsPrediction)
{
    // The image of a collimated beam grows with the index; its rms size spread across red, green
    // and blue is the lateral colour, about (x_screen - x_plate) dn / (n - 1): inversely as the
    // Abbe number for the same picture.
    const std::vector<std::string> media{"base", "fused-silica", "n-bk7", "polycarbonate"};
    double mean = 0;
    for (const std::string& id : media)
        mean += study(id.c_str()).chromatic.lateralColour * study(id.c_str()).chromatic.abbe / double(media.size());
    for (const std::string& id : media) {
        SCOPED_TRACE(id);
        const ChromaticResult& r = study(id.c_str()).chromatic;
        EXPECT_GT(r.abbe, 20.0);
        EXPECT_LT(r.abbe, 80.0);
        EXPECT_NEAR(r.lateralColour * r.abbe, mean, 0.1 * mean);
        // Traced and predicted by Snell's law alone agree.
        EXPECT_NEAR(r.predictedLateralColour, r.lateralColour, 0.12 * r.lateralColour);
        ASSERT_EQ(r.channels.size(), 3u);
        EXPECT_NEAR(r.channels[0].predictedScale, r.channels[0].scale, 0.002);
        EXPECT_NEAR(r.channels[2].predictedScale, r.channels[2].scale, 0.002);
        // Blue is refracted most and draws the largest picture, red the smallest.
        EXPECT_EQ(r.reference, 1);
        EXPECT_GT(r.channels[2].scale, 1.0);
        EXPECT_LT(r.channels[0].scale, 1.0);
        EXPECT_GT(r.channels[2].index, r.channels[1].index);
        EXPECT_GT(r.channels[1].index, r.channels[0].index);
        // A picture centred on the axis does not move.
        EXPECT_LT(r.centroidSpread, 0.2e-3);
        // The design itself is good at every wavelength (the 4.6 mm solar blur is larger).
        for (const ChromaticChannel& ch : r.channels)
            EXPECT_GT(ch.toTarget.ncc, 0.9) << ch.wavelength;
        EXPECT_GT(r.blur, r.lateralColour);
    }
    // Lower Abbe number, more colour.
    EXPECT_LT(study("fused-silica").chromatic.lateralColour, study("n-bk7").chromatic.lateralColour);
    EXPECT_LT(study("n-bk7").chromatic.lateralColour, study("base").chromatic.lateralColour);
    EXPECT_LT(study("base").chromatic.lateralColour, study("polycarbonate").chromatic.lateralColour);
    EXPECT_EQ(study_->report["format"], "resonant.chromatic-study");
    EXPECT_EQ(study_->report["cases"].size(), 6u);
}

TEST_F(OpticsSpectral, TheScreensSizeAndPositionChangeTheColourSeparation)
{
    // A picture the plate's own size bends the light least: lateral colour falls with the
    // displacement x_screen - x_plate.
    const ChromaticResult& base = study("base").chromatic;
    const ChromaticResult& unit = study("unit-magnification").chromatic;
    EXPECT_LT(unit.lateralColour, 0.25 * base.lateralColour);
    EXPECT_NEAR(unit.predictedLateralColour, unit.lateralColour, 0.1e-3);
    // A picture thrown 150 mm aside through polycarbonate: the colours' pictures move apart, by more
    // than the sun's blur, as Snell's law predicts. This is as far as refraction takes
    // wavelength-selective projection here: shifted copies of one picture, not different pictures.
    const ChromaticResult& thrown = study("deflected-polycarbonate").chromatic;
    EXPECT_GT(thrown.centroidSpread, 1.4 * thrown.blur);
    EXPECT_GT(thrown.centroidSpread, 50 * study("polycarbonate").chromatic.centroidSpread);
    EXPECT_NEAR(thrown.predictedCentroidSpread, thrown.centroidSpread, 0.1 * thrown.centroidSpread);
    EXPECT_LT(thrown.centroidSpread, 0.15 * study("deflected-polycarbonate").design.spec.target.surface.width());
    // The channel nearest the design's wavelength matches best.
    EXPECT_GT(thrown.channels[1].toTarget.ncc, thrown.channels[0].toTarget.ncc);
    EXPECT_GT(thrown.channels[1].toTarget.ncc, thrown.channels[2].toTarget.ncc);
}

TEST_F(OpticsSpectral, WhiteLightKeepsTheDesignAndShowsItsColourFringes)
{
    for (const ChromaticStudyCase& c : study_->cases) {
        SCOPED_TRACE(c.id);
        ASSERT_GT(c.chromatic.whiteLight.width, 0);
        EXPECT_GT(c.chromatic.whiteEfficiency, 0.8);
    }
    // On the axis, sunlight draws the design: the picture under the whole spectrum matches the
    // target as well as the one at the design's wavelength, and it is nearly white.
    const ChromaticStudyCase& base = study("base");
    EXPECT_GT(base.chromatic.whiteToTarget.ncc, base.design.finalMetrics.ncc - 0.03);
    const ColorImage& w = base.chromatic.whiteLight;
    Rgb sum{0, 0, 0};
    for (int j = 0; j < w.height; ++j)
        for (int i = 0; i < w.width; ++i)
            for (int k = 0; k < 3; ++k)
                sum[std::size_t(k)] += w.channel(i, j, k);
    EXPECT_NEAR(sum[0] / sum[1], 1.0, 0.1);
    EXPECT_NEAR(sum[2] / sum[1], 1.0, 0.1);
    // Thrown aside, the spectrum fans out into coloured fringes and the picture loses detail.
    const ChromaticStudyCase& thrown = study("deflected-polycarbonate");
    EXPECT_LT(thrown.chromatic.whiteToTarget.ncc, thrown.design.finalMetrics.ncc - 0.05);
    const double cell = thrown.design.spec.target.surface.width() / thrown.chromatic.whiteLight.width;
    const double cellBase = base.design.spec.target.surface.width() / w.width;
    EXPECT_GT(redBlueOffset(thrown.chromatic.whiteLight) * cell, 4e-3);  // about 9 mm
    EXPECT_LT(redBlueOffset(w) * cellBase, 0.5e-3);
}

TEST(OpticsSpectralPhysics, AMirrorHasNoLateralColour)
{
    json j = example("c-reflective-caustics.json");
    j["settings"]["fidelity"] = "preview";
    j["settings"]["corrections"] = 0;
    auto spec = DesignSpec::fromJson(j, examples());
    ASSERT_TRUE(spec) << spec.message();
    auto d = runDesign(spec.value());
    ASSERT_TRUE(d) << d.message();
    ChromaticSettings st;
    st.trace.fidelity = Fidelity::Preview;
    st.bands = 0;
    auto r = analyseChromatic(d.value(), st);
    ASSERT_TRUE(r) << r.message();
    EXPECT_EQ(r.value().abbe, 0.0);
    EXPECT_EQ(r.value().predictedLateralColour, 0.0);
    EXPECT_LT(r.value().lateralColour, 0.05e-3);
    EXPECT_LT(r.value().centroidSpread, 0.05e-3);
    for (const ChromaticChannel& ch : r.value().channels) {
        EXPECT_EQ(ch.index, 0.0);
        EXPECT_NEAR(ch.scale, 1.0, 1e-3);
    }
    EXPECT_EQ(r.value().whiteLight.width, 0);  // no white-light trace asked for
    EXPECT_EQ(r.value().report["format"], "resonant.chromatic-report");
}

TEST(OpticsSpectralPhysics, AChromaticStudyRefusesAnInvalidVariant)
{
    json j = example("e-chromatic-caustics.json");
    auto refused = [&](const std::function<void(json&)>& edit, const std::string& reason) {
        json k = j;
        edit(k);
        auto s = ChromaticStudySpec::fromJson(k, examples());
        ASSERT_FALSE(s) << reason;
        EXPECT_NE(s.message().find(reason), std::string::npos) << s.message();
    };
    refused([](json& k) { k["chromatic"]["variants"][1]["id"] = "fused-silica"; }, "two chromatic variants");
    refused([](json& k) { k["chromatic"]["variants"][0]["id"] = "base"; }, "not \"base\"");
    refused([](json& k) { k["chromatic"]["variants"][0]["patch"] = {{"element", {{"type", "mirror"}}}}; }, "variant 'fused-silica'");
    refused([](json& k) { k["chromatic"]["wavelengths"] = {100e-9}; }, "between 200 and 2500 nm");
    refused([](json& k) { k["chromatic"]["bands"] = 100; }, "0 (no white-light trace) to 64");
    auto ok = ChromaticStudySpec::fromJson(j, examples());
    ASSERT_TRUE(ok) << ok.message();
    EXPECT_EQ(ok.value().variants.size(), 5u);
    EXPECT_FALSE(ok.value().design.contains("chromatic"));
}
