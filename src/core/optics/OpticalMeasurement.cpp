// Optical measurements and their analysis (REQ-CHAT-20261206-028, RES-OFAB-010). See the header.
#include "optics/OpticalMeasurement.h"

#include "dsp/FourierTransform.h"
#include "laboratory/Sha256.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <sstream>

// The implementation is compiled once, in optics/ImageFile.cpp; this unit uses its 16-bit reader.
#define STBI_FAILURE_USERMSG
#include <stb_image.h>

namespace resonant::optics {

using nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string trim(std::string s)
{
    const auto b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos)
        return {};
    const auto e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

std::string extensionOf(const std::string& name)
{
    const auto dot = name.find_last_of('.');
    return dot == std::string::npos ? std::string() : lower(name.substr(dot + 1));
}

double percentileOf(std::vector<double> v, double p)
{
    if (v.empty())
        return 0.0;
    std::sort(v.begin(), v.end());
    const double pos = std::clamp(p, 0.0, 100.0) / 100.0 * static_cast<double>(v.size() - 1);
    const std::size_t i = static_cast<std::size_t>(std::floor(pos));
    const double f = pos - static_cast<double>(i);
    return i + 1 < v.size() ? v[i] * (1.0 - f) + v[i + 1] * f : v[i];
}

double medianOf(std::vector<double> v)
{
    return percentileOf(std::move(v), 50.0);
}

bool finiteRaster(const Raster& r)
{
    return r.nx > 0 && r.ny > 0 && r.v.size() == std::size_t(r.nx) * std::size_t(r.ny) &&
           std::all_of(r.v.begin(), r.v.end(), [](double x) { return std::isfinite(x); });
}

// A length with its unit ("5.5 um", "5.5e-6 m", "0.0055 mm") in metres; 0 when unreadable.
double lengthValue(const std::string& text)
{
    std::istringstream in(text);
    double v = 0.0;
    if (!(in >> v))
        return 0.0;
    std::string unit;
    in >> unit;
    unit = lower(unit);
    if (unit.empty() || unit == "m")
        return v;
    if (unit == "mm")
        return v * 1e-3;
    if (unit == "um" || unit == "µm" || unit == "micron" || unit == "microns")
        return v * 1e-6;
    if (unit == "nm")
        return v * 1e-9;
    return 0.0;
}

std::vector<std::string> splitFields(const std::string& line, char separator)
{
    std::vector<std::string> out;
    std::string field;
    std::istringstream in(line);
    while (std::getline(in, field, separator))
        out.push_back(trim(field));
    if (!line.empty() && line.back() == separator)
        out.emplace_back();
    return out;
}

bool parseNumber(const std::string& s, double& v)
{
    if (s.empty())
        return false;
    char* end = nullptr;
    v = std::strtod(s.c_str(), &end);
    return end && *end == '\0' && std::isfinite(v);
}

Result<MeasuredImage> importGrid(std::string_view bytes, char separator)
{
    using R = Result<MeasuredImage>;
    MeasuredImage m;
    m.format = separator == '\t' ? "tsv" : "csv";
    m.channel = "value";
    m.unit = "value";
    std::vector<std::vector<double>> rows;
    std::istringstream in{std::string(bytes)};
    std::string line;
    long number = 0;
    bool header = false;
    while (std::getline(in, line)) {
        ++number;
        const std::string t = trim(line);
        if (t.empty())
            continue;
        if (t[0] == '#') {
            const auto colon = t.find(':');
            if (colon != std::string::npos) {
                const std::string key = lower(trim(t.substr(1, colon - 1))), value = trim(t.substr(colon + 1));
                m.metadata[key] = value;
            }
            continue;
        }
        std::vector<std::string> fields = splitFields(t, separator == ',' && t.find(',') == std::string::npos && t.find(';') != std::string::npos
                                                             ? ';'
                                                             : separator);
        std::vector<double> row;
        row.reserve(fields.size());
        bool labels = false;
        for (const std::string& f : fields) {
            double v = 0.0;
            if (!parseNumber(f, v)) {
                if (rows.empty() && row.empty() && !header) {  // one header line of labels
                    labels = true;
                    break;
                }
                return R::failure("line " + std::to_string(number) + " has a value that is not a finite number: '" + f + "'");
            }
            row.push_back(v);
        }
        if (labels) {
            header = true;
            continue;
        }
        if (!rows.empty() && row.size() != rows.front().size())
            return R::failure("line " + std::to_string(number) + " has " + std::to_string(row.size()) + " values, the first row " +
                              std::to_string(rows.front().size()));
        rows.push_back(std::move(row));
    }
    if (rows.empty() || rows.front().empty())
        return R::failure("the grid has no values");
    if (rows.size() > 8192 || rows.front().size() > 8192)
        return R::failure("the grid is larger than 8192 x 8192");
    m.values = Raster(int(rows.front().size()), int(rows.size()));
    for (std::size_t r = 0; r < rows.size(); ++r)  // the first row is the top
        for (std::size_t i = 0; i < rows[r].size(); ++i)
            m.values.at(int(i), int(rows.size() - 1 - r)) = rows[r][i];
    if (m.metadata.contains("pitch"))
        m.pixelPitch = lengthValue(m.metadata["pitch"].get<std::string>());
    if (m.metadata.contains("unit"))
        m.unit = m.metadata["unit"].get<std::string>();
    if (m.metadata.contains("provenance"))
        m.provenance = lower(m.metadata["provenance"].get<std::string>());
    return m;
}

Result<MeasuredImage> importImage(std::string_view bytes, const MeasurementImportOptions& options)
{
    using R = Result<MeasuredImage>;
    if (bytes.size() > (std::size_t(1) << 30))
        return R::failure("the picture is larger than 1 GB");
    const auto* data = reinterpret_cast<const stbi_uc*>(bytes.data());
    const int len = int(bytes.size());
    int w = 0, h = 0, n = 0;
    MeasuredImage m;
    m.format = "image";
    const std::string channel = options.channel.empty() ? "luminance" : lower(options.channel);
    int c = -1;
    if (channel == "red")
        c = 0;
    else if (channel == "green")
        c = 1;
    else if (channel == "blue")
        c = 2;
    else if (channel != "luminance")
        return R::failure("the channel is luminance, red, green or blue, not '" + options.channel + "'");
    m.channel = channel;
    auto srgb = [](double v) { return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
    auto store = [&](auto* pixels, double top, int components, bool decode) {
        m.values = Raster(w, h);
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i) {
                const auto* p = pixels + (std::size_t(h - 1 - j) * w + i) * components;
                double rgb[3];
                bool saturated = false;
                for (int k = 0; k < 3; ++k) {
                    const double raw = double(p[components >= 3 ? k : 0]);
                    saturated = saturated || (top > 0.0 && raw >= top);
                    const double v = top > 0.0 ? raw / top : raw;
                    rgb[k] = decode ? srgb(v) : v;
                }
                if (saturated)
                    ++m.saturated;
                m.values.at(i, j) = c >= 0 ? rgb[c] : 0.2126 * rgb[0] + 0.7152 * rgb[1] + 0.0722 * rgb[2];
            }
    };
    if (stbi_is_hdr_from_memory(data, len)) {
        float* f = stbi_loadf_from_memory(data, len, &w, &h, &n, 3);
        if (!f)
            return R::failure(std::string("cannot decode the picture: ") + stbi_failure_reason());
        store(f, 0.0, 3, false);
        stbi_image_free(f);
        m.bitDepth = 0;
        m.unit = "relative radiance";
        m.notes.push_back("a high-dynamic-range picture: its values are taken as linear radiance");
    } else if (stbi_is_16_bit_from_memory(data, len)) {
        stbi_us* s = stbi_load_16_from_memory(data, len, &w, &h, &n, 3);
        if (!s)
            return R::failure(std::string("cannot decode the picture: ") + stbi_failure_reason());
        store(s, 65535.0, 3, options.decodeSrgb);
        stbi_image_free(s);
        m.bitDepth = 16;
    } else {
        stbi_uc* s = stbi_load_from_memory(data, len, &w, &h, &n, 3);
        if (!s)
            return R::failure(std::string("cannot decode the picture: ") + stbi_failure_reason());
        store(s, 255.0, 3, options.decodeSrgb);
        stbi_image_free(s);
        m.bitDepth = 8;
    }
    if (std::size_t(w) * std::size_t(h) > (std::size_t(64) << 20))
        return R::failure("the picture has more than 64 megapixels");
    if (m.bitDepth > 0)
        m.notes.push_back(options.decodeSrgb ? "the stored values were decoded from sRGB to linear light"
                                             : "the stored values are taken as they are (a camera's linear counts as a fraction of its "
                                               "full scale); a picture saved with a gamma curve needs decodeSrgb");
    if (n == 1 || n == 2)
        m.notes.push_back("a grey picture");
    if (m.saturated > 0)
        m.notes.push_back(std::to_string(m.saturated) + " pixels are saturated (at the top code): their light is under-counted");
    return m;
}

// A Tukey window: flat over the middle, a cosine taper over `taper` of each end (1: Hann).
double tukey(int i, int n, double taper)
{
    if (n <= 1)
        return 1.0;
    const double x = double(i) / double(n - 1);
    const double half = 0.5 * taper;
    if (half <= 0.0)
        return 1.0;
    if (x < half)
        return 0.5 - 0.5 * std::cos(kPi * x / half);
    if (x > 1.0 - half)
        return 0.5 - 0.5 * std::cos(kPi * (1.0 - x) / half);
    return 1.0;
}

// The image less its level (the mean; the median for registration, so that a dark background
// does not leave a window-shaped pedestal common to both images), windowed when asked: Hann for
// the spectrum, a Tukey window with a quarter tapered for registration (flat in the middle, so
// that it does not pull shifted content towards no shift).
void fillFft(const Raster& image, std::vector<dsp::Complex>& out, bool window, bool median = false)
{
    const int nx = image.nx, ny = image.ny;
    double mean = 0.0;
    if (median) {
        mean = medianOf(image.v);
    } else {
        for (double v : image.v)
            mean += v;
        mean /= double(image.v.size());
    }
    out.assign(image.v.size(), {0.0, 0.0});
    const double taper = median ? 0.25 : 1.0;
    for (int j = 0; j < ny; ++j) {
        const double wy = window ? tukey(j, ny, taper) : 1.0;
        for (int i = 0; i < nx; ++i) {
            const double wx = window ? tukey(i, nx, taper) : 1.0;
            out[std::size_t(j) * nx + i] = (image.at(i, j) - mean) * wx * wy;
        }
    }
}

// Parabolic sub-sample offset of a peak from three samples (-0.5..0.5).
double parabolic(double left, double centre, double right)
{
    const double d = left - 2.0 * centre + right;
    if (std::abs(d) < 1e-300)
        return 0.0;
    return std::clamp(0.5 * (left - right) / d, -0.5, 0.5);
}

struct Moments {
    double total = 0.0, cx = 0.0, cy = 0.0, sxx = 0.0, syy = 0.0, sxy = 0.0, peak = 0.0;
};

Moments momentsIn(const Raster& r, int i0, int i1, int j0, int j1)
{
    Moments m;
    for (int j = j0; j <= j1; ++j)
        for (int i = i0; i <= i1; ++i) {
            const double v = std::max(0.0, r.at(i, j));
            m.total += v;
            m.cx += v * (i + 0.5);
            m.cy += v * (j + 0.5);
            m.peak = std::max(m.peak, v);
        }
    if (m.total <= 0.0)
        return m;
    m.cx /= m.total;
    m.cy /= m.total;
    for (int j = j0; j <= j1; ++j)
        for (int i = i0; i <= i1; ++i) {
            const double v = std::max(0.0, r.at(i, j));
            const double x = i + 0.5 - m.cx, y = j + 0.5 - m.cy;
            m.sxx += v * x * x;
            m.syy += v * y * y;
            m.sxy += v * x * y;
        }
    m.sxx /= m.total;
    m.syy /= m.total;
    m.sxy /= m.total;
    return m;
}

}  // namespace

