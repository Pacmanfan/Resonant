// LumaForge's identity and the versions it records in every project (REQ-CHAT-20261206-013,
// RES-LUMA-002, RES-LUMA-008).
#pragma once

namespace lumaforge {

inline constexpr const char* kLumaForgeName = "LumaForge";
inline constexpr const char* kLumaForgeFullName = "LumaForge — Computational Optical Design by RESONANT";
inline constexpr const char* kLumaForgeTagline = "Shape Light. Create Form.";
inline constexpr const char* kLumaForgeVersion = "0.1.0";

// The project document (lumaforge.json in a .lumaforge package). Version 2 (REQ-CHAT-20261206-023)
// adds the project's kind, its diffractive design, experiments and calibration references;
// version-1 projects are migrated on opening (LumaPackage.cpp, lumaMigrationSteps).
inline constexpr const char* kProjectFormat = "lumaforge-project";
inline constexpr int kProjectSchemaVersion = 2;
inline constexpr const char* kPackageExtension = "lumaforge";
inline constexpr const char* kProjectDocumentName = "lumaforge.json";

// The service's operations (LumaForgeService): raised when an operation's contract changes.
inline constexpr int kServiceApiVersion = 1;

}  // namespace lumaforge
