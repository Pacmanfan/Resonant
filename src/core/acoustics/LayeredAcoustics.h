#pragma once

// Plane waves through layered fluids, in the frequency domain (RES-META-018).
//
// Each layer is a homogeneous fluid in which the pressure obeys the Helmholtz
// equation  d2p/dx2 + kx^2 p = 0  with its own density and wavenumber. At an
// interface the pressure and the normal particle velocity are continuous;
// these two conditions, not the homogeneous equation, carry a wave from one
// layer into the next. With the convention e^{+jwt}, a wave travelling
// toward +x is e^{-j k x}, and attenuation alpha (Np/m) gives the complex
// wavenumber k = w / c - j alpha.
//
// State vector (p, v) with v the normal particle velocity. A layer of
// thickness d relates its two faces by
//
//     | p |          | cos(kx d)          j Z sin(kx d) | | p |
//     | v |  (x=0) = | j sin(kx d) / Z    cos(kx d)     | | v |  (x=d)
//
// Z = rho w / kx. At oblique incidence the wavenumber along the layers,
// ky = k_in sin(theta), is the same in every layer and kx = sqrt(k^2 - ky^2),
// with the root that decays toward +x.
//
// Fidelity: analytical; exact for plane waves in ideal fluids with the stated
// attenuation. No shear waves: a solid layer is treated as a fluid with its
// density and longitudinal speed, which is exact only at normal incidence.
#include "foundation/Types.h"

#include <array>
#include <utility>
#include <vector>

namespace resonant::acoustics {

struct AcousticLayer {
    double thickness = 0.0;    // m
    double density = 1.2;      // kg/m^3
    double soundSpeed = 343.0; // m/s
    double attenuation = 0.0;  // Np/m
};

struct AcousticHalfSpace {
    double density = 1.2;
    double soundSpeed = 343.0;
    double impedance() const { return density * soundSpeed; }
};

using TransferMatrix = std::array<Complex, 4>;  // row-major 2 x 2

TransferMatrix layerTransferMatrix(const AcousticLayer& layer, double frequencyHz, double transverseWavenumber = 0.0);
TransferMatrix multiply(const TransferMatrix& a, const TransferMatrix& b);
// The layers in the order the wave meets them.
TransferMatrix stackTransferMatrix(const std::vector<AcousticLayer>& layers, double frequencyHz, double transverseWavenumber = 0.0);

struct LayeredResponse {
    Complex reflection;        // pressure amplitude reflected / incident, at the first face
    Complex transmission;      // pressure amplitude transmitted (at the last face) / incident (at the first face)
    double reflectedPower = 0.0;    // fractions of the incident power through a unit area of the layers
    double transmittedPower = 0.0;
    double absorbedPower = 0.0;     // 1 - reflected - transmitted: what the layers' attenuation dissipates
    bool evanescentOutput = false;  // beyond the critical angle of the last medium: nothing is carried away
};

// A plane wave from `incoming` onto the layers, leaving into `outgoing`, at `angle` (rad) from the normal.
LayeredResponse layeredResponse(const std::vector<AcousticLayer>& layers, const AcousticHalfSpace& incoming, const AcousticHalfSpace& outgoing,
                                double frequencyHz, double angle = 0.0);

// Bloch waves of the infinitely repeated cell `layers`, along the normal: cos(q a) = (M11 + M22) / 2.
// Returns q (1/m) with Re q in [0, pi/a] and Im q <= 0 (the decay per metre in a stop band or by loss).
Complex layeredBlochWavenumber(const std::vector<AcousticLayer>& cell, double frequencyHz);
// The right-hand side (M11 + M22) / 2; for lossless layers it is real, and |rhs| > 1 is a stop band.
Complex layeredBlochRhs(const std::vector<AcousticLayer>& cell, double frequencyHz);
// Stop bands of a lossless cell below fmax (LayeredDispersion::stopBands): a gap that closes is not one.
std::vector<std::pair<double, double>> layeredStopBands(const std::vector<AcousticLayer>& cell, double fmax, int samples = 20000);

// The dispersion relation cos(q a) = rhs(f) of the repeated cell along the normal on [0, fmax], for the band search
// (RES-META-018, -021). The layers are taken without loss (their attenuation is not used). A scan of `samples`
// frequencies finds the extrema of rhs, each refined to rounding by bisection on its derivative (the derivative of the
// product of the layers' matrices, in closed form), and cuts [0, fmax] there into pieces on which rhs is monotone:
// every value of cos(q a) has at most one root per piece. A stop band lies around an extremum with |rhs| > 1, so it
// is found however narrow it is, also between two frequencies of the scan. An extremum that only touches |rhs| = 1
// is a gap that closes (at the zone centre of an exact quarter-wave stack, for example): the two bands meet there,
// and the extremum is a double root, returned once for each band. "Touches" means within touchTolerance(), the
// rounding of rhs: 1e-12 times the largest (Zi/Zj + Zj/Zi) / 2 of two layers; a gap narrower than about one part in
// a million of its frequency is therefore reported closed. Two extrema closer than two steps of the scan are not
// resolved (the extrema lie inside the gaps, about half a band spacing apart in a two-layer cell).
class LayeredDispersion {
public:
    LayeredDispersion(std::vector<AcousticLayer> cell, double fmax, int samples = 20000);

    // The frequencies in [0, fmax] with cos(q a) = cosQa, ascending, a double root twice; at most `count` of them
    // (all when count < 0). Each is refined by bisection to rounding.
    std::vector<double> frequencies(double cosQa, int count = -1) const;
    // The intervals with |rhs| > 1, edges refined by bisection; a band running past fmax ends at fmax.
    std::vector<std::pair<double, double>> stopBands() const;

    struct Extremum {
        double frequency = 0.0;
        double rhs = 0.0;
        bool touching = false;  // | |rhs| - 1 | <= touchTolerance(): a gap that closes
    };
    const std::vector<Extremum>& extrema() const { return extrema_; }
    double touchTolerance() const { return touch_; }
    double fmax() const { return fmax_; }
    // rhs and its derivative d rhs / df (s), lossless.
    std::pair<double, double> relation(double frequencyHz) const;

private:
    double root(double lo, double hi, double cosQa) const;  // rhs monotone on [lo, hi], cosQa between its values there
    std::vector<AcousticLayer> cell_;
    double fmax_ = 0.0;
    double touch_ = 0.0;
    std::vector<Extremum> extrema_;
    std::vector<double> at_, value_;  // the ends of the pieces (0, the extrema, fmax) and rhs there
};

}  // namespace resonant::acoustics
