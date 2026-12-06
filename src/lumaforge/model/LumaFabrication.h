// LumaForge's physical geometry (REQ-CHAT-20261206-017, RES-LUMA-015, ADR-000337 decision 5).
//
// The project's optic is mapped onto the shared fabrication subsystem (src/core/fabrication),
// which derives the solids; LumaForge adds the project's identity and what only it knows (the
// design's material, whether a design exists), writes the files and records the export in the
// project.
//
// The mapping: the assembly's plate (the first, or the one named) becomes a fabrication plate in
// the plate's own frame: x along u = up x axis, y along up, z along the front face's normal
// (`axis`). Its faces are the engine's height fields, evaluated as the engine evaluates them
// (HeightField::at, the surface the forward simulation traces): front(x, y) = front.at(x, y);
// the back face's own frame is turned half a turn about y (its u is -u), so
// back(x, y) = back.at(-x, y). A design's samples are the height fields' nodes.
//
// Until a design exists the plate is the unshaped blank; LumaForge makes its geometry anyway, and
// says, in the result and in the report, that it does not form the image.
#pragma once

#include "LumaProject.h"
#include "OpticsEngine.h"

#include "fabrication/FabricationGeometry.h"
#include "fabrication/MeshExport.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace lumaforge {

// The project's options: the fabrication subsystem's defaults, then fabrication.advanced (its
// option names, SI units), with the workflow from fabrication.workflow ("none" means the
// default, negative-mold), then `overrides`.
Result<resonant::fabrication::FabricationOptions> fabricationOptions(const LumaProject& project,
                                                                     const nlohmann::json& overrides = nlohmann::json::object());
// fabrication.advanced, checked when it is set.
Status validateFabricationAdvanced(const FabricationSettings& settings);

struct FabricationSource {
    resonant::fabrication::PlateOptic optic;
    std::string componentId, componentName, material;
    bool blank = true;        // no design: the unshaped blank
    std::string designHash;   // SHA-256 of the component's description
    nlohmann::json pose;      // the component's position, axis and up in the scene (m)
    std::vector<std::string> notes;
};
// Refused: no plate in the assembly (a lens or a mirror cannot be made yet, with the reason), or
// an unknown component.
Result<FabricationSource> fabricationSource(const LumaProject& project, const std::string& component = {});

struct GeneratedGeometry {
    FabricationSource source;
    resonant::fabrication::FabricationOptions options;
    resonant::fabrication::FabricationResult result;
    std::string createdUtc;
    std::string configurationKey;  // what determined it (the assembly, the design's geometry, the fabrication settings)

    // The fabrication report (resonant.fabrication-report) with the project and the design.
    nlohmann::json report(const LumaProject& project) const;
    // A plain summary for the window and the service (no triangles).
    nlohmann::json summary() const;
};

// `overrides`: {"workflow"?, "options"?: {...}, "component"?}.
Result<GeneratedGeometry> generateGeometry(const LumaProject& project, const nlohmann::json& overrides = nlohmann::json::object());
// Whether `geometry` was generated from the project as it is now.
bool geometryCurrent(const LumaProject& project, const GeneratedGeometry& geometry);
std::string fabricationKey(const LumaProject& project);

struct ExportRequest {
    std::string directory;                           // created when missing
    std::vector<std::string> formats = {"stl-binary"};  // MeshExport's format ids
    std::string baseName;                            // "": from the project's name
};
// Writes every solid in every format into the directory as <base>-<role>.<ext> (the ASCII STL as
// <base>-<role>-ascii.stl) and <base>-fabrication-report.json, reads each mesh file back and
// checks it is the solid it should be, and records the export in the project: an `exports`
// entry and the report as the blob fabrication/<id>/report.json. Returns the entry.
Result<nlohmann::json> exportGeometry(LumaProject& project, const GeneratedGeometry& geometry, const ExportRequest& request);

}  // namespace lumaforge
