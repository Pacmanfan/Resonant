// Analytical views drawn (REQ-CHAT-20261128-022, RES-VIS-056): a spectrogram, a MAC matrix and a
// phase portrait in the application's views, with the axes and units their datasets name - the
// spectrogram's brightest row is the sinusoid's frequency, the MAC's diagonal has the colour of
// 1, the portrait is the trajectory's points.
#include "FieldImageWidget.h"
#include "PlotWidget.h"

#include "visualization/Analytical.h"
#include "visualization/ColorMap.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
namespace vis = resonant::visualization;

namespace {

vis::FieldDataset series(const std::string& id, const std::string& unit, double dt, const std::vector<double>& values)
{
    vis::SampledAxis axis;
    axis.quantity = {"time", "time", "s"};
    axis.count = values.size();
    axis.step = dt;
    vis::FieldDataset d;
    d.id = d.name = id;
    d.metadata.sourceSolver = "test.closed-form";
    d.metadata.sourceResult = "test";
    d.metadata.quantity = {id, id, unit};
    d.metadata.spacing = dt;
    d.metadata.computedPrecision = "double";
    d.metadata.provenance = vis::Provenance::Synthetic;
    d.metadata.interpolation = vis::Interpolation::None;
    d.metadata.declareUnknown("uncertainty", "constructed");
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofAxis(axis));
    d.frames.push_back({0.0, {vis::ValueView::own(values)}});
    return d;
}

vis::ColorScale fixed(double lo, double hi)
{
    vis::ColorScale s;
    s.automaticRange = false;
    s.minimum = lo;
    s.maximum = hi;
    return s;
}

}  // namespace

TEST(AnalyticalRender, TheSpectrogramsBrightestRowIsTheSinusoidsFrequencyAndItsAxesAreNamed)
{
    const double fs = 1000.0;
    std::vector<double> x;
    for (int i = 0; i < 4096; ++i)
        x.push_back(2.0 * std::sin(6.283185307179586 * 125.0 * i / fs));
    auto s = vis::spectrogram(series("voltage", "V", 1.0 / fs, x), {"hann", 256, 0.5});
    ASSERT_TRUE(s) << s.message();
    auto d = std::make_shared<vis::FieldDataset>(s.take());
    FieldImageWidget w;
    w.resize(420, 300);
    const vis::ColorMap& viridis = *vis::findColorMap("viridis");
    ASSERT_TRUE(w.setDataset(d, 0, fixed(0.0, 2.0), viridis));
    EXPECT_EQ(w.xLabel(), "time (s)");
    EXPECT_EQ(w.yLabel(), "frequency (Hz)");
    EXPECT_EQ(w.titleText().toStdString(), d->metadata.quantity.name + " [V]");
    const QImage& image = w.currentImage();
    ASSERT_FALSE(image.isNull());
    // The row of 125 Hz (of 0 .. 500 Hz, top = 500 Hz) is the brightest; far from it, the dark end.
    const int rows = image.height();
    int brightest = 0;
    double best = -1.0;
    for (int row = 0; row < rows; ++row) {
        const QColor c = image.pixelColor(image.width() / 2, row);
        const double luminance = 0.2126 * c.redF() + 0.7152 * c.greenF() + 0.0722 * c.blueF();
        if (luminance > best) {
            best = luminance;
            brightest = row;
        }
    }
    const double frequency = 500.0 * (1.0 - (brightest + 0.5) / rows);
    EXPECT_NEAR(frequency, 125.0, 500.0 / 128.0 + 500.0 / rows);
    const vis::Rgb dark = viridis.at(0.0);
    const QColor far = image.pixelColor(image.width() / 2, rows / 10);  // ~450 Hz
    EXPECT_NEAR(far.redF(), dark.r, 0.02);
    EXPECT_NEAR(far.blueF(), dark.b, 0.02);
    // A dataset that is not on a planar grid is refused.
    EXPECT_FALSE(w.setDataset(std::make_shared<vis::FieldDataset>(series("voltage", "V", 1.0 / fs, x)), 0, fixed(0.0, 2.0), viridis));
}

TEST(AnalyticalRender, TheMacMatrixAndAPhasePortraitAreDrawnWithTheirAxes)
{
    Eigen::MatrixXd mac = Eigen::MatrixXd::Identity(4, 4);
    mac(0, 1) = mac(1, 0) = 0.3;
    auto d = vis::modalAssuranceDataset(mac, "simulation", "measurement");
    ASSERT_TRUE(d) << d.message();
    const vis::ColorMap& gray = *vis::findColorMap("gray");
    auto image = FieldImageWidget::image(d.value(), 0, fixed(0.0, 1.0), gray, QSize(80, 80));
    ASSERT_TRUE(image) << image.message();
    // Cell (i, j) covers 20 x 20 pixels; row 0 is the top (the last mode of the second set).
    const auto cell = [&](int i, int j) { return image.value().pixelColor(20 * i + 10, 80 - (20 * j + 10)); };
    for (int i = 0; i < 4; ++i)
        EXPECT_NEAR(cell(i, i).redF(), gray.at(1.0).r, 0.01);
    EXPECT_NEAR(cell(0, 1).redF(), gray.at(0.3).r, 0.01);
    EXPECT_NEAR(cell(3, 0).redF(), gray.at(0.0).r, 0.01);
    const auto labels = FieldImageWidget::axisLabels(d.value().metadata.frame);
    EXPECT_EQ(labels.first, "mode of simulation");
    EXPECT_EQ(labels.second, "mode of measurement");
    EXPECT_EQ(FieldImageWidget::axisLabels("time-log-frequency: x is time (s), y log10 of the frequency (Hz)").second, "log10 frequency (Hz)");
    // A phase portrait: the trajectory's points in the plot, with the series' units.
    const double dt = 0.01;
    std::vector<double> xs, vs;
    for (int i = 0; i <= 400; ++i) {
        xs.push_back(std::cos(2.0 * i * dt));
        vs.push_back(-2.0 * std::sin(2.0 * i * dt));
    }
    const vis::FieldDataset px = series("position", "m", dt, xs), pv = series("velocity", "m/s", dt, vs);
    auto portrait = vis::phasePortrait({{&px, &pv}});
    ASSERT_TRUE(portrait) << portrait.message();
    const auto& t = portrait.value().trajectories.front();
    QVector<double> x, y;
    for (const Vec3& p : t.points) {
        x.push_back(p.x());
        y.push_back(p.y());
    }
    PlotWidget plot;
    plot.setCurve(x, y, "phase portrait", QString::fromStdString("position [" + portrait.value().axisUnits[0] + "]"),
                  QString::fromStdString("velocity [" + portrait.value().axisUnits[1] + "]"));
    EXPECT_EQ(plot.pointCount(), static_cast<int>(t.points.size()));
    EXPECT_EQ(plot.xLabel(), "position [m]");
}
