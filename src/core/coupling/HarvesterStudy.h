#pragma once

// The reference engineering study (Prompt 33 stage 8, REQ-CHAT-20261128-121; RES-REH-043..045):
//
//   REH-1: Resonant Acoustic Energy Harvester - Baseline and Optimization Study
//
// one reproducible run from a clean state over the application's own models, each part named by what computed it:
//  1-4  the acoustic environment, the conventional resonator (the Helmholtz collector with its cantilever), the
//       piezoelectric transducer and the load: what follows from REH-1's definition (describeHarvester), every value with
//       its basis;
//  5    the complete energy ledger at the power resonance and its conservation diagnostics;
//  6    the frequency-response sweep with its power peaks and coupled natural frequencies;
//  7    a material architecture comparison: the homogeneous brass substrate against a graded aluminium-to-brass one and a
//       brass octet-truss lattice (coupling/HarvesterMaterials);
//  8    a metamaterial-assisted comparison: the same cantilever flush in the wall, closing a quarter-wave channel, behind a
//       locally resonant channel (a resonator duct), and REH-1 (coupling/HarvesterStructures, HarvesterComparison);
//  9    an optimization run: the template harvester.load-and-tuning run by the optimization engine, its optimum verified
//       by a direct load sweep (a separate code path), and the optimized device compared with the baseline;
//  10   a sensitivity and uncertainty study: the engine's local sensitivities of the load power at the optimum, and its
//       robustness over Latin-hypercube samples of the stated tolerances (the damping ratio, the PZT's modulus);
//  11   a validation-ready measurement configuration: the laboratory model, the sensors and what each reads, the
//       excitation, the range and resolution, the data roles (calibration and independent validation kept apart), and the
//       status against experiment: unvalidated;
//  12   the engineering report (markdown or HTML) and the numerical exports (CSV, JSON), each naming the device revision
//       and the study run.
//
// The run's id is a fingerprint of everything that determines it (the device's definition and the options), so the
// same inputs give the same id and the same numbers. Nothing is measured: REH-1 is an illustrative design with
// handbook constants, and the report says so.

#include "coupling/EnergyHarvester.h"

#include <nlohmann/json.hpp>

#include <string>

namespace resonant::coupling {

struct HarvesterStudyOptions {
    double startHz = 150.0, endHz = 320.0;  // the sweeps' range
    int points = 171;
    int optimizationEvaluations = 80;
    int robustSamples = 16;
    int optimizationPoints = 69;  // frequencies of each candidate's own sweep
};

struct HarvesterStudy {
    std::string title = "REH-1: Resonant Acoustic Energy Harvester - Baseline and Optimization Study";
    std::string runId;     // "reh-study-" + the fingerprint of the inputs
    std::string created;   // UTC
    std::string device, revision;
    nlohmann::json parts;  // "environment", "resonator", "transducer", "load", "ledger", "frequencyResponse", "materials",
                           // "structures", "optimization", "sensitivity", "measurement", "limitations"
    nlohmann::json toJson() const;
};

// The study of a device, from its definition alone.
Result<HarvesterStudy> runHarvesterStudy(const HarvesterDevice& device, const HarvesterStudyOptions& options = {});
// The id a study of these inputs has: known before it runs, the same for the same inputs.
std::string harvesterStudyRunId(const HarvesterDevice& device, const HarvesterStudyOptions& options);

// The engineering report: "markdown" or "html". Every section distinguishes what was calculated, what was assumed and
// what was observed (nothing).
Result<std::string> harvesterStudyReport(const HarvesterStudy& study, const std::string& format);
// The numerical exports: "frequency-response" (csv), "comparisons" (csv), "ledger" (csv), "study" (json). Each names the
// device, its revision and the study run in its header.
Result<std::string> harvesterStudyExport(const HarvesterStudy& study, const std::string& what);

}  // namespace resonant::coupling
