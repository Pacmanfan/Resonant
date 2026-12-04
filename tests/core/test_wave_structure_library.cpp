// The starter structures of engineered acoustic waves (REQ-CHAT-20261128-090, Prompt 31 section 9.2;
// RES-META-012): examples/wave_structures/catalog.json states for every structure its physical
// principle, model fidelity, frequency range, assumptions, expected behaviour and validation reference.
// Every project loads, every structure's analysis runs, and what the catalogue expects is checked against
// closed forms written here, independently of the analyses: Rayleigh's multipole formula for a square
// array of cylinders, Rytov's relation and the transfer matrices of layers, Ingard's end corrections, the
// Bloch relation of a periodically shunted duct. A structure is called a metamaterial only where its
// stop band opens at a cell resonance far below the Bragg frequency, or where sub-wavelength cells set an
// effective index; the phononic crystals, the Bragg mirrors and the defects are called what they are.
#include "coupling/MetamaterialAnalyses.h"
#include "functional/FunctionalStudy.h"
#include "metastructure/Fidelity.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"

#include <gtest/gtest.h>

#include <cmath>
#include <complex>
#include <filesystem>
#include <fstream>
#include <limits>
#include <set>
#include <sstream>

using namespace resonant;
using namespace resonant::functional;
using nlohmann::json;
namespace fs = std::filesystem;

namespace {

constexpr double kPi = 3.14159265358979323846;
using Cx = std::complex<double>;

const fs::path kExamples = fs::path(RESONANT_SOURCE_DIR) / "examples";

json readJson(const fs::path& file)
{
    std::ifstream in(file);
    return json::parse(in);
}

json catalog() { return readJson(kExamples / "wave_structures" / "catalog.json"); }

struct Example {
    json file;  // the project file as written
    std::unique_ptr<Project> project;
    std::vector<FunctionalStructure> structures;  // bound here: a reference into a temporary result would dangle

    const FunctionalStructure& structure(const std::string& id) const
    {
        for (const FunctionalStructure& s : structures)
            if (s.id == id)
                return s;
        ADD_FAILURE() << "no structure " << id;
        return structures.front();
    }
    // A library material's acoustic value, as the project file states it.
    double acoustic(const std::string& material, const std::string& key) const
    {
        for (const json& m : file["materials"])
            if (m["id"] == material)
                return m["domains"]["acoustic"][key]["value"].get<double>();
        ADD_FAILURE() << "no material " << material;
        return 0.0;
    }
};

Example load(const std::string& relative)
{
    Example e;
    e.file = readJson(kExamples / relative);
    auto loaded = loadProjectFile(kExamples / relative);
    EXPECT_TRUE(loaded) << relative << ": " << loaded.message();
    if (!loaded)
        return e;
    e.project = std::move(loaded.value().project);
    auto structures = structuresOf(*e.project);
    EXPECT_TRUE(structures) << relative << ": " << structures.message();
    if (structures)
        e.structures = structures.value();
    return e;
}

json analyze(const Example& e, const FunctionalStructure& s)
{
    auto d = analyzeDocument(s, *e.project, AnalysisRegistry::instance(), "", nullptr);
    EXPECT_TRUE(d) << s.id << ": " << d.message();
    return d ? d.value() : json::object();
}

json analyze(const Example& e, const std::string& id) { return analyze(e, e.structure(id)); }

double metric(const json& d, const std::string& key)
{
    for (const json& m : d["metrics"])
        if (m["key"] == key)
            return m["value"].is_number() ? m["value"].get<double>() : std::numeric_limits<double>::quiet_NaN();
    ADD_FAILURE() << "no metric " << key;
    return std::numeric_limits<double>::quiet_NaN();
}

const json& curve(const json& d, const std::string& id)
{
    for (const json& c : d["curves"])
        if (c["id"] == id)
            return c;
    ADD_FAILURE() << "no curve " << id;
    static const json none = json::object();
    return none;
}

// --- independent closed forms -------------------------------------------------------------------------------

using Matrix = std::array<Cx, 4>;  // (p, v) or (p, U) transfer matrix, row major

Matrix product(const Matrix& a, const Matrix& b)
{
    return {a[0] * b[0] + a[1] * b[2], a[0] * b[1] + a[1] * b[3], a[2] * b[0] + a[3] * b[2], a[2] * b[1] + a[3] * b[3]};
}

// A fluid layer of thickness d in (p, v): [cos kd, j Z sin kd; j sin kd / Z, cos kd].
Matrix layer(double rho, double c, double d, double f)
{
    const double k = 2 * kPi * f / c, z = rho * c;
    return {Cx(std::cos(k * d)), Cx(0, z * std::sin(k * d)), Cx(0, std::sin(k * d) / z), Cx(std::cos(k * d))};
}

// Transmitted power through a stack between half-spaces of impedance z.
double transmittedPower(const Matrix& m, double z)
{
    const Cx t = 2.0 / (m[0] + m[1] / z + z * m[2] + m[3]);
    return std::norm(t);
}

// Bisection of g on [a, b] where g changes sign.
template <typename G>
double root(G g, double a, double b)
{
    double ga = g(a);
    for (int i = 0; i < 200; ++i) {
        const double m = 0.5 * (a + b), gm = g(m);
        if ((gm > 0) == (ga > 0)) {
            a = m;
            ga = gm;
        } else {
            b = m;
        }
    }
    return 0.5 * (a + b);
}

// The contiguous band around the curve's minimum where y < threshold: {from, to}.
std::pair<double, double> bandBelow(const json& c, double threshold)
{
    const std::vector<double> x = c["x"].get<std::vector<double>>(), y = c["y"].get<std::vector<double>>();
    size_t lowest = 0;
    for (size_t i = 1; i < y.size(); ++i)
        if (y[i] < y[lowest])
            lowest = i;
    size_t lo = lowest, hi = lowest;
    while (lo > 0 && y[lo - 1] < threshold)
        --lo;
    while (hi + 1 < y.size() && y[hi + 1] < threshold)
        ++hi;
    return {x[lo], x[hi]};
}

std::string testSources()
{
    std::string all;
    for (const auto& entry : fs::directory_iterator(fs::path(RESONANT_SOURCE_DIR) / "tests" / "core"))
        if (entry.path().extension() == ".cpp") {
            std::ifstream in(entry.path());
            std::stringstream s;
            s << in.rdbuf();
            all += s.str();
        }
    return all;
}

}  // namespace