// ---------------------------------------------------------------- import

json MeasuredImage::toJson(bool withValues) const
{
    json j = {{"width", values.nx}, {"height", values.ny}, {"unit", unit}, {"pixelPitch", pixelPitch}, {"bitDepth", bitDepth},
              {"channel", channel}, {"format", format}, {"fileName", fileName}, {"sha256", sha256}, {"provenance", provenance},
              {"saturated", saturated}, {"metadata", metadata}, {"notes", notes}};
    if (withValues)
        j["values"] = rasterJson(values);
    return j;
}

Result<MeasuredImage> importMeasurement(std::string_view bytes, const MeasurementImportOptions& options)
{
    using R = Result<MeasuredImage>;
    if (bytes.empty())
        return R::failure("the measurement file is empty");
    std::string format = lower(options.format);
    if (format.empty()) {
        const std::string ext = extensionOf(options.fileName);
        if (ext == "csv" || ext == "txt")
            format = "csv";
        else if (ext == "tsv")
            format = "tsv";
        else
            format = "image";
    }
    Result<MeasuredImage> r = format == "csv"   ? importGrid(bytes, ',')
                              : format == "tsv" ? importGrid(bytes, '\t')
                              : format == "image"
                                  ? importImage(bytes, options)
                                  : R::failure("the measurement format is image, csv or tsv, not '" + options.format + "'");
    if (!r)
        return r;
    MeasuredImage m = r.take();
    m.fileName = options.fileName;
    m.sha256 = laboratory::sha256Hex(bytes);
    if (options.pixelPitch > 0.0)
        m.pixelPitch = options.pixelPitch;
    if (!options.provenance.empty())
        m.provenance = lower(options.provenance);
    if (!m.provenance.empty() && m.provenance != "measured" && m.provenance != "synthetic")
        return R::failure("the provenance is measured or synthetic, not '" + m.provenance + "'");
    if (m.provenance.empty())
        m.notes.push_back("its provenance (measured or synthetic) is not stated");
    if (m.pixelPitch <= 0.0)
        m.notes.push_back("its pixel pitch in the measured plane is not stated: positions and widths are in pixels");
    if (!finiteRaster(m.values))
        return R::failure("the measurement has values that are not finite numbers");
    return m;
}

std::string measurementGridCsv(const Raster& values, const json& metadata)
{
    std::ostringstream out;
    out.precision(10);
    if (metadata.is_object())
        for (const auto& [k, v] : metadata.items())
            out << "# " << k << ": " << (v.is_string() ? v.get<std::string>() : v.dump()) << "\n";
    for (int j = values.ny - 1; j >= 0; --j) {
        for (int i = 0; i < values.nx; ++i)
            out << (i ? "," : "") << values.at(i, j);
        out << "\n";
    }
    return out.str();
}

json MeasuredSpectrum::toJson(bool withValues) const
{
    json j = {{"points", wavelength.size()}, {"unit", unit}, {"fileName", fileName}, {"sha256", sha256}, {"provenance", provenance},
              {"notes", notes}};
    if (!wavelength.empty()) {
        j["from"] = wavelength.front();
        j["to"] = wavelength.back();
    }
    if (withValues) {
        j["wavelength"] = wavelength;
        j["value"] = value;
    }
    return j;
}

