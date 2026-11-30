#pragma once

// The transfer matrix of a lumped network (REQ-CHAT-20261128-145, RES-PHC-014; extends
// RES-RSN-004): between chosen inputs and outputs,
//
//     (K - w^2 M + j w C(w)) Q = B U,      Y_r = (j w)^{d_r} (Cy Q)_r,      H(w) = Y / U,
//
// B (coordinates x inputs) gives the generalized force of each input per unit, Cy (outputs x
// coordinates) the output each coordinate's displacement makes, d_r the output's derivative
// order (0 displacement, 1 velocity, 2 acceleration). One LU factorization per frequency serves
// every input. The damping may depend on the frequency (a domain's resistances evaluated at each
// w); otherwise the network's dampers are used. e^{+j w t}, peak amplitudes, as drivenResponse.

#include "foundation/Result.h"
#include "oscillators/LumpedNetwork.h"

#include <Eigen/Dense>

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace resonant::oscillators {

struct TransferSpec {
    Eigen::MatrixXd B;               // coordinates x inputs
    Eigen::MatrixXd Cy;              // outputs x coordinates
    std::vector<int> derivative;     // per output: 0, 1 or 2
    // Damping matrices by mechanism at angular frequency w (replaces the network's when set).
    std::function<std::map<std::string, Eigen::MatrixXd>(double omega)> damping;
};

// The spec for coordinates as inputs (unit forces on them) and as outputs.
TransferSpec coordinateTransfer(int coordinates, const std::vector<int>& inputs, const std::vector<int>& outputs, int derivative);

struct TransferPoint {
    double frequencyHz = 0.0;
    Eigen::MatrixXcd H;              // outputs x inputs
    Eigen::MatrixXcd Q;              // coordinates x inputs: the displacement per unit input
};

Result<std::vector<TransferPoint>> transferMatrix(const Network& network, const TransferSpec& spec, const std::vector<double>& frequenciesHz);

// The steady response to one input vector U at one frequency with its power balance: supplied
// 1/2 Re(F^H V) = dissipated (per mechanism), time-averaged kinetic and potential energies.
struct HarmonicBalance {
    double frequencyHz = 0.0;
    Eigen::VectorXcd displacement, output;
    double suppliedPower = 0.0;
    std::map<std::string, double> dissipated;
    double kineticEnergy = 0.0, potentialEnergy = 0.0;
    double residual = 0.0;           // |supplied - sum dissipated| / supplied
};
Result<HarmonicBalance> harmonicBalance(const Network& network, const TransferSpec& spec, const Eigen::VectorXcd& input, double frequencyHz);

}  // namespace resonant::oscillators
