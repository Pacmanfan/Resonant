#include "optics/OpticalSpectrum.h"

#include <algorithm>
#include <cmath>

namespace resonant::optics {

using nlohmann::json;

namespace {
constexpr double kPlanck = 6.62607015e-34, kBoltzmann = 1.380649e-23, kLight = 299792458.0;

std::vector<std::pair<double, double>> gaussianGrid(double center, double fwhm, double weight)
{
    const double sigma = fwhm / (2.0 * std::sqrt(2.0 * std::log(2.0)));
    std::vector<std::pair<double, double>> g;
    const double lo = center - 4 * sigma, hi = center + 4 * sigma;
    const int n = 401;
    for (int i = 0; i < n; ++i) {
        const double l = lo + (hi - lo) * i / (n - 1);
        g.push_back({l, weight * std::exp(-0.5 * std::pow((l - center) / sigma, 2)) / (sigma * std::sqrt(2 * 3.14159265358979323846))});
    }
    return g;
}

// Sums densities given on different grids onto one ascending grid.
std::vector<std::pair<double, double>> merge(const std::vector<std::vector<std::pair<double, double>>>& parts)
{
    double lo = 1e9, hi = 0;
    for (const auto& p : parts) {
        lo = std::min(lo, p.front().first);
        hi = std::max(hi, p.back().first);
    }
    const int n = 1201;
    std::vector<std::pair<double, double>> out;
    for (int i = 0; i < n; ++i) {
        const double l = lo + (hi - lo) * i / (n - 1);
        double v = 0;
        for (const auto& p : parts) {
            if (l < p.front().first || l > p.back().first)
                continue;
            const auto up = std::lower_bound(p.begin(), p.end(), l, [](const auto& a, double x) { return a.first < x; });
            if (up == p.begin()) {
                v += up->second;
                continue;
            }
            const auto dn = up - 1;
            const double s = up == p.end() ? 0.0 : (l - dn->first) / (up->first - dn->first);
            v += up == p.end() ? dn->second : dn->second + s * (up->second - dn->second);
        }
        out.push_back({l, v});
    }
    return out;
}
}  // namespace

Spectrum::Spectrum()
{
    // Set directly: the factories construct a default Spectrum first.
    lines_ = {{550e-9, 1.0}};
    definition_ = {{"kind", "monochromatic"}, {"wavelength", 550e-9}};
    normalize();
}

Spectrum Spectrum::monochromatic(double wavelength)
{
    Spectrum s = lines({{wavelength, 1.0}});
    s.kind_ = "monochromatic";
    s.definition_ = {{"kind", "monochromatic"}, {"wavelength", wavelength}};
    return s;
}

Spectrum Spectrum::lines(std::vector<std::pair<double, double>> l)
{
    Spectrum s;
    s.kind_ = "lines";
    s.continuous_.clear();
    s.lines_ = std::move(l);
    std::sort(s.lines_.begin(), s.lines_.end());
    json arr = json::array();
    for (const auto& [w, p] : s.lines_)
        arr.push_back({{"wavelength", w}, {"power", p}});
    s.definition_ = {{"kind", "lines"}, {"lines", arr}};
    s.normalize();
    return s;
}

Spectrum Spectrum::gaussian(double center, double fwhm)
{
    Spectrum s;
    s.kind_ = "gaussian";
    s.lines_.clear();
    s.continuous_ = gaussianGrid(center, fwhm, 1.0);
    s.definition_ = {{"kind", "gaussian"}, {"center", center}, {"fwhm", fwhm}};
    s.normalize();
    return s;
}

Spectrum Spectrum::table(std::vector<std::pair<double, double>> samples)
{
    Spectrum s;
    s.kind_ = "table";
    s.lines_.clear();
    std::sort(samples.begin(), samples.end());
    s.continuous_ = samples;
    json arr = json::array();
    for (const auto& [w, p] : samples)
        arr.push_back({w, p});
    s.definition_ = {{"kind", "table"}, {"samples", arr}};
    s.normalize();
    return s;
}

Spectrum Spectrum::blackbody(double temperature, double minWavelength, double maxWavelength)
{
    Spectrum s;
    s.kind_ = "blackbody";
    s.lines_.clear();
    const int n = 801;
    for (int i = 0; i < n; ++i) {
        const double l = minWavelength + (maxWavelength - minWavelength) * i / (n - 1);
        const double b = 2 * kPlanck * kLight * kLight / std::pow(l, 5) / (std::exp(kPlanck * kLight / (l * kBoltzmann * temperature)) - 1.0);
        s.continuous_.push_back({l, b});
    }
    s.definition_ = {{"kind", "blackbody"}, {"temperature", temperature}, {"minWavelength", minWavelength}, {"maxWavelength", maxWavelength}};
    s.normalize();
    return s;
}

Spectrum Spectrum::whiteLed(double blueFraction)
{
    Spectrum s;
    s.kind_ = "white-led";
    s.lines_.clear();
    s.continuous_ = merge({gaussianGrid(450e-9, 20e-9, blueFraction), gaussianGrid(560e-9, 110e-9, 1.0 - blueFraction)});
    s.definition_ = {{"kind", "white-led"}, {"blueFraction", blueFraction}};
    s.normalize();
    return s;
}

void Spectrum::normalize()
{
    cumulative_.clear();
    if (continuous_.empty()) {
        double total = 0;
        for (const auto& l : lines_)
            total += std::max(l.second, 0.0);
        double c = 0;
        for (auto& l : lines_) {
            l.second = total > 0 ? std::max(l.second, 0.0) / total : 1.0 / lines_.size();
            c += l.second;
            cumulative_.push_back(c);
        }
        return;
    }
    // Trapezoids between grid points: cumulative_[i] is the power below continuous_[i].
    double c = 0;
    cumulative_.push_back(0.0);
    for (std::size_t i = 1; i < continuous_.size(); ++i) {
        c += 0.5 * (std::max(continuous_[i].second, 0.0) + std::max(continuous_[i - 1].second, 0.0)) *
             (continuous_[i].first - continuous_[i - 1].first);
        cumulative_.push_back(c);
    }
    if (c > 0)
        for (auto& v : cumulative_)
            v /= c;
}

double Spectrum::minWavelength() const
{
    return continuous_.empty() ? lines_.front().first : continuous_.front().first;
}

double Spectrum::maxWavelength() const
{
    return continuous_.empty() ? lines_.back().first : continuous_.back().first;
}

double Spectrum::meanWavelength() const
{
    if (continuous_.empty()) {
        double m = 0;
        for (const auto& [w, p] : lines_)
            m += w * p;
        return m;
    }
    double m = 0;
    for (std::size_t i = 1; i < continuous_.size(); ++i)
        m += 0.5 * (continuous_[i].first + continuous_[i - 1].first) * (cumulative_[i] - cumulative_[i - 1]);
    return m;
}

double Spectrum::sample(double u) const
{
    if (continuous_.empty()) {
        for (std::size_t i = 0; i < lines_.size(); ++i)
            if (u < cumulative_[i])
                return lines_[i].first;
        return lines_.back().first;
    }
    const auto it = std::upper_bound(cumulative_.begin(), cumulative_.end(), u);
    if (it == cumulative_.begin())
        return continuous_.front().first;
    if (it == cumulative_.end())
        return continuous_.back().first;
    const std::size_t i = static_cast<std::size_t>(it - cumulative_.begin());
    const double s = (u - cumulative_[i - 1]) / std::max(cumulative_[i] - cumulative_[i - 1], 1e-300);
    return continuous_[i - 1].first + s * (continuous_[i].first - continuous_[i - 1].first);
}

json Spectrum::toJson() const
{
    return definition_;
}

Result<Spectrum> Spectrum::fromJson(const json& j)
{
    using R = Result<Spectrum>;
    auto positive = [](double v) { return std::isfinite(v) && v > 0; };
    if (j.is_number()) {
        if (!positive(j.get<double>()))
            return R::failure("a wavelength must be positive");
        return monochromatic(j.get<double>());
    }
    if (!j.is_object())
        return R::failure("a spectrum is a wavelength or an object with a kind");
    const std::string kind = j.value("kind", std::string("monochromatic"));
    if (kind == "monochromatic") {
        const double w = j.value("wavelength", 550e-9);
        if (!positive(w))
            return R::failure("a monochromatic spectrum needs a positive wavelength");
        return monochromatic(w);
    }
    if (kind == "lines" || kind == "rgb") {
        std::vector<std::pair<double, double>> l;
        if (kind == "rgb") {
            // Red, green and blue laser-like lines with equal power unless given.
            l = {{j.value("red", 630e-9), j.value("redPower", 1.0)}, {j.value("green", 532e-9), j.value("greenPower", 1.0)},
                 {j.value("blue", 465e-9), j.value("bluePower", 1.0)}};
        } else {
            const json arr = j.value("lines", json::array());
            for (const json& e : arr)
                l.push_back({e.value("wavelength", 0.0), e.value("power", 1.0)});
        }
        if (l.empty())
            return R::failure("a line spectrum needs at least one line");
        for (const auto& [w, p] : l)
            if (!positive(w) || !(p >= 0))
                return R::failure("a spectral line needs a positive wavelength and a power >= 0");
        Spectrum s = lines(l);
        if (kind == "rgb") {
            s.kind_ = "rgb";
            s.definition_ = j;
        }
        return s;
    }
    if (kind == "gaussian") {
        const double c = j.value("center", 550e-9), w = j.value("fwhm", 20e-9);
        if (!positive(c) || !positive(w))
            return R::failure("a Gaussian band needs a positive centre and width");
        return gaussian(c, w);
    }
    if (kind == "table") {
        std::vector<std::pair<double, double>> t;
        for (const json& e : j.value("samples", json::array()))
            if (e.is_array() && e.size() == 2)
                t.push_back({e[0].get<double>(), e[1].get<double>()});
        if (t.size() < 2)
            return R::failure("a tabulated spectrum needs at least two samples");
        return table(t);
    }
    if (kind == "blackbody") {
        const double t = j.value("temperature", 5778.0);
        if (!positive(t))
            return R::failure("a blackbody needs a positive temperature");
        return blackbody(t, j.value("minWavelength", 380e-9), j.value("maxWavelength", 780e-9));
    }
    if (kind == "white-led") {
        const double b = j.value("blueFraction", 0.28);
        if (!(b >= 0 && b <= 1))
            return R::failure("a white LED's blue fraction is between 0 and 1");
        return whiteLed(b);
    }
    return R::failure("unknown spectrum kind '" + kind + "' (monochromatic, lines, rgb, gaussian, table, blackbody, white-led)");
}

}  // namespace resonant::optics
