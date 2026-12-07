#include "optics/DiffractiveStructure.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

namespace resonant::optics {

namespace {

constexpr double kPi = 3.141592653589793238462643383280;
constexpr double kTwoPi = 2.0 * kPi;

using json = nlohmann::json;

bool carrierPrimitive(const std::string& p)
{
    return p == "linear-grating" || p == "radial-grating" || p == "concentric-grating" || p == "crossed-grating" ||
           p == "periodic-2d" || p == "variable-period-grating" || p == "variable-orientation-grating" || p == "blazed-grating";
}

bool reliefPrimitive(const std::string& p)
{
    return p == "binary-relief" || p == "multilevel-relief" || p == "continuous-relief";
}

double fraction(double u)
{
    return u - std::floor(u);
}

// The fringe coordinate of a carrier in periods and its gradient [1/m] at the local point
// (xr, yr) relative to the centre. `second` selects the second grating vector.
struct Fringe {
    double u = 0.0;
    double gx = 0.0, gy = 0.0;
};

Fringe fringe(const DiffractiveStructure& s, double xr, double yr, bool second)
{
    Fringe f;
    const std::string& p = s.primitive;
    if (p == "radial-grating") {
        const double r2 = xr * xr + yr * yr;
        f.u = static_cast<double>(s.spokes) * std::atan2(yr, xr) / kTwoPi;
        if (r2 > 0.0) {
            const double scale = static_cast<double>(s.spokes) / kTwoPi / r2;
            f.gx = -yr * scale;
            f.gy = xr * scale;
        }
        return f;
    }
    if (p == "concentric-grating") {
        const double r = std::hypot(xr, yr);
        f.u = r / s.period;
        if (r > 0.0) {
            f.gx = xr / r / s.period;
            f.gy = yr / r / s.period;
        }
        return f;
    }
    const double d = second ? s.period2 : s.period;
    const double theta = second ? s.orientation2 : s.orientation;
    const double c = std::cos(theta), sn = std::sin(theta);
    const double along = xr * c + yr * sn, across = -xr * sn + yr * c;
    if (p == "variable-period-grating") {
        const double frequency = 1.0 / d + s.chirp * along;
        f.u = along / d + 0.5 * s.chirp * along * along;
        f.gx = frequency * c;
        f.gy = frequency * sn;
        return f;
    }
    if (p == "variable-orientation-grating") {
        f.u = (along + 0.5 * s.bend * across * across) / d;
        const double ga = 1.0 / d, gt = s.bend * across / d;
        f.gx = ga * c - gt * sn;
        f.gy = ga * sn + gt * c;
        return f;
    }
    f.u = along / d;
    f.gx = c / d;
    f.gy = sn / d;
    return f;
}

// The profile: the phase (phase modulation) or the amplitude (amplitude modulation) at the
// fraction w of a period, as a fraction of the full modulation (0..1).
double profileValue(const std::string& profile, double w, double duty, int levels)
{
    if (profile == "binary")
        return w < duty ? 1.0 : 0.0;
    if (profile == "sinusoidal")
        return 0.5 * (1.0 + std::cos(kTwoPi * w));
    if (profile == "blazed")
        return w;
    // multilevel: an L-step staircase rising over the period (steps of 1/L of the full depth,
    // so that a depth of 2π gives the steps 2πk/L of an L-level blaze).
    return std::floor(w * static_cast<double>(levels)) / static_cast<double>(levels);
}

bool insideRegion(const DiffractiveStructure& s, double xr, double yr)
{
    if (s.region == "disc")
        return 4.0 * (xr * xr + yr * yr) <= s.regionWidth * s.regionWidth;
    if (s.region == "rectangle")
        return 2.0 * std::abs(xr) <= s.regionWidth && 2.0 * std::abs(yr) <= s.regionHeight;
    return true;
}

StructurePoint fromPhaseOrAmplitude(const DiffractiveStructure& s, double value, double phaseScale)
{
    StructurePoint p;
    if (s.modulation == "amplitude") {
        p.amplitude = value;
        p.transmission = {value, 0.0};
    } else {
        p.phase = value * s.phaseDepth;
        p.transmission = std::polar(1.0, p.phase * phaseScale);
    }
    return p;
}

void setPeriod(StructurePoint& p, const Fringe& f)
{
    const double g = std::hypot(f.gx, f.gy);
    p.localPeriod = g > 0.0 ? 1.0 / g : 0.0;
    p.localOrientation = g > 0.0 ? std::atan2(f.gy, f.gx) : 0.0;
}

StructurePoint evaluateAt(const DiffractiveStructure& s, double x, double y, double phaseScale)
{
    const double xr = x - s.centreX, yr = y - s.centreY;
    if (!insideRegion(s, xr, yr)) {
        StructurePoint outside;
        outside.inside = false;
        return outside;
    }
    const std::string& p = s.primitive;
    if (p == "crossed-grating") {
        const Fringe f1 = fringe(s, xr, yr, false), f2 = fringe(s, xr, yr, true);
        const double v1 = profileValue(s.profile, fraction(f1.u), s.dutyCycle, s.levels);
        const double v2 = profileValue(s.profile, fraction(f2.u), s.dutyCycle, s.levels);
        StructurePoint a = fromPhaseOrAmplitude(s, v1, phaseScale), b = fromPhaseOrAmplitude(s, v2, phaseScale);
        StructurePoint out;
        out.transmission = a.transmission * b.transmission;
        out.phase = a.phase + b.phase;
        out.amplitude = a.amplitude * b.amplitude;
        setPeriod(out, s.period <= s.period2 ? f1 : f2);
        return out;
    }
    if (p == "periodic-2d") {
        const Fringe f1 = fringe(s, xr, yr, false), f2 = fringe(s, xr, yr, true);
        double v;
        if (s.profile == "binary")
            v = (fraction(f1.u) < s.dutyCycle && fraction(f2.u) < s.dutyCycle) ? 1.0 : 0.0;
        else if (s.profile == "sinusoidal")
            v = 0.25 * (2.0 + std::cos(kTwoPi * f1.u) + std::cos(kTwoPi * f2.u));
        else
            v = 0.5 * (profileValue(s.profile, fraction(f1.u), s.dutyCycle, s.levels) +
                       profileValue(s.profile, fraction(f2.u), s.dutyCycle, s.levels));
        StructurePoint out = fromPhaseOrAmplitude(s, v, phaseScale);
        setPeriod(out, s.period <= s.period2 ? f1 : f2);
        return out;
    }
    if (carrierPrimitive(p)) {
        const Fringe f = fringe(s, xr, yr, false);
        const std::string profile = p == "blazed-grating" ? std::string("blazed") : s.profile;
        StructurePoint out = fromPhaseOrAmplitude(s, profileValue(profile, fraction(f.u), s.dutyCycle, s.levels), phaseScale);
        setPeriod(out, f);
        return out;
    }
    if (p == "zone-plate") {
        const double r = std::hypot(xr, yr);
        const std::complex<double> t = zonePlateTransmission(s.zonePlate, r);
        StructurePoint out;
        out.amplitude = std::abs(t);
        if (out.amplitude > 0.0) {
            double phase = std::arg(t);
            if (phase < 0.0)
                phase += kTwoPi;
            if (phase >= kTwoPi - 1e-12)
                phase = 0.0;
            out.phase = phase;
            out.transmission = std::polar(out.amplitude, phase * phaseScale);
        } else {
            out.transmission = {0.0, 0.0};
        }
        // A lens's local grating: the period λ√(r² + f²)/r in the medium after the plate.
        const double lambda = s.zonePlate.wavelength / s.zonePlate.index;
        if (r > 0.0) {
            out.localPeriod = lambda * std::hypot(r, s.zonePlate.focalLength) / r;
            out.localOrientation = std::atan2(yr, xr);
        }
        return out;
    }
    if (p == "phase-map") {
        const double fi = xr / s.mapDx + 0.5 * static_cast<double>(s.mapNx);
        const double fj = yr / s.mapDy + 0.5 * static_cast<double>(s.mapNy);
        StructurePoint out;
        if (fi < 0.0 || fj < 0.0 || fi >= static_cast<double>(s.mapNx) || fj >= static_cast<double>(s.mapNy)) {
            out.inside = false;
            return out;
        }
        const std::size_t i = static_cast<std::size_t>(fi), j = static_cast<std::size_t>(fj);
        out.phase = s.phaseMap[i + s.mapNx * j];
        out.amplitude = s.amplitudeMap.empty() ? 1.0 : s.amplitudeMap[i + s.mapNx * j];
        out.transmission = std::polar(out.amplitude, out.phase * phaseScale);
        return out;
    }
    if (reliefPrimitive(p)) {
        StructurePoint child = evaluateAt(s.children.front(), x, y, 1.0);
        if (!child.inside)
            return child;
        double phase = child.phase - kTwoPi * std::floor(child.phase / kTwoPi);
        if (phase >= kTwoPi)
            phase = 0.0;
        if (p == "binary-relief")
            phase = quantizePhase(phase, 2);
        else if (p == "multilevel-relief")
            phase = quantizePhase(phase, s.levels);
        StructurePoint out = child;
        out.phase = phase;
        out.transmission = std::polar(child.amplitude, phase * phaseScale);
        return out;
    }
    // composite
    StructurePoint out;
    if (s.combine == "regions") {
        out.inside = false;
        for (const DiffractiveStructure& c : s.children) {
            StructurePoint q = evaluateAt(c, x, y, phaseScale);
            if (q.inside)
                return q;
        }
        return out;
    }
    out.inside = false;
    for (const DiffractiveStructure& c : s.children) {
        const StructurePoint q = evaluateAt(c, x, y, phaseScale);
        if (!q.inside)
            continue;
        out.inside = true;
        out.transmission *= q.transmission;
        out.phase += q.phase;
        out.amplitude *= q.amplitude;
        if (q.localPeriod > 0.0 && (out.localPeriod == 0.0 || q.localPeriod < out.localPeriod)) {
            out.localPeriod = q.localPeriod;
            out.localOrientation = q.localOrientation;
        }
    }
    return out;
}

Status validateNode(const DiffractiveStructure& s, int depth)
{
    auto bad = [&](const std::string& what) { return Status::failure(s.primitive + ": " + what); };
    if (depth > 8)
        return Status::failure("a structure is at most 8 levels deep");
    const auto& known = structurePrimitives();
    if (std::find(known.begin(), known.end(), s.primitive) == known.end())
        return Status::failure("unknown structure primitive '" + s.primitive + "'");
    if (!std::isfinite(s.centreX) || !std::isfinite(s.centreY))
        return bad("the centre must be finite");
    if (s.region != "all" && s.region != "disc" && s.region != "rectangle")
        return bad("the region is all, disc or rectangle");
    if (s.region == "disc" && !(s.regionWidth > 0.0))
        return bad("a disc region needs its diameter (regionWidth > 0)");
    if (s.region == "rectangle" && (!(s.regionWidth > 0.0) || !(s.regionHeight > 0.0)))
        return bad("a rectangle region needs regionWidth and regionHeight > 0");
    if (carrierPrimitive(s.primitive)) {
        if (s.primitive == "radial-grating") {
            if (s.spokes == 0 || std::abs(s.spokes) > 100000)
                return bad("spokes must be 1 to 100000 (negative: turning the other way)");
        } else if (!(s.period > 0.0) || s.period > 1.0) {
            return bad("the period must be positive (metres, at most 1 m)");
        }
        if ((s.primitive == "crossed-grating" || s.primitive == "periodic-2d") && (!(s.period2 > 0.0) || s.period2 > 1.0))
            return bad("the second period must be positive (metres)");
        if (s.profile != "binary" && s.profile != "sinusoidal" && s.profile != "blazed" && s.profile != "multilevel")
            return bad("the profile is binary, sinusoidal, blazed or multilevel");
        if (s.modulation != "phase" && s.modulation != "amplitude")
            return bad("the modulation is phase or amplitude");
        if (!(s.dutyCycle > 0.0 && s.dutyCycle < 1.0))
            return bad("the duty cycle is between 0 and 1");
        if (!std::isfinite(s.phaseDepth) || s.phaseDepth < 0.0 || s.phaseDepth > 64.0 * kPi)
            return bad("the phase depth is 0 to 64π rad");
        if (!std::isfinite(s.chirp) || !std::isfinite(s.bend) || !std::isfinite(s.orientation) || !std::isfinite(s.orientation2))
            return bad("the orientation, chirp and bend must be finite");
    }
    if ((s.profile == "multilevel" || s.primitive == "multilevel-relief") && (s.levels < 2 || s.levels > 256))
        return bad("levels must be 2 to 256");
    if (!(s.designWavelength > 0.0) || s.designWavelength > 1e-4)
        return bad("the design wavelength must be given in metres");
    if (s.primitive == "zone-plate") {
        if (!(s.zonePlate.wavelength > 0.0) || !(s.zonePlate.focalLength > 0.0))
            return bad("a zone plate needs its wavelength and focal length");
        if (s.zonePlate.zoneCount <= 0 && !(s.zonePlate.aperture > 0.0))
            return bad("a zone plate needs its zone count or its aperture");
        if (s.zonePlate.type == ZonePlateType::Multilevel && (s.zonePlate.levels < 2 || s.zonePlate.levels > 256))
            return bad("a multilevel zone plate has 2 to 256 levels");
    }
    if (s.primitive == "phase-map") {
        if (s.mapNx == 0 || s.mapNy == 0 || s.phaseMap.size() != s.mapNx * s.mapNy)
            return bad("the phase map's size does not match mapNx × mapNy");
        if (!(s.mapDx > 0.0) || !(s.mapDy > 0.0))
            return bad("the phase map's pitch must be positive");
        for (double v : s.phaseMap)
            if (!std::isfinite(v))
                return bad("the phase map holds a value that is not finite");
        if (!s.amplitudeMap.empty() && s.amplitudeMap.size() != s.phaseMap.size())
            return bad("the amplitude map's size does not match the phase map's");
        for (double v : s.amplitudeMap)
            if (!(v >= 0.0 && v <= 1.0))
                return bad("the amplitude map's values lie between 0 and 1");
    }
    if (reliefPrimitive(s.primitive) && s.children.size() != 1)
        return bad("a relief quantizes exactly one child structure");
    if (s.primitive == "composite") {
        if (s.children.empty())
            return bad("a composite needs children");
        if (s.combine != "product" && s.combine != "regions")
            return bad("combine is product or regions");
    }
    for (const DiffractiveStructure& c : s.children)
        if (Status st = validateNode(c, depth + 1); !st)
            return st;
    return Status::success();
}

json zonePlateJson(const ZonePlateDesign& z)
{
    return {{"wavelength", z.wavelength}, {"focalLength", z.focalLength}, {"aperture", z.aperture},
            {"zoneCount", z.zoneCount},   {"type", zonePlateTypeId(z.type)}, {"levels", z.levels}, {"index", z.index}};
}

}  // namespace

const std::vector<std::string>& structurePrimitives()
{
    static const std::vector<std::string> list = {
        "linear-grating",  "radial-grating", "concentric-grating", "crossed-grating",   "periodic-2d",
        "variable-period-grating", "variable-orientation-grating", "blazed-grating", "binary-relief",
        "multilevel-relief", "continuous-relief", "zone-plate", "phase-map", "composite"};
    return list;
}

std::string structurePrimitiveSummary(const std::string& p)
{
    if (p == "linear-grating")
        return "straight fringes: period, orientation, profile, duty cycle, phase depth";
    if (p == "radial-grating")
        return "spokes around a centre: the number of periods around it (negative: turning the other way), profile, phase depth; "
               "blazed to a depth of 2π it is a spiral phase plate whose spoke count is the vortex's topological charge";
    if (p == "concentric-grating")
        return "rings of constant period around a centre: period, profile, phase depth";
    if (p == "crossed-grating")
        return "two linear gratings multiplied: two periods and orientations";
    if (p == "periodic-2d")
        return "a two-dimensional lattice of posts (binary) or a smooth egg-crate (sinusoidal): two grating vectors";
    if (p == "variable-period-grating")
        return "a chirped grating: the spatial frequency 1/d + chirp·s changes along the grating vector";
    if (p == "variable-orientation-grating")
        return "curved fringes: the orientation turns across the grating (bend, 1/m)";
    if (p == "blazed-grating")
        return "a sawtooth: phase depth 2π m sends the light into order m";
    if (p == "binary-relief")
        return "a child's phase wrapped to [0, 2π) and quantized to two levels (0, π)";
    if (p == "multilevel-relief")
        return "a child's phase wrapped and quantized to L levels of 2π/L";
    if (p == "continuous-relief")
        return "a child's phase wrapped to [0, 2π): a kinoform";
    if (p == "zone-plate")
        return "a Fresnel zone plate: wavelength, focal length, zones or aperture, binary or multilevel, phase or amplitude";
    if (p == "phase-map")
        return "a sampled phase (from a design or a hologram), with each cell's amplitude for a complex or amplitude hologram: its "
               "grid and pitch";
    if (p == "composite")
        return "children combined: their transmissions multiplied, or each in its own region";
    return {};
}

Status validateStructure(const DiffractiveStructure& structure)
{
    return validateNode(structure, 0);
}

StructurePoint evaluateStructure(const DiffractiveStructure& structure, double x, double y, double phaseScale)
{
    return evaluateAt(structure, x, y, phaseScale);
}

double reliefPhaseScale(double designWavelength, double wavelength, GratingMode mode, double nStructureDesign, double nStructureAt,
                        double nEnvironment)
{
    if (!(wavelength > 0.0) || !(designWavelength > 0.0))
        return 1.0;
    const double ratio = designWavelength / wavelength;
    if (mode == GratingMode::Reflection)
        return ratio;
    const double contrast = nStructureDesign - nEnvironment;
    return std::abs(contrast) > 0.0 ? ratio * (nStructureAt - nEnvironment) / contrast : ratio;
}

Result<SampledStructure> sampleStructure(const DiffractiveStructure& structure, const WaveGrid& grid, double phaseScale, int oversample)
{
    using R = Result<SampledStructure>;
    if (Status s = validateStructure(structure); !s)
        return R::failure(s.message());
    if (oversample < 1 || oversample > 16)
        return R::failure("oversample is 1 to 16");
    auto field = WaveField::zeros(grid.nx, grid.ny, grid.dx, grid.dy, grid.wavelength, grid.index);
    if (!field)
        return R::failure(field.message());
    SampledStructure out;
    out.transmission = field.take();
    WaveField& f = out.transmission;
    const double pitch = std::max(grid.dx, grid.dy);
    std::size_t under = 0, periodic = 0;
    double minPeriod = std::numeric_limits<double>::infinity(), maxPeriod = 0.0;
    const double inv = 1.0 / static_cast<double>(oversample * oversample);
    for (std::size_t j = 0; j < f.ny; ++j)
        for (std::size_t i = 0; i < f.nx; ++i) {
            const double x = f.x(i), y = f.y(j);
            std::complex<double> sum{0.0, 0.0};
            for (int b = 0; b < oversample; ++b)
                for (int a = 0; a < oversample; ++a) {
                    const double px = x + ((a + 0.5) / oversample - 0.5) * f.dx;
                    const double py = y + ((b + 0.5) / oversample - 0.5) * f.dy;
                    sum += evaluateAt(structure, px, py, phaseScale).transmission;
                }
            f.at(i, j) = sum * inv;
            const StructurePoint centre = evaluateAt(structure, x, y, phaseScale);
            if (centre.inside && centre.localPeriod > 0.0) {
                ++periodic;
                minPeriod = std::min(minPeriod, centre.localPeriod);
                maxPeriod = std::max(maxPeriod, centre.localPeriod);
                if (centre.localPeriod < 2.0 * pitch)
                    ++under;
            }
        }
    out.minPeriod = periodic ? minPeriod : 0.0;
    out.maxPeriod = maxPeriod;
    out.undersampledFraction = static_cast<double>(under) / static_cast<double>(f.size());
    char b[320];
    std::snprintf(b, sizeof b,
                  "%zu × %zu samples of %.3g µm, each the mean of %d × %d points of the transmission; smallest local period %.3g µm",
                  f.nx, f.ny, pitch * 1e6, oversample, oversample, out.minPeriod * 1e6);
    out.statement = b;
    if (out.undersampledFraction > 0.01) {
        std::snprintf(b, sizeof b,
                      "the grid's pitch (%.3g µm) cannot carry the structure: %.1f %% of the samples see a local period below two "
                      "pitches (smallest %.3g µm); use a pitch of at most %.3g µm",
                      pitch * 1e6, 100.0 * out.undersampledFraction, out.minPeriod * 1e6, 0.5 * out.minPeriod * 1e6);
        return R::failure(b);
    }
    return out;
}

Result<WaveField> applyStructure(const WaveField& incident, const DiffractiveStructure& structure, double phaseScale, int oversample)
{
    WaveGrid grid;
    grid.nx = incident.nx;
    grid.ny = incident.ny;
    grid.dx = incident.dx;
    grid.dy = incident.dy;
    grid.wavelength = incident.wavelength;
    grid.index = incident.index;
    // The structure is placed in the incident field's coordinates.
    DiffractiveStructure shifted = structure;
    shifted.centreX -= incident.centreX;
    shifted.centreY -= incident.centreY;
    auto sampled = sampleStructure(shifted, grid, phaseScale, oversample);
    if (!sampled)
        return Result<WaveField>::failure(sampled.message());
    WaveField out = incident;
    for (std::size_t k = 0; k < out.size(); ++k)
        out.u[k] *= sampled.value().transmission.u[k];
    return out;
}

StructurePeriods structurePeriods(const DiffractiveStructure& structure, double halfWidth, double halfHeight, int samples)
{
    StructurePeriods p;
    double lo = std::numeric_limits<double>::infinity(), hi = 0.0;
    const int n = std::max(3, samples);
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            const double x = structure.centreX + halfWidth * (2.0 * i / (n - 1) - 1.0);
            const double y = structure.centreY + halfHeight * (2.0 * j / (n - 1) - 1.0);
            const StructurePoint q = evaluateAt(structure, x, y, 1.0);
            if (q.inside && q.localPeriod > 0.0) {
                p.periodic = true;
                lo = std::min(lo, q.localPeriod);
                hi = std::max(hi, q.localPeriod);
            }
        }
    p.minPeriod = p.periodic ? lo : 0.0;
    p.maxPeriod = hi;
    return p;
}