Result<MeasuredSpectrum> importSpectrum(std::string_view csv, const std::string& fileName, const std::string& provenance)
{
    using R = Result<MeasuredSpectrum>;
    MeasuredSpectrum s;
    s.fileName = fileName;
    s.sha256 = laboratory::sha256Hex(csv);
    s.provenance = lower(provenance);
    double scale = 1e-9;
    std::istringstream in{std::string(csv)};
    std::string line;
    long number = 0;
    std::vector<std::pair<double, double>> points;
    bool header = false;
    while (std::getline(in, line)) {
        ++number;
        const std::string t = trim(line);
        if (t.empty())
            continue;
        if (t[0] == '#') {
            const auto colon = t.find(':');
            if (colon != std::string::npos) {
                const std::string key = lower(trim(t.substr(1, colon - 1))), value = trim(t.substr(colon + 1));
                if (key == "provenance" && s.provenance.empty())
                    s.provenance = lower(value);
                if (key == "unit")
                    s.unit = value;
            }
            continue;
        }
        const char sep = t.find(',') != std::string::npos ? ',' : t.find('\t') != std::string::npos ? '\t' : t.find(';') != std::string::npos ? ';' : ' ';
        std::vector<std::string> f = splitFields(t, sep);
        f.erase(std::remove(f.begin(), f.end(), std::string()), f.end());
        double a = 0.0, b = 0.0;
        if (f.size() < 2 || !parseNumber(f[0], a) || !parseNumber(f[1], b)) {
            if (points.empty() && !header) {
                header = true;
                const std::string h = lower(t);
                if (h.find("[um]") != std::string::npos || h.find("[µm]") != std::string::npos || h.find("(um)") != std::string::npos)
                    scale = 1e-6;
                else if (h.find("[m]") != std::string::npos)
                    scale = 1.0;
                if (f.size() >= 2) {
                    const auto open = f[1].find('['), close = f[1].find(']');
                    if (open != std::string::npos && close != std::string::npos && close > open && s.unit.empty())
                        s.unit = f[1].substr(open + 1, close - open - 1);
                }
                continue;
            }
            return R::failure("line " + std::to_string(number) + " is not a wavelength and a value");
        }
        points.push_back({a * scale, b});
    }
    if (points.size() < 3)
        return R::failure("a spectrum needs at least three points");
    std::sort(points.begin(), points.end());
    for (std::size_t k = 1; k < points.size(); ++k)
        if (points[k].first == points[k - 1].first)
            return R::failure("the spectrum has two values at one wavelength");
    for (const auto& [w, v] : points) {
        if (w <= 0.0)
            return R::failure("a wavelength is not positive");
        s.wavelength.push_back(w);
        s.value.push_back(v);
    }
    if (s.provenance.empty())
        s.notes.push_back("its provenance (measured or synthetic) is not stated");
    else if (s.provenance != "measured" && s.provenance != "synthetic")
        return R::failure("the provenance is measured or synthetic, not '" + s.provenance + "'");
    s.notes.push_back(scale == 1e-9 ? "wavelengths read in nm" : scale == 1e-6 ? "wavelengths read in µm" : "wavelengths read in m");
    return s;
}

json SpectrumSummary::toJson() const
{
    return {{"peakWavelength", peakWavelength}, {"centroid", centroid}, {"fwhm", fwhm}, {"peak", peak}};
}

Result<SpectrumSummary> summarizeSpectrum(const MeasuredSpectrum& s)
{
    if (s.wavelength.size() < 3 || s.wavelength.size() != s.value.size())
        return Result<SpectrumSummary>::failure("a spectrum needs at least three points");
    SpectrumSummary out;
    const auto top = std::max_element(s.value.begin(), s.value.end());
    const std::size_t k = std::size_t(top - s.value.begin());
    out.peak = *top;
    out.peakWavelength = s.wavelength[k];
    double sum = 0.0, weighted = 0.0;
    for (std::size_t i = 0; i < s.value.size(); ++i) {
        const double v = std::max(0.0, s.value[i]);
        sum += v;
        weighted += v * s.wavelength[i];
    }
    out.centroid = sum > 0.0 ? weighted / sum : out.peakWavelength;
    const double half = 0.5 * out.peak;
    double left = s.wavelength.front(), right = s.wavelength.back();
    bool hasLeft = false, hasRight = false;
    for (std::size_t i = k; i > 0; --i)
        if (s.value[i - 1] < half) {
            const double f = (half - s.value[i - 1]) / (s.value[i] - s.value[i - 1]);
            left = s.wavelength[i - 1] + f * (s.wavelength[i] - s.wavelength[i - 1]);
            hasLeft = true;
            break;
        }
    for (std::size_t i = k; i + 1 < s.value.size(); ++i)
        if (s.value[i + 1] < half) {
            const double f = (s.value[i] - half) / (s.value[i] - s.value[i + 1]);
            right = s.wavelength[i] + f * (s.wavelength[i + 1] - s.wavelength[i]);
            hasRight = true;
            break;
        }
    out.fwhm = hasLeft && hasRight ? right - left : 0.0;
    return out;
}

json SpectrumComparison::toJson() const
{
    return {{"points", points}, {"correlation", correlation}, {"rmse", rmse}, {"peakShift", peakShift}, {"overlapFrom", overlapFrom},
            {"overlapTo", overlapTo}};
}

Result<SpectrumComparison> compareSpectra(const MeasuredSpectrum& measured, const MeasuredSpectrum& predicted)
{
    using R = Result<SpectrumComparison>;
    if (measured.wavelength.size() < 3 || predicted.wavelength.size() < 3)
        return R::failure("both spectra need at least three points");
    SpectrumComparison c;
    c.overlapFrom = std::max(measured.wavelength.front(), predicted.wavelength.front());
    c.overlapTo = std::min(measured.wavelength.back(), predicted.wavelength.back());
    std::vector<double> m, p, w;
    for (std::size_t i = 0; i < measured.wavelength.size(); ++i) {
        const double x = measured.wavelength[i];
        if (x < c.overlapFrom || x > c.overlapTo)
            continue;
        const auto it = std::lower_bound(predicted.wavelength.begin(), predicted.wavelength.end(), x);
        std::size_t k = std::size_t(it - predicted.wavelength.begin());
        double v = 0.0;
        if (k == 0)
            v = predicted.value.front();
        else if (k >= predicted.wavelength.size())
            v = predicted.value.back();
        else {
            const double f = (x - predicted.wavelength[k - 1]) / (predicted.wavelength[k] - predicted.wavelength[k - 1]);
            v = predicted.value[k - 1] * (1.0 - f) + predicted.value[k] * f;
        }
        m.push_back(measured.value[i]);
        p.push_back(v);
        w.push_back(x);
    }
    if (m.size() < 3)
        return R::failure("the spectra overlap at fewer than three measured wavelengths");
    c.points = m.size();
    const double sm = std::accumulate(m.begin(), m.end(), 0.0), sp = std::accumulate(p.begin(), p.end(), 0.0);
    const double scale = std::abs(sp) > 0.0 ? sm / sp : 1.0;
    double mm = sm / double(m.size()), pm = scale * sp / double(p.size());
    double cov = 0.0, vm = 0.0, vp = 0.0, err = 0.0, peakM = 0.0;
    std::size_t km = 0, kp = 0;
    for (std::size_t i = 0; i < m.size(); ++i) {
        const double ps = scale * p[i];
        cov += (m[i] - mm) * (ps - pm);
        vm += (m[i] - mm) * (m[i] - mm);
        vp += (ps - pm) * (ps - pm);
        err += (m[i] - ps) * (m[i] - ps);
        peakM = std::max(peakM, std::abs(m[i]));
        if (m[i] > m[km])
            km = i;
        if (p[i] > p[kp])
            kp = i;
    }
    c.correlation = vm > 0.0 && vp > 0.0 ? cov / std::sqrt(vm * vp) : 0.0;
    c.rmse = peakM > 0.0 ? std::sqrt(err / double(m.size())) / peakM : 0.0;
    c.peakShift = w[km] - w[kp];
    return c;
}

