#include "visualization/WaveAnalysis.h"

#include "visualization/DerivedQuantities.h"
#include "visualization/FieldSampling.h"

#include <Eigen/Dense>

#include <cmath>
#include <cstdio>
#include <limits>

namespace resonant::visualization {

namespace {

std::string number(double v)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.4g", v);
    return buffer;
}

Status harmonicScalar(const FieldDataset& d, const char* what)
{
    if (Status s = d.validate(); !s)
        return s;
    if (d.metadata.time.kind != TimeKind::Harmonic || !d.complex)
        return Status::failure(std::string(what) + " needs harmonic phasors");
    if (d.metadata.time.phaseConvention != "e^{+j omega t}" && d.metadata.time.phaseConvention != "e^{-i omega t}")
        return Status::failure(std::string(what) + ": the phase convention '" + d.metadata.time.phaseConvention + "' is not one this knows");
    return Status::success();
}

bool sameGrid(const FieldDataset& a, const FieldDataset& b)
{
    if (a.geometry == b.geometry)
        return true;
    if (a.geometry->kind != GeometryKind::Grid || b.geometry->kind != GeometryKind::Grid)
        return false;
    const StructuredGrid &x = a.geometry->grid, &y = b.geometry->grid;
    return x.nu == y.nu && x.nv == y.nv && x.nw == y.nw && (x.origin - y.origin).norm() <= 1e-12 * (1.0 + x.origin.norm()) &&
           (x.axisU - y.axisU).norm() <= 1e-12 * (1.0 + x.axisU.norm()) && (x.axisV - y.axisV).norm() <= 1e-12 * (1.0 + x.axisV.norm()) &&
           (x.axisW - y.axisW).norm() <= 1e-12 * (1.0 + x.axisW.norm());
}

Metadata derivedFrom(const FieldDataset& d, const QuantityInfo& q, const std::string& operation)
{
    Metadata m = d.metadata;
    if (m.derivation.empty())
        m.derivation.push_back("source: " + std::string(toString(d.metadata.provenance)) + " dataset '" + d.name + "' (" + d.metadata.quantity.name +
                               ", " + d.metadata.quantity.unit + ")");
    m.derivation.push_back(operation);
    m.provenance = Provenance::Derived;
    m.quantity = q;
    m.uncertainty.clear();
    m.declareUnknown("uncertainty", "not propagated through '" + operation + "'");
    return m;
}

}  // namespace