ScalarValidity structureValidity(const DiffractiveStructure& structure, double halfWidth, double halfHeight, double wavelength)
{
    const StructurePeriods p = structurePeriods(structure, halfWidth, halfHeight);
    if (!p.periodic) {
        ScalarValidity v;
        v.comfortable = true;
        v.statement = "The structure has no local period to compare with the wavelength (a sampled phase): its validity follows "
                      "from its sampling pitch, stated with it.";
        return v;
    }
    return scalarValidity(p.minPeriod, wavelength);
}

double quantizePhase(double phase, int levels)
{
    double w = phase - kTwoPi * std::floor(phase / kTwoPi);
    if (levels < 2)
        return w;
    const double step = kTwoPi / levels;
    double q = step * std::floor(w / step + 1e-12);
    if (q >= kTwoPi - 1e-12)
        q = 0.0;
    return q;
}

double quantizationEfficiency(int levels)
{
    if (levels < 2)
        return 1.0;
    const double x = kPi / levels;
    const double s = std::sin(x) / x;
    return s * s;
}

Result<std::vector<double>> structureHeights(const DiffractiveStructure& structure, const WaveGrid& grid,
                                             const ReliefConversion& conversion)
{
    using R = Result<std::vector<double>>;
    if (Status s = validateStructure(structure); !s)
        return R::failure(s.message());
    // An amplitude structure anywhere in the tree is a mask, not a relief.
    std::vector<const DiffractiveStructure*> nodes = {&structure};
    while (!nodes.empty()) {
        const DiffractiveStructure* n = nodes.back();
        nodes.pop_back();
        if (n->modulation == "amplitude" && carrierPrimitive(n->primitive))
            return R::failure("an amplitude structure is a mask, not a relief: export it as a mask");
        if (n->primitive == "zone-plate" && n->zonePlate.type == ZonePlateType::BinaryAmplitude)
            return R::failure("a binary amplitude zone plate is a mask, not a relief: export it as a mask");
        if (n->primitive == "phase-map" && !n->amplitudeMap.empty())
            return R::failure("a phase map with amplitudes (a complex or an amplitude hologram) is made on a modulator or as a mask, "
                              "not as a relief");
        for (const DiffractiveStructure& c : n->children)
            nodes.push_back(&c);
    }
    if (grid.nx == 0 || grid.ny == 0 || !(grid.dx > 0.0) || !(grid.dy > 0.0))
        return R::failure("the relief grid needs a size and a pitch");
    if (grid.nx * grid.ny > (std::size_t(1) << 26))
        return R::failure("the relief grid exceeds 2^26 samples");
    const double unit = depthForPhase(1.0, structure.designWavelength, conversion.mode, conversion.nStructure, conversion.nEnvironment,
                                      conversion.incidence);
    if (!std::isfinite(unit) || !(unit > 0.0))
        return R::failure("the material does not turn a relief into a phase (equal indices, or grazing light)");
    std::vector<double> h(grid.nx * grid.ny, 0.0);
    for (std::size_t j = 0; j < grid.ny; ++j)
        for (std::size_t i = 0; i < grid.nx; ++i) {
            const double x = (static_cast<double>(i) - static_cast<double>(grid.nx / 2)) * grid.dx;
            const double y = (static_cast<double>(j) - static_cast<double>(grid.ny / 2)) * grid.dy;
            const StructurePoint q = evaluateAt(structure, x, y, 1.0);
            double phase = q.inside ? q.phase : 0.0;
            if (conversion.wrap) {
                phase -= kTwoPi * std::floor(phase / kTwoPi);
                if (phase >= kTwoPi - 1e-12)
                    phase = 0.0;
            }
            h[i + grid.nx * j] = phase * unit;
        }
    return h;
}

