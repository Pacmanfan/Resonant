#include "fabrication/ReliefExport.h"

#include "archive/ZipArchive.h"
#include "fabrication/ReliefSolid.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>

namespace resonant::fabrication {

namespace {

using json = nlohmann::json;

void put32(std::string& out, std::uint32_t v)
{
    out.push_back(static_cast<char>((v >> 24) & 0xff));
    out.push_back(static_cast<char>((v >> 16) & 0xff));
    out.push_back(static_cast<char>((v >> 8) & 0xff));
    out.push_back(static_cast<char>(v & 0xff));
}

void chunk(std::string& png, const char* type, const std::string& data)
{
    put32(png, static_cast<std::uint32_t>(data.size()));
    std::string body(type, 4);
    body += data;
    png += body;
    put32(png, archive::crc32(body));
}

Status writeBytes(const std::filesystem::path& path, const std::string& bytes)
{
    std::error_code ec;
    if (!path.parent_path().empty())
        std::filesystem::create_directories(path.parent_path(), ec);
    const std::filesystem::path temporary = path.string() + ".tmp";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out)
            return Status::failure("cannot write " + path.filename().string());
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        if (!out)
            return Status::failure("cannot write " + path.filename().string());
    }
    std::filesystem::rename(temporary, path, ec);
    if (ec)
        return Status::failure("cannot write " + path.filename().string() + ": " + ec.message());
    return Status::success();
}

}  // namespace

std::string encodeGrayPng(std::size_t width, std::size_t height, int bitDepth, const std::vector<std::uint16_t>& samples)
{
    const std::size_t bytesPerSample = bitDepth == 16 ? 2 : 1;
    std::string raw;
    raw.reserve(height * (1 + width * bytesPerSample));
    for (std::size_t row = 0; row < height; ++row) {
        raw.push_back('\0');  // filter: none
        for (std::size_t col = 0; col < width; ++col) {
            const std::uint16_t v = samples[col + width * row];
            if (bytesPerSample == 2)
                raw.push_back(static_cast<char>(v >> 8));
            raw.push_back(static_cast<char>(v & 0xff));
        }
    }
    // zlib: stored (uncompressed) deflate blocks and the Adler-32 of the data.
    std::string z;
    z.push_back(static_cast<char>(0x78));
    z.push_back(static_cast<char>(0x01));
    std::size_t at = 0;
    do {
        const std::size_t n = std::min<std::size_t>(65535, raw.size() - at);
        const bool last = at + n == raw.size();
        z.push_back(static_cast<char>(last ? 1 : 0));
        z.push_back(static_cast<char>(n & 0xff));
        z.push_back(static_cast<char>((n >> 8) & 0xff));
        z.push_back(static_cast<char>(~n & 0xff));
        z.push_back(static_cast<char>((~n >> 8) & 0xff));
        z.append(raw, at, n);
        at += n;
    } while (at < raw.size());
    std::uint32_t a = 1, b = 0;
    for (unsigned char c : raw) {
        a = (a + c) % 65521u;
        b = (b + a) % 65521u;
    }
    put32(z, (b << 16) | a);

    std::string png("\x89PNG\r\n\x1a\n", 8);
    std::string ihdr;
    put32(ihdr, static_cast<std::uint32_t>(width));
    put32(ihdr, static_cast<std::uint32_t>(height));
    ihdr.push_back(static_cast<char>(bitDepth));
    ihdr.push_back('\0');  // greyscale
    ihdr.push_back('\0');  // deflate
    ihdr.push_back('\0');  // adaptive filtering
    ihdr.push_back('\0');  // no interlace
    chunk(png, "IHDR", ihdr);
    chunk(png, "IDAT", z);
    chunk(png, "IEND", std::string());
    return png;
}

Result<json> writeHeightMapPng(const MicroRelief& r, const std::filesystem::path& path)
{
    if (Status s = validateRelief(r); !s)
        return Result<json>::failure(s.message());
    const auto [lo, hi] = std::minmax_element(r.height.begin(), r.height.end());
    const double depth = *hi - *lo;
    const double step = depth > 0.0 ? depth / 65535.0 : 0.0;
    std::vector<std::uint16_t> samples(r.nx * r.ny);
    double worst = 0.0;
    for (std::size_t row = 0; row < r.ny; ++row) {
        const std::size_t j = r.ny - 1 - row;  // the image's top row is the highest y
        for (std::size_t i = 0; i < r.nx; ++i) {
            const double h = r.at(i, j) - *lo;
            const long q = step > 0.0 ? std::lround(h / step) : 0;
            samples[i + r.nx * row] = static_cast<std::uint16_t>(std::clamp(q, 0L, 65535L));
            worst = std::max(worst, std::abs(static_cast<double>(q) * step - h));
        }
    }
    if (Status s = writeBytes(path, encodeGrayPng(r.nx, r.ny, 16, samples)); !s)
        return Result<json>::failure(s.message());
    json sidecar = {{"format", "resonant-relief-height-map"},
                    {"version", 1},
                    {"image", path.filename().string()},
                    {"name", r.name},
                    {"width", r.nx},
                    {"height", r.ny},
                    {"pitchX", r.dx},
                    {"pitchY", r.dy},
                    {"units", "m"},
                    {"zeroHeight", *lo},
                    {"heightPerStep", step},
                    {"maximumHeight", *hi},
                    {"levels", r.levels},
                    {"largestQuantizationError", worst},
                    {"orientation", "image row 0 is the highest y; column 0 the lowest x; height = zeroHeight + value * heightPerStep"}};
    if (Status s = writeBytes(path.string() + ".json", sidecar.dump(1) + "\n"); !s)
        return Result<json>::failure(s.message());
    return sidecar;
}