Result<FieldDataset> localWavenumber(const FieldDataset& d)
{
    using R = Result<FieldDataset>;
    if (Status s = harmonicScalar(d, "a local wavenumber"); !s)
        return R::failure(s.message());
    if (d.layout.rank != 0)
        return R::failure("the local wavenumber is taken of a scalar (a pressure, a potential, one component)");
    if (d.geometry->kind != GeometryKind::Grid || d.association != Association::Point)
        return R::failure("the local wavenumber is computed on a grid of samples");
    const StructuredGrid& g = d.geometry->grid;
    const int n[3] = {g.nu, g.nv, g.nw};
    std::vector<int> sampled;
    const Vec3 axes[3] = {g.axisU, g.axisV, g.axisW};
    for (int a = 0; a < 3; ++a)
        if (n[a] > 1)
            sampled.push_back(a);
    Eigen::MatrixXd basis(3, static_cast<Eigen::Index>(sampled.size()));
    for (std::size_t c = 0; c < sampled.size(); ++c)
        basis.col(static_cast<Eigen::Index>(c)) = axes[sampled[c]] / (n[sampled[c]] - 1);
    // grad P in the plane / volume of the samples: the least-squares inverse of the index-space derivatives.
    const Eigen::MatrixXd toWorld = basis * (basis.transpose() * basis).inverse();
    // e^{+j omega t}: P ~ e^{-j k . x}, so the wave vector is -grad(arg P); e^{-i omega t}: +grad(arg P).
    const double sign = d.metadata.time.phaseConvention == "e^{+j omega t}" ? -1.0 : 1.0;
    const std::size_t count = g.pointCount();
    std::vector<double> kx(count, 0.0), ky(count, 0.0), kz(count, 0.0);
    std::vector<std::uint8_t> valid(count, 1);
    bool anyInvalid = false;
    for (int w = 0; w < g.nw; ++w)
        for (int v = 0; v < g.nv; ++v)
            for (int u = 0; u < g.nu; ++u) {
                const std::size_t t = g.index(u, v, w);
                const std::complex<double> p = d.value(0, t);
                Eigen::VectorXd im(static_cast<Eigen::Index>(sampled.size()));
                bool ok = d.valid(t) && std::abs(p) > 0.0;
                for (std::size_t c = 0; c < sampled.size() && ok; ++c) {
                    int lo[3] = {u, v, w}, hi[3] = {u, v, w};
                    const int a = sampled[c];
                    lo[a] = std::max(0, lo[a] - 1);
                    hi[a] = std::min(n[a] - 1, hi[a] + 1);
                    const std::size_t tl = g.index(lo[0], lo[1], lo[2]), th = g.index(hi[0], hi[1], hi[2]);
                    ok = d.valid(tl) && d.valid(th);
                    const std::complex<double> dp = (d.value(0, th) - d.value(0, tl)) / static_cast<double>(hi[a] - lo[a]);
                    im(static_cast<Eigen::Index>(c)) = (dp / p).imag();
                }
                if (!ok) {
                    valid[t] = 0;
                    anyInvalid = true;
                    continue;
                }
                const Vec3 k = sign * Vec3(toWorld * im);
                kx[t] = k.x();
                ky[t] = k.y();
                kz[t] = k.z();
            }
    FieldDataset out;
    out.id = d.id + "/wavenumber";
    out.name = "local wave vector (" + d.name + ")";
    out.geometry = d.geometry;
    out.layout = ComponentLayout::vector();
    out.metadata = derivedFrom(d, {d.metadata.quantity.id + ".wave_vector", "local wave vector of " + d.metadata.quantity.name, "1/m"},
                               "local wave vector k = " + std::string(sign < 0 ? "-" : "") + "Im(grad P / P) (the gradient of the phase without unwrapping; central "
                               "differences) under " + d.metadata.time.phaseConvention + ": the direction the phase fronts travel");
    out.metadata.time = {TimeKind::Static, 0.0, "", "", "", "the local wave vector of the " + number(d.metadata.time.frequencyHz) + " Hz phasors"};
    out.frames.push_back({0.0, {ValueView::own(kx), ValueView::own(ky), ValueView::own(kz)}});
    if (anyInvalid)
        out.mask = Mask{ValueView::own(valid), true, "zero amplitude (no phase) or next to a masked sample"};
    if (Status s = out.validate(); !s)
        return R::failure(s.message());
    return out;
}

Result<FieldDataset> localPhaseSpeed(const FieldDataset& d)
{
    auto k = localWavenumber(d);
    if (!k)
        return k;
    auto magnitudeK = magnitude(k.value());
    if (!magnitudeK)
        return magnitudeK;
    const double omega = 2.0 * kPi * d.metadata.time.frequencyHz;
    const FieldDataset& kk = magnitudeK.value();
    std::vector<double> speed(kk.tupleCount(), 0.0);
    std::vector<std::uint8_t> valid(kk.tupleCount(), 1);
    bool anyInvalid = false;
    for (std::size_t t = 0; t < kk.tupleCount(); ++t) {
        const double km = kk.real(0, t);
        if (!kk.valid(t) || !(km > 0.0)) {
            valid[t] = 0;
            anyInvalid = true;
            continue;
        }
        speed[t] = omega / km;
    }
    FieldDataset out = kk;
    out.id = d.id + "/phase_speed";
    out.name = "local phase speed (" + d.name + ")";
    out.metadata = derivedFrom(kk, {d.metadata.quantity.id + ".phase_speed", "local phase speed of " + d.metadata.quantity.name, "m/s"},
                               "local phase speed omega / |k| (omega = 2 pi " + number(d.metadata.time.frequencyHz) +
                               " Hz): the speed of the phase fronts, not of energy (that is the group velocity)");
    out.frames = {{0.0, {ValueView::own(speed)}}};
    out.mask = anyInvalid ? std::optional<Mask>(Mask{ValueView::own(valid), true, "no phase gradient there"}) : std::nullopt;
    if (Status s = out.validate(); !s)
        return Result<FieldDataset>::failure(s.message());
    return out;
}

