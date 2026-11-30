#pragma once

// Plane-wave acoustic networks of ducts (REQ-CHAT-20261128-137, RES-PGM-027): branched
// waveguides with junctions, side resonators, apertures and ports, in the frequency domain.
//
// Model ("plane-wave duct network"): below the first cross mode of every duct (f_c = 1.8412 c /
// (2 pi a) for a circular duct of radius a; c / (2 w) for a rectangular one of largest side w) the
// field in a duct is two plane waves. A duct of length L and area S between nodes a and b is
// its exact transfer matrix, stamped as the nodal admittance
//     [U_a; U_b] = 1 / (j Z sin kL) [cos kL, -1; -1, cos kL] [p_a; p_b],   Z = rho omega / (k S),
// (U into the duct at each end, exp(+j omega t) as in Conventions.h). At a junction the pressure
// is common and the volume velocities sum to zero (the acoustic mass of the junction is
// neglected). With wall losses the wavenumber is Kirchhoff's wide-tube value
// k = omega / c + (1 - j) alpha, alpha = sqrt(omega nu / 2) (1 + (gamma - 1) / sqrt(Pr)) / (a c).
//
// Elements: side Helmholtz resonators (the lumped impedance of manipulators/Helmholtz without
// free-field radiation: the duct is their outside), apertures (a series orifice of area A and
// thickness t in a duct of area S_d: inertance rho (t + 2 * 0.8488 a_o psi) / A and the viscous
// resistance of that effective length, a_o = sqrt(A / pi), with Ingard's interaction factor
// psi = 1 - 1.47 xi + 0.47 xi^3, xi = sqrt(A / S_d) (the form used for perforates: the end
// corrections vanish as the orifice opens to the duct's own area; psi = 1, an orifice in a wall,
// when S_d is not given); a closed aperture joins nothing), terminations (rigid,
// anechoic, open - the unflanged radiation impedance (rho c / S)((ka)^2 / 4 + 0.6133 j ka) -
// or a stated impedance) and sources (a semi-infinite input duct carrying an incident wave:
// the Norton equivalent 2 p_i S / (rho c) with admittance S / (rho c)).
//
// Power (peak amplitudes): incident and reflected |p|^2 S / (2 rho c) at a source, transmitted
// into anechoic and open terminations, absorbed by resonators and apertures (Re(Z) |U|^2 / 2),
// lost in ducts (the net power through their ends). The balance closes to rounding: the
// residual is reported.

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "manipulators/Helmholtz.h"

#include <map>
#include <string>
#include <vector>

namespace resonant::acoustics {

struct DuctMedium {
    double density = 1.204;      // kg/m^3 (air at 20 degC)
    double soundSpeed = 343.0;   // m/s
    double viscosity = 1.81e-5;  // Pa s
    double gamma = 1.4;
    double prandtl = 0.71;
};

struct Duct {
    std::string id;
    int a = 0, b = 0;             // nodes
    double length = 0.0;          // m
    double area = 0.0;            // m^2
    double radius = 0.0;          // m, for losses and the cut-off (0: sqrt(area / pi))
    bool wallLosses = true;
    double width = 0.0;           // m, the largest side of a rectangular duct (0: circular)
    double equivalentRadius() const;
};

struct SideResonator {
    std::string id;
    int node = 0;
    manipulators::HelmholtzSpec resonator;  // its medium is the network's
};

struct Aperture {
    std::string id;
    int a = 0, b = 0;
    double area = 0.0;            // m^2, the open area (<= 0: closed)
    double thickness = 0.0;       // m
    double ductArea = 0.0;        // m^2, of the smaller duct it joins (0: an orifice in a wall)
};

enum class TerminationKind { Rigid, Anechoic, Open, Impedance };

struct Termination {
    std::string id;
    int node = 0;
    TerminationKind kind = TerminationKind::Anechoic;
    double area = 0.0;            // m^2: of the duct beyond (anechoic, open)
    Complex impedance{0.0, 0.0};  // Pa s/m^3 (Impedance)
};

struct Source {
    std::string id;
    int node = 0;
    double area = 0.0;            // m^2, of the input duct
    Complex amplitude{1.0, 0.0};  // Pa, peak, of the incident wave at the node
};

struct DuctNetwork {
    int nodes = 0;
    DuctMedium medium;
    std::vector<Duct> ducts;
    std::vector<SideResonator> resonators;
    std::vector<Aperture> apertures;
    std::vector<Termination> terminations;
    std::vector<Source> sources;
    Status validate() const;
};

struct NetworkPoint {
    double frequencyHz = 0.0;
    std::vector<Complex> pressure;                 // per node, Pa
    double incident = 0.0, reflected = 0.0;        // W, all sources
    std::map<std::string, double> transmitted;     // W, per anechoic, open or impedance termination
    std::map<std::string, double> absorbed;        // W, per resonator and aperture
    std::map<std::string, double> ductLoss;        // W, per duct
    std::map<std::string, Complex> reflection;     // per source: p_reflected / p_incident
    double residual = 0.0;                         // W: incident - reflected - transmitted - absorbed - lost
    std::vector<std::string> warnings;             // ducts above their cut-off
};

// The lowest cross-mode cut-off of a duct (Hz).
double cutoffFrequency(const Duct& duct, const DuctMedium& medium);
// The wavenumber in a duct (complex with wall losses).
Complex ductWavenumber(const Duct& duct, const DuctMedium& medium, double frequencyHz);

Result<NetworkPoint> solveNetwork(const DuctNetwork& network, double frequencyHz);
Result<std::vector<NetworkPoint>> sweepNetwork(const DuctNetwork& network, const std::vector<double>& frequenciesHz);

// The pressure amplitude at `samples` points along a duct, from its node a to its node b.
std::vector<Complex> ductPressure(const DuctNetwork& network, const NetworkPoint& point, std::size_t duct, int samples);

}  // namespace resonant::acoustics
