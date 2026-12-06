// Export of solids for making them, and reading the files back (REQ-CHAT-20261206-017,
// RES-LUMA-015, ADR-000337 decision 5).
//
// Formats:
//   stl-binary, stl-ascii  STL in millimetres (binary: one unnamed triangle list; ASCII: one
//                          "solid <name>" block per solid)
//   obj                    Wavefront OBJ in millimetres, one "o <name>" per solid, shared vertices
//   ply                    ASCII PLY in millimetres, every solid in one vertex and face list
//   3mf                    3MF core model (unit "millimeter"), one object per solid, in a stored
//                          ZIP (archive/ZipArchive)
//   step                   STEP AP214 faceted B-rep through geometry/StepWriter; the file declares
//                          its unit (metre), so CAD reads the right size
// Each writer refuses a solid without triangles or with an index out of range. The readers read
// back what the writers write (and ordinary files of the same formats): the solids in metres. A
// file's lengths are rounded to 10 significant digits (binary STL: 32-bit floats).
#pragma once

#include "foundation/Result.h"
#include "geometry/StepWriter.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::fabrication {

enum class MeshFormat { StlBinary, StlAscii, Obj, Ply, ThreeMf, Step };

struct MeshFormatInfo {
    MeshFormat format;
    std::string id;         // stl-binary | stl-ascii | obj | ply | 3mf | step
    std::string extension;  // without the dot
    std::string name;       // shown to people
    std::string units;      // the file's length unit
};
const std::vector<MeshFormatInfo>& meshFormats();
const MeshFormatInfo& meshFormatInfo(MeshFormat format);
std::optional<MeshFormat> meshFormatFromId(const std::string& id);

struct ExportHeader {
    std::string title = "RESONANT fabrication";
    std::string description;
    std::string timestamp = "2000-01-01T00:00:00";  // ISO 8601
    std::string author;
    std::string software = "RESONANT";
};

Result<std::string> writeMesh(const std::vector<geometry::NamedSolid>& solids, MeshFormat format, const ExportHeader& header = {});
// Writes atomically: to a temporary file beside `path`, then renamed over it.
Status writeMeshFile(const std::filesystem::path& path, const std::vector<geometry::NamedSolid>& solids, MeshFormat format,
                     const ExportHeader& header = {});

// The solids a file holds, in metres. STL and STEP triangles do not share vertices in the
// file; the reader keeps them as they are (MeshValidation welds them).
Result<std::vector<geometry::NamedSolid>> readMesh(std::string_view bytes, MeshFormat format);
Result<std::vector<geometry::NamedSolid>> readMeshFile(const std::filesystem::path& path, MeshFormat format);

}  // namespace resonant::fabrication
