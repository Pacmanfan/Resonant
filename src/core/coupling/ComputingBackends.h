#pragma once

// The backends of physical computing (REQ-CHAT-20261128-145, RES-PHC-013..016, ADR-000259): a
// configuration of a device becomes a model of an existing solver, and the solver computes the
// response. Nothing here is a second physics engine.
//
//   mechanical.lumped-network   oscillators::Network from mass-spring resonators, masses,
//                               springs and dampers; forces in, displacements or velocities out.
//   acoustic.helmholtz-network  Helmholtz resonators and cavities joined by necks as a lumped
//                               acoustic network (the generalization of manipulators::coupledHelmholtz):
//                               coordinates are the volumes moved through the necks, the stiffness
//                               is sum_n (rho c^2 / V_n) a_n a_n^T over the cavities (a_n the net
//                               inflow of cavity n), the inertances are rho L_eff / S, the radiation
//                               and viscous resistances are evaluated at each frequency; a driving
//                               pressure at a resonator's mouth in, cavity pressures out.
//   acoustic.free-field         point sources in the medium superposed at one frequency
//                               (acoustics::propagationMatrix with the free-field model): a source's
//                               volume velocity Q gives p = j w rho Q e^{-jkr} / (4 pi r).
//   acoustic.fdtd               the same sources and points on a three-dimensional FDTD grid
//                               (fdtd::run): the full-wave field in time, with the harmonic amplitude
//                               at the points; an independent check of the free-field model.
//
// Every result carries a computation record: the lumped and free-field models are reduced-order
// or analytical (they state what they omit), the FDTD is a simulation. A resonant gain is never
// an energy gain: every harmonic response balances the supplied power against the dissipation.

#include "acoustics/InverseDesign.h"
#include "acoustics/Medium.h"
#include "computing/Encoding.h"
#include "computing/PhysicalComputing.h"
#include "foundation/Result.h"
#include "oscillators/LumpedNetwork.h"
#include "oscillators/TransferMatrix.h"

#include <Eigen/Dense>

#include <complex>
#include <map>
#include <string>
#include <vector>

namespace resonant {
class JobContext;
}

namespace resonant::coupling {

inline constexpr const char* kComputingBackendsVersion = "1";

struct ComputingModel {
    std::string backend, device, configuration;
    std::string designKey, configurationKey;
    // Lumped backends.
    oscillators::Network network;
    oscillators::TransferSpec spec;
    double referenceFrequencyHz = 0.0;  // where frequency-dependent resistances are frozen in transients
    // Field backends.
    std::vector<acoustics::PointSource> sources;  // one per input channel's node
    std::vector<acoustics::TargetPoint> points;   // one per output channel's node
    acoustics::Medium medium;
    double fdtdPointsPerWavelength = 14.0;
    double fdtdCellSize = 0.0;           // m; 0 = from the points per wavelength
    // Channels in use, in the order of the columns and rows of every transfer matrix.
    std::vector<std::string> inputs, outputs;
    std::vector<std::string> inputQuantities, outputQuantities, inputUnits, outputUnits;
    std::vector<std::string> coordinates;
    computing::ComputationRecord record;
    std::vector<std::string> warnings;
};

struct ModelOptions {
    std::string backend;                 // another backend for the same device (free-field <-> fdtd); empty = the device's
    acoustics::Medium medium;            // the acoustic backends' medium (air at 20 degC by default)
    double referenceFrequencyHz = 0.0;   // Helmholtz transients: 0 = the lowest natural frequency
    double fdtdPointsPerWavelength = 14.0;
    double fdtdCellSize = 0.0;           // m, a fixed cell (so that nodes fall on cell centres); 0 = from the points per wavelength
    bool viscous = true;                 // Helmholtz networks: the necks' viscous resistances (off: inviscid, as the FDTD solver is)
};

// The linear part of a mechanical device's network in a configuration: its nodes (mass-spring
// resonators, masses) and its spring and damper couplings; `index` maps node ids to coordinates.
// Couplings of other kinds are refused, or handed back in `others` for a caller that models them
// (the nonlinear backend's polynomial springs).
Result<oscillators::Network> mechanicalNetwork(const computing::PhysicalComputingDevice& device, const computing::Configuration& configuration,
                                               std::map<std::string, int>* index = nullptr,
                                               std::vector<const computing::PhysicalCoupling*>* others = nullptr);

// The model of a configuration (its device is the configuration's).
Result<ComputingModel> buildComputingModel(const computing::PhysicalComputingDesign& design, std::string_view configuration,
                                           const ModelOptions& options = {});

struct TransferResult {
    std::vector<double> frequenciesHz;
    std::vector<Eigen::MatrixXcd> H;     // outputs x inputs, per frequency
    computing::ComputationRecord record;
    std::vector<std::string> warnings;
};
Result<TransferResult> computingTransfer(const ComputingModel& model, const std::vector<double>& frequenciesHz, JobContext* context = nullptr);

// The steady response to one harmonic input, with the power balance: the supplied power equals
// the dissipated power (by mechanism) to rounding; the stored energies are time averages.
struct HarmonicOutput {
    double frequencyHz = 0.0;
    std::vector<std::complex<double>> inputs, outputs;   // channel amplitudes (peak), in the channels' units
    double suppliedPower = 0.0;                          // W (lumped acoustic: the same in Pa m^3/s)
    std::map<std::string, double> dissipated;            // W, per mechanism
    double kineticEnergy = 0.0, potentialEnergy = 0.0;   // J, time averages
    double balanceResidual = 0.0;                        // |supplied - dissipated| / supplied
    computing::ComputationRecord record;
    std::vector<std::string> warnings;
};
Result<HarmonicOutput> computingHarmonic(const ComputingModel& model, const computing::HarmonicSet& input, JobContext* context = nullptr);

// The response in time to sampled input signals (one per input channel; missing ones are zero),
// with the energy ledger of the lumped backends: supplied = stored + dissipated (+ residual).
struct TransientOutput {
    computing::SampledSignals outputs;
    double supplied = 0.0, dissipated = 0.0, stored = 0.0;   // J at the end
    std::map<std::string, double> dissipatedByMechanism;
    double residual = 0.0;                                    // relative, the integrator's ledger
    computing::ComputationRecord record;
    std::vector<std::string> warnings;
};
Result<TransientOutput> computingTransient(const ComputingModel& model, const computing::SampledSignals& inputs, double duration,
                                           JobContext* context = nullptr);

// The natural modes of a lumped model (frequency, decay, Q, shape, participation).
Result<std::vector<oscillators::NetworkMode>> computingModes(const ComputingModel& model);

}  // namespace resonant::coupling