Status writeHeightCsv(const MicroRelief& r, const std::filesystem::path& path)
{
    if (Status s = validateRelief(r); !s)
        return s;
    std::string out;
    char b[160];
    std::snprintf(b, sizeof b, "# %s: heights in metres; %zu columns x %zu rows; pitch %.9g m x %.9g m; first row is the highest y\n",
                  r.name.c_str(), r.nx, r.ny, r.dx, r.dy);
    out += b;
    for (std::size_t row = 0; row < r.ny; ++row) {
        const std::size_t j = r.ny - 1 - row;
        for (std::size_t i = 0; i < r.nx; ++i) {
            std::snprintf(b, sizeof b, i + 1 < r.nx ? "%.9g," : "%.9g\n", r.at(i, j));
            out += b;
        }
    }
    return writeBytes(path, out);
}

Result<std::vector<std::filesystem::path>> writeLevelMasks(const MicroRelief& r, const std::filesystem::path& directory,
                                                           const std::string& stem)
{
    using R = Result<std::vector<std::filesystem::path>>;
    if (Status s = validateRelief(r); !s)
        return R::failure(s.message());
    if (r.levels.size() < 2)
        return R::failure("a continuous relief has no levels: snap it to levels first");
    std::vector<std::filesystem::path> written;
    for (std::size_t k = 1; k < r.levels.size(); ++k) {
        const double threshold = 0.5 * (r.levels[k - 1] + r.levels[k]);
        std::vector<std::uint16_t> mask(r.nx * r.ny);
        for (std::size_t row = 0; row < r.ny; ++row)
            for (std::size_t i = 0; i < r.nx; ++i)
                mask[i + r.nx * row] = r.at(i, r.ny - 1 - row) > threshold ? 255 : 0;
        const std::filesystem::path p = directory / (stem + "-level-" + std::to_string(k) + ".png");
        if (Status s = writeBytes(p, encodeGrayPng(r.nx, r.ny, 8, mask)); !s)
            return R::failure(s.message());
        written.push_back(p);
    }
    return written;
}

Result<geometry::NamedSolid> reliefSolid(const MicroRelief& r, double baseThickness)
{
    using R = Result<geometry::NamedSolid>;
    if (Status s = validateRelief(r); !s)
        return R::failure(s.message());
    if (r.nx > 1024 || r.ny > 1024)
        return R::failure("a relief mesh is limited to 1024 × 1024 samples (the height map carries larger ones)");
    if (!(baseThickness > 0.0))
        return R::failure("the base must have a thickness");
    const double lowest = *std::min_element(r.height.begin(), r.height.end());
    ReliefGrid grid;
    for (std::size_t i = 0; i < r.nx; ++i)
        grid.xs.push_back(r.x(i));
    for (std::size_t j = 0; j < r.ny; ++j)
        grid.ys.push_back(r.y(j));
    grid.base = lowest - baseThickness;
    grid.fill(ReliefGrid::Cell::Surface);
    const double x0 = r.x(0), y0 = r.y(0);
    grid.surface = [&r, x0, y0](double x, double y) {
        // Bilinear between the samples: exact at every sample.
        const double fi = std::clamp((x - x0) / r.dx, 0.0, static_cast<double>(r.nx - 1));
        const double fj = std::clamp((y - y0) / r.dy, 0.0, static_cast<double>(r.ny - 1));
        const std::size_t i = std::min(static_cast<std::size_t>(fi), r.nx - 2);
        const std::size_t j = std::min(static_cast<std::size_t>(fj), r.ny - 2);
        const double a = fi - static_cast<double>(i), b = fj - static_cast<double>(j);
        return (1 - a) * (1 - b) * r.at(i, j) + a * (1 - b) * r.at(i + 1, j) + (1 - a) * b * r.at(i, j + 1) + a * b * r.at(i + 1, j + 1);
    };
    return buildRelief(grid, r.name,
                       "relief through every sample's height, linear between samples (steps become ramps one pitch wide)");
}

}  // namespace resonant::fabrication
