#pragma once
// Process calibration: test structures, measured values and revisions (REQ-CHAT-20261206-027,
// RES-OFAB-008, prompt §11.6 and §23; docs/lumaforge/FABRICATION_ENGINEERING.md). Independent of
// any physics.
//
// A calibration is the record of what a machine was measured to do on one material with one
// process: the test structures it made (calibration artifacts), the values measured on them and
// by what method, revised as measurements are added. Applied, its values become the process's
// demonstrated limits, each with its source (calibration, revision, artifact, date); nothing else
// does. A calibration belongs to its device, process and material: it is refused for another
// (a characterization of one machine or material is never reused for another).
//
// Measured quantities and how several measurements of one are combined (conservatively):
//   minFeature, minGap, minDepth, depthStep, positioning, depthRepeatability, roughness,
//   heatAffected                      the largest measured (the limit a part can rely on);
//   maxDepth, maxSlope                the smallest measured;
//   depthPerPass                      the mean (a rate, used by the job's passes), with its spread;
//   spotSize                          the mean, the device's demonstrated spot.
// Values are entered by hand or come from a calibration run (REQ-CHAT-20261206-028).
//
// The artifacts are generated for the process's scale (around its nominal or demonstrated
// feature, or a device's spot): a line-width ladder, a gap ladder, a depth-per-pass ladder, a
// level staircase, a period ladder of gratings and a slope wedge (phase 6); a crossed grating, a
// position grid of crosses, repeated posts, roughness pads and a binary Fresnel zone plate as a
// known optical reference (phase 7). Each is a relief that the job and the exports take like any
// other, with what to measure on each of its steps.
//
// A calibration run (phase 7, prompt §17 steps 4 to 7) records one making of an artifact: the
// device, process and material, the actual process parameters (power, speed, passes, ... as set
// on the machine), the job, the date, the measurement files, and for each step of the artifact
// what was measured (or that it did not come out). The deviation analysis compares each step
// with its nominal value (error, relative error, bias, RMS, the worst, a least-squares scale and
// offset) and derives the calibration measurements the run supports, each by a stated rule:
//   line-ladder, gap-ladder   minFeature / minGap: the narrowest step from which every wider
//                             step came out (its measured width when measured)
//   depth-ladder              depthPerPass: the least-squares rate through zero over the passes;
//                             depthRepeatability: the residuals' standard deviation (3 pads or
//                             more); minDepth: the one-pass pad's depth
//   level-staircase           depthStep: the mean measured step when every level is distinct
//                             (rising, residuals under half a step); depthRepeatability: the
//                             residuals' standard deviation
//   period-ladder             minFeature: half the shortest period from which every longer
//                             grating came out
//   slope-wedge               maxSlope: the steepest wedge, with every shallower one, within 10 %
//                             of its angle (its measured angle)
//   position-grid             positioning: the largest placement error of the crosses
//   repeated-posts            depthRepeatability: the standard deviation of the posts' heights
//   roughness-pads            roughness: the largest measured roughness (Ra)
//   crossed-grating, zone-plate  no limit: the scale errors along x and y (and their difference),
//                             the focal length's error and the radii's scale error it implies,
//                             as statements
// The measurements are then added as a calibration revision (addMeasurements) with the run as
// their source; nothing is added without a run's or a person's measured value.
#include "fabrication/DeviceProfile.h"
#include "fabrication/MicroRelief.h"
#include "fabrication/ProcessFeasibility.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <limits>
#include <string>
#include <vector>

