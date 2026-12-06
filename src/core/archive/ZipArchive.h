// A ZIP container with stored (uncompressed) entries (REQ-CHAT-20261206-013, ADR-000337).
//
// Shared packaging for applications of the RESONANT ecosystem: LumaForge's project packages
// (`.lumaforge`) and 3MF geometry packages are ZIP files. Entries are written without
// compression (method 0) with their CRC-32, which every ZIP and 3MF reader accepts; the
// content of these packages (PNG images, binary grids, meshes) hardly compresses, and the
// core gains no dependency.
//
// Reading accepts stored entries only; an entry compressed by another tool is refused with
// its name and method, never misread. ZIP64 is not supported: an archive is limited to
// 65535 entries and 4 GiB, and a larger one is refused. Entry names are relative paths with
// '/' separators; a name that is absolute, contains "..", a backslash or a NUL is refused,
// so reading never writes outside a folder it is extracted into.
//
// The output is deterministic: entries keep their order and every entry carries the same
// fixed modification time (1980-01-01 00:00, the earliest DOS time) unless one is given, so
// the same content gives the same bytes.
#pragma once

#include "foundation/Result.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::archive {

struct ZipEntry {
    std::string name;  // relative path in the archive, '/' separated
    std::string data;  // the bytes
};

// The DOS date and time written into every entry (0x0021 / 0x0000: 1980-01-01 00:00:00).
struct ZipTimestamp {
    std::uint16_t dosDate = 0x0021;
    std::uint16_t dosTime = 0x0000;
};

// CRC-32 (ISO 3309, polynomial 0xEDB88320), as ZIP uses it.
std::uint32_t crc32(std::string_view bytes);

// Whether `name` is an acceptable entry name; `why` says why not.
bool validEntryName(std::string_view name, std::string* why = nullptr);

// The archive's bytes. Refused: an invalid or repeated name, too many entries, too large.
Result<std::string> writeZip(const std::vector<ZipEntry>& entries, ZipTimestamp timestamp = {});
// The entries in their order. Refused: not a ZIP, a truncated or inconsistent archive, a
// compressed or encrypted entry, a CRC mismatch, an invalid or repeated name.
Result<std::vector<ZipEntry>> readZip(std::string_view bytes);

// Writes atomically: to a temporary file beside `path`, then renamed over it.
Status writeZipFile(const std::filesystem::path& path, const std::vector<ZipEntry>& entries, ZipTimestamp timestamp = {});
Result<std::vector<ZipEntry>> readZipFile(const std::filesystem::path& path);

}  // namespace resonant::archive