TEST(WaveStructureLibrary, TheCatalogueStatesWhatEachStarterStructureIsAndEveryOneLoads)
{
    const json c = catalog();
    ASSERT_EQ(c["format"], "resonant.example-catalog");
    const std::set<std::string> asked{"Simple periodic acoustic medium", "Layered acoustic structure", "Helmholtz-resonator array",
                                      "Membrane-resonator array",        "Graded acoustic structure", "Defect-containing periodic structure",
                                      "Acoustic focusing structure",     "Waveguide structure"};
    std::set<std::string> titles, metamaterials;
    std::set<std::string> fidelities;
    for (metastructure::Fidelity f : metastructure::allFidelities())
        fidelities.insert(std::string(metastructure::toString(f)));
    const std::string sources = testSources();
    for (const json& e : c["entries"]) {
        const std::string id = e["id"];
        titles.insert(e["title"].get<std::string>());
        // What every entry must state.
        for (const char* key : {"physicalPrinciple", "expectedBehaviour", "frequencyRangeBasis"})
            EXPECT_GT(e.value(key, std::string()).size(), 20u) << id << " " << key;
        EXPECT_TRUE(fidelities.count(e["modelFidelity"]["class"].get<std::string>())) << id << ": " << e["modelFidelity"]["class"];
        EXPECT_FALSE(e["modelFidelity"].value("statement", std::string()).empty()) << id;
        const auto range = e["frequencyRangeHz"].get<std::vector<double>>();
        ASSERT_EQ(range.size(), 2u) << id;
        EXPECT_GE(range[0], 0.0) << id;
        EXPECT_LT(range[0], range[1]) << id;
        EXPECT_FALSE(e["assumptions"].empty()) << id;
        EXPECT_FALSE(e["validationReference"].empty()) << id;
        EXPECT_FALSE(e["classification"].value("kind", std::string()).empty()) << id;
        EXPECT_FALSE(e["classification"].value("grounds", std::string()).empty()) << id;
        if (e["classification"]["metamaterial"].get<bool>())
            metamaterials.insert(id);
        // The tests that verify it exist.
        ASSERT_FALSE(e["verifiedBy"].empty()) << id;
        for (const json& t : e["verifiedBy"]) {
            const std::string name = t.get<std::string>();
            const auto dot = name.find('.');
            ASSERT_NE(dot, std::string::npos) << name;
            EXPECT_NE(sources.find("TEST(" + name.substr(0, dot) + ", " + name.substr(dot + 1) + ")"), std::string::npos) << id << ": " << name;
        }
        // The project loads, holds the structure, and the structure is the analysis and model the entry names.
        const Example x = load(e["project"].get<std::string>());
        ASSERT_TRUE(x.project) << id;
        const FunctionalStructure& s = x.structure(e["structure"].get<std::string>());
        EXPECT_EQ(s.analysis.kind, e["analysis"].get<std::string>()) << id;
        const AnalysisKind* kind = AnalysisRegistry::instance().find(s.analysis.kind);
        ASSERT_NE(kind, nullptr) << id;
        const std::string model = s.analysis.model.empty() ? kind->models.front().id : s.analysis.model;
        EXPECT_EQ(model, e["model"].get<std::string>()) << id;
        EXPECT_GT(x.project->scene.objectCount(), 0u) << id;
    }
    EXPECT_EQ(titles, asked);
    // Metamaterial only where a defensible engineered-wave phenomenon is shown (checked by the physics below):
    // the two locally resonant arrays and the gradient-index lens.
    EXPECT_EQ(metamaterials, (std::set<std::string>{"helmholtz-array", "membrane-array", "focusing"}));
}

