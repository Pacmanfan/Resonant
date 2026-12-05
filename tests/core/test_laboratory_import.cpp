// Importing measurement files (RES-LAB-003, -004): units and metadata from the file,
// conversions recorded, the raw bytes' digest kept, and every problem of an invalid file
// reported with its row and column - nothing discarded silently.
#include "laboratory/LabImport.h"
#include "laboratory/Sha256.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <string>
#include <tuple>
#include <vector>

using namespace resonant;
using namespace resonant::laboratory;
namespace ex = resonant::experiments;

namespace {

bool has(const ImportReport& r, const std::string& code, const std::string& severity)
{
    for (const auto& i : r.issues)
        if (i.code == code && i.severity == severity)
            return true;
    return false;
}

ImportResult csv(const std::string& text, ImportOptions o = {})
{
    if (o.fileName.empty())
        o.fileName = "data.csv";
    return importData(text, o);
}

}  // namespace

TEST(LaboratoryImport, Sha256KnownVectors)
{
    EXPECT_EQ(sha256Hex(""), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    EXPECT_EQ(sha256Hex("abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    EXPECT_EQ(sha256Hex(std::string(1000, 'a')).size(), 64u);
}

TEST(LaboratoryImport, FrequencyResponseWithUnitsAndMetadata)
{
    const std::string text = "# quantity: Displacement\n# instrument: impact hammer and accelerometer (example)\n# provenance: synthetic\n"
                             "# uncertainty: 2 %\nfrequency [kHz], magnitude [mm/N], phase [deg]\n0.1, 1.0, -10\n0.2, 2.0, -90\n0.3, 0.5, -170\n";
    const ImportResult r = csv(text);
    ASSERT_TRUE(r.report.accepted) << r.report.toJson().dump();
    ASSERT_EQ(r.datasets.size(), 1u);
    const auto& d = r.datasets[0];
    EXPECT_EQ(d.record.kind, ex::MeasurementKind::TransferFunction);
    EXPECT_EQ(d.record.quantity.quantity, ex::Quantity::Displacement);
    ASSERT_TRUE(d.record.quantity.per.has_value());
    EXPECT_EQ(*d.record.quantity.per, ex::Quantity::Force);
    EXPECT_DOUBLE_EQ(d.data.axis[1], 200.0);                       // kHz -> Hz
    EXPECT_NEAR(std::abs(d.data.complex[1]), 2.0e-3, 1e-15);       // mm/N -> m/N
    EXPECT_NEAR(std::arg(d.data.complex[1]), -3.14159265358979 / 2, 1e-12);  // deg -> rad
    EXPECT_EQ(d.record.category, ex::DataCategory::Raw);
    EXPECT_TRUE(d.record.simulatedDevice);  // synthetic: generated, not measured
    EXPECT_NE(d.record.note.find("synthetic"), std::string::npos);
    EXPECT_EQ(d.record.acquisition["source"]["sha256"], sha256Hex(text));
    EXPECT_TRUE(d.record.history.empty());  // raw: no processing
    ASSERT_EQ(d.record.acquisition["importSteps"].size(), 1u);
    EXPECT_EQ(d.record.acquisition["importSteps"][0]["operation"], "import");
    EXPECT_NEAR(d.record.uncertainty.combinedRelative(), 0.02, 1e-15);
    EXPECT_EQ(r.report.kind, "frequency-response");
    EXPECT_EQ(r.report.sha256, sha256Hex(text));
}

TEST(LaboratoryImport, TimeSeriesAndConversions)
{
    const ImportResult r = csv("# provenance: measured\n# instrument: thermocouple logger\ntime [ms], temperature [degC]\n0, 20\n100, 21\n200, 22.5\n");
    ASSERT_TRUE(r.report.accepted);
    const auto& d = r.datasets[0];
    EXPECT_EQ(d.record.quantity.quantity, ex::Quantity::Temperature);
    EXPECT_NEAR(d.data.real[0], 293.15, 1e-12);  // degC -> K, recorded
    EXPECT_NEAR(d.record.timeBase.sampleRateHz, 10.0, 1e-12);
    EXPECT_TRUE(has(r.report, "conversion", "info"));
    EXPECT_FALSE(d.record.simulatedDevice);
}

TEST(LaboratoryImport, InvalidDatasetsAreReportedAndNothingIsDiscarded)
{
    // Missing unit: no dataset.
    ImportResult r = csv("# provenance: measured\ntime [s], voltage\n0, 1\n1, 2\n");
    EXPECT_FALSE(r.report.accepted);
    EXPECT_TRUE(r.datasets.empty());
    EXPECT_TRUE(has(r.report, "missing-unit", "error"));
    // A malformed row: an error with its row; with acceptPartial, the row is left out and that is recorded.
    const std::string malformed = "# provenance: measured\n# instrument: daq\ntime [s], voltage [V]\n0, 1\n1, 2, 3\n2, 3\n";
    r = csv(malformed);
    EXPECT_FALSE(r.report.accepted);
    bool rowFound = false;
    for (const auto& i : r.report.issues)
        rowFound = rowFound || (i.code == "malformed-row" && i.row == 5);
    EXPECT_TRUE(rowFound);
    ImportOptions partial;
    partial.acceptPartial = true;
    r = csv(malformed, partial);
    ASSERT_TRUE(r.report.accepted);
    EXPECT_EQ(r.datasets[0].data.real.size(), 2u);
    EXPECT_EQ(r.datasets[0].record.acquisition["importSteps"].back()["operation"], "exclude-rows");
    EXPECT_FALSE(r.datasets[0].record.quality.notes.empty());
    // NaN and infinity: kept as read, each reported.
    r = csv("# provenance: measured\n# instrument: daq\ntime [s], voltage [V]\n0, 1\n1, nan\n2, inf\n3,\n");
    ASSERT_TRUE(r.report.accepted);
    EXPECT_TRUE(std::isnan(r.datasets[0].data.real[1]));
    EXPECT_TRUE(std::isinf(r.datasets[0].data.real[2]));
    EXPECT_TRUE(has(r.report, "not-finite", "warning"));
    EXPECT_TRUE(has(r.report, "missing-value", "warning"));
    // Timestamps.
    EXPECT_TRUE(has(csv("time [s], voltage [V]\n0, 1\n2, 2\n1, 3\n").report, "non-monotonic-time", "error"));
    EXPECT_TRUE(has(csv("time [s], voltage [V]\n0, 1\n1, 2\n1, 3\n").report, "duplicate-time", "error"));
    EXPECT_TRUE(has(csv("time [s], voltage [V]\n0, 1\n1, 2\n3, 3\n4, 3\n").report, "inconsistent-sampling", "warning"));
    EXPECT_TRUE(has(csv("# sample rate: 100\ntime [s], voltage [V]\n0, 1\n1, 2\n2, 3\n").report, "sampling-mismatch", "warning"));
    // A missing channel, an unknown unit, missing metadata, a missing frame.
    ImportOptions expect;
    expect.expectedColumns = {"current"};
    EXPECT_TRUE(has(csv("time [s], voltage [V]\n0, 1\n1, 2\n", expect).report, "missing-column", "error"));
    EXPECT_TRUE(has(csv("time [s], speed [furlong/s]\n0, 1\n1, 2\n").report, "unknown-unit", "error"));
    EXPECT_TRUE(has(csv("time [s], voltage [V]\n0, 1\n1, 2\n").report, "missing-metadata", "warning"));
    EXPECT_TRUE(has(csv("# provenance: measured\nx [m], y [m], z [m], pressure [Pa]\n0,0,0,1\n1,0,0,2\n").report, "missing-frame", "warning"));
    // Empty, malformed JSON, not a WAVE.
    EXPECT_TRUE(has(csv("").report, "empty", "error"));
    ImportOptions js;
    js.fileName = "bad.json";
    EXPECT_TRUE(has(importData("{not json", js).report, "unreadable", "error"));
    ImportOptions wv;
    wv.fileName = "bad.wav";
    EXPECT_TRUE(has(importData("RIFFxxxxNOPE", wv).report, "unreadable", "error"));
}

TEST(LaboratoryImport, JsonScalarsAndWave)
{
    ImportOptions js;
    js.fileName = "q.json";
    const ImportResult s = importData(R"({"format": "resonant.dataset", "metadata": {"provenance": "measured", "instrument": "network analyser"},
        "scalars": [{"name": "resonance", "quantity": "Frequency", "unit": "kHz", "value": 2.5, "uncertainty": 0.01}]})", js);
    ASSERT_TRUE(s.report.accepted) << s.report.toJson().dump();
    EXPECT_EQ(s.datasets[0].record.kind, ex::MeasurementKind::Scalar);
    EXPECT_DOUBLE_EQ(s.datasets[0].data.real[0], 2500.0);
    EXPECT_DOUBLE_EQ(s.datasets[0].record.uncertainty.combinedStandard(2500.0), 10.0);
    // A 16-bit stereo WAVE, written here.
    std::string wav = "RIFF";
    const auto u32 = [&](uint32_t v) {
        for (int i = 0; i < 4; ++i)
            wav.push_back(static_cast<char>((v >> (8 * i)) & 0xff));
    };
    const auto u16 = [&](uint16_t v) {
        wav.push_back(static_cast<char>(v & 0xff));
        wav.push_back(static_cast<char>(v >> 8));
    };
    const int frames = 4;
    u32(36 + frames * 4);
    wav += "WAVEfmt ";
    u32(16);
    u16(1);
    u16(2);
    u32(8000);
    u32(8000 * 4);
    u16(4);
    u16(16);
    wav += "data";
    u32(frames * 4);
    for (int f = 0; f < frames; ++f) {
        u16(static_cast<uint16_t>(16384));                     // +0.5
        u16(static_cast<uint16_t>(static_cast<int16_t>(-16384)));  // -0.5
    }
    ImportOptions wo;
    wo.fileName = "tap.wav";
    wo.provenance = "measured";
    const ImportResult w = importData(wav, wo);
    ASSERT_TRUE(w.report.accepted) << w.report.toJson().dump();
    ASSERT_EQ(w.datasets.size(), 2u);
    EXPECT_EQ(w.datasets[0].record.quantity.quantity, ex::Quantity::DigitalFullScale);
    EXPECT_DOUBLE_EQ(w.datasets[0].record.timeBase.sampleRateHz, 8000.0);
    EXPECT_DOUBLE_EQ(w.datasets[0].data.real[0], 0.5);
    EXPECT_DOUBLE_EQ(w.datasets[1].data.real[0], -0.5);
}

// REQ-CHAT-20261204-003: a declared quantity is recognised by its canonical name or its
// identifier, in any letter case, for every quantity; an unknown one is refused with the
// reason instead of falling back to the unit's quantity (which read S11 data as strain).
TEST(LaboratoryImport, EveryDeclaredQuantityIsRecognisedByItsNameAndAnUnknownOneIsRefused)
{
    const auto& all = ex::allQuantities();
    ASSERT_EQ(all.size(), static_cast<size_t>(ex::Quantity::Irradiance) + 1);
    for (size_t i = 0; i < all.size(); ++i)
        EXPECT_EQ(all[i], static_cast<ex::Quantity>(i));
    for (ex::Quantity q : all) {
        const std::string name(ex::toString(q)), id(ex::quantityIdentifier(q));
        std::string spaced = name, upper = name;
        std::replace(spaced.begin(), spaced.end(), '-', ' ');
        std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        for (const std::string& text : {name, id, spaced, upper}) {
            auto r = ex::quantityFromName(text);
            ASSERT_TRUE(r) << text << ": " << r.message();
            EXPECT_EQ(r.value(), q) << text;
        }
        // Through the importer: a column named neutrally, in the quantity's SI unit, takes the declared quantity.
        const std::string unit(ex::siUnit(q));
        for (const std::string& text : {name, id}) {
            const ImportResult r = csv("# provenance: synthetic\n# quantity: " + text + "\ntime [s], reading [" + unit + "]\n0, 1\n1, 2\n");
            ASSERT_TRUE(r.report.accepted) << text << ": " << r.report.toJson().dump();
            ASSERT_EQ(r.datasets.size(), 1u) << text;
            EXPECT_EQ(r.datasets[0].record.quantity.quantity, q) << text << " [" << unit << "]";
            EXPECT_FALSE(has(r.report, "assumed-quantity", "info")) << text;
            EXPECT_FALSE(has(r.report, "quantity-mismatch", "warning")) << text;
        }
    }
    // Full scale is a dimensionless reading: declared over a [1] column it is kept as full scale.
    ImportResult fs = csv("# provenance: measured\n# instrument: daq\n# quantity: DigitalFullScale\ntime [s], channel [1]\n0, 0.5\n1, -0.5\n");
    ASSERT_TRUE(fs.report.accepted) << fs.report.toJson().dump();
    EXPECT_EQ(fs.datasets[0].record.quantity.quantity, ex::Quantity::DigitalFullScale);
    // The framework's own records stay exact.
    EXPECT_FALSE(ex::quantityFromString("ScatteringParameter"));
    EXPECT_FALSE(ex::quantityFromName(""));

    // The S11 file of example d: before the fix, '# quantity: ScatteringParameter' was not recognised and the [1]
    // column was stored as strain [m/m].
    const std::string s11 = "# provenance: synthetic\n# instrument: synthetic network analyser (example)\n# quantity: ScatteringParameter\n"
                            "frequency [GHz], real [1], imag [1], uncertainty [1]\n2, -0.90, 0.43, 0.0042\n2.05, -0.90, 0.44, 0.0042\n";
    ImportResult r = csv(s11);
    ASSERT_TRUE(r.report.accepted) << r.report.toJson().dump();
    EXPECT_EQ(r.datasets[0].record.quantity.quantity, ex::Quantity::ScatteringParameter);
    EXPECT_EQ(r.datasets[0].record.quantity.unit(), "1");
    EXPECT_EQ(r.datasets[0].record.domain, PhysicsDomain::Electromagnetic);
    EXPECT_FALSE(has(r.report, "assumed-quantity", "info"));

    // An unknown declared quantity: refused with the reason and the known names; nothing falls back silently.
    r = csv("# provenance: synthetic\n# quantity: Scattering Parametre\nfrequency [Hz], real [1], imag [1]\n1, 0.5, 0.1\n2, 0.4, 0.2\n");
    EXPECT_FALSE(r.report.accepted);
    EXPECT_TRUE(r.datasets.empty());
    ASSERT_TRUE(has(r.report, "unknown-quantity", "error"));
    for (const auto& i : r.report.issues)
        if (i.code == "unknown-quantity") {
            EXPECT_NE(i.message.find("Scattering Parametre"), std::string::npos) << i.message;
            EXPECT_NE(i.message.find("s-parameter"), std::string::npos) << i.message;
        }
    // With partial acceptance the data is kept, the error stays in the report.
    ImportOptions partial;
    partial.acceptPartial = true;
    r = csv("# provenance: synthetic\n# quantity: Scattering Parametre\nfrequency [Hz], real [1], imag [1]\n1, 0.5, 0.1\n2, 0.4, 0.2\n", partial);
    ASSERT_TRUE(r.report.accepted);
    EXPECT_TRUE(has(r.report, "unknown-quantity", "error"));
    EXPECT_FALSE(r.datasets[0].record.quality.notes.empty());
    // The axis of a sweep, and a JSON scalar.
    EXPECT_TRUE(has(csv("# provenance: synthetic\n# axis quantity: lenght\ndepth [mm], temperature [K]\n1, 300\n2, 301\n").report, "unknown-quantity", "error"));
    ImportOptions js;
    js.fileName = "s.json";
    r = importData(R"({"format": "resonant.dataset", "metadata": {"provenance": "measured", "instrument": "meter"},
        "scalars": [{"name": "gain", "quantity": "Gainz", "unit": "1", "value": 2.0}]})", js);
    EXPECT_FALSE(r.report.accepted);
    EXPECT_TRUE(has(r.report, "unknown-quantity", "error"));

    // A declared ratio, a declaration the unit does not fit (said, with what was taken), a column named by a quantity.
    r = csv("# provenance: synthetic\n# quantity: Velocity per Voltage\nfrequency [Hz], magnitude [m/s/V]\n1, 0.5\n2, 0.4\n");
    ASSERT_TRUE(r.report.accepted) << r.report.toJson().dump();
    EXPECT_EQ(r.datasets[0].record.quantity.quantity, ex::Quantity::Velocity);
    ASSERT_TRUE(r.datasets[0].record.quantity.per.has_value());
    EXPECT_EQ(*r.datasets[0].record.quantity.per, ex::Quantity::Voltage);
    r = csv("# provenance: synthetic\n# quantity: voltage\ntime [s], current [A]\n0, 1\n1, 2\n");
    ASSERT_TRUE(r.report.accepted);
    EXPECT_EQ(r.datasets[0].record.quantity.quantity, ex::Quantity::Current);
    EXPECT_TRUE(has(r.report, "quantity-mismatch", "warning"));
    r = csv("# provenance: synthetic\ntime [s], s-parameter [1], angle [rad]\n0, 1, 0.1\n1, 2, 0.2\n");
    ASSERT_TRUE(r.report.accepted);
    EXPECT_EQ(r.datasets[0].record.quantity.quantity, ex::Quantity::ScatteringParameter);
    EXPECT_EQ(r.datasets[1].record.quantity.quantity, ex::Quantity::Angle);
    EXPECT_FALSE(has(r.report, "assumed-quantity", "info"));
}

// Touchstone (REQ-CHAT-20261204-007): the format of vector network analyser measurements. One
// s-parameter dataset per S_ij over frequency in Hz; the frequency unit, the number format and the
// reference impedance are what the file states, kept in the record with the conversion.
TEST(LaboratoryImport, TouchstoneFilesInEveryUnitAndNumberFormatGiveTheSameSParameter)
{
    // One S11 of 0.5 at -60 degrees at 1 and 2 GHz, written in RI, MA and DB with Hz, MHz and GHz.
    const std::complex<double> s = std::polar(0.5, -60.0 * std::acos(-1.0) / 180.0);
    const std::string header = "! provenance: synthetic\n! instrument: example analyser\n";
    char ri[256], ma[256], db[256];
    std::snprintf(ri, sizeof ri, "# HZ S RI R 50\n1e9 %.12g %.12g\n2e9 %.12g %.12g\n", s.real(), s.imag(), s.real(), s.imag());
    std::snprintf(ma, sizeof ma, "# MHz S MA R 50\n1000 0.5 -60\n2000 0.5 -60\n");
    std::snprintf(db, sizeof db, "# GHz S DB R 50\n1 %.12g -60\n2 %.12g -60\n", 20.0 * std::log10(0.5), 20.0 * std::log10(0.5));
    const std::vector<std::tuple<std::string, std::string, std::string>> files = {{ri, "HZ", "RI"}, {ma, "MHZ", "MA"}, {db, "GHZ", "DB"}};
    for (const auto& [text, unit, format] : files) {
        ImportOptions o;
        o.fileName = "sheet.s1p";
        const ImportResult r = importData(header + text, o);
        ASSERT_TRUE(r.report.accepted) << format << ": " << r.report.toJson().dump();
        EXPECT_EQ(r.report.format, "touchstone");
        EXPECT_EQ(r.report.kind, "frequency-response");
        EXPECT_EQ(r.report.provenance, "synthetic");
        ASSERT_EQ(r.datasets.size(), 1u);
        const ImportedDataset& d = r.datasets[0];
        EXPECT_EQ(d.record.quantity.quantity, ex::Quantity::ScatteringParameter);
        EXPECT_EQ(d.record.quantity.unit(), "1");
        EXPECT_EQ(d.record.id, "sheet-s11");
        ASSERT_EQ(d.data.axis, (std::vector<double>{1e9, 2e9})) << format;
        ASSERT_EQ(d.data.complex.size(), 2u);
        for (const auto& v : d.data.complex)
            EXPECT_LT(std::abs(v - s), 1e-12) << format;
        const auto& ts = d.record.acquisition["touchstone"];
        EXPECT_EQ(ts["frequencyUnit"], unit);
        EXPECT_EQ(ts["format"], format);
        EXPECT_EQ(ts["referenceImpedance"], nlohmann::json::array({50.0}));
        EXPECT_EQ(ts["parameter"], "S11");
        EXPECT_EQ(d.record.acquisition["source"]["sha256"], r.report.sha256);
        EXPECT_EQ(d.record.acquisition["provenance"], "synthetic");
        EXPECT_TRUE(d.record.simulatedDevice);
        ASSERT_FALSE(d.record.acquisition["importSteps"].empty());
        EXPECT_EQ(d.record.acquisition["importSteps"][0]["parameters"]["frequencyUnit"], unit);
        EXPECT_NE(d.record.acquisition["importSteps"][0]["description"].get<std::string>().find(unit + " to Hz"), std::string::npos);
    }
}

TEST(LaboratoryImport, ATwoPortTouchstoneFileGivesItsFourSParametersInTheFilesOrder)
{
    // Touchstone 1 writes a two-port's data as S11 S21 S12 S22; the reference impedance is 75 ohm.
    ImportOptions o;
    o.fileName = "line.S2P";  // the extension in any letter case
    o.provenance = "measured";
    const ImportResult r = importData("! instrument: example analyser\n! uncertainty: 0.01\n# GHz S RI R 75\n"
                                      "1 0.11 0.12 0.21 0.22 0.31 0.32 0.41 0.42\n2 0.13 0.14 0.23 0.24 0.33 0.34 0.43 0.44\n",
                                      o);
    ASSERT_TRUE(r.report.accepted) << r.report.toJson().dump();
    EXPECT_EQ(r.report.provenance, "measured");
    EXPECT_EQ(r.report.rows, 2u);
    EXPECT_EQ(r.report.columns, 4u);
    ASSERT_EQ(r.datasets.size(), 4u);
    // In the record's order S11, S12, S21, S22 (row by row); in the file's S11, S21, S12, S22.
    const std::vector<std::pair<std::string, std::complex<double>>> expected = {
        {"S11", {0.11, 0.12}}, {"S12", {0.31, 0.32}}, {"S21", {0.21, 0.22}}, {"S22", {0.41, 0.42}}};
    for (size_t k = 0; k < 4; ++k) {
        const ImportedDataset& d = r.datasets[k];
        EXPECT_EQ(d.record.acquisition["touchstone"]["parameter"], expected[k].first);
        EXPECT_EQ(d.record.acquisition["touchstone"]["referenceImpedance"], nlohmann::json::array({75.0, 75.0}));
        EXPECT_EQ(d.data.complex[0], expected[k].second) << expected[k].first;
        // The stated uncertainty (an absolute value in the s-parameter's unit, 1) is the record's.
        EXPECT_NEAR(d.record.uncertainty.combinedStandard(1.0), 0.01, 1e-12);
    }
    EXPECT_FALSE(r.datasets[0].record.simulatedDevice);
    // The reference impedance is stated in the report: the S-parameters are normalized to it.
    bool stated = false;
    for (const auto& i : r.report.issues)
        stated = stated || (i.code == "conversion" && i.message.find("reference impedance 75, 75 ohm") != std::string::npos);
    EXPECT_TRUE(stated) << r.report.toJson().dump();
}

TEST(LaboratoryImport, AVersionTwoTouchstoneFileWithPortsOfDifferentReferencesIsRead)
{
    ImportOptions o;
    o.fileName = "network.s2p";
    o.provenance = "synthetic";
    const ImportResult r = importData("[Version] 2.0\n# MHz S MA R 50\n[Number of Ports] 2\n[Two-Port Data Order] 12_21\n[Reference] 50 75\n"
                                      "[Number of Frequencies] 1\n[Network Data]\n100 0.5 0 0.1 90 0.2 -90 0.6 180\n[End]\n",
                                      o);
    ASSERT_TRUE(r.report.accepted) << r.report.toJson().dump();
    ASSERT_EQ(r.datasets.size(), 4u);
    EXPECT_EQ(r.datasets[0].record.acquisition["touchstone"]["version"], "2.0");
    EXPECT_EQ(r.datasets[0].record.acquisition["touchstone"]["referenceImpedance"], nlohmann::json::array({50.0, 75.0}));
    // [Two-Port Data Order] 12_21: the second pair is S12.
    EXPECT_LT(std::abs(r.datasets[1].data.complex[0] - std::complex<double>(0.0, 0.1)), 1e-12);
    EXPECT_LT(std::abs(r.datasets[2].data.complex[0] - std::complex<double>(0.0, -0.2)), 1e-12);
    EXPECT_EQ(r.datasets[0].data.axis[0], 100e6);
    EXPECT_TRUE(has(r.report, "conversion", "info"));
}

TEST(LaboratoryImport, ATouchstoneFileThatCannotBeReadIsReportedAndCreatesNoDataset)
{
    ImportOptions o;
    o.fileName = "bad.s1p";
    o.provenance = "synthetic";
    // Z parameters are not S-parameters: refused, not converted.
    ImportResult z = importData("# GHz Z RI R 50\n1 50 0\n", o);
    EXPECT_FALSE(z.report.accepted);
    EXPECT_TRUE(z.datasets.empty());
    EXPECT_TRUE(has(z.report, "unreadable", "error")) << z.report.toJson().dump();
    // Frequencies must increase; the reason names the line.
    ImportResult order = importData("# GHz S RI R 50\n2 0.1 0\n1 0.1 0\n", o);
    EXPECT_FALSE(order.report.accepted);
    ASSERT_TRUE(has(order.report, "unreadable", "error"));
    EXPECT_NE(order.report.toJson().dump().find("line 3"), std::string::npos) << order.report.toJson().dump();
    // No network data at all.
    ImportResult empty = importData("! provenance: synthetic\n# GHz S RI R 50\n", o);
    EXPECT_FALSE(empty.report.accepted);
    // A declared quantity that is not an s-parameter is a warning: a Touchstone file holds S-parameters.
    ImportResult declared = importData("! quantity: Voltage\n# GHz S RI R 50\n1 0.1 0\n", o);
    ASSERT_TRUE(declared.report.accepted);
    EXPECT_TRUE(has(declared.report, "quantity-mismatch", "warning"));
    EXPECT_EQ(declared.datasets[0].record.quantity.quantity, ex::Quantity::ScatteringParameter);
    // The format may be named: touchstone or the extension.
    ImportOptions named = o;
    named.fileName = "export.txt";
    named.format = "s1p";
    EXPECT_TRUE(importData("# GHz S RI R 50\n1 0.1 0\n", named).report.accepted);
    named.format = "touchstone";
    EXPECT_TRUE(importData("# GHz S RI R 50\n1 0.1 0\n", named).report.accepted);
}
