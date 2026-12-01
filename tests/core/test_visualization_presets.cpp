// Presets and encodings (REQ-CHAT-20261128-027, RES-VIS-074..077, ADR-000270): each personality
// builds layers from the same techniques for the datasets it can show and says what it left
// out; channels are checked against the technique and the data (a phase by hue only with a cyclic
// map); every encoding has its legend; custom presets save and load.
#include "visualization/Presets.h"

#include <gtest/gtest.h>

using namespace resonant;
using namespace resonant::visualization;

namespace {

std::shared_ptr<const FieldDataset> field(int rank, bool complex, int nw)
{
    StructuredGrid g;
    g.axisU = Vec3(1, 0, 0);
    g.axisV = Vec3(0, 1, 0);
    g.axisW = nw > 1 ? Vec3(0, 0, 1) : Vec3::Zero();
    g.nu = g.nv = 3;
    g.nw = nw;
    auto d = std::make_shared<FieldDataset>();
    d->name = "f";
    d->metadata.sourceSolver = "test.closed-form";
    d->metadata.sourceResult = "test";
    d->metadata.quantity = rank == 1 ? QuantityInfo{"electric_field", "electric field", "V/m"} : QuantityInfo{"acoustic_pressure", "acoustic pressure", "Pa"};
    d->metadata.spacing = 0.5;
    d->metadata.computedPrecision = "double";
    d->metadata.provenance = Provenance::Synthetic;
    d->metadata.declareUnknown("uncertainty", "constructed");
    if (complex)
        d->metadata.time = {TimeKind::Harmonic, 1e3, "e^{+j omega t}", "peak", "", ""};
    d->geometry = std::make_shared<const Geometry>(Geometry::ofGrid(g));
    d->complex = complex;
    d->layout = rank == 1 ? ComponentLayout::vector() : ComponentLayout::scalar();
    FieldFrame f;
    for (int c = 0; c < d->layout.components(); ++c) {
        if (complex) {
            std::vector<std::complex<double>> v(g.pointCount());
            for (std::size_t i = 0; i < v.size(); ++i)
                v[i] = std::polar(1.0 + i, 0.2 * i + c);
            f.components.push_back(ValueView::own(v));
        } else {
            std::vector<double> v(g.pointCount());
            for (std::size_t i = 0; i < v.size(); ++i)
                v[i] = 1.0 + static_cast<double>(i) + c;
            f.components.push_back(ValueView::own(v));
        }
    }
    d->frames.push_back(f);
    return d;
}

}  // namespace

TEST(VisualizationPresets, PersonalitiesBuildLayersFromTheSameTechniques)
{
    DatasetRegistry r;
    r.add("pressure", field(0, true, 1));
    r.add("volume", field(0, false, 3));
    r.add("velocity", field(1, false, 1));
    ASSERT_EQ(builtInPresets().size(), 4u);
    auto engineering = applyPreset("engineering", r, {"pressure", "velocity", "missing"});
    ASSERT_TRUE(engineering) << engineering.message();
    std::vector<Technique> kinds;
    for (const Layer& l : engineering.value().stack.layers())
        kinds.push_back(l.technique);
    EXPECT_EQ(kinds, (std::vector<Technique>{Technique::ColorMap, Technique::Contours, Technique::Glyphs}));
    EXPECT_EQ(engineering.value().stack.layers()[0].quantity.derivation, "magnitude");  // phasors: a named derivation
    EXPECT_EQ(engineering.value().display.at("labels"), "numeric");
    EXPECT_FALSE(engineering.value().notes.empty());  // "no dataset 'missing'"
    auto cinematic = applyPreset("cinematic", r, {"volume", "velocity"});
    ASSERT_TRUE(cinematic);
    EXPECT_EQ(cinematic.value().stack.layers()[0].technique, Technique::Volume);
    EXPECT_EQ(cinematic.value().stack.layers()[1].technique, Technique::Streamlines);
    EXPECT_EQ(cinematic.value().encodings.begin()->second.front().channel, Channel::AnimationSpeed);
    EXPECT_FALSE(applyPreset("psychedelic", r, {"volume"}));
}

TEST(VisualizationPresets, EncodingsAreCheckedAndEveryOneHasALegend)
{
    DatasetRegistry r;
    r.add("E", field(1, true, 1));
    LayerStack stack;
    Layer glyphs;
    glyphs.technique = Technique::Glyphs;
    glyphs.dataset = "E";
    glyphs.quantity = {"instantaneous", "", 0, 0.0, 1.0, false};
    ASSERT_TRUE(stack.check(glyphs, r)) << stack.check(glyphs, r).message();
    // Direction by orientation, magnitude by length, phase of Ex by hue (cyclic).
    Encoding orientation{Channel::Orientation, "E", {"instantaneous", "", 0, 0.0, 1.0, false}, ColorScale{}};
    Encoding length{Channel::Length, "E", {"magnitude", "", 0, 0.0, 1.0, false}, ColorScale{}};
    ColorScale cyclic;
    cyclic.colorMap = "phase-circle";
    Encoding hue{Channel::Hue, "E", {"phase", "", 0, 0.0, 1.0, false}, cyclic};
    // phase of a vector: refused - a component first.
    EXPECT_FALSE(checkEncoding(glyphs, hue, r, stack));
    r.add("Ex", std::make_shared<const FieldDataset>([&] {
              FieldDataset x = *field(0, true, 1);
              x.metadata.quantity = {"electric_field.x", "x component of electric field", "V/m"};
              return x;
          }()));
    hue.dataset = "Ex";
    EXPECT_TRUE(checkEncoding(glyphs, hue, r, stack)) << checkEncoding(glyphs, hue, r, stack).message();
    Encoding sequentialPhase = hue;
    sequentialPhase.scale.colorMap = "viridis";
    EXPECT_FALSE(checkEncoding(glyphs, sequentialPhase, r, stack));
    Encoding trails{Channel::TrailPersistence, "E", {}, ColorScale{}};
    EXPECT_FALSE(checkEncoding(glyphs, trails, r, stack));  // glyphs have no trails
    auto legends = legendsOf(glyphs, {orientation, length, hue}, r, stack);
    ASSERT_TRUE(legends) << legends.message();
    ASSERT_EQ(legends.value().size(), 3u);
    EXPECT_NE(legends.value()[2].statement.find("cyclic"), std::string::npos);
    EXPECT_EQ(legends.value()[1].unit, "V/m");
    // A custom preset saves and loads.
    PresetResult custom;
    ASSERT_TRUE(custom.stack.add(glyphs));
    custom.encodings[custom.stack.layers()[0].id] = {orientation, length, hue};
    custom.display["camera"] = "smooth";
    auto back = loadPreset(savePreset("my EM view", custom));
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().encodings.begin()->second.size(), 3u);
    EXPECT_EQ(back.value().encodings.begin()->second[2].scale.colorMap, "phase-circle");
    EXPECT_EQ(back.value().display.at("camera"), "smooth");
}