TEST(WaveStructureLibrary, TheSonicCrystalHasACompleteGapAndItsLongWavesFollowRayleighsFormula)
{
    const Example e = load("wave_structures/a-sonic-crystal.resonant");
    ASSERT_TRUE(e.project);
    const json d = analyze(e, "sc-crystal");
    EXPECT_EQ(d["details"]["fidelity"], "modal model");
    EXPECT_GE(metric(d, "gap.count"), 1.0);
    EXPECT_NEAR(metric(d, "gap.lower"), 8.6e3, 0.2e3);
    EXPECT_NEAR(metric(d, "gap.upper"), 11.0e3, 0.2e3);
    EXPECT_GT(metric(d, "gap.relativeWidth"), 0.2);
    EXPECT_LT(metric(d, "bands.convergence"), 1e-3);
    // Long waves: Rayleigh's formula for a square array of cylinders (Perrins, McKenzie, McPhedran 1979) gives the
    // effective inverse density, 1/rho_eff = (1/rho0) (1 - 2f / (T + f - 0.305827 f^4 / T - 0.013362 f^8 / T)), with
    // T = (1 + e) / (1 - e), e = rho0 / rho1 (the conductivity analogue of the flow round the rods); the compliances
    // add. The dilute mixing rule (Maxwell Garnett) misses the f^4 interaction: 279.8 m/s here.
    const json cell = e.structure("sc-crystal").analysis.settings["cell"];
    const double a = cell["lattice"]["vectors"][0][0].get<double>(), r = cell["regions"][0]["shape"]["radius"].get<double>();
    const double rho0 = e.acoustic("mat-air", "density"), c0 = e.acoustic("mat-air", "soundSpeed");
    const double rho1 = e.acoustic("mat-aluminum", "density"), c1 = e.acoustic("mat-aluminum", "soundSpeed");
    const double f = kPi * r * r / (a * a), eps = rho0 / rho1, t = (1 + eps) / (1 - eps);
    const double inverseDensity = (1.0 - 2.0 * f / (t + f - 0.305827 * std::pow(f, 4) / t - 0.013362 * std::pow(f, 8) / t)) / rho0;
    const double modulus = 1.0 / (f / (rho1 * c1 * c1) + (1.0 - f) / (rho0 * c0 * c0));
    const double rayleigh = std::sqrt(modulus * inverseDensity);
    EXPECT_NEAR(metric(d, "longWave.speed"), rayleigh, 3e-3 * rayleigh);
    EXPECT_LT(metric(d, "longWave.speed"), c0);
    // The radius is a design parameter of the structure: thinner rods, a narrower gap.
    FunctionalStructure thin = e.structure("sc-crystal");
    for (auto& p : thin.parameters)
        if (p.id == "r")
            p.value = 0.005;
    const json t2 = analyze(e, thin);
    EXPECT_LT(metric(t2, "gap.relativeWidth"), metric(d, "gap.relativeWidth"));
}