json toJson(const DiffractiveStructure& s)
{
    json j = {{"primitive", s.primitive}, {"designWavelength", s.designWavelength}, {"centreX", s.centreX}, {"centreY", s.centreY},
              {"region", s.region}};
    if (s.region != "all") {
        j["regionWidth"] = s.regionWidth;
        j["regionHeight"] = s.regionHeight;
    }
    if (carrierPrimitive(s.primitive)) {
        j["period"] = s.period;
        j["orientation"] = s.orientation;
        j["profile"] = s.profile;
        j["modulation"] = s.modulation;
        j["dutyCycle"] = s.dutyCycle;
        j["phaseDepth"] = s.phaseDepth;
        j["levels"] = s.levels;
        if (s.primitive == "crossed-grating" || s.primitive == "periodic-2d") {
            j["period2"] = s.period2;
            j["orientation2"] = s.orientation2;
        }
        if (s.primitive == "variable-period-grating")
            j["chirp"] = s.chirp;
        if (s.primitive == "variable-orientation-grating")
            j["bend"] = s.bend;
        if (s.primitive == "radial-grating")
            j["spokes"] = s.spokes;
    }
    if (s.primitive == "multilevel-relief")
        j["levels"] = s.levels;
    if (s.primitive == "zone-plate")
        j["zonePlate"] = zonePlateJson(s.zonePlate);
    if (s.primitive == "phase-map") {
        j["phaseMap"] = {{"nx", s.mapNx}, {"ny", s.mapNy}, {"dx", s.mapDx}, {"dy", s.mapDy}, {"phase", s.phaseMap}};
        if (!s.amplitudeMap.empty())
            j["phaseMap"]["amplitude"] = s.amplitudeMap;
    }
    if (s.primitive == "composite")
        j["combine"] = s.combine;
    if (!s.children.empty()) {
        json children = json::array();
        for (const DiffractiveStructure& c : s.children)
            children.push_back(toJson(c));
        j["children"] = children;
    }
    return j;
}