// ---------------------------------------------------------------- corrections

json BackgroundCorrection::toJson() const
{
    return {{"method", method}, {"level", level}, {"slopeX", slopeX}, {"slopeY", slopeY}, {"noise", noise}, {"samples", samples}};
}

Result<Raster> correctBackground(const Raster& image, const BackgroundOptions& options, BackgroundCorrection* applied)
{
    using R = Result<Raster>;
    if (!finiteRaster(image))
        return R::failure("the image is empty or has values that are not finite");
    BackgroundCorrection b;
    b.method = options.method;
    Raster out = image;
    const int nx = image.nx, ny = image.ny;
    const int band = options.band > 0 ? options.band : std::max(2, int(std::lround(0.05 * std::min(nx, ny))));
    auto borderSamples = [&](std::vector<double>& v, std::vector<std::array<double, 2>>* at) {
        for (int j = 0; j < ny; ++j)
            for (int i = 0; i < nx; ++i)
                if (i < band || j < band || i >= nx - band || j >= ny - band) {
                    v.push_back(image.at(i, j));
                    if (at)
                        at->push_back({i + 0.5 - 0.5 * nx, j + 0.5 - 0.5 * ny});
                }
    };
    auto stddev = [](const std::vector<double>& v, double centre) {
        double s = 0.0;
        for (double x : v)
            s += (x - centre) * (x - centre);
        return v.size() > 1 ? std::sqrt(s / double(v.size() - 1)) : 0.0;
    };
    if (options.method == "none") {
    } else if (options.method == "border") {
        if (2 * band >= std::min(nx, ny))
            return R::failure("the border band is wider than half the image");
        std::vector<double> v;
        borderSamples(v, nullptr);
        b.level = medianOf(v);
        b.samples = v.size();
        b.noise = stddev(v, b.level);
        for (double& x : out.v)
            x -= b.level;
    } else if (options.method == "plane") {
        if (2 * band >= std::min(nx, ny))
            return R::failure("the border band is wider than half the image");
        std::vector<double> v;
        std::vector<std::array<double, 2>> at;
        borderSamples(v, &at);
        // Least squares for a + bx + cy (centred coordinates).
        double s[3][4] = {};
        for (std::size_t k = 0; k < v.size(); ++k) {
            const double f[3] = {1.0, at[k][0], at[k][1]};
            for (int r = 0; r < 3; ++r) {
                for (int c = 0; c < 3; ++c)
                    s[r][c] += f[r] * f[c];
                s[r][3] += f[r] * v[k];
            }
        }
        for (int c = 0; c < 3; ++c) {
            int p = c;
            for (int r = c + 1; r < 3; ++r)
                if (std::abs(s[r][c]) > std::abs(s[p][c]))
                    p = r;
            std::swap(s[c], s[p]);
            if (std::abs(s[c][c]) < 1e-300)
                return R::failure("the border band does not determine a plane");
            for (int r = 0; r < 3; ++r)
                if (r != c) {
                    const double f = s[r][c] / s[c][c];
                    for (int k = c; k < 4; ++k)
                        s[r][k] -= f * s[c][k];
                }
        }
        b.level = s[0][3] / s[0][0];
        b.slopeX = s[1][3] / s[1][1];
        b.slopeY = s[2][3] / s[2][2];
        b.samples = v.size();
        double res = 0.0;
        for (std::size_t k = 0; k < v.size(); ++k) {
            const double d = v[k] - (b.level + b.slopeX * at[k][0] + b.slopeY * at[k][1]);
            res += d * d;
        }
        b.noise = v.size() > 3 ? std::sqrt(res / double(v.size() - 3)) : 0.0;
        for (int j = 0; j < ny; ++j)
            for (int i = 0; i < nx; ++i)
                out.at(i, j) -= b.level + b.slopeX * (i + 0.5 - 0.5 * nx) + b.slopeY * (j + 0.5 - 0.5 * ny);
    } else if (options.method == "dark") {
        if (!options.dark || options.dark->nx != nx || options.dark->ny != ny)
            return R::failure("the dark frame is missing or of another size");
        for (std::size_t k = 0; k < out.v.size(); ++k)
            out.v[k] -= options.dark->v[k];
        b.level = std::accumulate(options.dark->v.begin(), options.dark->v.end(), 0.0) / double(options.dark->v.size());
        b.samples = options.dark->v.size();
        b.noise = stddev(options.dark->v, b.level);
    } else if (options.method == "percentile") {
        b.level = percentileOf(image.v, options.percentile);
        b.samples = image.v.size();
        for (double& x : out.v)
            x -= b.level;
    } else {
        return R::failure("the background method is border, plane, dark, percentile or none, not '" + options.method + "'");
    }
    if (options.clampNegative)
        for (double& x : out.v)
            x = std::max(0.0, x);
    if (applied)
        *applied = b;
    return out;
}

Result<Raster> normalizedImage(const Raster& image, const std::string& method, double* factor)
{
    using R = Result<Raster>;
    if (!finiteRaster(image))
        return R::failure("the image is empty or has values that are not finite");
    Raster out = image;
    const auto [lo, hi] = std::minmax_element(image.v.begin(), image.v.end());
    double f = 1.0, offset = 0.0;
    if (method == "peak")
        f = *hi;
    else if (method == "total")
        f = std::accumulate(image.v.begin(), image.v.end(), 0.0);
    else if (method == "mean")
        f = std::accumulate(image.v.begin(), image.v.end(), 0.0) / double(image.v.size());
    else if (method == "range") {
        f = *hi - *lo;
        offset = *lo;
    } else
        return R::failure("the normalization is peak, total, range or mean, not '" + method + "'");
    if (!(std::abs(f) > 0.0))
        return R::failure("the image is uniform or dark: it cannot be normalized by its " + method);
    for (double& x : out.v)
        x = (x - offset) / f;
    if (factor)
        *factor = f;
    return out;
}

json ContrastStatistics::toJson() const
{
    return {{"minimum", minimum}, {"maximum", maximum}, {"mean", mean}, {"standardDeviation", standardDeviation}, {"low", low},
            {"high", high}, {"michelson", michelson}, {"rms", rms}, {"dynamicRange", dynamicRange}};
}

ContrastStatistics contrastStatistics(const Raster& image)
{
    ContrastStatistics c;
    if (image.v.empty())
        return c;
    const auto [lo, hi] = std::minmax_element(image.v.begin(), image.v.end());
    c.minimum = *lo;
    c.maximum = *hi;
    c.mean = std::accumulate(image.v.begin(), image.v.end(), 0.0) / double(image.v.size());
    double s = 0.0;
    for (double x : image.v)
        s += (x - c.mean) * (x - c.mean);
    c.standardDeviation = image.v.size() > 1 ? std::sqrt(s / double(image.v.size() - 1)) : 0.0;
    c.low = percentileOf(image.v, 1.0);
    c.high = percentileOf(image.v, 99.0);
    c.michelson = c.high + c.low > 0.0 ? (c.high - c.low) / (c.high + c.low) : 0.0;
    c.rms = std::abs(c.mean) > 0.0 ? c.standardDeviation / std::abs(c.mean) : 0.0;
    c.dynamicRange = c.low > 0.0 ? c.high / c.low : 0.0;
    return c;
}

// ---------------------------------------------------------------- registration and frequencies

