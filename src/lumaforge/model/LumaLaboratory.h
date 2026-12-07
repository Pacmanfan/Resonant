// The laboratory: physical experiments and their records (REQ-CHAT-20261206-028, RES-LUMA-032,
// RES-LUMA-033, RES-OFAB-009, RES-OFAB-010; docs/lumaforge/LABORATORY.md).
//
// An experiment is what was made and measured, kept in the project's `experiments` with every
// earlier state. Two kinds:
//   design        an optical design made and measured: it keeps the design as it was (its
//                 snapshot, fingerprint and the project's revision), the forward simulation's
//                 configuration and its prediction (the figures, the orders, and the predicted
//                 pictures as project files), the light, the material, the process, the device and
//                 its version, the calibration revision, the job, the process settings as set on
//                 the machine, the fabrication date, the measurement conditions, the measurement
//                 files, photographs, the measured figures, the analyses, notes and the history
//   calibration   a calibration artifact made and measured (prompt §17): the artifact, the run
//                 (fabrication/ProcessCalibration's CalibrationRun) and its deviation analysis, and
//                 when applied the calibration revision it produced
// Every change makes a new revision and keeps the previous state in `history`; a measurement or an
// analysis is never replaced, and a later change of the design never touches an experiment (its
// snapshot is its own; `designChanged` says when the project's design differs from it).
//
// The prediction is the design's own forward simulation (the diffractive designer's
// simulateDiffractive; for a refractive design, the project's newest forward simulation when it
// is current), computed when the experiment is created; nothing displayed as predicted comes
// from anywhere else. Measurements are files (images, CSV grids, spectra) or values entered by
// hand; their analysis is the shared engine's (optics/OpticalMeasurement).
//
// Project files:
//   measurements/<experiment>/<id>-<name>          the imported bytes, unchanged
//   experiments/<experiment>/predicted/<view>.f64  a predicted picture: nx * ny little-endian doubles
//   experiments/<experiment>/analysis/<id>-error.f64  a reconstruction's error map
#pragma once

#include "LumaProject.h"

#include "foundation/Result.h"
#include "optics/VectorRaster.h"

#include <nlohmann/json.hpp>

#include <functional>
#include <map>
#include <string>

namespace resonant::compute {
class ThreadPool;
}

namespace lumaforge {

// A project file by path (the project's and those an update adds); null when absent.
using BlobLookup = std::function<const std::string*(const std::string&)>;

const nlohmann::json* findExperiment(const nlohmann::json& experiments, const std::string& id);
// A fresh id ("exp-" or "cal-" and eight hexadecimal digits) not used by `experiments`.
std::string newExperimentId(const nlohmann::json& experiments, const std::string& prefix);
// The next revision of `previous` with `changes` merged at the top level: the previous state
// (without its history) is appended to the history with `summary`.
nlohmann::json revisedExperiment(const nlohmann::json& previous, const nlohmann::json& changes, const std::string& summary);
// The SHA-256 of the design sections (LumaProject::designSnapshot, without the fabrication
// engineering selection).
std::string designFingerprint(const LumaProject& project);

struct ExperimentDraft {
    nlohmann::json experiment;
    std::map<std::string, std::string> blobs;
};
// A design experiment of the open project: its design as it is, and its prediction.
// `arguments`: {name?, notes?, conditions?, processSettings?, fabricationDate?, job?, predict?: true}.
resonant::Result<ExperimentDraft> createDesignExperiment(const LumaProject& project, const nlohmann::json& selection,
                                                         const nlohmann::json& arguments, resonant::compute::ThreadPool* pool);

struct MeasurementFile {
    nlohmann::json entry;  // the experiment's record of it
    std::string path, bytes;
};
// A file read for an experiment: kind image | grid | spectrum | photograph (from the extension when
// not given). Images, grids and spectra are read now, so a file that cannot be analysed is refused.
resonant::Result<MeasurementFile> readMeasurementFile(const nlohmann::json& experiment, const std::string& bytes,
                                                      const nlohmann::json& arguments);

// A measurement's picture as the engine reads it again from the project file.
resonant::Result<resonant::optics::Raster> measurementRaster(const nlohmann::json& measurement, const BlobLookup& blobs,
                                                             double* pixelPitch = nullptr);
// A predicted picture of the experiment ("" the first intensity view; for a reconstruction the
// output); `metresPerCell` 0 when its axes are directions (a far field).
resonant::Result<resonant::optics::Raster> predictedRaster(const nlohmann::json& experiment, const std::string& view, const BlobLookup& blobs,
                                                           double* metresPerCell = nullptr, std::string* chosen = nullptr);

struct AnalysisDraft {
    nlohmann::json analysis;   // {id, kind, createdUtc, inputs, settings, result, comparison, statements, files}
    nlohmann::json measured;   // figures for the experiment's `measured` {quantity: {value, unit, standard?, analysis}}
    std::map<std::string, std::string> blobs;
};
// kind: image | orders | beam | focus | reconstruction | spectrum | scalar (see LABORATORY.md).
resonant::Result<AnalysisDraft> analyzeExperiment(const nlohmann::json& experiment, const nlohmann::json& arguments, const BlobLookup& blobs);

// Two experiments side by side: one row per recorded field {field, a, b, same}.
nlohmann::json compareExperiments(const nlohmann::json& a, const nlohmann::json& b);
// The experiment as a report: markdown or html (self-contained).
resonant::Result<std::string> experimentReport(const nlohmann::json& experiment, const std::string& format);

}  // namespace lumaforge