TEST(WaveStructureLibrary, TheLayeredStackFollowsRytovsRelationAndItsTransferMatrices)
{
    const Example e = load("wave_structures/b-layered-stack.resonant");
    ASSERT_TRUE(e.project);
    const json cell = e.structure("ls-medium").analysis.settings["cell"];
    const double a = cell["lattice"]["vectors"][0][0].get<double>(), from = cell["regions"][0]["shape"]["from"].get<double>();
    const double d1 = from * a, d2 = (1.0 - from) * a;
    const double rho1 = e.acoustic("mat-water", "density"), c1 = e.acoustic("mat-water", "soundSpeed");
    const double rho2 = e.acoustic("mat-acrylic", "density"), c2 = e.acoustic("mat-acrylic", "soundSpeed");
    const double z1 = rho1 * c1, z2 = rho2 * c2;
    // Rytov: cos(q a) = cos(k1 d1) cos(k2 d2) - (z1/z2 + z2/z1)/2 sin(k1 d1) sin(k2 d2); the first stop band where |.| > 1.
    const auto rytov = [&](double f) {
        const double p1 = 2 * kPi * f * d1 / c1, p2 = 2 * kPi * f * d2 / c2;
        return std::cos(p1) * std::cos(p2) - 0.5 * (z1 / z2 + z2 / z1) * std::sin(p1) * std::sin(p2);
    };
    const auto outside = [&](double f) { return std::abs(rytov(f)) - 1.0; };
    double lower = 0.0;
    for (double f = 1e3; f < 300e3 && lower == 0.0; f += 100.0)
        if (outside(f) > 0)
            lower = root(outside, f - 100.0, f);
    double upper = 0.0;
    for (double f = lower + 100.0; f < 300e3 && upper == 0.0; f += 100.0)
        if (outside(f) < 0)
            upper = root(outside, f - 100.0, f);
    ASSERT_GT(lower, 0.0);
    ASSERT_GT(upper, lower);
    const json medium = analyze(e, "ls-medium");
    EXPECT_EQ(medium["details"]["fidelity"], "analytical unit-cell model");
    EXPECT_NEAR(metric(medium, "gap.lower"), lower, 1e-6 * lower);
    EXPECT_NEAR(metric(medium, "gap.upper"), upper, 1e-6 * upper);
    EXPECT_NEAR(lower, 77.6e3, 0.1e3);  // as the catalogue states
    EXPECT_NEAR(upper, 126.3e3, 0.1e3);
    // Long waves: Wood's rule (densities averaged along the normal, compliances averaged).
    const double phi = d1 / a, rho = phi * rho1 + (1 - phi) * rho2, k = 1.0 / (phi / (z1 * c1) + (1 - phi) / (z2 * c2));
    EXPECT_NEAR(metric(medium, "longWave.speed"), std::sqrt(k / rho), 1e-5 * std::sqrt(k / rho));

    // The finite stack of eight cells in water: every frequency against the product of the layers' transfer matrices.
    const json stack = analyze(e, "ls-stack");
    const int cells = e.structure("ls-stack").analysis.settings["structure"]["counts"][0].get<int>();
    ASSERT_EQ(cells, 8);
    const json& t = curve(stack, "transmitted");
    const auto fx = t["x"].get<std::vector<double>>(), ty = t["y"].get<std::vector<double>>();
    ASSERT_EQ(fx.size(), 291u);
    double lowFrequencyMean = 0.0;
    int lowFrequencyPoints = 0;
    for (size_t i = 0; i < fx.size(); ++i) {
        Matrix m{Cx(1), Cx(0), Cx(0), Cx(1)};
        for (int n = 0; n < cells; ++n)
            m = product(m, product(layer(rho1, c1, d1, fx[i]), layer(rho2, c2, d2, fx[i])));
        EXPECT_NEAR(ty[i], transmittedPower(m, z1), 1e-9) << fx[i];
        if (fx[i] <= 50e3) {
            lowFrequencyMean += ty[i];
            ++lowFrequencyPoints;
        }
    }
    const double least = metric(stack, "transmission.minimum");
    EXPECT_LT(least, 2e-5);
    EXPECT_GT(metric(stack, "transmission.minimumFrequency"), lower);
    EXPECT_LT(metric(stack, "transmission.minimumFrequency"), upper);
    EXPECT_GT(lowFrequencyMean / lowFrequencyPoints, 0.9);
}

