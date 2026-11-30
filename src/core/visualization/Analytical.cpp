#include "visualization/Analytical.h"

#include "dsp/Spectrum.h"
#include "dsp/Windows.h"
#include "foundation/Dimensions.h"

#include <cmath>
#include <cstdio>
#include <limits>

namespace resonant::visualization {

namespace {

constexpr double kPiValue = 3.14159265358979323846;

std::string number(double v)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.4g", v);
    return buffer;
}

Status timeSeries(const FieldDataset& d)
{
    if (Status s = d.validate(); !s)
        return s;
    if (d.geometry->kind != GeometryKind::Axis || d.layout.rank != 0 || d.complex)
        return Status::failure("a real scalar series on a sampled axis is needed ('" + d.name + "' is not one)");
    const auto second = parseUnit("s");
    if (!second.ok() || !hasDimension(d.geometry->axis.quantity.unit, second.value().dimension))
        return Status::failure("the series' axis is not time ('" + d.geometry->axis.quantity.unit + "')");
    return Status::success();
}

Metadata analysisMetadata(const FieldDataset& d, const QuantityInfo& q, const std::string& operation)
{
    Metadata m = d.metadata;
    if (m.derivation.empty())
        m.derivation.push_back("source: " + std::string(toString(d.metadata.provenance)) + " series '" + d.name + "' (" + d.metadata.quantity.name + ", " +
                               d.metadata.quantity.unit + ")");
    m.derivation.push_back(operation);
    m.provenance = Provenance::Derived;
    m.quantity = q;
    m.uncertainty.clear();
    m.declareUnknown("uncertainty", "not propagated through '" + operation + "'");
    m.time = {TimeKind::Static, 0.0, "", "", "", "a time-frequency analysis of the series"};
    return m;
}

}  // namespace

Result<PhasePortrait> phasePortrait(const std::vector<std::vector<const FieldDataset*>>& sets, int marks)
{
    using R = Result<PhasePortrait>;
    if (sets.empty())
        return R::failure("no series");
    PhasePortrait p;
    for (std::size_t s = 0; s < sets.size(); ++s) {
        const auto& set = sets[s];
        if (set.size() < 2 || set.size() > 3)
            return R::failure("a phase-space trajectory has two or three coordinates");
        for (std::size_t a = 0; a < set.size(); ++a) {
            if (!set[a])
                return R::failure("a series is missing");
            if (Status st = timeSeries(*set[a]); !st)
                return R::failure(st.message());
            const SampledAxis& axis = set[a]->geometry->axis;
            const SampledAxis& first = set[0]->geometry->axis;
            if (axis.count != first.count)
                return R::failure("the coordinates of a trajectory must share their time axis");
            for (std::size_t i = 0; i < axis.count; ++i)
                if (std::abs(axis.at(i) - first.at(i)) > 1e-12 * std::max(1.0, std::abs(first.at(i))))
                    return R::failure("the coordinates of a trajectory must share their time axis");
            if (s == 0) {
                p.axisNames[a] = set[a]->metadata.quantity.name;
                p.axisUnits[a] = set[a]->metadata.quantity.unit;
            } else if (p.axisUnits[a] != set[a]->metadata.quantity.unit) {
                return R::failure("every trajectory of a portrait has the same axes");
            }
        }
        PhaseTrajectory t;
        const SampledAxis& axis = set[0]->geometry->axis;
        for (std::size_t i = 0; i < axis.count; ++i) {
            if (!set[0]->valid(i) || !set[1]->valid(i) || (set.size() > 2 && !set[2]->valid(i)))
                continue;
            t.points.push_back(Vec3(set[0]->real(0, i), set[1]->real(0, i), set.size() > 2 ? set[2]->real(0, i) : 0.0));
            t.time.push_back(axis.at(i));
        }
        for (int k = 0; k < marks && t.points.size() > 1; ++k)
            t.directionMarks.push_back(static_cast<std::size_t>((static_cast<double>(k) + 0.5) / marks * static_cast<double>(t.points.size() - 1)));
        p.trajectories.push_back(std::move(t));
    }
    p.notes.push_back("phase-space trajectories of the recorded series, straight between samples; arrows mark the sense of time");
    if (sets.size() > 1)
        p.notes.push_back(std::to_string(sets.size()) + " trajectories (initial conditions)");
    return p;
}

