// The Hybrid Optical Assembly (REQ-CHAT-20261206-026, RES-LUMA-029, prompt §9 and §9.1): conventional
// optics and a diffractive plate on one axis, simulated by the engine's hybrid coordinator
// (optics/HybridOptics), never by a model of LumaForge's own.
//
// The assembly: a light (a laser, or a broadband source: sunlight, a white LED, a halogen lamp,
// collimated), its components in order along the axis - one diffractive plate (a linear grating:
// period, groove direction, profile, phase depth, material, size, tilt) and conventional lenses
// before or after it - and a screen. Each component states its geometry, material, position,
// orientation, optical properties, its simulation model and, for the plate, its fabrication
// requirements (the relief's depth, smallest feature and aspect ratio, from the designer's relief).
//
// Two routes, chosen from the light (or by the user), each stating what it transfers:
//   rays  coupling 1: collimated light meets the plate; each order of the grating equation, at each
//         of the spectrum's wavelengths, becomes one of the engine's sources, traced through the real
//         (thick, spherical) lenses after the plate to the screen by the engine's tracer. Power and
//         direction only: no phase, no interference between orders; any light, laser or broadband.
//         A lens before the plate would make the light meet it converging: refused (the tracer
//         cannot yet start from given rays).
//   wave  coupling 2: a laser's Gaussian beam carried to the plate by the ABCD law through the lenses
//         before it, multiplied by the plate's sampled transmission and propagated by the wave
//         engine through ideal thin lenses after it to the screen. Phase and interference kept;
//         a laser only (an incoherent source carries no phase to keep).
// Both are checked against the paraxial prediction of where each order lands (a ray through ideal
// thin lenses), and for a laser the wave route is compared with the ray route.
#pragma once

#include "DemoStudio.h"
#include "DiffractiveDesign.h"

#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::compute {
class ThreadPool;
}

namespace lumaforge {

struct HybridLight {
    std::string kind = "laser";  // laser | sunlight | white-led | halogen-lamp
    double wavelength = 633e-9;  // the laser's vacuum wavelength [m]
    double power = 1e-3;         // [W]
    double waist = 0.3e-3;       // the laser's 1/e² radius at its waist, at the start of the axis [m]
    double diameter = 2e-3;      // a broadband beam's diameter (collimated) [m]
    double angle = 0.0;          // the light's direction in the x-z plane [rad]
};

struct HybridComponent {
    std::string id, name;
    std::string kind = "plate";       // plate | lens
    double distance = 0.05;           // its position along the axis from the light's start [m]
    double diameter = 10e-3;          // its clear aperture [m]
    std::string material = "pmma";    // the plate's relief material; the lens's glass
    // plate: a linear grating
    double period = 40e-6;            // [m]
    double orientation = 0.0;         // the grating vector's direction in the plate [rad]
    std::string profile = "binary";   // binary | sinusoidal | blazed | multilevel
    double phaseDepth = 3.141592653589793;  // at designWavelength [rad]
    int levels = 4;                   // multilevel
    double designWavelength = 633e-9; // [m]
    double tilt = 0.0;                // the plate turned about y [rad]
    // lens
    double focalLength = 0.1;         // [m] at the light's (mean) wavelength
    double thickness = 3e-3;          // centre thickness (the ray route's real lens) [m]
};

struct HybridScreen {
    double distance = 0.16;  // from the light's start [m]
    double size = 8e-3;      // its side [m]
    int cells = 256;
};

struct HybridAssembly {
    std::string name = "Grating and lens";
    HybridLight light;
    std::vector<HybridComponent> components;
    HybridScreen screen;
    std::string model = "auto";  // auto (wave for a laser, rays otherwise) | rays | wave
    nlohmann::json toJson() const;
    static resonant::Result<HybridAssembly> fromJson(const nlohmann::json& j);
};

// A laser at 633 nm through a binary π grating of 40 µm at 50 mm and a 100 mm lens 10 mm behind it:
// the screen in the lens's back focal plane shows the orders as spots.
HybridAssembly defaultHybridAssembly();
resonant::Status validateHybrid(const HybridAssembly& assembly);
// The route the assembly is simulated by ("rays" | "wave"), or why neither can take it.
resonant::Result<std::string> hybridRoute(const HybridAssembly& assembly);

// The plate as the designer's own structure (a custom linear grating at its design wavelength):
// its relief, feasibility and fabrication requirements are those of the diffractive designer.
resonant::Result<DiffractiveDesign> hybridPlateDesign(const HybridAssembly& assembly);
// The plate's fabrication requirements: its relief's depth, smallest feature, aspect ratio, levels.
resonant::Result<nlohmann::json> hybridPlateRequirements(const HybridAssembly& assembly);

struct HybridSpot {
    int order = 0;
    double wavelength = 0.0;
    double predicted = 0.0;  // the paraxial position on the screen along x [m]
    double measured = 0.0;   // the simulated spot's centre [m] (NaN: not found)
    double power = 0.0;      // in the spot [W]
};

struct HybridSimulation {
    std::string route;
    bool preview = false;
    std::vector<DemoView> views;
    std::vector<HybridSpot> spots;
    nlohmann::json values = nlohmann::json::object();
    std::vector<std::string> statements;   // what each coupling transferred and assumed
    std::vector<std::string> limitations;
    std::vector<nlohmann::json> components;  // each component's description, its model and (plate) its requirements
    std::string summary;
    double seconds = 0.0;
    nlohmann::json toJson(bool withValues = false) const;
};
resonant::Result<HybridSimulation> simulateHybrid(const HybridAssembly& assembly, bool preview = false,
                                                  resonant::compute::ThreadPool* pool = nullptr);

}  // namespace lumaforge