Result<FieldDataset> groupSpeedBetween(const FieldDataset& a, const FieldDataset& b)
{
    using R = Result<FieldDataset>;
    if (!sameGrid(a, b))
        return R::failure("the two fields must be on the same grid");
    const double fa = a.metadata.time.frequencyHz, fb = b.metadata.time.frequencyHz;
    if (!(std::abs(fb - fa) > 0.0))
        return R::failure("a group velocity needs the field at two different frequencies (one frequency gives only the phase speed)");
    auto ka = localWavenumber(a), kb = localWavenumber(b);
    if (!ka || !kb)
        return R::failure(!ka ? ka.message() : kb.message());
    auto ma = magnitude(ka.value()), mb = magnitude(kb.value());
    if (!ma || !mb)
        return R::failure("the wavenumber magnitudes could not be formed");
    const double dw = 2.0 * kPi * (fb - fa);
    std::vector<double> speed(ma.value().tupleCount(), 0.0);
    std::vector<std::uint8_t> valid(speed.size(), 1);
    bool anyInvalid = false;
    for (std::size_t t = 0; t < speed.size(); ++t) {
        const double dk = mb.value().real(0, t) - ma.value().real(0, t);
        if (!ma.value().valid(t) || !mb.value().valid(t) || !(std::abs(dk) > 1e-9 * std::max(mb.value().real(0, t), 1e-300))) {
            valid[t] = 0;
            anyInvalid = true;
            continue;
        }
        speed[t] = dw / dk;
    }
    FieldDataset out = ma.value();
    out.id = a.id + "/group_speed";
    out.name = "group speed between " + number(fa) + " Hz and " + number(fb) + " Hz";
    out.metadata = derivedFrom(a, {a.metadata.quantity.id + ".group_speed", "local group speed of " + a.metadata.quantity.name, "m/s"},
                               "group speed (omega_b - omega_a) / (|k_b| - |k_a|) between the fields at " + number(fa) + " Hz and " + number(fb) +
                                   " Hz: a finite difference, meaningful where each field is one travelling wave");
    out.metadata.time = {TimeKind::Static, 0.0, "", "", "", "between " + number(fa) + " Hz and " + number(fb) + " Hz"};
    out.frames = {{0.0, {ValueView::own(speed)}}};
    out.mask = anyInvalid ? std::optional<Mask>(Mask{ValueView::own(valid), true, "no change of the wavenumber between the frequencies, or no phase"}) : std::nullopt;
    if (Status s = out.validate(); !s)
        return R::failure(s.message());
    return out;
}

namespace {

Status sameKind(const std::vector<const FieldDataset*>& fields, bool sameFrequency)
{
    if (fields.size() < 2)
        return Status::failure("at least two fields");
    for (const FieldDataset* f : fields) {
        if (!f)
            return Status::failure("a field is missing");
        if (Status s = harmonicScalar(*f, "interference"); !s)
            return s;
        if (!sameGrid(*fields[0], *f) || f->layout.components() != fields[0]->layout.components() || f->association != fields[0]->association)
            return Status::failure("the fields must be on the same grid with the same layout");
        if (f->metadata.quantity.unit != fields[0]->metadata.quantity.unit)
            return Status::failure("the fields must be of one quantity in one unit");
        if (f->metadata.time.phaseConvention != fields[0]->metadata.time.phaseConvention || f->metadata.time.amplitude != fields[0]->metadata.time.amplitude)
            return Status::failure("the fields must share the phase convention and the amplitude meaning");
        if (sameFrequency && f->metadata.time.frequencyHz != fields[0]->metadata.time.frequencyHz)
            return Status::failure("fields at different frequencies do not interfere in a steady pattern: superpose them in time instead");
    }
    return Status::success();
}

}  // namespace

