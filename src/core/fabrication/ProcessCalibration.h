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
// Values are entered by hand in this phase; reading them from images and measurement files, and
// comparing predictions with measurements, is the experimental phase's (REQ-CHAT-20261206-028).
//
// The artifacts are generated for the process's scale (around its nominal or demonstrated
// feature, or a device's spot): a line-width ladder, a gap ladder, a depth-per-pass ladder, a
// level staircase, a period ladder of gratings and a slope wedge. Each is a relief that the job
// and the exports take like any other.
#include "fabrication/DeviceProfile.h"
#include "fabrication/MicroRelief.h"
#include "fabrication/ProcessFeasibility.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::fabrication {

struct CalibrationArtifact {
    std::string id;         // line-ladder | gap-ladder | depth-ladder | level-staircase | period-ladder | slope-wedge
    std::string label, measures, description;
    std::vector<double> steps;  // the ladder's nominal values [m] (passes for the depth ladder)
    std::string stepUnit = "m";
    MicroRelief relief;
    nlohmann::json toJson(bool withRelief = false) const;
};

// The artifacts for the process (and the device, when given) at the relief pitch `pitch` [m]
// (0: a fifth of the smallest step).
std::vector<CalibrationArtifact> calibrationArtifacts(const ProcessProfile& process, const DeviceProfile* device = nullptr,
                                                      double pitch = 0.0);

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

}  // namespace resonant::fabrication
