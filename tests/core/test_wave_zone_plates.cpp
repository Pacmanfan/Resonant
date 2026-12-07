// Zone plates (REQ-CHAT-20261206-022, RES-WOPT-008, -014; prompt section 29.2): the zone radii,
// the foci and efficiencies of the orders, and the focal position found by propagating the
// plate's field, for several wavelengths, focal lengths, zone counts and types.
#include "compute/ThreadPool.h"
#include "optics/WavePropagation.h"
#include "optics/ZonePlate.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant::optics;

namespace {
constexpr double kPi = 3.141592653589793238462643383280;
}

// r_n² = nλf + (nλ/2)²: the path to the focus grows by λ/2 from one boundary to the next.
TEST(WaveZonePlates, ZoneBoundariesAddHalfAWavelengthToThePath) {
    ZonePlateDesign d;
    d.wavelength = 633e-9;
    d.focalLength = 0.05;
    d.zoneCount = 40;
    const auto radii = zoneRadii(d);
    ASSERT_EQ(radii.size(), 40u);
    for (std::size_t n = 0; n < radii.size(); ++n)
        EXPECT_NEAR(std::hypot(radii[n], d.focalLength) - d.focalLength, (n + 1) * d.wavelength / 2.0, 1e-15);
    EXPECT_NEAR(apertureDiameter(d), 2.0 * radii.back(), 1e-15);
    EXPECT_NEAR(outermostZoneWidth(d), radii[39] - radii[38], 1e-15);
    // An aperture gives back its zone count.
    ZonePlateDesign byAperture = d;
    byAperture.zoneCount = 0;
    byAperture.aperture = apertureDiameter(d) + 1e-9;
    EXPECT_EQ(zoneCount(byAperture), 40);
}

// The foci of a binary phase plate are at f/m for odd m with 4/(mπ)²; an amplitude plate keeps
// 25 % undiffracted and puts 1/π² in the first order; a four-level plate puts sinc²(1/4) there.
TEST(WaveZonePlates, OrdersHaveTheirFocalLengthsAndEfficiencies) {
    ZonePlateDesign d;
    d.focalLength = 0.1;
    d.zoneCount = 30;
    for (const ZonePlateFocus& f : zonePlateFoci(d, 5)) {
        EXPECT_EQ(std::abs(f.order) % 2, 1);
        EXPECT_NEAR(f.focalLength, 0.1 / f.order, 1e-15);
        EXPECT_NEAR(f.efficiency, 4.0 / (f.order * f.order * kPi * kPi), 1e-15);
    }
    d.type = ZonePlateType::BinaryAmplitude;
    const auto amplitude = zonePlateFoci(d, 1);
    ASSERT_EQ(amplitude.size(), 3u);
    EXPECT_NEAR(amplitude[1].efficiency, 0.25, 1e-15);
    EXPECT_NEAR(amplitude[2].efficiency, 1.0 / (kPi * kPi), 1e-15);
    d.type = ZonePlateType::Multilevel;
    d.levels = 4;
    const auto four = zonePlateFoci(d, 5);
    ASSERT_FALSE(four.empty());
    bool first = false;
    for (const ZonePlateFocus& f : four)
        if (f.order == 1) {
            first = true;
            EXPECT_NEAR(f.efficiency, std::pow(std::sin(kPi / 4) / (kPi / 4), 2.0), 1e-12);
        } else {
            EXPECT_EQ(((f.order - 1) % 4 + 4) % 4, 0);  // orders 1 + 4k only
        }
    EXPECT_TRUE(first);
}

// The plate's field, propagated by the angular spectrum through the focal region, has its axial
// maximum at the design focal length within 1 %, for three wavelengths, three focal lengths,
// different zone counts and three plate types.
TEST(WaveZonePlates, PropagationFindsTheFocusWhereTheDesignPutsIt) {
    struct Case {
        double wavelength, focalLength;
        int zones;
        ZonePlateType type;
    };
    resonant::compute::ThreadPool pool(4);
    for (const Case& c : {Case{633e-9, 0.05, 40, ZonePlateType::BinaryPhase}, Case{450e-9, 0.03, 30, ZonePlateType::BinaryAmplitude},
                          Case{1064e-9, 0.08, 25, ZonePlateType::Multilevel}, Case{532e-9, 0.04, 50, ZonePlateType::Kinoform}}) {
        ZonePlateDesign d;
        d.wavelength = c.wavelength;
        d.focalLength = c.focalLength;
        d.zoneCount = c.zones;
        d.type = c.type;
        d.levels = 4;
        const double aperture = apertureDiameter(d);
        const double dx = std::min(outermostZoneWidth(d) / 3.0, aperture / 700.0);
        const std::size_t n = static_cast<std::size_t>(std::ceil(aperture * 1.1 / dx / 2.0)) * 2;
        const auto field = zonePlateField(d, n, dx);
        ASSERT_TRUE(field.ok()) << field.message();
        const auto scan = axialScan(field.value(), 0.7 * c.focalLength, 1.3 * c.focalLength, 61, 2, &pool);
        ASSERT_TRUE(scan.ok()) << scan.message();
        EXPECT_NEAR(scan.value().peakDistance, c.focalLength, 0.01 * c.focalLength)
            << zonePlateTypeId(c.type) << " at " << c.wavelength * 1e9 << " nm, " << c.zones << " zones";
    }
}

// The grid must hold the aperture and resolve the outermost zone; otherwise the field is refused.
TEST(WaveZonePlates, AFieldThatCannotResolveThePlateIsRefused) {
    ZonePlateDesign d;
    d.zoneCount = 40;
    d.focalLength = 0.05;
    EXPECT_FALSE(zonePlateField(d, 256, 20e-6).ok());  // zones 14 µm wide, 20 µm samples
    EXPECT_FALSE(zonePlateField(d, 64, 4e-6).ok());    // a 0.26 mm grid for a 2.25 mm plate
    EXPECT_TRUE(zonePlateField(d, 640, 4e-6).ok());
}
