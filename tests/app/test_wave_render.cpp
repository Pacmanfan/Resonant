// Phase and magnitude drawn together (REQ-CHAT-20261128-020, RES-VIS-042) through the real
// OpenGL pipeline: the hue at a point is the cyclic map's colour of the phasor's phase there (the
// phasor interpolated, not its phase), the brightness its magnitude over the scale, the phase
// offset turns the hues, and the opacity can follow the magnitude.
#include "VisualizationRenderFixture.h"

#include "render/ScalarFieldLayer.h"
#include "visualization/DerivedQuantities.h"

#include <complex>

using namespace resonant;
using namespace visualization_test;
namespace vis = resonant::visualization;

namespace {

template <typename F>
std::shared_ptr<vis::FieldDataset> phasorPlane(int n, F&& p)
{
    vis::StructuredGrid g;
    g.origin = Vec3(-1, -1, 0);
    g.axisU = Vec3(2, 0, 0);
    g.axisV = Vec3(0, 2, 0);
    g.nu = g.nv = n;
    auto d = std::make_shared<vis::FieldDataset>();
    d->name = "phasors";
    d->metadata.sourceSolver = "test.closed-form";
    d->metadata.sourceResult = "test";
    d->metadata.quantity = {"acoustic_pressure", "acoustic pressure", "Pa"};
    d->metadata.time = {vis::TimeKind::Harmonic, 1000.0, "e^{+j omega t}", "peak", "", ""};
    d->metadata.spacing = 2.0 / (n - 1);
    d->metadata.computedPrecision = "double";
    d->metadata.provenance = vis::Provenance::Synthetic;
    d->metadata.declareUnknown("uncertainty", "constructed");
    d->geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(g));
    d->complex = true;
    std::vector<std::complex<double>> v;
    for (std::size_t i = 0; i < g.pointCount(); ++i)
        v.push_back(p(d->geometry->position(i)));
    d->frames.push_back({0.0, {vis::ValueView::own(v)}});
    return d;
}

bool near(const QColor& a, const vis::Rgb& b, int tolerance = 8)
{
    return std::abs(a.red() - static_cast<int>(std::lround(b.r * 255))) <= tolerance &&
           std::abs(a.green() - static_cast<int>(std::lround(b.g * 255))) <= tolerance &&
           std::abs(a.blue() - static_cast<int>(std::lround(b.b * 255))) <= tolerance;
}

}  // namespace

class WaveRender : public VisualizationRender {};

TEST_F(WaveRender, PhaseAndMagnitudeAreDrawnTogether)
{
    auto* layer = add<render::ScalarFieldLayer>();
    ASSERT_NE(layer, nullptr);
    const vis::ColorMap& circle = *vis::findColorMap("phase-circle");
    const auto hue = [&](double phase) { return circle.at((vis::wrapPhase(phase) + vis::kPi) / (2.0 * vis::kPi)); };
    const auto scaled = [](vis::Rgb c, double b) { return vis::Rgb{c.r * b, c.g * b, c.b * b}; };
    // Unit magnitude, phase -pi/2 * x: the hue follows x, full brightness.
    auto wave = phasorPlane(41, [](const Vec3& x) { return std::polar(1.0, -0.5 * vis::kPi * x.x()); });
    ASSERT_TRUE(layer->setDataset(wave));
    EXPECT_TRUE(layer->complexMode());
    render::PhaseView view;
    view.magnitude.automaticRange = false;
    view.magnitude.minimum = 0.0;
    view.magnitude.maximum = 1.0;
    ASSERT_TRUE(layer->setPhaseView(view, circle));
    draw();
    for (double x : {-0.8, -0.3, 0.0, 0.45, 0.9})
        EXPECT_TRUE(near(at(Vec3(x, 0.1, 0)), hue(-0.5 * vis::kPi * x))) << "x = " << x;
    // The phasor is interpolated, not the phase: across the wrap at x = +-1 ... a field whose phase
    // jumps from pi to -pi between two samples still has its hue (red-ish both sides), never the
    // colours of the phases in between.
    auto wrap = phasorPlane(3, [](const Vec3& x) { return std::polar(1.0, x.x() < 0.0 ? vis::kPi - 0.1 : (x.x() > 0.0 ? -vis::kPi + 0.1 : vis::kPi)); });
    ASSERT_TRUE(layer->setDataset(wrap));
    draw();
    EXPECT_TRUE(near(at(Vec3(-0.5, 0.0, 0)), hue(vis::kPi - 0.05), 12));
    EXPECT_TRUE(near(at(Vec3(0.5, 0.0, 0)), hue(-vis::kPi + 0.05), 12));
    // Magnitude as brightness: |P| = (x + 1) / 2 at phase 0.
    auto ramp = phasorPlane(41, [](const Vec3& x) { return std::complex<double>(0.5 * (x.x() + 1.0), 0.0); });
    ASSERT_TRUE(layer->setDataset(ramp));
    draw();
    for (double x : {-0.6, 0.0, 0.6})
        EXPECT_TRUE(near(at(Vec3(x, 0.0, 0)), scaled(hue(0.0), 0.5 * (x + 1.0)))) << "x = " << x;
    // An offset of pi/2 turns the hue; opacity from amplitude fades the small values out.
    view.phaseOffset = 0.5 * vis::kPi;
    view.opacityFromAmplitude = true;
    ASSERT_TRUE(layer->setPhaseView(view, circle));
    draw();
    const vis::Rgb b{renderer_.background.x(), renderer_.background.y(), renderer_.background.z()};
    const double m = 0.5 * (0.6 + 1.0);
    const vis::Rgb c = scaled(hue(0.5 * vis::kPi), m);
    EXPECT_TRUE(near(at(Vec3(0.6, 0.0, 0)), {m * c.r + (1 - m) * b.r, m * c.g + (1 - m) * b.g, m * c.b + (1 - m) * b.b}, 10));
    // A sequential map is not a phase map; a real dataset leaves the complex view.
    EXPECT_FALSE(layer->setPhaseView(view, *vis::findColorMap("viridis")));
}