json Registration::toJson() const
{
    return {{"dx", dx}, {"dy", dy}, {"peak", peak}};
}

Result<Registration> registerImages(const Raster& reference, const Raster& moving)
{
    using R = Result<Registration>;
    if (!finiteRaster(reference) || !finiteRaster(moving))
        return R::failure("an image is empty or has values that are not finite");
    if (reference.nx != moving.nx || reference.ny != moving.ny)
        return R::failure("the images to register have different sizes");
    if (reference.nx < 4 || reference.ny < 4)
        return R::failure("the images are too small to register (at least 4 x 4)");
    const std::size_t nx = std::size_t(reference.nx), ny = std::size_t(reference.ny);
    dsp::FftPlan2D plan(nx, ny);
    std::vector<dsp::Complex> a, b;
    fillFft(reference, a, true, true);
    fillFft(moving, b, true, true);
    plan.forward(a);
    plan.forward(b);
    // The moving image's content at +d gives F_m = F_r e^{-2πi k d / n}: F_m conj(F_r) peaks at +d.
    // Each frequency is normalized to unit magnitude, regularized by 10⁻³ of the strongest so that
    // frequencies holding only rounding noise do not take part with full weight.
    double strongest = 0.0;
    for (std::size_t k = 0; k < a.size(); ++k) {
        b[k] *= std::conj(a[k]);
        strongest = std::max(strongest, std::abs(b[k]));
    }
    const double epsilon = 1e-3 * strongest;
    double weight = 0.0;
    for (std::size_t k = 0; k < a.size(); ++k) {
        const double m = std::abs(b[k]);
        a[k] = m + epsilon > 1e-300 ? b[k] / (m + epsilon) : dsp::Complex(0.0, 0.0);
        weight += m + epsilon > 1e-300 ? m / (m + epsilon) : 0.0;
    }
    weight /= double(a.size());
    plan.inverse(a);
    std::size_t best = 0;
    for (std::size_t k = 1; k < a.size(); ++k)
        if (a[k].real() > a[best].real())
            best = k;
    const std::size_t bi = best % nx, bj = best / nx;
    auto at = [&](long i, long j) {
        i = ((i % long(nx)) + long(nx)) % long(nx);
        j = ((j % long(ny)) + long(ny)) % long(ny);
        return a[std::size_t(j) * nx + std::size_t(i)].real();
    };
    Registration r;
    // The peak relative to its value for a pure translation (the mean weight).
    r.peak = weight > 0.0 ? std::min(1.0, a[best].real() / weight) : 0.0;
    const double centre = a[best].real();
    // Sub-cell: a Gaussian (a parabola through the logarithms) where the neighbours are positive,
    // else a parabola.
    auto refine = [&](double l, double c, double rr) {
        if (l > 0.0 && c > 0.0 && rr > 0.0)
            return parabolic(std::log(l), std::log(c), std::log(rr));
        return parabolic(l, c, rr);
    };
    const double ox = refine(at(long(bi) - 1, long(bj)), centre, at(long(bi) + 1, long(bj)));
    const double oy = refine(at(long(bi), long(bj) - 1), centre, at(long(bi), long(bj) + 1));
    r.dx = double(dsp::frequencyIndex(bi, nx)) + ox;
    r.dy = double(dsp::frequencyIndex(bj, ny)) + oy;
    return r;
}

Raster translated(const Raster& image, double dx, double dy)
{
    Raster out(image.nx, image.ny, 0.0);
    for (int j = 0; j < image.ny; ++j)
        for (int i = 0; i < image.nx; ++i)
            out.at(i, j) = sampleBilinear(image, i + 0.5 - dx, j + 0.5 - dy);
    return out;
}

json SpatialFrequencyAnalysis::toJson() const
{
    return {{"fx", fx}, {"fy", fy}, {"period", period}, {"orientation", orientation}, {"share", share},
            {"size", {power.nx, power.ny}}};
}

Result<SpatialFrequencyAnalysis> spatialFrequencies(const Raster& image, double minimumFrequency)
{
    using R = Result<SpatialFrequencyAnalysis>;
    if (!finiteRaster(image) || image.nx < 8 || image.ny < 1)
        return R::failure("the image is empty, smaller than 8 cells across, or has values that are not finite");
    const std::size_t nx = std::size_t(image.nx), ny = std::size_t(image.ny);
    dsp::FftPlan2D plan(nx, ny);
    std::vector<dsp::Complex> f;
    fillFft(image, f, true);
    plan.forward(f);
    dsp::fftShift(f, nx, ny);
    SpatialFrequencyAnalysis s;
    s.power = Raster(int(nx), int(ny));
    for (std::size_t k = 0; k < f.size(); ++k)
        s.power.v[k] = std::norm(f[k]);
    const long cx = long(nx / 2), cy = long(ny / 2);
    double total = 0.0, bestP = -1.0;
    long bi = -1, bj = -1;
    for (long j = 0; j < long(ny); ++j)
        for (long i = 0; i < long(nx); ++i) {
            const long kx = i - cx, ky = j - cy;
            if (kx == 0 && ky == 0)
                continue;
            const double p = s.power.at(int(i), int(j));
            total += p;
            if (std::hypot(double(kx), double(ky)) < minimumFrequency)
                continue;
            if (kx < 0 || (kx == 0 && ky < 0))  // the conjugate half
                continue;
            if (p > bestP) {
                bestP = p;
                bi = i;
                bj = j;
            }
        }
    if (bi < 0 || total <= 0.0)
        return s;  // a uniform image: no dominant component
    // Power-weighted centroid within ±1 bin for the sub-bin frequency.
    double sw = 0.0, sx = 0.0, sy = 0.0;
    for (long j = bj - 1; j <= bj + 1; ++j)
        for (long i = bi - 1; i <= bi + 1; ++i)
            if (i >= 0 && j >= 0 && i < long(nx) && j < long(ny)) {
                const double p = s.power.at(int(i), int(j));
                sw += p;
                sx += p * double(i - cx);
                sy += p * double(j - cy);
            }
    s.fx = sx / sw / double(nx);
    s.fy = sy / sw / double(ny);
    const double fr = std::hypot(s.fx, s.fy);
    s.period = fr > 0.0 ? 1.0 / fr : 0.0;
    s.orientation = std::atan2(s.fy, s.fx);
    s.share = std::min(1.0, 2.0 * sw / total);
    return s;
}

// ---------------------------------------------------------------- peaks and orders

json ImagePeak::toJson() const
{
    return {{"x", x}, {"y", y}, {"value", value}, {"power", power}};
}

