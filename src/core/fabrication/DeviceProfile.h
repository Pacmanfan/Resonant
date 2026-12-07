#pragma once
// Fabrication devices as profiles (REQ-CHAT-20261206-027, RES-OFAB-001, -002, prompt §11 and §22,
// ADR-000338; docs/lumaforge/FABRICATION_ENGINEERING.md): a machine described by what it states and
// what was measured on it, never by what a machine of its kind usually does. Independent of any
// physics: the optical design never sees a device.
//
// A device profile names the process it runs (a ProcessProfile id), its coordinate system, its
// working area, positioning accuracy, motion and the commands it takes, the ranges of its process
// parameters, the job formats it reads, its calibration and its safety requirements. Each
// parameter's range and setting is a ProfileValue with its basis: nominal (the manufacturer's or
// the owner's statement), demonstrated (measured, with its source) or unknown. Nothing is assumed:
// a 20 W 1064 nm fiber laser states its wavelength and average power; its spot size, pulse
// duration, repetition rate, pulse energy, scan speed and achievable resolution are unknown until
// its owner states or measures them.
//
// The device makes the process concrete (effectiveProcess): the limits a device determines (the
// smallest feature and gap from its spot size, its positioning accuracy, its working area) are
// the device's, and unknown when it does not state them, so that a design assessed against the
// device says "insufficient characterization data" rather than borrowing the family's orders of
// magnitude. The family's figures stay visible as such.
//
// Profiles are versioned: reviseDevice keeps every earlier version, with what changed and when.
#include "fabrication/ProcessFeasibility.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::fabrication {

// One process parameter of a device: the range the machine accepts and, when characterized or
// chosen, its setting. A parameter that does not apply is left out.
struct DeviceParameter {
    std::string id, label, unit;  // unit: SI (m, W, s, Hz, J, m/s), or "count" / "text"
    ProfileValue min, max;        // the range it accepts (unknown when not stated)
    ProfileValue value;           // the stated or measured setting (unknown: never assumed)
    std::string text;             // a textual setting (the scan strategy)
};

struct CoordinateSystem {
    std::string origin = "unknown";  // where (0, 0, 0) is: "field centre", "stage corner", ...
    std::string x = "+x", y = "+y", z = "+z towards the beam";
    std::string units = "mm";        // the unit its jobs are written in
};

struct DeviceProfile {
    std::string id, name, version = "1";
    std::string kind = "laser";       // laser | lithography | additive | machining | replication | other
    std::string process;              // the ProcessProfile it runs (its id)
    std::string manufacturer, model, serial;
    std::string description;
    CoordinateSystem coordinates;
    ProfileValue workingX, workingY, workingZ;  // the working area's extent [m]
    ProfileValue positioning;                   // positioning accuracy [m]
    std::string motion;                         // "galvanometer scanner", "XY stage", ...
    std::vector<std::string> commands;          // the job commands it takes (mark, hatch, contour, ...)
    std::vector<DeviceParameter> parameters;
    std::vector<std::string> strategies;        // scan strategies it offers
    std::vector<std::string> outputFormats;     // the job formats it reads (FabricationJob's format ids)
    std::string validatedFormat;                // the format a validated integration reads ("" none)
    std::string calibration;                    // the calibration profile its measured values come from
    int calibrationRevision = 0;
    std::vector<std::string> materials;         // the materials it is used on
    std::vector<std::string> safety;            // the safety requirements of running it
    std::vector<std::string> limitations;
    std::string changed, changedOn;             // what the latest version changed, and when (ISO date)
    nlohmann::json history = nlohmann::json::array();  // the earlier versions, oldest first
    nlohmann::json toJson() const;
};

Result<DeviceProfile> deviceProfileFromJson(const nlohmann::json& j);
// Well formed: an id, a known kind, every range with min ≤ max, every setting within its range.
Status validateDeviceProfile(const DeviceProfile& device);
const DeviceParameter* findDeviceParameter(const DeviceProfile& device, const std::string& id);
DeviceParameter* findDeviceParameter(DeviceProfile& device, const std::string& id);

// The laser parameters a laser device describes (prompt §22): wavelength, averagePower,
// pulseDuration, repetitionRate, pulseEnergy, spotSize, scanSpeed, hatchSpacing, focus, passes.
const std::vector<std::string>& laserParameterIds();

// The built-in device templates, each one profile among others, never a definition of its family:
//   fiber-laser-20w-1064   the first available machine: a 20 W 1064 nm fiber laser marker. Its
//                          wavelength and average power are its owner's statement (nominal);
//                          everything else is unknown.
//   uv-laser-generic, photolithography-generic, two-photon-generic: empty profiles of their kind,
//                          every value unknown, to be filled from the machine's documentation.
const std::vector<DeviceProfile>& deviceTemplates();
const DeviceProfile* findDevice(const std::vector<DeviceProfile>& library, const std::string& id);

// A new version of `previous`: `updated` with the version incremented, `change` and `date`
// recorded and `previous` appended to the history. Refused when the ids differ or nothing changed.
Result<DeviceProfile> reviseDevice(const DeviceProfile& previous, DeviceProfile updated, const std::string& change,
                                   const std::string& date);

// The process as this device runs it: `process` with the limits the device determines replaced by
// the device's (unknown when it does not state them), its name, and the statements of what came
// from where. Refused when the device runs another process.
struct EffectiveProcess {
    ProcessProfile profile;
    std::vector<std::string> statements;
};
Result<EffectiveProcess> effectiveProcess(const ProcessProfile& process, const DeviceProfile& device);

}  // namespace resonant::fabrication
