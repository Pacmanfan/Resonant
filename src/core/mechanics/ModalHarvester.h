#pragma once

// The piezoelectric cantilever with several bending modes (REQ-CHAT-20261128-059,
// RES-BELL-008, ADR-000242): the modal extension of the lumped single-mode model
// (mechanics/PiezoelectricBeam), from the same specification.
//
// Each mode n has the tip deflection of its shape phi_n as its coordinate q_n:
//     m_n q_n'' + c_n q_n' + k_n q_n + theta_n V = F_n
//     C V' + I_load = sum_n theta_n q_n'
// with m_n, k_n from the Rayleigh-Ritz modes of the layered beam (mechanics/BeamModes),
// c_n = 2 zeta sqrt(k_n m_n), and for each electroded layer
//     theta_n = e31 p b (z - z_n) [phi_n'(L_e1) - phi_n'(L_e0)] / L
// (the bending strain integrated over the electrode: the slope difference across
// its span). Capacitances and the series or parallel connection are those of the
// lumped model. The modes are orthogonal, so the mass and stiffness are diagonal.
//
// The lumped model's static shape is replaced by the true first mode, which
// removes its 1.5 % frequency error; the higher modes add what a single mode
// cannot show: further resonances, and the charge cancellation of an electrode
// that spans a strain node.
//
// Assumptions: those of the lumped model without "the first mode only"; the same
// modal damping ratio for every mode unless one is stated per mode.

#include "mechanics/BeamModes.h"
#include "mechanics/PiezoelectricBeam.h"

namespace resonant::mechanics {

struct ModalHarvesterModel {
    std::vector<BeamMode> shapes;
    std::vector<double> mass, stiffness, damping, theta;  // per mode: kg, N/m, N s/m, N/V
    std::vector<double> shortCircuitHz;
    double capacitance = 0.0;   // F
    double dampingRatio = 0.0;
    std::string dampingSource;
    double neutralAxis = 0.0;   // m from the bottom face
    double bendingStiffness = 0.0, massPerLength = 0.0;  // EI (N m^2), kg/m
    std::vector<std::vector<double>> layerTheta;  // [layer][mode]
    std::vector<double> layerCapacitance;
    // The bending strain at a layer's mid-height per unit modal coordinate at s = x / L:
    // -(z - z_n) phi_n''(s) / L^2.
    std::vector<double> layerOffset;  // z - z_n of each piezoelectric layer, m
    std::vector<std::string> assumptions;
};

// rootStiffness: N m/rad of the support (0: rigidly clamped).
Result<ModalHarvesterModel> modalHarvester(const HarvesterSpec& spec, int modes, double rootStiffness = 0.0);

}  // namespace resonant::mechanics