std::vector<ImagePeak> findPeaks(const Raster& image, const PeakOptions& options)
{
    std::vector<ImagePeak> out;
    if (!finiteRaster(image))
        return out;
    const int nx = image.nx, ny = image.ny;
    const double top = *std::max_element(image.v.begin(), image.v.end());
    if (!(top > 0.0))
        return out;
    const double threshold = options.threshold * top;
    const int sep = std::max(1, options.separation);
    const int radius = options.radius > 0 ? options.radius : std::max(1, sep / 2);
    struct Candidate {
        int i, j;
        double v;
    };
    std::vector<Candidate> candidates;
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i) {
            const double v = image.at(i, j);
            if (v < threshold)
                continue;
            bool isMax = true;
            for (int dj = -1; dj <= 1 && isMax; ++dj)
                for (int di = -1; di <= 1; ++di) {
                    if (!di && !dj)
                        continue;
                    const int a = i + di, b = j + dj;
                    if (a < 0 || b < 0 || a >= nx || b >= ny)
                        continue;
                    const double w = image.at(a, b);
                    // Ties go to the first in raster order.
                    if (w > v || (w == v && (b < j || (b == j && a < i)))) {
                        isMax = false;
                        break;
                    }
                }
            if (isMax)
                candidates.push_back({i, j, v});
        }
    std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) { return a.v > b.v; });
    std::vector<Candidate> kept;
    for (const Candidate& c : candidates) {
        bool far = true;
        for (const Candidate& k : kept)
            if (std::hypot(double(c.i - k.i), double(c.j - k.j)) < sep) {
                far = false;
                break;
            }
        if (far)
            kept.push_back(c);
        if (kept.size() >= options.maximum)
            break;
    }
    for (const Candidate& c : kept) {
        std::vector<double> ring;
        for (int dj = -radius - 1; dj <= radius + 1; ++dj)
            for (int di = -radius - 1; di <= radius + 1; ++di) {
                const double r = std::hypot(double(di), double(dj));
                const int a = c.i + di, b = c.j + dj;
                if (r > radius && r <= radius + 1.5 && a >= 0 && b >= 0 && a < nx && b < ny)
                    ring.push_back(image.at(a, b));
            }
        const double background = ring.empty() ? 0.0 : medianOf(ring);
        double sw = 0.0, sx = 0.0, sy = 0.0;
        for (int dj = -radius; dj <= radius; ++dj)
            for (int di = -radius; di <= radius; ++di) {
                const int a = c.i + di, b = c.j + dj;
                if (std::hypot(double(di), double(dj)) > radius + 0.5 || a < 0 || b < 0 || a >= nx || b >= ny)
                    continue;
                const double w = std::max(0.0, image.at(a, b) - background);
                sw += w;
                sx += w * (a + 0.5);
                sy += w * (b + 0.5);
            }
        ImagePeak p;
        p.value = c.v;
        p.power = sw;
        p.x = sw > 0.0 ? sx / sw : c.i + 0.5;
        p.y = sw > 0.0 ? sy / sw : c.j + 0.5;
        out.push_back(p);
    }
    return out;
}

json MeasuredOrder::toJson() const
{
    return {{"mx", mx},
            {"my", my},
            {"x", x},
            {"y", y},
            {"sx", sx},
            {"sy", sy},
            {"angleX", std::asin(std::clamp(sx, -1.0, 1.0))},
            {"angleY", std::asin(std::clamp(sy, -1.0, 1.0))},
            {"predictedX", predictedX},
            {"predictedY", predictedY},
            {"positionError", positionError},
            {"power", power},
            {"share", share},
            {"predictedShare", predictedShare}};
}

json OrderAnalysis::toJson() const
{
    json o = json::array(), u = json::array();
    for (const MeasuredOrder& m : orders)
        o.push_back(m.toJson());
    for (const ImagePeak& p : unassigned)
        u.push_back(p.toJson());
    return {{"orders", o},           {"unassigned", u},
            {"axisX", axisX},        {"axisY", axisY},
            {"periodX", periodX},    {"periodY", periodY},
            {"periodXSpread", periodXSpread}, {"periodYSpread", periodYSpread},
            {"zeroGiven", zeroGiven}, {"statements", statements}};
}