namespace resonant::fabrication {

struct CalibrationArtifact {
    std::string id;         // line-ladder | gap-ladder | depth-ladder | level-staircase | period-ladder | slope-wedge |
                            // crossed-grating | position-grid | repeated-posts | roughness-pads | zone-plate
    std::string label, measures, description;
    std::vector<double> steps;  // the ladder's nominal values [m] (passes for the depth ladder, rad for the wedges)
    std::string stepUnit = "m";
    std::vector<std::string> stepLabels;  // one per step
    std::string measure;                  // what to measure on each step, and in what unit
    std::string measuredUnit = "m";       // the unit of a step's measured value (m, rad)
    MicroRelief relief;
    nlohmann::json toJson(bool withRelief = false) const;
};

// The artifacts for the process (and the device, when given) at the relief pitch `pitch` [m]
// (0: a fifth of the smallest step). The zone plate is designed for `referenceWavelength`.
std::vector<CalibrationArtifact> calibrationArtifacts(const ProcessProfile& process, const DeviceProfile* device = nullptr,
                                                      double pitch = 0.0, double referenceWavelength = 633e-9);
const CalibrationArtifact* findArtifact(const std::vector<CalibrationArtifact>& artifacts, const std::string& id);

struct Measurement {
    std::string quantity;  // see above
    double value = 0.0;    // SI
    std::string artifact, method = "manual", date, by, note;
    nlohmann::json toJson() const;
};

const std::vector<std::string>& measuredQuantities();

struct CalibrationProfile {
    std::string id, name, device, process, material;
    int revision = 0;  // 0: no measurement yet
    std::string date, note;
    std::vector<Measurement> measurements;
    nlohmann::json history = nlohmann::json::array();  // the earlier revisions, oldest first
    nlohmann::json toJson() const;
};

Result<CalibrationProfile> calibrationFromJson(const nlohmann::json& j);
Status validateCalibration(const CalibrationProfile& calibration);

// A new revision with `added` measurements (the earlier ones kept), dated, the previous revision
// in the history.
Result<CalibrationProfile> addMeasurements(const CalibrationProfile& previous, const std::vector<Measurement>& added,
                                           const std::string& date, const std::string& note);

struct CalibratedProcess {
    ProcessProfile profile;   // the demonstrated limits from the calibration
    DeviceProfile device;     // the device with its calibration and demonstrated spot
    double depthPerPass = 0.0, depthPerPassSpread = 0.0;  // [m]; 0: not measured
    std::vector<std::string> statements;
};

// `process` (as the device runs it: effectiveProcess) with the calibration's measured values as
// its demonstrated limits. Refused for another device, process or material.
Result<CalibratedProcess> applyCalibration(const ProcessProfile& process, const DeviceProfile& device, const CalibrationProfile& calibration,
                                           const std::string& material);

// One making of an artifact and what was measured on it.
struct RunStep {
    bool present = true;   // the step came out (a line stood, a groove stayed open, a level is distinct)
    double measured = std::numeric_limits<double>::quiet_NaN();  // in the artifact's measuredUnit; NaN: not measured
    std::string note;
};

struct CalibrationRun {
    std::string id, artifact, device, process, material;
    std::string calibration;      // the calibration in use when it was made ("" none) and its revision
    int calibrationRevision = 0;
    std::string job;              // the job it was made from (its id or file)
    std::string date, by, method, note;  // method: how it was measured (optical microscope, profilometer, diffraction, ...)
    nlohmann::json parameters = nlohmann::json::object();  // the actual process parameters as set on the machine
    nlohmann::json artifactSettings = nlohmann::json::object();  // the artifact's generation (pitch, wavelength) to make it again
    std::vector<RunStep> steps;   // one per step of the artifact
    std::vector<std::string> files;  // the measurement files (project paths)
    nlohmann::json toJson() const;
};
Result<CalibrationRun> calibrationRunFromJson(const nlohmann::json& j);
Status validateCalibrationRun(const CalibrationRun& run, const CalibrationArtifact& artifact);

struct StepDeviation {
    std::string label;
    double nominal = 0.0;
    bool present = true;
    double measured = std::numeric_limits<double>::quiet_NaN();
    double error = std::numeric_limits<double>::quiet_NaN();     // measured - nominal
    double relative = std::numeric_limits<double>::quiet_NaN();  // error / nominal
    nlohmann::json toJson() const;
};

struct DeviationAnalysis {
    std::string run, artifact, quantity, unit;
    std::vector<StepDeviation> steps;
    std::size_t measuredSteps = 0, presentSteps = 0;
    double bias = 0.0, rms = 0.0, worst = 0.0;  // of the errors where measured
    double scale = 1.0, offset = 0.0;           // measured ≈ scale × nominal + offset (two measured steps or more)
    bool fitted = false;
    std::vector<Measurement> measurements;      // what the run supports, for the calibration's next revision
    std::vector<std::string> statements;
    nlohmann::json toJson() const;
};
// Refused when the run is of another artifact or does not have one entry per step.
Result<DeviationAnalysis> analyzeDeviations(const CalibrationArtifact& artifact, const CalibrationRun& run);

}  // namespace resonant::fabrication
