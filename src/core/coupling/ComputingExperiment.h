#pragma once

// Physical computing experiments in the Experimental Laboratory (REQ-CHAT-20261128-151,
// RES-PHC-043..047, ADR-000259). Nothing here is a second laboratory: a computing device is
// measured, its transfer estimated, compared, calibrated and validated with the laboratory's own
// imports, processing steps, comparisons, calibrations and validations; this file adds what a
// physical computing network needs on top of them:
//
//   excitationSignals       the design's excitation protocols as signals (harmonic, multitone,
//                           sweep, band-limited noise) - the drive of an identification
//   syntheticAcquisition    a stand-in for an acquisition when no hardware is attached: the
//                           configuration's model driven by an excitation, read through the
//                           readout's sensor models, written as a laboratory import file whose
//                           header says it is synthetic and states the parameters it was made with
//   computingNetworkParameters / predictComputingNetwork
//                           the laboratory model "computing.network-transfer": the transfer from
//                           one input channel to one output channel of a stored design's
//                           configuration, with every numeric node and coupling parameter
//                           ("<element>.<parameter>") available to the laboratory's calibration
//   datasetLabel            the data label of a laboratory dataset (synthetic, simulated,
//                           imported-experimental, live-experimental), processed data keeping the
//                           label of its sources
//   computingExperiment     the experimental workflow of a laboratory study linked to a design:
//                           each step, the records that carry it, their labels, the measured
//                           resonances against the model's modes and the repeatability of
//                           repeated transfer estimates
//
// The laboratory keeps every imported file's bytes and checksum, never changes a dataset
// (processing makes new ones), keeps a calibration in its own record (applied only on request,
// as a new revision) and refuses a validation on data the calibration consumed.
//
// Programmed networks (Prompt 37, REQ-CHAT-20261128-172, RES-PHC-078, RES-PHC-079): a design with a
// material configuration is measured, predicted and calibrated through the project's
// field-programmable materials. Its laboratory parameters are the network parameters that no
// material state determines and the material parameters of the mechanism that programs it
// ("material:<material>.<name>": youngsModulus, d31, eps33T); a programmed element's parameter is
// never one (the material state determines it). A calibration applied makes new revisions beside
// the originals - a calibrated copy of each material with its fitted parameters, a region, a
// device and a configuration that use it, or a calibrated configuration of the network parameters -
// and never changes the original design or material.

#include "computing/Encoding.h"
#include "computing/PhysicalComputing.h"
#include "computing/Readout.h"
#include "coupling/LaboratoryModels.h"
#include "coupling/LaboratoryStudies.h"
#include "foundation/Result.h"
#include "fpcm/FieldProgrammableMaterial.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace resonant {
class JobContext;
class Project;
}  // namespace resonant