Result<OrderAnalysis> analyzeOrders(const Raster& image, const ScreenGeometry& g, const PeakOptions& peakOptions)
{
    using R = Result<OrderAnalysis>;
    if (!finiteRaster(image))
        return R::failure("the image is empty or has values that are not finite");
    if (!(g.distance > 0.0) || !(g.pixelPitch > 0.0) || !(g.wavelength > 0.0))
        return R::failure("the orders need the screen's distance, the pixel pitch on it and the wavelength");
    std::vector<PredictedOrder> predicted = g.predicted;
    if (predicted.empty()) {
        if (!(g.periodX > 0.0) && !(g.periodY > 0.0))
            return R::failure("the orders need the predicted orders or the grating's period");
        const int mxMax = g.periodX > 0.0 ? g.maximumOrder : 0, myMax = g.periodY > 0.0 ? g.maximumOrder : 0;
        for (int my = -myMax; my <= myMax; ++my)
            for (int mx = -mxMax; mx <= mxMax; ++mx) {
                PredictedOrder p;
                p.mx = mx;
                p.my = my;
                p.sx = g.periodX > 0.0 ? mx * g.wavelength / g.periodX : 0.0;
                p.sy = g.periodY > 0.0 ? my * g.wavelength / g.periodY : 0.0;
                predicted.push_back(p);
            }
    }
    predicted.erase(std::remove_if(predicted.begin(), predicted.end(), [](const PredictedOrder& p) { return p.sx * p.sx + p.sy * p.sy >= 1.0; }),
                    predicted.end());
    const auto zero = std::find_if(predicted.begin(), predicted.end(), [](const PredictedOrder& p) { return p.mx == 0 && p.my == 0; });
    if (zero == predicted.end())
        return R::failure("the predicted orders have no zeroth order to place the axis");
    std::vector<ImagePeak> peaks = findPeaks(image, peakOptions);
    if (peaks.empty())
        return R::failure("no spot rises above the threshold");
    auto screen = [&](double sx, double sy, double& X, double& Y) {
        const double sz = std::sqrt(std::max(1e-12, 1.0 - sx * sx - sy * sy));
        X = g.distance * sx / sz / g.pixelPitch;
        Y = g.distance * sy / sz / g.pixelPitch;
    };
    double z0x = 0.0, z0y = 0.0;
    screen(zero->sx, zero->sy, z0x, z0y);
    // Each order's spot relative to the axis, and the tolerance: 0.3 of the closest spacing.
    std::vector<std::array<double, 2>> rel(predicted.size());
    for (std::size_t k = 0; k < predicted.size(); ++k)
        screen(predicted[k].sx, predicted[k].sy, rel[k][0], rel[k][1]);
    double spacing = 1e300;
    for (std::size_t k = 0; k < predicted.size(); ++k)
        for (std::size_t l = k + 1; l < predicted.size(); ++l)
            spacing = std::min(spacing, std::hypot(rel[k][0] - rel[l][0], rel[k][1] - rel[l][1]));
    const double tolerance = spacing < 1e299 ? std::max(1.0, 0.3 * spacing) : 0.25 * std::min(image.nx, image.ny);
    double totalPredicted = 0.0;
    bool allPredicted = true;
    for (const PredictedOrder& p : predicted) {
        if (p.efficiency >= 0.0)
            totalPredicted += p.efficiency;
        else
            allPredicted = false;
    }
    // The orders assigned with the axis meeting the screen at (ax, ay).
    auto assign = [&](double ax, double ay) {
        OrderAnalysis a;
        a.axisX = ax;
        a.axisY = ay;
        std::vector<int> owner(predicted.size(), -1);
        std::vector<double> ownerDistance(predicted.size(), 1e300);
        for (std::size_t p = 0; p < peaks.size(); ++p) {
            int best = -1;
            double bestD = tolerance;
            for (std::size_t k = 0; k < predicted.size(); ++k)
                if (const double d = std::hypot(peaks[p].x - rel[k][0] - a.axisX, peaks[p].y - rel[k][1] - a.axisY); d <= bestD) {
                    bestD = d;
                    best = int(k);
                }
            // Peaks are strongest first: a second spot on one order is unassigned.
            if (best >= 0 && owner[std::size_t(best)] < 0) {
                owner[std::size_t(best)] = int(p);
                ownerDistance[std::size_t(best)] = bestD;
            }
        }
        std::vector<bool> used(peaks.size(), false);
        double totalPower = 0.0, assignedPredicted = 0.0;
        for (std::size_t k = 0; k < predicted.size(); ++k)
            if (owner[k] >= 0) {
                const ImagePeak& p = peaks[std::size_t(owner[k])];
                used[std::size_t(owner[k])] = true;
                MeasuredOrder m;
                m.mx = predicted[k].mx;
                m.my = predicted[k].my;
                m.x = p.x;
                m.y = p.y;
                const double X = (p.x - a.axisX) * g.pixelPitch, Y = (p.y - a.axisY) * g.pixelPitch;
                const double r = std::sqrt(X * X + Y * Y + g.distance * g.distance);
                m.sx = X / r;
                m.sy = Y / r;
                m.predictedX = rel[k][0] + a.axisX;
                m.predictedY = rel[k][1] + a.axisY;
                m.positionError = ownerDistance[k];
                m.power = p.power;
                totalPower += p.power;
                if (predicted[k].efficiency >= 0.0)
                    assignedPredicted += predicted[k].efficiency;
                a.orders.push_back(m);
            }
        for (std::size_t p = 0; p < peaks.size(); ++p)
            if (!used[p])
                a.unassigned.push_back(peaks[p]);
        for (MeasuredOrder& m : a.orders) {
            m.share = totalPower > 0.0 ? m.power / totalPower : 0.0;
            if (allPredicted && assignedPredicted > 0.0)
                for (const PredictedOrder& p : predicted)
                    if (p.mx == m.mx && p.my == m.my)
                        m.predictedShare = p.efficiency / assignedPredicted;
        }
        std::sort(a.orders.begin(), a.orders.end(), [](const MeasuredOrder& l, const MeasuredOrder& r) {
            return l.my != r.my ? l.my < r.my : l.mx < r.mx;
        });
        return a;
    };
    OrderAnalysis a;
    const bool given = std::isfinite(g.zeroX) && std::isfinite(g.zeroY);
    if (given) {
        // The axis from the given zeroth order, at the detected spot when one is within reach.
        double zx = g.zeroX, zy = g.zeroY, best = tolerance;
        for (const ImagePeak& p : peaks)
            if (const double d = std::hypot(p.x - g.zeroX, p.y - g.zeroY); d < best) {
                best = d;
                zx = p.x;
                zy = p.y;
            }
        a = assign(zx - z0x, zy - z0y);
    } else if (allPredicted && totalPredicted > 0.0) {
        // Each of the five strongest spots taken as each predicted order: the placement whose
        // detected shares overlap the predicted efficiencies (of all predicted orders) most. A
        // blazed grating's strongest spot is not its zeroth order, and a weak zeroth order may not
        // be detected at all.
        double bestScore = -1.0;
        for (std::size_t p = 0; p < std::min<std::size_t>(5, peaks.size()); ++p)
            for (std::size_t k = 0; k < predicted.size(); ++k) {
                OrderAnalysis c = assign(peaks[p].x - rel[k][0], peaks[p].y - rel[k][1]);
                double score = 0.0;
                for (const MeasuredOrder& m : c.orders)
                    for (const PredictedOrder& q : predicted)
                        if (q.mx == m.mx && q.my == m.my)
                            score += std::min(m.share, q.efficiency / totalPredicted);
                const bool zeroth = predicted[k].mx == 0 && predicted[k].my == 0;
                if (score > bestScore + 1e-6 || (std::abs(score - bestScore) <= 1e-6 && zeroth)) {
                    bestScore = score;
                    a = c;
                }
            }
        a.statements.push_back("The axis was placed where the detected spots' shares best match the predicted efficiencies (each of "
                               "the five strongest spots tried as each order); give the zeroth order's position to fix it.");
    } else {
        a = assign(peaks.front().x - z0x, peaks.front().y - z0y);
        a.statements.push_back("The zeroth order was taken as the strongest spot; give its position when another order is stronger "
                               "(a blazed grating).");
    }
    a.zeroGiven = given;
    if (spacing < 3.0)
        a.statements.push_back("The orders lie less than 3 pixels apart on this screen: move the screen further or use a finer camera.");
    // The period from the orders' directions relative to the zeroth order's (the predicted one:
    // the axis is placed so that the zeroth order travels along it).
    auto period = [&](bool x, double& value, double& spread) {
        std::vector<double> v, w;
        for (const MeasuredOrder& m : a.orders) {
            const int order = x ? m.mx : m.my;
            if (order == 0 || (x ? m.my : m.mx) != 0)
                continue;
            const double ds = x ? m.sx - zero->sx : m.sy - zero->sy;
            if (std::abs(ds) > 0.0) {
                v.push_back(order * g.wavelength / ds);
                w.push_back(std::abs(double(order)));
            }
        }
        if (v.empty())
            return;
        const double sw = std::accumulate(w.begin(), w.end(), 0.0);
        double mean = 0.0;
        for (std::size_t k = 0; k < v.size(); ++k)
            mean += w[k] * v[k] / sw;
        double s = 0.0;
        for (std::size_t k = 0; k < v.size(); ++k)
            s += (v[k] - mean) * (v[k] - mean);
        value = mean;
        spread = v.size() > 1 ? std::sqrt(s / double(v.size() - 1)) : 0.0;
    };
    period(true, a.periodX, a.periodXSpread);
    period(false, a.periodY, a.periodYSpread);
    a.statements.push_back("Directions from the spots' positions on a screen normal to the axis at " +
                           std::to_string(g.distance * 1e3).substr(0, 6) + " mm; the shares are of the detected orders' power above "
                           "the local background, not of the incident power.");
    if (!a.unassigned.empty())
        a.statements.push_back(std::to_string(a.unassigned.size()) + " spots match no predicted order (stray light, ghosts or "
                                                                     "orders beyond the predicted ones).");
    return a;
}

// ---------------------------------------------------------------- beam and focus

json BeamProfile::toJson() const
{
    return {{"centroidX", centroidX},       {"centroidY", centroidY},       {"d4SigmaX", d4SigmaX},     {"d4SigmaY", d4SigmaY},
            {"d4SigmaMajor", d4SigmaMajor}, {"d4SigmaMinor", d4SigmaMinor}, {"angle", angle},           {"ellipticity", ellipticity},
            {"peak", peak},                 {"total", total},               {"pitch", pitch},           {"unit", pitch > 0.0 ? "m" : "cells"},
            {"iterations", iterations}};
}

Result<BeamProfile> beamProfile(const Raster& image, double pitch)
{
    using R = Result<BeamProfile>;
    if (!finiteRaster(image))
        return R::failure("the image is empty or has values that are not finite");
    int i0 = 0, i1 = image.nx - 1, j0 = 0, j1 = image.ny - 1;
    Moments m = momentsIn(image, i0, i1, j0, j1);
    if (!(m.total > 0.0))
        return R::failure("the image has no light above zero");
    BeamProfile b;
    // ISO 11146: the integration area three times the beam's width, iterated until it settles.
    for (int it = 0; it < 12; ++it) {
        const double hx = 1.5 * 4.0 * std::sqrt(m.sxx) + 1.0, hy = 1.5 * 4.0 * std::sqrt(m.syy) + 1.0;
        const int a0 = std::max(0, int(std::floor(m.cx - hx))), a1 = std::min(image.nx - 1, int(std::ceil(m.cx + hx)));
        const int b0 = std::max(0, int(std::floor(m.cy - hy))), b1 = std::min(image.ny - 1, int(std::ceil(m.cy + hy)));
        b.iterations = it + 1;
        if (a0 == i0 && a1 == i1 && b0 == j0 && b1 == j1)
            break;
        i0 = a0;
        i1 = a1;
        j0 = b0;
        j1 = b1;
        const Moments n = momentsIn(image, i0, i1, j0, j1);
        if (!(n.total > 0.0))
            break;
        m = n;
    }
    const double scale = pitch > 0.0 ? pitch : 1.0;
    b.pitch = pitch;
    b.centroidX = m.cx * scale;
    b.centroidY = m.cy * scale;
    b.d4SigmaX = 4.0 * std::sqrt(m.sxx) * scale;
    b.d4SigmaY = 4.0 * std::sqrt(m.syy) * scale;
    const double tr = m.sxx + m.syy, root = std::sqrt((m.sxx - m.syy) * (m.sxx - m.syy) + 4.0 * m.sxy * m.sxy);
    b.d4SigmaMajor = 2.0 * std::sqrt(2.0) * std::sqrt(std::max(0.0, tr + root)) * scale;
    b.d4SigmaMinor = 2.0 * std::sqrt(2.0) * std::sqrt(std::max(0.0, tr - root)) * scale;
    b.angle = 0.5 * std::atan2(2.0 * m.sxy, m.sxx - m.syy);
    b.ellipticity = b.d4SigmaMajor > 0.0 ? b.d4SigmaMinor / b.d4SigmaMajor : 1.0;
    b.peak = m.peak;
    b.total = m.total;
    return b;
}