Result<FieldDataset> superpose(const std::vector<const FieldDataset*>& fields)
{
    if (Status s = sameKind(fields, true); !s)
        return Result<FieldDataset>::failure(s.message());
    const FieldDataset& first = *fields[0];
    const std::size_t n = first.tupleCount();
    const int components = first.layout.components();
    FieldDataset out = first;
    out.id = first.id + "/sum";
    out.name = "superposition of " + std::to_string(fields.size()) + " fields";
    std::string names;
    for (const FieldDataset* f : fields)
        names += (names.empty() ? "" : ", ") + f->name;
    out.metadata = derivedFrom(first, first.metadata.quantity, "phasor sum of " + names);
    out.metadata.time = first.metadata.time;
    FieldFrame frame;
    std::vector<std::uint8_t> valid(n, 1);
    bool anyInvalid = false;
    for (int c = 0; c < components; ++c) {
        std::vector<std::complex<double>> sum(n);
        for (std::size_t t = 0; t < n; ++t)
            for (const FieldDataset* f : fields) {
                sum[t] += f->value(0, t, c);
                if (!f->valid(t)) {
                    valid[t] = 0;
                    anyInvalid = true;
                }
            }
        frame.components.push_back(ValueView::own(std::move(sum)));
    }
    out.frames = {frame};
    out.mask = anyInvalid ? std::optional<Mask>(Mask{ValueView::own(valid), true, "a component field is masked there"}) : std::nullopt;
    if (Status s = out.validate(); !s)
        return Result<FieldDataset>::failure(s.message());
    return out;
}

Result<FieldDataset> interferenceFactor(const std::vector<const FieldDataset*>& fields)
{
    if (Status s = sameKind(fields, true); !s)
        return Result<FieldDataset>::failure(s.message());
    const FieldDataset& first = *fields[0];
    if (first.layout.rank != 0)
        return Result<FieldDataset>::failure("the interference factor is taken of scalar fields");
    const std::size_t n = first.tupleCount();
    std::vector<double> factor(n, 0.0);
    std::vector<std::uint8_t> valid(n, 1);
    bool anyInvalid = false;
    for (std::size_t t = 0; t < n; ++t) {
        std::complex<double> sum = 0.0;
        double powers = 0.0;
        bool ok = true;
        for (const FieldDataset* f : fields) {
            sum += f->value(0, t);
            powers += std::norm(f->value(0, t));
            ok = ok && f->valid(t);
        }
        if (!ok || !(powers > 0.0)) {
            valid[t] = 0;
            anyInvalid = true;
            continue;
        }
        factor[t] = std::norm(sum) / powers;
    }
    FieldDataset out;
    out.id = first.id + "/interference";
    out.name = "interference factor";
    out.geometry = first.geometry;
    out.association = first.association;
    out.metadata = derivedFrom(first, {first.metadata.quantity.id + ".interference", "interference factor of " + std::to_string(fields.size()) + " fields", "1"},
                               "interference factor |sum P_i|^2 / sum |P_i|^2: 1 none, above 1 constructive, below 1 destructive (0: complete cancellation)");
    out.metadata.time = {TimeKind::Static, 0.0, "", "", "", "the steady interference pattern at " + number(first.metadata.time.frequencyHz) + " Hz"};
    out.frames.push_back({0.0, {ValueView::own(factor)}});
    if (anyInvalid)
        out.mask = Mask{ValueView::own(valid), true, "no field there, or a field is masked"};
    if (Status s = out.validate(); !s)
        return Result<FieldDataset>::failure(s.message());
    return out;
}