TEST(WaveStructureLibrary, TheResonatorArraysStopSoundAtTheirResonanceFarBelowTheBraggFrequency)
{
    // Helmholtz resonators on a duct (metamaterials/b-resonator-duct).
    {
        const Example e = load("metamaterials/b-resonator-duct.resonant");
        ASSERT_TRUE(e.project);
        const json d = analyze(e, "fs-resonator-duct");
        const json& g = e.file["scene"]["objects"][0]["geometry"]["parameters"];
        const double R = g["cavityRadius"].get<double>(), L = g["cavityLength"].get<double>(), rn = g["neckRadius"].get<double>(),
                     ln = g["neckLength"].get<double>();
        const double c0 = e.structure("fs-resonator-duct").environment.value("soundSpeed", 343.0);
        const double spacing = 0.05, ductRadius = 0.025;  // the structure's free parameters
        // Ingard's end corrections: flanged outside, 8 r / (3 pi) (1 - 1.25 r / R) inside the cavity.
        const double effectiveNeck = ln + 8 * rn / (3 * kPi) + 8 * rn / (3 * kPi) * (1 - 1.25 * rn / R);
        const double volume = kPi * R * R * L, neck = kPi * rn * rn;
        const double f0 = c0 / (2 * kPi) * std::sqrt(neck / (volume * effectiveNeck));
        EXPECT_NEAR(metric(d, "duct.resonatorF0"), f0, 1e-6 * f0);
        const double ratio = volume / (kPi * ductRadius * ductRadius * spacing);
        EXPECT_NEAR(metric(d, "duct.negativeModulusUpper"), f0 * std::sqrt(1 + ratio), 1e-6 * f0);
        EXPECT_LT(metric(d, "gap1.lower"), f0);
        EXPECT_GT(metric(d, "gap1.upper"), f0);
        EXPECT_LT(metric(d, "gap1.transmissionDb"), -20.0);
        // A metamaterial: the gap at the resonance, far below the Bragg frequency, with sub-wavelength cells.
        EXPECT_NEAR(metric(d, "duct.braggFrequency"), c0 / (2 * spacing), 1e-9);
        EXPECT_LT(metric(d, "gap1.upper"), 0.3 * metric(d, "duct.braggFrequency"));
        EXPECT_LT(spacing * f0 / c0, 0.1);
    }
    // Membranes in the wall of a duct (wave_structures/c-membrane-duct).
    {
        const Example e = load("wave_structures/c-membrane-duct.resonant");
        ASSERT_TRUE(e.project);
        const FunctionalStructure& s = e.structure("md-array");
        const json& st = s.analysis.settings;
        const json& res = st["cell"]["resonators"][0]["parameters"];
        const double a = st["cell"]["lattice"]["vectors"][0][0].get<double>(), area = st["ductArea"].get<double>();
        const double m = res["mass"].get<double>(), k = res["stiffness"].get<double>(), A = res["area"].get<double>();
        const double rho0 = e.acoustic("mat-air", "density"), c0 = e.acoustic("mat-air", "soundSpeed"), z0 = rho0 * c0 / area;
        const double f0 = std::sqrt(k / m) / (2 * kPi);
        ASSERT_NEAR(f0, 400.0, 1e-9);
        // The periodically shunted duct: cell = duct a/2, shunt Y = 1 / (j (w M - 1 / (w C))), duct a/2 in (p, U);
        // its stop band where |(M11 + M22) / 2| > 1.
        const double M = m / (A * A), C = A * A / k;
        const auto halfTrace = [&](double f) {
            const double w = 2 * kPi * f, ka = w / c0 * a / 2;
            const Matrix duct{Cx(std::cos(ka)), Cx(0, z0 * std::sin(ka)), Cx(0, std::sin(ka) / z0), Cx(std::cos(ka))};
            const Matrix shunt{Cx(1), Cx(0), 1.0 / Cx(0, w * M - 1 / (w * C)), Cx(1)};
            const Matrix cellMatrix = product(product(duct, shunt), duct);
            return std::abs(0.5 * (cellMatrix[0] + cellMatrix[3]).real()) - 1.0;
        };
        const double edgeLow = root(halfTrace, 350.0, 399.0), edgeHigh = root(halfTrace, 500.0, 700.0);
        EXPECT_NEAR(edgeLow, 390.9, 0.5);
        EXPECT_NEAR(edgeHigh, 615.0, 0.5);
        const json d = analyze(e, s);
        EXPECT_EQ(d["details"]["fidelity"], "analytical unit-cell model");
        // The retrieved bulk modulus is negative across that stop band (one interval, edges within the frequency step).
        const json& negative = d["details"]["negativeProperties"]["negativeRetrievedBulkModulus"];
        ASSERT_EQ(negative.size(), 1u) << negative.dump();
        const double step = (st["frequencyHighHz"].get<double>() - st["frequencyLowHz"].get<double>()) / (st["frequencyPoints"].get<double>() - 1);
        EXPECT_NEAR(negative[0][0].get<double>(), edgeLow, step);
        EXPECT_NEAR(negative[0][1].get<double>(), edgeHigh, step);
        // The long-wave limit agrees: negative from f0 to f0 sqrt(1 + F), within its own error (the cell is 0.09 of the
        // wavelength at the upper edge: 1.2 % of f0 here); slower sound below f0.
        const double F = rho0 * c0 * c0 * C / (area * a), fl = st["frequencyLowHz"].get<double>();
        EXPECT_NEAR(edgeHigh, f0 * std::sqrt(1 + F), 0.02 * f0);
        const double slow = c0 / std::sqrt(1 + F / (1 - fl * fl / (f0 * f0)));
        EXPECT_NEAR(metric(d, "effective.soundSpeed"), slow, 5e-3 * slow);
        EXPECT_NEAR(slow, 220.0, 1.0);
        // A metamaterial: sub-wavelength cells, the stop band far below the Bragg frequency.
        EXPECT_LT(a * f0 / c0, 0.1);
        EXPECT_LT(negative[0][1].get<double>(), 0.3 * c0 / (2 * a));
    }
}