namespace resonant::coupling {

inline constexpr const char* kComputingLabModel = "computing.network-transfer";

// The design's excitation protocol `excitation` as sampled signals on its channels.
//   harmonic   A_c cos(2 pi f t + phi_c) per channel
//   multitone  sum_k A_k cos(2 pi f_k t + phi_k) on every channel, Schroeder phases
//              phi_k = -pi k (k - 1) / K (a low crest factor; Schroeder 1970)
//   sweep      a linear sweep A cos(2 pi (f0 t + (f1 - f0) t^2 / (2 T))) over T, then silence
//   noise      seeded Gaussian noise, band-limited by zeroing its spectrum outside the band,
//              scaled to the stated rms (a different, independent sequence on each channel)
// Pulses and sequences carry information and are made by the encodings.
Result<computing::SampledSignals> excitationSignals(const computing::PhysicalComputingDesign& design, std::string_view excitation, double sampleRateHz,
                                                    double duration);

// Parameter values ("<element>.<parameter>" -> SI value) written into the configuration (as its
// overrides), so that they hold in that configuration whatever the device's nominal values.
Result<computing::PhysicalComputingDesign> withParameters(const computing::PhysicalComputingDesign& design, std::string_view configuration,
                                                          const std::map<std::string, double>& values);

struct AcquisitionSpec {
    std::string configuration, excitation, readout;
    // periodic   the steady response to the drive repeated with the record as its period, from the
    //            configuration's frequency response (its frequency-dependent losses included); the
    //            record's length in samples is a power of two and the drive has no static part
    // transient  the response from rest by time integration (frequency-dependent resistances frozen
    //            at the model's reference frequency); the first `settle` seconds are left out
    std::string method = "periodic";
    double sampleRateHz = 0.0;           // 0: the readout's rate
    double duration = 0.0;               // s; 0: the readout's duration
    double settle = 0.0;                 // transient: s driven before the record starts (left out of the file)
    std::map<std::string, double> truth; // the "built" device's parameters where they differ from the design (SI)
    std::uint64_t seed = 1;              // the sensors' noise
    std::string fileName = "synthetic-acquisition.csv";
};

struct Acquisition {
    computing::SampledSignals drive;      // the excitation as applied (the reference channels)
    computing::Measurement measurement;   // the sensors' readings (label synthetic)
    std::string csv;                      // the laboratory import file
    nlohmann::json record;                // what was done, with the truth and the seed
};

// A synthetic acquisition (label synthetic: generated with stated parameters to exercise the
// workflow; never a measurement). The file has one time column, the drive of each excited
// channel (as applied: a noise-free reference) and each sensor's reading.
// A programmed design is acquired through `materials` (the "built" device's material parameters may
// differ: "material:<material>.<name>" in the truth); a state whose stiffness depends on the
// frequency (a resistive shunt) is not acquired.
Result<Acquisition> syntheticAcquisition(const computing::PhysicalComputingDesign& design, const AcquisitionSpec& spec, JobContext* context = nullptr,
                                         const fpcm::Workspace* materials = nullptr);

// The material parameters a laboratory may estimate for a programmed design ("material:<id>.<name>").
const std::vector<std::string>& materialParameterNames();
// The design with parameter values applied and, for a programmed design, the materials with theirs:
// network parameters "<element>.<parameter>" (refused for a parameter a material state determines),
// material parameters "material:<material>.<name>" (a programmed design only).
struct ParameterizedNetwork {
    computing::PhysicalComputingDesign design;
    std::optional<fpcm::Workspace> materials;  // the project's materials with the material parameters applied
    bool programmed = false;
};
Result<ParameterizedNetwork> parameterizedNetwork(const computing::PhysicalComputingDesign& design, std::string_view configuration,
                                                  const std::map<std::string, double>& values, const fpcm::Workspace* materials);

// The laboratory model's parameters and prediction (configuration: {"design", "configuration",
// "input", "output"}; the design is one stored in the project's "physical-computing" extension):
// every numeric parameter of the configuration's nodes and couplings, as "<element>.<parameter>"
// with its effective value in that configuration, and H(output, input) over frequency.
LabModel computingLaboratoryModel();  // the registry entry
Result<std::vector<LabModelParameter>> computingNetworkParameters(const nlohmann::json& configuration, const Project& project);
Result<Prediction> predictComputingNetwork(const nlohmann::json& configuration, const std::map<std::string, double>& parameters,
                                           const std::vector<double>& frequenciesHz, const Project& project, JobContext* context = nullptr);

// The design stored in the project under `id`.
Result<computing::PhysicalComputingDesign> storedDesign(const Project& project, const std::string& id);

// A calibration of computing.network-transfer applied (RES-PHC-079): new revisions beside the
// originals. Network parameters: a configuration "<configuration>-<suffix>" of the same device with
// the estimates as its values. Material parameters: a copy "<material>-<suffix>" of each material
// with its fitted parameters (provenance fitted, the standard error as the uncertainty, the
// calibration as the source), a region "<region>-<suffix>" of it, a device "<device>-<suffix>" whose
// programmable elements are made of those regions and a configuration of that device with the
// measured configuration's material states on them. The original design, configuration and
// materials are left as they are; the design gains the new objects as a new revision.
// Returns {"design" (the revised design), "materials" (the fpcm workspace JSON, or null when
// unchanged), "configuration", "device", "materialCopies": {...}, "regions": {...}}.
Result<nlohmann::json> calibratedComputingRevision(const Project& project, const nlohmann::json& calibration, const std::string& suffix,
                                                   const std::string& date);

// The label of a laboratory dataset: synthetic (provenance synthetic), simulated (from a simulated
// device), imported-experimental (read from a file), live-experimental (acquired by an instrument
// in a run); a processed dataset has the label of its first source (`records`: every dataset).
computing::DataLabel datasetLabel(const experiments::MeasurementRecord& record, const std::vector<experiments::MeasurementRecord>& records = {});

// The experimental workflow of a laboratory study that links a design (model link kind
// "physical-computing-design"; the configuration in the study's conditions, default the first):
// per step its status and the records that carry it, with their labels; the resonances of each
// estimated transfer against the model's modes; the repeatability of repeated estimates.
Result<nlohmann::json> computingExperiment(const Project& project, const laboratory::Workspace& workspace, const std::string& studyId,
                                           const std::vector<experiments::MeasurementRecord>& records, const DatasetLoader& load,
                                           JobContext* context = nullptr);

}  // namespace resonant::coupling