json FocusScan::toJson() const
{
    return {{"z", z}, {"width", width}, {"peak", peak}, {"focus", focus}, {"waist", waist}, {"rayleighRange", rayleighRange},
            {"fitResidual", fitResidual}, {"method", method}};
}

Result<FocusScan> focusFromStack(const std::vector<Raster>& frames, const std::vector<double>& z, double pitch,
                                 const BackgroundOptions& background)
{
    using R = Result<FocusScan>;
    if (frames.size() < 2 || frames.size() != z.size())
        return R::failure("a focus scan needs at least two frames, each with its position z");
    FocusScan f;
    for (std::size_t k = 0; k < frames.size(); ++k) {
        if (!std::isfinite(z[k]))
            return R::failure("a frame's position is not a finite number");
        auto clean = correctBackground(frames[k], background);
        if (!clean)
            return R::failure("frame " + std::to_string(k + 1) + ": " + clean.message());
        auto b = beamProfile(clean.value(), pitch);
        if (!b)
            return R::failure("frame " + std::to_string(k + 1) + ": " + b.message());
        f.z.push_back(z[k]);
        f.width.push_back(0.5 * (b.value().d4SigmaX + b.value().d4SigmaY));
        f.peak.push_back(b.value().peak);
    }
    const std::size_t smallest = std::size_t(std::min_element(f.width.begin(), f.width.end()) - f.width.begin());
    f.focus = f.z[smallest];
    f.waist = f.width[smallest];
    f.method = "the smallest frame";
    if (f.z.size() >= 3) {
        // w² = A + B z + C z², centred and scaled for conditioning.
        const double zc = std::accumulate(f.z.begin(), f.z.end(), 0.0) / double(f.z.size());
        double zs = 0.0;
        for (double v : f.z)
            zs = std::max(zs, std::abs(v - zc));
        if (zs > 0.0) {
            double s[3][4] = {};
            for (std::size_t k = 0; k < f.z.size(); ++k) {
                const double t = (f.z[k] - zc) / zs, w2 = f.width[k] * f.width[k];
                const double row[3] = {1.0, t, t * t};
                for (int r = 0; r < 3; ++r) {
                    for (int c = 0; c < 3; ++c)
                        s[r][c] += row[r] * row[c];
                    s[r][3] += row[r] * w2;
                }
            }
            bool ok = true;
            for (int c = 0; c < 3 && ok; ++c) {
                int p = c;
                for (int r = c + 1; r < 3; ++r)
                    if (std::abs(s[r][c]) > std::abs(s[p][c]))
                        p = r;
                std::swap(s[c], s[p]);
                if (std::abs(s[c][c]) < 1e-300) {
                    ok = false;
                    break;
                }
                for (int r = 0; r < 3; ++r)
                    if (r != c) {
                        const double q = s[r][c] / s[c][c];
                        for (int k = c; k < 4; ++k)
                            s[r][k] -= q * s[c][k];
                    }
            }
            if (ok) {
                const double A = s[0][3] / s[0][0], B = s[1][3] / s[1][1], C = s[2][3] / s[2][2];
                const double t0 = C > 0.0 ? -B / (2.0 * C) : 0.0, w02 = A - B * B / (4.0 * C);
                if (C > 0.0 && w02 > 0.0 && std::abs(t0) <= 1.5) {
                    f.focus = zc + t0 * zs;
                    f.waist = std::sqrt(w02);
                    // w² = w0² (1 + ((z - z0) / zR)²): C / zs² = w0² / zR².
                    f.rayleighRange = f.waist * zs / std::sqrt(C);
                    f.method = "parabola fit of w²";
                    double res = 0.0;
                    for (std::size_t k = 0; k < f.z.size(); ++k) {
                        const double t = (f.z[k] - zc) / zs;
                        res += std::pow(f.width[k] - std::sqrt(std::max(0.0, A + B * t + C * t * t)), 2);
                    }
                    f.fitResidual = std::sqrt(res / double(f.z.size())) / f.waist;
                }
            }
        }
    }
    return f;
}

// ---------------------------------------------------------------- reconstruction

json ReconstructionComparison::toJson(bool withValues) const
{
    json j = {{"registration", registration.toJson()}, {"resampled", resampled}, {"metrics", metrics.toJson()},
              {"size", {predicted.nx, predicted.ny}}};
    if (withValues) {
        j["predicted"] = rasterJson(predicted);
        j["error"] = rasterJson(error);
    }
    return j;
}

Result<ReconstructionComparison> compareReconstruction(const Raster& measured, const Raster& predicted, const ReconstructionOptions& options)
{
    using R = Result<ReconstructionComparison>;
    if (!finiteRaster(measured) || !finiteRaster(predicted))
        return R::failure("an image is empty or has values that are not finite");
    ReconstructionComparison c;
    c.predicted = predicted;
    if (predicted.nx != measured.nx || predicted.ny != measured.ny) {
        c.predicted = resampled(predicted, measured.nx, measured.ny);
        c.resampled = true;
    }
    if (options.registerShift && measured.nx >= 4 && measured.ny >= 4) {
        auto r = registerImages(c.predicted, measured);
        if (!r)
            return R::failure(r.message());
        c.registration = r.value();
        c.predicted = translated(c.predicted, c.registration.dx, c.registration.dy);
    }
    if (!options.mask.empty() && options.mask.size() != measured.v.size())
        return R::failure("the mask is not on the measured grid");
    c.metrics = compareImages(measured, c.predicted, options.mask);
    c.error = differenceMap(measured, c.predicted);
    return c;
}

json rasterJson(const Raster& r)
{
    return {{"nx", r.nx}, {"ny", r.ny}, {"values", r.v}};
}

Result<Raster> rasterFromJson(const json& j)
{
    using R = Result<Raster>;
    if (!j.is_object() || !j.contains("nx") || !j.contains("ny") || !j.contains("values") || !j["values"].is_array())
        return R::failure("a grid is {nx, ny, values}");
    const int nx = j["nx"].get<int>(), ny = j["ny"].get<int>();
    if (nx <= 0 || ny <= 0 || nx > 8192 || ny > 8192 || j["values"].size() != std::size_t(nx) * std::size_t(ny))
        return R::failure("the grid's values do not fill nx x ny (at most 8192 x 8192)");
    Raster r(nx, ny);
    for (std::size_t k = 0; k < r.v.size(); ++k) {
        if (!j["values"][k].is_number())
            return R::failure("a grid value is not a number");
        r.v[k] = j["values"][k].get<double>();
        if (!std::isfinite(r.v[k]))
            return R::failure("a grid value is not finite");
    }
    return r;
}

}  // namespace resonant::optics