TEST(WaveStructureLibrary, TheGradedStackReflectsOverAWiderBandThanItsUniformReference)
{
    const Example e = load("wave_structures/d-graded-stack.resonant");
    ASSERT_TRUE(e.project);
    const json graded = analyze(e, "gs-graded"), uniform = analyze(e, "gs-uniform");
    const json& assembly = e.structure("gs-graded").analysis.settings["structure"];
    const json& cell = assembly["cell"];
    const double a = cell["lattice"]["vectors"][0][0].get<double>(), from = cell["regions"][0]["shape"]["from"].get<double>();
    const double first = assembly["gradings"][0]["start"].get<double>(), last = assembly["gradings"][0]["end"].get<double>();
    const int cells = assembly["counts"][0].get<int>();
    const double rho1 = e.acoustic("mat-water", "density"), c1 = e.acoustic("mat-water", "soundSpeed");
    const double rho2 = e.acoustic("mat-acrylic", "density"), c2 = e.acoustic("mat-acrylic", "soundSpeed");
    // Every frequency against the product of the graded cells' transfer matrices (each cell scaled as a whole).
    for (const auto& [d, isGraded] : {std::pair<const json&, bool>{graded, true}, {uniform, false}}) {
        const json& t = curve(d, "transmitted");
        const auto fx = t["x"].get<std::vector<double>>(), ty = t["y"].get<std::vector<double>>();
        for (size_t i = 0; i < fx.size(); ++i) {
            Matrix m{Cx(1), Cx(0), Cx(0), Cx(1)};
            for (int n = 0; n < cells; ++n) {
                const double length = isGraded ? first + (last - first) * n / (cells - 1) : a;
                m = product(m, product(layer(rho1, c1, from * length, fx[i]), layer(rho2, c2, (1 - from) * length, fx[i])));
            }
            EXPECT_NEAR(ty[i], transmittedPower(m, rho1 * c1), 1e-9) << fx[i];
        }
    }
    const auto [gLow, gHigh] = bandBelow(curve(graded, "transmitted"), 0.1);
    const auto [uLow, uHigh] = bandBelow(curve(uniform, "transmitted"), 0.1);
    // The uniform reference stops between the edges of Rytov's band (77.6 to 126.3 kHz, the layered example's cell).
    EXPECT_NEAR(uLow, 77.6e3, 1.5e3);
    EXPECT_NEAR(uHigh, 126.3e3, 1.5e3);
    // The graded stack covers the middle of the Bragg bands of its first and last cells, and a much wider band.
    const double centre = 0.5 * (77.6e3 + 126.3e3);
    EXPECT_LT(gLow, centre * a / first);
    EXPECT_GT(gHigh, centre * a / last);
    EXPECT_GT(gHigh - gLow, 1.5 * (uHigh - uLow));
}

