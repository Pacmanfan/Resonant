#include "archive/ZipArchive.h"

#include <array>
#include <fstream>
#include <limits>
#include <set>
#include <sstream>
#include <system_error>

namespace resonant::archive {

namespace {

constexpr std::uint32_t kLocalSignature = 0x04034b50u;
constexpr std::uint32_t kCentralSignature = 0x02014b50u;
constexpr std::uint32_t kEndSignature = 0x06054b50u;
constexpr std::uint16_t kVersionNeeded = 20;            // 2.0
constexpr std::uint16_t kVersionMadeBy = (3u << 8) | 20;  // Unix, 2.0
constexpr std::uint16_t kUtf8Flag = 0x0800;
constexpr std::size_t kLocalHeaderSize = 30;
constexpr std::size_t kCentralHeaderSize = 46;
constexpr std::size_t kEndRecordSize = 22;

const std::array<std::uint32_t, 256>& crcTable()
{
    static const std::array<std::uint32_t, 256> table = [] {
        std::array<std::uint32_t, 256> t{};
        for (std::uint32_t n = 0; n < 256; ++n) {
            std::uint32_t c = n;
            for (int k = 0; k < 8; ++k)
                c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            t[n] = c;
        }
        return t;
    }();
    return table;
}

void put16(std::string& out, std::uint16_t v)
{
    out.push_back(char(v & 0xff));
    out.push_back(char((v >> 8) & 0xff));
}

void put32(std::string& out, std::uint32_t v)
{
    for (int i = 0; i < 4; ++i)
        out.push_back(char((v >> (8 * i)) & 0xff));
}

std::uint16_t get16(std::string_view b, std::size_t at)
{
    return std::uint16_t(std::uint8_t(b[at]) | (std::uint16_t(std::uint8_t(b[at + 1])) << 8));
}

std::uint32_t get32(std::string_view b, std::size_t at)
{
    std::uint32_t v = 0;
    for (int i = 3; i >= 0; --i)
        v = (v << 8) | std::uint8_t(b[at + std::size_t(i)]);
    return v;
}

}  // namespace

std::uint32_t crc32(std::string_view bytes)
{
    const auto& table = crcTable();
    std::uint32_t c = 0xFFFFFFFFu;
    for (char ch : bytes)
        c = table[(c ^ std::uint8_t(ch)) & 0xffu] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

bool validEntryName(std::string_view name, std::string* why)
{
    auto refuse = [&](const char* reason) {
        if (why)
            *why = reason;
        return false;
    };
    if (name.empty())
        return refuse("the name is empty");
    if (name.size() > 0xffff)
        return refuse("the name is too long");
    if (name.front() == '/')
        return refuse("the name is an absolute path");
    if (name.find('\\') != std::string_view::npos)
        return refuse("the name contains a backslash");
    if (name.find('\0') != std::string_view::npos)
        return refuse("the name contains a NUL character");
    if (name.size() >= 2 && name[1] == ':')
        return refuse("the name starts with a drive letter");
    std::size_t start = 0;
    while (start <= name.size()) {
        const std::size_t end = name.find('/', start);
        const std::string_view part = name.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start);
        if (end == std::string_view::npos) {
            if (part == "." || part == "..")
                return refuse("the name contains a '.' or '..' component");
            break;
        }
        if (part.empty() || part == "." || part == "..")
            return refuse("the name contains an empty, '.' or '..' component");
        start = end + 1;
        if (start == name.size())
            break;  // a trailing '/' names a folder
    }
    return true;
}

Result<std::string> writeZip(const std::vector<ZipEntry>& entries, ZipTimestamp timestamp)
{
    if (entries.size() > 0xffffu)
        return Result<std::string>::failure("a ZIP without ZIP64 holds at most 65535 entries");
    std::set<std::string> names;
    std::string out, central;
    for (const ZipEntry& entry : entries) {
        std::string why;
        if (!validEntryName(entry.name, &why))
            return Result<std::string>::failure("ZIP entry '" + entry.name + "': " + why);
        if (!names.insert(entry.name).second)
            return Result<std::string>::failure("ZIP entry '" + entry.name + "' appears twice");
        if (entry.data.size() > 0xfffffffeu || out.size() > 0xfffffffeu - kLocalHeaderSize - entry.name.size() - entry.data.size())
            return Result<std::string>::failure("the archive exceeds 4 GiB (ZIP64 is not supported)");
        const std::uint32_t offset = std::uint32_t(out.size());
        const std::uint32_t crc = crc32(entry.data);
        const auto size = std::uint32_t(entry.data.size());
        put32(out, kLocalSignature);
        put16(out, kVersionNeeded);
        put16(out, kUtf8Flag);
        put16(out, 0);  // stored
        put16(out, timestamp.dosTime);
        put16(out, timestamp.dosDate);
        put32(out, crc);
        put32(out, size);
        put32(out, size);
        put16(out, std::uint16_t(entry.name.size()));
        put16(out, 0);
        out += entry.name;
        out += entry.data;

        put32(central, kCentralSignature);
        put16(central, kVersionMadeBy);
        put16(central, kVersionNeeded);
        put16(central, kUtf8Flag);
        put16(central, 0);
        put16(central, timestamp.dosTime);
        put16(central, timestamp.dosDate);
        put32(central, crc);
        put32(central, size);
        put32(central, size);
        put16(central, std::uint16_t(entry.name.size()));
        put16(central, 0);  // extra
        put16(central, 0);  // comment
        put16(central, 0);  // disk
        put16(central, 0);  // internal attributes
        const bool folder = !entry.name.empty() && entry.name.back() == '/';
        put32(central, (folder ? 040755u : 0100644u) << 16);  // Unix mode in the external attributes
        put32(central, offset);
        central += entry.name;
    }
    if (out.size() + central.size() > 0xfffffffeu)
        return Result<std::string>::failure("the archive exceeds 4 GiB (ZIP64 is not supported)");
    const auto centralOffset = std::uint32_t(out.size());
    out += central;
    put32(out, kEndSignature);
    put16(out, 0);
    put16(out, 0);
    put16(out, std::uint16_t(entries.size()));
    put16(out, std::uint16_t(entries.size()));
    put32(out, std::uint32_t(central.size()));
    put32(out, centralOffset);
    put16(out, 0);
    return out;
}

Result<std::vector<ZipEntry>> readZip(std::string_view bytes)
{
    using R = Result<std::vector<ZipEntry>>;
    if (bytes.size() < kEndRecordSize)
        return R::failure("not a ZIP archive (too short)");
    // The end record is the last 22 bytes plus a comment of up to 65535 bytes.
    std::size_t end = std::string_view::npos;
    const std::size_t lowest = bytes.size() > kEndRecordSize + 0xffff ? bytes.size() - kEndRecordSize - 0xffff : 0;
    for (std::size_t at = bytes.size() - kEndRecordSize + 1; at-- > lowest;) {
        if (get32(bytes, at) == kEndSignature && at + kEndRecordSize + get16(bytes, at + 20) == bytes.size()) {
            end = at;
            break;
        }
    }
    if (end == std::string_view::npos)
        return R::failure("not a ZIP archive (no end of central directory)");
    if (get16(bytes, end + 4) != 0 || get16(bytes, end + 6) != 0)
        return R::failure("multi-volume ZIP archives are not supported");
    const std::uint16_t count = get16(bytes, end + 10);
    const std::uint32_t centralSize = get32(bytes, end + 12);
    const std::uint32_t centralOffset = get32(bytes, end + 16);
    if (count == 0xffffu || centralSize == 0xffffffffu || centralOffset == 0xffffffffu)
        return R::failure("ZIP64 archives are not supported");
    if (std::size_t(centralOffset) + centralSize > end)
        return R::failure("the ZIP central directory lies outside the archive");

    std::vector<ZipEntry> entries;
    std::set<std::string> names;
    std::size_t at = centralOffset;
    for (std::uint16_t i = 0; i < count; ++i) {
        if (at + kCentralHeaderSize > end || get32(bytes, at) != kCentralSignature)
            return R::failure("the ZIP central directory is damaged");
        const std::uint16_t flags = get16(bytes, at + 8);
        const std::uint16_t method = get16(bytes, at + 10);
        const std::uint32_t crc = get32(bytes, at + 16);
        const std::uint32_t compressed = get32(bytes, at + 20);
        const std::uint32_t size = get32(bytes, at + 24);
        const std::uint16_t nameLength = get16(bytes, at + 28);
        const std::uint16_t extraLength = get16(bytes, at + 30);
        const std::uint16_t commentLength = get16(bytes, at + 32);
        const std::uint32_t localOffset = get32(bytes, at + 42);
        if (at + kCentralHeaderSize + nameLength + extraLength + commentLength > end)
            return R::failure("the ZIP central directory is damaged");
        std::string name(bytes.substr(at + kCentralHeaderSize, nameLength));
        at += kCentralHeaderSize + nameLength + extraLength + commentLength;

        std::string why;
        if (!validEntryName(name, &why))
            return R::failure("ZIP entry '" + name + "': " + why);
        if (flags & 0x0001u)
            return R::failure("ZIP entry '" + name + "' is encrypted");
        if (method != 0)
            return R::failure("ZIP entry '" + name + "' is compressed (method " + std::to_string(method) +
                              "); only stored entries are read");
        if (compressed != size)
            return R::failure("ZIP entry '" + name + "' has inconsistent sizes");
        if (std::size_t(localOffset) + kLocalHeaderSize > centralOffset || get32(bytes, localOffset) != kLocalSignature)
            return R::failure("ZIP entry '" + name + "': its local header is missing");
        const std::size_t dataAt =
            std::size_t(localOffset) + kLocalHeaderSize + get16(bytes, localOffset + 26) + get16(bytes, localOffset + 28);
        if (dataAt + size > centralOffset)
            return R::failure("ZIP entry '" + name + "' extends beyond its data");
        std::string data(bytes.substr(dataAt, size));
        if (crc32(data) != crc)
            return R::failure("ZIP entry '" + name + "' fails its CRC-32 check");
        if (!names.insert(name).second)
            return R::failure("ZIP entry '" + name + "' appears twice");
        if (name.back() == '/')
            continue;  // a folder entry carries no data
        entries.push_back({std::move(name), std::move(data)});
    }
    return entries;
}

Status writeZipFile(const std::filesystem::path& path, const std::vector<ZipEntry>& entries, ZipTimestamp timestamp)
{
    auto bytes = writeZip(entries, timestamp);
    if (!bytes)
        return Status::failure(bytes.message());
    std::filesystem::path temporary = path;
    temporary += ".tmp-write";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out)
            return Status::failure("cannot write " + temporary.filename().string());
        out.write(bytes.value().data(), std::streamsize(bytes.value().size()));
        out.flush();
        if (!out) {
            out.close();
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            return Status::failure("cannot write " + temporary.filename().string());
        }
    }
    std::error_code error;
    std::filesystem::rename(temporary, path, error);
    if (error) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        return Status::failure("cannot replace " + path.filename().string() + ": " + error.message());
    }
    return Status::success();
}

Result<std::vector<ZipEntry>> readZipFile(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return Result<std::vector<ZipEntry>>::failure("cannot read " + path.filename().string());
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return readZip(buffer.str());
}

}  // namespace resonant::archive