PoincareSection poincareSection(const PhaseTrajectory& t, const Vec3& normal, double offset, double tolerance)
{
    PoincareSection s;
    const Vec3 n = normal.normalized();
    for (std::size_t i = 1; i < t.points.size(); ++i) {
        const double a = n.dot(t.points[i - 1]) - offset, b = n.dot(t.points[i]) - offset;
        if (a < 0.0 && b >= 0.0) {
            const double w = a / (a - b);
            s.crossings.push_back(t.points[i - 1] + w * (t.points[i] - t.points[i - 1]));
            s.times.push_back(t.time[i - 1] + w * (t.time[i] - t.time[i - 1]));
        }
    }
    for (std::size_t i = 1; i < s.times.size(); ++i)
        s.returnTimes.push_back(s.times[i] - s.times[i - 1]);
    if (s.returnTimes.size() >= 2) {
        double lo = std::numeric_limits<double>::infinity(), hi = 0.0, spread = 0.0, extent = 0.0;
        for (double r : s.returnTimes) {
            lo = std::min(lo, r);
            hi = std::max(hi, r);
        }
        for (const Vec3& c : s.crossings) {
            spread = std::max(spread, (c - s.crossings.front()).norm());
            extent = std::max(extent, c.norm());
        }
        s.periodic = (hi - lo) <= tolerance * hi && spread <= tolerance * std::max(extent, 1e-300);
    }
    return s;
}

std::vector<Vec3> restPointEstimates(const PhaseTrajectory& t, double fraction)
{
    std::vector<double> speed;
    double largest = 0.0;
    for (std::size_t i = 1; i < t.points.size(); ++i) {
        const double dt = t.time[i] - t.time[i - 1];
        speed.push_back(dt > 0.0 ? (t.points[i] - t.points[i - 1]).norm() / dt : 0.0);
        largest = std::max(largest, speed.back());
    }
    std::vector<Vec3> rest;
    for (std::size_t i = 0; i < speed.size(); ++i)
        if (speed[i] < fraction * largest)
            rest.push_back(0.5 * (t.points[i] + t.points[i + 1]));
    return rest;
}

Result<FieldDataset> spectrogram(const FieldDataset& d, const SpectrogramOptions& o)
{
    using R = Result<FieldDataset>;
    if (Status s = timeSeries(d); !s)
        return R::failure(s.message());
    const SampledAxis& axis = d.geometry->axis;
    if (axis.values)
        return R::failure("a spectrogram needs a uniformly sampled series");
    const auto kind = dsp::windowKindFromString(o.window);
    if (!kind)
        return R::failure(kind.message());
    if (o.length < 8 || !(o.overlap >= 0.0 && o.overlap < 1.0))
        return R::failure("a frame of at least 8 samples and an overlap in [0, 1)");
    if (axis.count < o.length)
        return R::failure("the series is shorter than one frame");
    const double dt = axis.step;
    const std::size_t hop = std::max<std::size_t>(1, static_cast<std::size_t>(std::llround(static_cast<double>(o.length) * (1.0 - o.overlap))));
    std::size_t padded = 1;
    while (padded < o.length)
        padded *= 2;
    const std::vector<double> w = dsp::windowCoefficients(kind.value(), o.length);
    const double gain = dsp::windowProperties(w).coherentGain;
    const std::size_t frames = (axis.count - o.length) / hop + 1, bins = padded / 2 + 1;
    std::vector<double> amplitude(frames * bins, 0.0);
    std::vector<std::uint8_t> valid(frames * bins, 1);
    bool anyInvalid = false;
    for (std::size_t f = 0; f < frames; ++f) {
        std::vector<std::complex<double>> x(padded, 0.0);
        bool ok = true;
        for (std::size_t i = 0; i < o.length; ++i) {
            const std::size_t t = f * hop + i;
            ok = ok && d.valid(t);
            x[i] = d.real(0, t) * w[i];
        }
        dsp::fft(x);
        for (std::size_t k = 0; k < bins; ++k) {
            // The peak amplitude of a sinusoid at a bin centre: 2 |X| / (N cg), DC and Nyquist once.
            const double scale = (k == 0 || k == padded / 2) ? 1.0 : 2.0;
            amplitude[f + frames * k] = scale * std::abs(x[k]) / (static_cast<double>(o.length) * gain);
            if (!ok) {
                valid[f + frames * k] = 0;
                anyInvalid = true;
            }
        }
    }
    StructuredGrid g;
    const double first = axis.start + 0.5 * static_cast<double>(o.length - 1) * dt;
    g.origin = Vec3(first, 0.0, 0.0);
    g.axisU = Vec3(static_cast<double>((frames - 1) * hop) * dt, 0.0, 0.0);
    g.axisV = Vec3(0.0, 0.5 / dt, 0.0);
    g.axisW = Vec3::Zero();
    g.nu = static_cast<int>(frames);
    g.nv = static_cast<int>(bins);
    if (frames < 2)
        g.axisU = Vec3::Zero();
    FieldDataset out;
    out.id = d.id + "/spectrogram";
    out.name = "spectrogram of " + d.metadata.quantity.name;
    out.geometry = std::make_shared<const Geometry>(Geometry::ofGrid(g));
    const double binWidth = 1.0 / (static_cast<double>(padded) * dt);
    out.metadata = analysisMetadata(d, {d.metadata.quantity.id + ".spectrogram", "short-time amplitude of " + d.metadata.quantity.name, d.metadata.quantity.unit},
                                    "short-time Fourier transform: " + std::string(dsp::toString(kind.value())) + " window of " + std::to_string(o.length) +
                                        " samples (" + number(static_cast<double>(o.length) * dt) + " s), hop " + std::to_string(hop) + " (" +
                                        number(o.overlap * 100.0) + " % overlap), " + std::to_string(padded) +
                                        "-point FFT; one-sided peak amplitude of a sinusoid at a bin centre");
    out.metadata.frame = "time-frequency: x is time (s), y frequency (Hz)";
    out.metadata.spacing = 0.0;
    out.metadata.resolution = std::to_string(frames) + " frames every " + number(static_cast<double>(hop) * dt) + " s, " + std::to_string(bins) +
                              " bins " + number(binWidth) + " Hz apart (resolution about " + number(dsp::windowProperties(w).noiseBandwidthBins / (static_cast<double>(o.length) * dt)) + " Hz)";
    out.metadata.interpolation = Interpolation::Nearest;
    out.metadata.assumptions.push_back("values at the frame centres and bin frequencies only: between them the display holds the nearest");
    out.frames.push_back({0.0, {ValueView::own(std::move(amplitude))}});
    if (anyInvalid)
        out.mask = Mask{ValueView::own(std::move(valid)), true, "the frame contains masked samples"};
    if (Status s = out.validate(); !s)
        return R::failure(s.message());
    return out;
}