Result<DiffractiveStructure> structureFromJson(const json& j)
{
    using R = Result<DiffractiveStructure>;
    if (!j.is_object())
        return R::failure("a structure is a JSON object");
    DiffractiveStructure s;
    try {
        s.primitive = j.value("primitive", s.primitive);
        s.designWavelength = j.value("designWavelength", s.designWavelength);
        s.centreX = j.value("centreX", 0.0);
        s.centreY = j.value("centreY", 0.0);
        s.region = j.value("region", s.region);
        s.regionWidth = j.value("regionWidth", 0.0);
        s.regionHeight = j.value("regionHeight", 0.0);
        s.period = j.value("period", s.period);
        s.orientation = j.value("orientation", s.orientation);
        s.period2 = j.value("period2", s.period2);
        s.orientation2 = j.value("orientation2", s.orientation2);
        s.chirp = j.value("chirp", 0.0);
        s.bend = j.value("bend", 0.0);
        s.spokes = j.value("spokes", 0);
        s.profile = j.value("profile", s.profile);
        s.modulation = j.value("modulation", s.modulation);
        s.dutyCycle = j.value("dutyCycle", s.dutyCycle);
        s.phaseDepth = j.value("phaseDepth", s.phaseDepth);
        s.levels = j.value("levels", s.levels);
        s.combine = j.value("combine", s.combine);
        if (const auto z = j.find("zonePlate"); z != j.end()) {
            s.zonePlate.wavelength = z->value("wavelength", s.zonePlate.wavelength);
            s.zonePlate.focalLength = z->value("focalLength", s.zonePlate.focalLength);
            s.zonePlate.aperture = z->value("aperture", 0.0);
            s.zonePlate.zoneCount = z->value("zoneCount", 0);
            s.zonePlate.levels = z->value("levels", s.zonePlate.levels);
            s.zonePlate.index = z->value("index", 1.0);
            auto type = zonePlateTypeFromId(z->value("type", std::string("binary-phase")));
            if (!type)
                return R::failure(type.message());
            s.zonePlate.type = type.value();
        }
        if (const auto m = j.find("phaseMap"); m != j.end()) {
            s.mapNx = m->value("nx", std::size_t(0));
            s.mapNy = m->value("ny", std::size_t(0));
            s.mapDx = m->value("dx", 0.0);
            s.mapDy = m->value("dy", 0.0);
            s.phaseMap = m->value("phase", std::vector<double>());
            s.amplitudeMap = m->value("amplitude", std::vector<double>());
        }
        if (const auto c = j.find("children"); c != j.end()) {
            if (!c->is_array())
                return R::failure("children is a list of structures");
            for (const json& child : *c) {
                auto parsed = structureFromJson(child);
                if (!parsed)
                    return parsed;
                s.children.push_back(parsed.take());
            }
        }
    } catch (const json::exception& e) {
        return R::failure(std::string("a structure field has the wrong type: ") + e.what());
    }
    if (Status st = validateStructure(s); !st)
        return R::failure(st.message());
    return s;
}

}  // namespace resonant::optics
