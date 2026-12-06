// LumaForge's preferences as data (REQ-CHAT-20261206-013, RES-LUMA-019). The application
// stores them under its own settings identity (LumaPreferencesStore); the defaults apply to
// every new design. Advanced Mode is off by default, so the default experience stays simple
// however many settings exist.
#pragma once

#include "LumaProject.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace lumaforge {

struct LumaPreferences {
    std::string theme = "dark";               // dark | light
    std::string units = "mm";                 // mm | cm | m (display only; projects are in metres)
    std::string defaultLight = "sunlight";    // a light preset
    std::string defaultMaterial = "pmma";     // an engine catalogue material
    std::string defaultProjection = "flat-screen";
    double defaultDistance = 1.0;             // m
    double defaultSize = 0.20;                // m
    std::string defaultQuality = "design";    // preview | design | validation
    std::string compute = "cpu";              // cpu | gpu (a GPU backend is an extension point; the CPU is used)
    bool advancedMode = false;                // advanced sections open by default
    int recentLimit = 10;
    std::string projectFolder;                // empty: the user's documents folder
    std::string examplesFolder;               // empty: the installed example library
    std::string logLevel = "info";            // debug | info | warning | error
    bool logToFile = true;

    nlohmann::json toJson() const;
    // Unknown or invalid values keep the default; `notes` says which were ignored.
    static LumaPreferences fromJson(const nlohmann::json& j, std::vector<std::string>* notes = nullptr);
    // A new design starts from these defaults.
    void applyTo(LumaProject& project) const;
};

// A length in the preferred units, for display ("250 mm", "25 cm", "0.25 m").
std::string formatLength(double metres, const std::string& units);

}  // namespace lumaforge
