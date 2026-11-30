#pragma once

// Energy-flow visualization (REQ-CHAT-20261128-024, RES-VIS-061..064, ADR-000267).
//
// Spatial energy flow, from the fields themselves (named derivations, the physics written out):
// - the time-averaged Poynting vector S = 1/2 Re(E x H*) (W/m^2) of harmonic E and H phasors on
//   one grid (peak amplitudes; RMS phasors give S = Re(E x H*), stated by the data);
// - the time-averaged acoustic intensity I = 1/2 Re(p v*) of harmonic pressure phasors, with the
//   particle velocity from the linear inviscid momentum equation v = -grad p / (j omega rho)
//   (under e^{+j omega t}) for a stated density rho - a model assumption, said so;
// - the time-averaged acoustic energy density w = |p|^2 / (4 rho c^2) + rho |v|^2 / 4.
//
// System energy flow: a pathway of stages (acoustic, mechanical, piezoelectric, electrical, ...)
// with the calculated energy or power each one receives, passes on, stores and dissipates, and
// the residual that the accounting could not attribute; band widths proportional to the
// amounts. It reads an accounting report's flow graph and balance (accounting/Conservation:
// "flows" with nodes and edges, "breakdown" with input, output, dissipated, stored, residual and
// status) - it computes no energy of its own and never balances a residual away.

#include "foundation/Result.h"
#include "visualization/FieldDataset.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::visualization {

Result<FieldDataset> poyntingVector(const FieldDataset& electric, const FieldDataset& magnetic);
Result<FieldDataset> acousticIntensity(const FieldDataset& pressure, double density);
Result<FieldDataset> acousticEnergyDensity(const FieldDataset& pressure, double density, double soundSpeed);

struct FlowStage {
    std::string id, name, domain;
    int column = 0;            // left to right along the pathway
    double received = 0.0, passed = 0.0, stored = 0.0, dissipated = 0.0;  // in the report's unit
    bool member = true;        // inside the accounting boundary
};

struct FlowBand {
    std::string from, to, role;  // role: input, internal, output, dissipated
    double amount = 0.0;
    double width = 0.0;          // relative to the largest band (1)
};

struct EnergyPathway {
    std::vector<FlowStage> stages;
    std::vector<FlowBand> bands;
    std::string unit;          // J or W, as the report
    double input = 0.0, output = 0.0, stored = 0.0, dissipated = 0.0, residual = 0.0;
    std::string status;        // the report's balance status
    std::vector<std::string> notes;
};

// The energy pathway of an accounting report (its "flows" and its energy "breakdown").
Result<EnergyPathway> energyPathway(const nlohmann::json& report, const std::string& family = "energy");

}  // namespace resonant::visualization