TEST(WaveStructureLibrary, APointDefectHoldsAStateAndALineDefectGuidesInsideTheGap)
{
    {
        const Example e = load("wave_structures/e-point-defect.resonant");
        ASSERT_TRUE(e.project);
        const json d = analyze(e, "pd-defect");
        ASSERT_GE(metric(d, "defect.count"), 1.0);
        const double f = metric(d, "defect.frequency");
        // Inside the host's complete gap, as the same result computes it, and inside the gap the defect analysis used.
        EXPECT_GT(f, metric(d, "gap.lower"));
        EXPECT_LT(f, metric(d, "gap.upper"));
        EXPECT_GT(f, metric(d, "defect.gapLower"));
        EXPECT_LT(f, metric(d, "defect.gapUpper"));
        EXPECT_NEAR(f, 9.97e3, 0.1e3);
        // Concentrated in the emptied cell (a 25th of the supercell's area) and decaying into the crystal.
        EXPECT_GT(metric(d, "defect.cellShare"), 3.0 / 25.0);
        EXPECT_LT(metric(d, "defect.edgeRatio"), 0.1);
        EXPECT_EQ(d["details"]["defect"]["kind"], "point");
        EXPECT_EQ(d["details"]["defect"]["cells"], 5);
        // What the model cannot hold is refused: an unknown defect, and a defect of a layered model.
        FunctionalStructure odd = e.structure("pd-defect");
        odd.analysis.settings["defect"]["kind"] = "ring";
        auto refused = analyzeDocument(odd, *e.project, AnalysisRegistry::instance(), "", nullptr);
        ASSERT_FALSE(refused);
        EXPECT_NE(refused.message().find("defect.kind"), std::string::npos) << refused.message();
    }
    {
        const Example e = load("wave_structures/f-line-defect-guide.resonant");
        ASSERT_TRUE(e.project);
        const json d = analyze(e, "lg-guide");
        ASSERT_GE(metric(d, "guide.count"), 1.0);
        EXPECT_GT(metric(d, "guide.lowest"), metric(d, "guide.gapLower"));
        EXPECT_LT(metric(d, "guide.highest"), metric(d, "guide.gapUpper"));
        EXPECT_GE(metric(d, "guide.gapLower"), metric(d, "gap.lower") - 1.0);
        EXPECT_LE(metric(d, "guide.gapUpper"), metric(d, "gap.upper") + 1.0);
        // Guided: most of |p|^2 in the emptied row (a seventh of the area), even about it, nothing in the far cladding.
        EXPECT_NEAR(metric(d, "guide.channelArea"), 1.0 / 7.0, 1e-12);
        EXPECT_GT(metric(d, "guide.channelShare"), 3.0 * metric(d, "guide.channelArea"));
        EXPECT_GT(metric(d, "guide.parity"), 0.9);
        EXPECT_LT(metric(d, "guide.claddingDecay"), 0.01);
        const json& band = curve(d, "guide1");
        EXPECT_FALSE(band["x"].empty());
        EXPECT_EQ(d["details"]["defect"]["kind"], "line");
    }
}