Result<StandingWaveProfile> standingWave(const FieldDataset& d, const std::vector<Vec3>& path, double step)
{
    using R = Result<StandingWaveProfile>;
    if (Status s = harmonicScalar(d, "a standing-wave profile"); !s)
        return R::failure(s.message());
    if (d.layout.rank != 0)
        return R::failure("a standing-wave profile is taken of a scalar");
    if (path.size() < 2 || !(step > 0.0))
        return R::failure("a path of at least two points and a positive step");
    StandingWaveProfile p;
    p.unit = d.metadata.quantity.unit;
    double travelled = 0.0;
    for (std::size_t i = 0; i + 1 < path.size(); ++i) {
        const Vec3 a = path[i], b = path[i + 1];
        const double length = (b - a).norm();
        const int steps = std::max(1, static_cast<int>(std::ceil(length / step)));
        for (int k = 0; k <= steps; ++k) {
            if (i > 0 && k == 0)
                continue;
            const double f = static_cast<double>(k) / steps;
            const Vec3 x = a + f * (b - a);
            auto s = sampleAt(d, 0, x);
            if (!s)
                return R::failure(s.message());
            if (!s.value().valid)
                return R::failure("the path leaves the data (or crosses masked samples) at " + number(travelled + f * length) + " m");
            p.points.push_back(x);
            p.distance.push_back(travelled + f * length);
            p.magnitude.push_back(std::abs(s.value().values[0]));
        }
        travelled += length;
    }
    double lo = std::numeric_limits<double>::infinity(), hi = 0.0;
    for (std::size_t i = 0; i < p.magnitude.size(); ++i) {
        lo = std::min(lo, p.magnitude[i]);
        hi = std::max(hi, p.magnitude[i]);
        if (i > 0 && i + 1 < p.magnitude.size()) {
            if (p.magnitude[i] < p.magnitude[i - 1] && p.magnitude[i] <= p.magnitude[i + 1])
                p.nodes.push_back(p.distance[i]);
            if (p.magnitude[i] > p.magnitude[i - 1] && p.magnitude[i] >= p.magnitude[i + 1])
                p.antinodes.push_back(p.distance[i]);
        }
    }
    p.ratio = lo > 0.0 ? hi / lo : std::numeric_limits<double>::infinity();
    return p;
}

Result<FieldDataset> harmonicAnimation(const FieldDataset& d, int count)
{
    using R = Result<FieldDataset>;
    if (Status s = d.validate(); !s)
        return R::failure(s.message());
    if (d.metadata.time.kind != TimeKind::Harmonic)
        return R::failure("a phase animation needs harmonic phasors");
    if (count < 2)
        return R::failure("at least two phases per period");
    FieldDataset out;
    const double f = d.metadata.time.frequencyHz;
    for (int k = 0; k < count; ++k) {
        auto x = instantaneous(d, 2.0 * kPi * k / count);
        if (!x)
            return R::failure(x.message());
        if (k == 0) {
            out = x.value();
            out.frames.clear();
            out.metadata.time = {TimeKind::Series, 0.0, "", "", "omega t = 0 of the phasors (one period of " + number(1.0 / f) + " s)", ""};
            out.metadata.derivation.back() = "instantaneous value Re{X e^{j omega t}} at " + std::to_string(count) + " instants over one period";
            out.name = "animation of " + d.name;
        }
        out.frames.push_back({k / (count * f), x.value().frames[0].components});
    }
    if (Status s = out.validate(); !s)
        return R::failure(s.message());
    return out;
}