Result<FieldDataset> scalogram(const FieldDataset& d, const ScalogramOptions& o)
{
    using R = Result<FieldDataset>;
    if (Status s = timeSeries(d); !s)
        return R::failure(s.message());
    const SampledAxis& axis = d.geometry->axis;
    if (axis.values)
        return R::failure("a scalogram needs a uniformly sampled series");
    if (o.scales < 2)
        return R::failure("at least two scales");
    const double dt = axis.step, duration = dt * static_cast<double>(axis.count - 1);
    const double lo = o.lowestHz > 0.0 ? o.lowestHz : 4.0 / duration, hi = o.highestHz > 0.0 ? o.highestHz : 0.25 / dt;
    if (!(hi > lo))
        return R::failure("the highest frequency must lie above the lowest");
    if (hi > 0.5 / dt)
        return R::failure("frequencies above the Nyquist frequency are not in the series");
    constexpr double omega0 = 6.0;
    const std::size_t n = axis.count;
    const int m = o.scales;
    std::vector<double> magnitude(n * static_cast<std::size_t>(m), 0.0);
    std::vector<std::uint8_t> valid(magnitude.size(), 1);
    for (int k = 0; k < m; ++k) {
        const double logf = std::log10(lo) + (std::log10(hi) - std::log10(lo)) * k / (m - 1);
        const double f = std::pow(10.0, logf);
        const double s = omega0 / (2.0 * kPiValue * f);  // the scale whose wavelet's centre frequency is f
        // A cosine of amplitude A at f gives |W| = A sqrt(s) pi^(-1/4) sqrt(2 pi) / 2: divided out.
        const double norm = 0.5 * std::sqrt(s) * std::pow(kPiValue, -0.25) * std::sqrt(2.0 * kPiValue);
        const auto reach = static_cast<long>(std::ceil(6.0 * s / dt));
        const double coi = std::sqrt(2.0) * s;
        for (std::size_t b = 0; b < n; ++b) {
            std::complex<double> w = 0.0;
            for (long i = std::max(0L, static_cast<long>(b) - reach); i <= std::min(static_cast<long>(n) - 1, static_cast<long>(b) + reach); ++i) {
                const double u = (static_cast<double>(i) - static_cast<double>(b)) * dt / s;
                w += d.real(0, static_cast<std::size_t>(i)) * std::pow(kPiValue, -0.25) * std::exp(-0.5 * u * u) * std::polar(1.0, -omega0 * u);
            }
            w *= dt / std::sqrt(s);
            const std::size_t index = b + n * static_cast<std::size_t>(k);
            magnitude[index] = std::abs(w) / norm;
            const double tb = static_cast<double>(b) * dt;
            if (tb < coi || duration - tb < coi)
                valid[index] = 0;
        }
    }
    StructuredGrid g;
    g.origin = Vec3(axis.start, std::log10(lo), 0.0);
    g.axisU = Vec3(duration, 0.0, 0.0);
    g.axisV = Vec3(0.0, std::log10(hi) - std::log10(lo), 0.0);
    g.axisW = Vec3::Zero();
    g.nu = static_cast<int>(n);
    g.nv = m;
    FieldDataset out;
    out.id = d.id + "/scalogram";
    out.name = "scalogram of " + d.metadata.quantity.name;
    out.geometry = std::make_shared<const Geometry>(Geometry::ofGrid(g));
    out.metadata = analysisMetadata(d, {d.metadata.quantity.id + ".scalogram", "wavelet amplitude of " + d.metadata.quantity.name, d.metadata.quantity.unit},
                                    "continuous wavelet transform, Morlet (omega0 = 6), " + std::to_string(m) + " scales from " + number(lo) + " Hz to " +
                                        number(hi) + " Hz (log-spaced, labelled by the wavelet's centre frequency); amplitude of a cosine at that frequency");
    out.metadata.frame = "time-log-frequency: x is time (s), y log10 of the frequency (Hz)";
    out.metadata.spacing = 0.0;
    out.metadata.resolution = std::to_string(n) + " times x " + std::to_string(m) + " scales";
    out.metadata.interpolation = Interpolation::Nearest;
    out.frames.push_back({0.0, {ValueView::own(std::move(magnitude))}});
    out.mask = Mask{ValueView::own(std::move(valid)), true, "outside the cone of influence: the wavelet reaches past the record's ends"};
    if (Status s = out.validate(); !s)
        return R::failure(s.message());
    return out;
}

Result<Eigen::MatrixXd> modalAssurance(const Eigen::MatrixXcd& a, const Eigen::MatrixXcd& b)
{
    if (a.rows() != b.rows() || a.rows() == 0)
        return Result<Eigen::MatrixXd>::failure("the mode sets must have the same degrees of freedom");
    Eigen::MatrixXd mac(a.cols(), b.cols());
    for (Eigen::Index i = 0; i < a.cols(); ++i)
        for (Eigen::Index j = 0; j < b.cols(); ++j) {
            const double na = a.col(i).squaredNorm(), nb = b.col(j).squaredNorm();
            if (!(na > 0.0) || !(nb > 0.0))
                return Result<Eigen::MatrixXd>::failure("a mode shape is zero");
            mac(i, j) = std::norm(a.col(i).dot(b.col(j))) / (na * nb);
        }
    return mac;
}

Result<FieldDataset> modalAssuranceDataset(const Eigen::MatrixXd& mac, const std::string& first, const std::string& second)
{
    if (mac.rows() < 1 || mac.cols() < 1)
        return Result<FieldDataset>::failure("an empty MAC matrix");
    if (!mac.allFinite() || mac.minCoeff() < -1e-12 || mac.maxCoeff() > 1.0 + 1e-12)
        return Result<FieldDataset>::failure("MAC values lie between 0 and 1");
    StructuredGrid g;
    g.origin = Vec3(0.5, 0.5, 0.0);
    g.axisU = Vec3(static_cast<double>(mac.rows()), 0.0, 0.0);
    g.axisV = Vec3(0.0, static_cast<double>(mac.cols()), 0.0);
    g.axisW = Vec3::Zero();
    g.nu = static_cast<int>(mac.rows()) + 1;
    g.nv = static_cast<int>(mac.cols()) + 1;
    g.nw = 1;
    FieldDataset d;
    d.name = "MAC";
    d.geometry = std::make_shared<const Geometry>(Geometry::ofGrid(g));
    d.association = Association::Cell;
    Metadata& m = d.metadata;
    m.sourceSolver = "visualization.modal-assurance";
    m.sourceResult = first + " / " + second;
    m.quantity = {"modal_assurance", "modal assurance criterion", "1"};
    m.frame = "modes: x is mode of " + first + ", y mode of " + second;
    m.time.kind = TimeKind::Static;
    m.time.meaning = "the correlation of two mode sets";
    m.spacing = 1.0;
    m.resolution = std::to_string(mac.rows()) + " x " + std::to_string(mac.cols()) + " mode pairs";
    m.interpolation = Interpolation::CellConstant;
    m.computedPrecision = "double";
    m.provenance = Provenance::Derived;
    m.derivation.push_back("MAC(i, j) = |phi_i^H psi_j|^2 / ((phi_i^H phi_i)(psi_j^H psi_j))");
    m.declareUnknown("uncertainty", "not propagated from the mode shapes");
    std::vector<double> v(static_cast<std::size_t>(mac.size()));
    for (Eigen::Index j = 0; j < mac.cols(); ++j)
        for (Eigen::Index i = 0; i < mac.rows(); ++i)
            v[static_cast<std::size_t>(i + mac.rows() * j)] = mac(i, j);
    d.frames.push_back({0.0, {ValueView::own(std::move(v))}});
    if (Status st = d.validate(); !st)
        return Result<FieldDataset>::failure(st.message());
    return d;
}

}  // namespace resonant::visualization