Result<FieldDataset> superposeInTime(const std::vector<const FieldDataset*>& fields, const std::vector<double>& times)
{
    using R = Result<FieldDataset>;
    if (fields.size() == 1) {
        if (!fields[0])
            return R::failure("a field is missing");
        if (Status s = harmonicScalar(*fields[0], "a superposition in time"); !s)
            return R::failure(s.message());
    } else if (Status s = sameKind(fields, false); !s) {
        return R::failure(s.message());
    }
    if (fields[0]->metadata.time.phaseConvention != "e^{+j omega t}")
        return R::failure("the superposition in time here uses the convention e^{+j omega t}");
    if (times.empty())
        return R::failure("no time");
    for (std::size_t i = 1; i < times.size(); ++i)
        if (!(times[i] > times[i - 1]))
            return R::failure("the times must increase strictly");
    const FieldDataset& first = *fields[0];
    const std::size_t n = first.tupleCount();
    const int components = first.layout.components();
    FieldDataset out;
    out.id = first.id + "/time";
    out.name = "superposition in time of " + std::to_string(fields.size()) + " component(s)";
    out.geometry = first.geometry;
    out.association = first.association;
    out.layout = first.layout;
    std::string frequencies;
    for (const FieldDataset* f : fields)
        frequencies += (frequencies.empty() ? "" : ", ") + number(f->metadata.time.frequencyHz) + " Hz";
    out.metadata = derivedFrom(first, {first.metadata.quantity.id + ".instantaneous", "instantaneous " + first.metadata.quantity.name, first.metadata.quantity.unit},
                               "sum of Re{P_i e^{j omega_i t}} over the components at " + frequencies + " (each from its own phasors)");
    out.metadata.time = {TimeKind::Series, 0.0, "", "", "t = 0 at the phase reference of every component", ""};
    std::vector<std::uint8_t> valid(n, 1);
    bool anyInvalid = false;
    for (double t : times) {
        FieldFrame frame;
        frame.time = t;
        for (int c = 0; c < components; ++c) {
            std::vector<double> v(n, 0.0);
            for (const FieldDataset* f : fields) {
                const std::complex<double> rotation = std::polar(1.0, 2.0 * kPi * f->metadata.time.frequencyHz * t);
                for (std::size_t i = 0; i < n; ++i) {
                    v[i] += (f->value(0, i, c) * rotation).real();
                    if (!f->valid(i)) {
                        valid[i] = 0;
                        anyInvalid = true;
                    }
                }
            }
            frame.components.push_back(ValueView::own(std::move(v)));
        }
        out.frames.push_back(std::move(frame));
    }
    if (anyInvalid)
        out.mask = Mask{ValueView::own(valid), true, "a component is masked there"};
    if (Status s = out.validate(); !s)
        return R::failure(s.message());
    return out;
}

Result<Legend> phaseMagnitudeLegend(const FieldDataset& d, const ColorScale& magnitude, const ColorMap& cyclic, double phaseOffset, bool opacityFromAmplitude)
{
    if (Status s = harmonicScalar(d, "a phase-and-magnitude view"); !s)
        return Result<Legend>::failure(s.message());
    if (d.layout.rank != 0)
        return Result<Legend>::failure("a phase-and-magnitude view is of a scalar: take a component first");
    if (cyclic.kind != ColorMapKind::Cyclic)
        return Result<Legend>::failure("the phase is drawn through a cyclic map");
    if (Status s = magnitude.validate(); !s)
        return Result<Legend>::failure(s.message());
    Legend l;
    l.title = "phase of " + d.metadata.quantity.name;
    l.unit = "rad";
    l.colorMap = cyclic.id;
    l.kind = ColorMapKind::Cyclic;
    l.minimum = -kPi;
    l.maximum = kPi;
    // The bar: the colour of phase phi at t = (phi + pi) / 2 pi, after the offset.
    const int samples = 64;
    for (int i = 0; i < samples; ++i) {
        const double phi = -kPi + 2.0 * kPi * i / (samples - 1);
        l.colors.push_back(cyclic.at((wrapPhase(phi + phaseOffset) + kPi) / (2.0 * kPi)));
    }
    const char* labels[5] = {"-pi", "-pi/2", "0", "pi/2", "pi"};
    for (int i = 0; i < 5; ++i)
        l.ticks.push_back({-kPi + i * kPi / 2.0, i / 4.0, labels[i]});
    const std::string unit = d.metadata.quantity.unit.empty() ? "" : " " + d.metadata.quantity.unit;
    l.notes.push_back("brightness: |" + d.metadata.quantity.name + "| from " + number(magnitude.minimum) + " (dark) to " + number(magnitude.maximum) + unit +
                      (magnitude.scaling == Scaling::Logarithmic ? " (logarithmic)" : ""));
    if (opacityFromAmplitude)
        l.notes.push_back("opacity follows the magnitude: small amplitudes fade out");
    else if (magnitude.opacity < 1.0)
        l.notes.push_back("drawn at " + number(magnitude.opacity * 100.0) + " % opacity");
    if (phaseOffset != 0.0)
        l.notes.push_back("phase reference shifted by " + number(phaseOffset) + " rad");
    l.notes.push_back("phasors " + d.metadata.time.phaseConvention + ", " + d.metadata.time.amplitude + " amplitude, at " + number(d.metadata.time.frequencyHz) + " Hz");
    if (d.mask)
        l.notes.push_back("not drawn where " + d.mask->reason);
    return l;
}

}  // namespace resonant::visualization
