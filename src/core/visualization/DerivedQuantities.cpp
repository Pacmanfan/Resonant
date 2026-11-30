#include "visualization/DerivedQuantities.h"

#include "foundation/Dimensions.h"

#include <Eigen/Eigenvalues>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <optional>
#include <utility>

namespace resonant::visualization {

namespace {

using Values = std::array<std::complex<double>, 9>;

bool singlePrecision(const FieldDataset& d)
{
    for (const FieldFrame& f : d.frames)
        for (const ValueView& v : f.components)
            if (v.type() == ScalarType::Float32 || v.type() == ScalarType::ComplexFloat32)
                return true;
    return false;
}

std::string number(double v)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.6g", v);
    return buffer;
}

struct Spec {
    QuantityInfo quantity;
    ComponentLayout layout = ComponentLayout::scalar();
    bool complex = false;
    std::string operation;
    std::optional<TimeInfo> time;
    std::string invalidReason;  // what a tuple the computation rejects means
};

template <typename T>
ValueView store(std::vector<std::complex<double>>& values, bool asComplex)
{
    if (asComplex) {
        std::vector<std::complex<T>> out(values.size());
        for (std::size_t i = 0; i < values.size(); ++i)
            out[i] = std::complex<T>(static_cast<T>(values[i].real()), static_cast<T>(values[i].imag()));
        return ValueView::own(std::move(out));
    }
    std::vector<T> out(values.size());
    for (std::size_t i = 0; i < values.size(); ++i)
        out[i] = static_cast<T>(values[i].real());
    return ValueView::own(std::move(out));
}

// A harmonic source becomes a static state of what the operation reads from its phasors.
TimeInfo staticOf(const TimeInfo& t, const std::string& what)
{
    TimeInfo s;
    s.kind = TimeKind::Static;
    s.meaning = what + " at " + number(t.frequencyHz) + " Hz (" + t.amplitude + " phasors, " + t.phaseConvention + ")";
    return s;
}

// compute(frame, tuple, out) fills layout.components() values and returns false where the
// derived value does not exist (masked).
template <typename F>
FieldDataset build(const FieldDataset& source, const Spec& spec, F&& compute)
{
    FieldDataset d;
    d.id = source.id.empty() ? std::string() : source.id + "/" + spec.quantity.id;
    d.name = spec.quantity.name + (source.name.empty() ? std::string() : " (" + source.name + ")");
    d.geometry = source.geometry;
    d.association = source.association;
    d.layout = spec.layout;
    d.complex = spec.complex;

    Metadata& m = d.metadata;
    m = source.metadata;
    if (m.derivation.empty())
        m.derivation.push_back("source: " + std::string(toString(source.metadata.provenance)) + " dataset '" + source.name + "' (" +
                               source.metadata.quantity.name + ", " + source.metadata.quantity.unit + ")");
    m.derivation.push_back(spec.operation);
    m.provenance = Provenance::Derived;
    m.quantity = spec.quantity;
    if (spec.time)
        m.time = *spec.time;
    std::string stated;
    for (const UncertaintyEntry& u : source.metadata.uncertainty)
        stated += (stated.empty() ? "" : "; ") + std::string(toString(u.category)) + ": " + u.description;
    std::string earlier;
    for (const Unknown& u : source.metadata.unknowns)
        if (u.fact == "uncertainty")
            earlier = u.reason;
    m.uncertainty.clear();
    m.declareUnknown("uncertainty", "not propagated through '" + spec.operation + "'" +
                                        (!stated.empty() ? " (the source stated " + stated + ")"
                                                         : !earlier.empty() ? " (the source's was unknown: " + earlier + ")" : std::string()));

    const std::size_t tuples = source.tupleCount();
    const int components = spec.layout.components();
    const bool single = singlePrecision(source);
    std::vector<std::uint8_t> validity(tuples, 1);
    bool rejected = false;
    for (std::size_t f = 0; f < source.frames.size(); ++f) {
        std::vector<std::vector<std::complex<double>>> values(static_cast<std::size_t>(components), std::vector<std::complex<double>>(tuples));
        Values out{};
        for (std::size_t t = 0; t < tuples; ++t) {
            out.fill(std::complex<double>(0.0, 0.0));
            if (!compute(f, t, out)) {
                validity[t] = 0;
                rejected = true;
                out.fill(std::complex<double>(0.0, 0.0));
            }
            for (int c = 0; c < components; ++c)
                values[static_cast<std::size_t>(c)][t] = out[static_cast<std::size_t>(c)];
        }
        FieldFrame frame;
        frame.time = source.frames[f].time;
        for (auto& v : values)
            frame.components.push_back(single ? store<float>(v, spec.complex) : store<double>(v, spec.complex));
        d.frames.push_back(std::move(frame));
    }
    if (rejected) {
        std::string reason = spec.invalidReason;
        if (source.mask) {
            for (std::size_t t = 0; t < tuples; ++t)
                validity[t] = validity[t] && source.mask->valid(t);
            reason = source.mask->reason + "; or " + reason;
        }
        d.mask = Mask{ValueView::own(std::move(validity)), true, reason};
    } else {
        d.mask = source.mask;
    }
    return d;
}

Status needsValid(const FieldDataset& source)
{
    if (Status s = source.validate(); !s)
        return Status::failure("cannot derive from an invalid dataset: " + s.message());
    return Status::success();
}

QuantityInfo derivedQuantity(const FieldDataset& s, const std::string& suffix, const std::string& name, const std::string& unit)
{
    return {s.metadata.quantity.id + "." + suffix, name + " of " + s.metadata.quantity.name, unit};
}

bool isStress(const std::string& unit)
{
    const auto pa = parseUnit("Pa");
    return pa.ok() && hasDimension(unit, pa.value().dimension);
}

// Eigen-decomposition of the real symmetric tensor at a tuple, values in descending order.
std::pair<Eigen::Vector3d, Eigen::Matrix3d> principal(const FieldDataset& s, std::size_t f, std::size_t t)
{
    const Eigen::Matrix3d m = s.tensor(f, t).real();
    Eigen::SelfAdjointEigenSolver<Eigen::Matrix3d> solver(m);
    // Ascending from the solver; reversed so index 0 is the largest.
    Eigen::Vector3d values = solver.eigenvalues().reverse();
    Eigen::Matrix3d vectors = solver.eigenvectors().rowwise().reverse();
    return {values, vectors};
}

Status needsRealSymmetricTensor(const FieldDataset& s, const char* what)
{
    if (s.layout.rank != 2 || !s.layout.symmetric)
        return Status::failure(std::string(what) + " needs a symmetric second-order tensor");
    if (s.complex)
        return Status::failure(std::string(what) + " of complex phasors is not defined: take the instantaneous value or the real part first");
    return Status::success();
}

}  // namespace

double wrapPhase(double radians)
{
    if (!std::isfinite(radians))
        return radians;
    double r = std::remainder(radians, 2.0 * kPi);  // [-pi, pi]
    if (r <= -kPi)
        r += 2.0 * kPi;
    return r;
}

std::vector<double> unwrapPhase(const std::vector<double>& wrapped)
{
    std::vector<double> out(wrapped.size());
    double offset = 0.0;
    for (std::size_t i = 0; i < wrapped.size(); ++i) {
        if (i > 0) {
            const double jump = wrapped[i] - wrapped[i - 1];
            if (jump > kPi)
                offset -= 2.0 * kPi * std::round(jump / (2.0 * kPi));
            else if (jump < -kPi)
                offset += 2.0 * kPi * std::round(-jump / (2.0 * kPi));
        }
        out[i] = wrapped[i] + offset;
    }
    return out;
}

Result<FieldDataset> magnitude(const FieldDataset& s)
{
    if (Status v = needsValid(s); !v)
        return Result<FieldDataset>::failure(v.message());
    if (s.layout.rank == 2)
        return Result<FieldDataset>::failure("the magnitude of a tensor is not one quantity: choose a named derivation (von Mises, a principal "
                                             "value, the trace) or a component");
    if (!s.categories.empty())
        return Result<FieldDataset>::failure("category indices have no magnitude");
    Spec spec;
    spec.quantity = derivedQuantity(s, "magnitude", "magnitude", s.metadata.quantity.unit);
    spec.operation = s.layout.rank == 0 ? "magnitude |x|"
                     : s.complex       ? "phasor norm sqrt(|x|^2 + |y|^2 + |z|^2) (not the largest instantaneous magnitude)"
                                       : "Euclidean norm sqrt(x^2 + y^2 + z^2)";
    if (s.metadata.time.kind == TimeKind::Harmonic)
        spec.time = staticOf(s.metadata.time, s.layout.rank == 0 ? "the amplitude" : "the phasor norm");
    const int n = s.layout.components();
    return build(s, spec, [&](std::size_t f, std::size_t t, Values& out) {
        double sum = 0.0;
        for (int c = 0; c < n; ++c)
            sum += std::norm(s.value(f, t, c));
        out[0] = std::sqrt(sum);
        return true;
    });
}

Result<FieldDataset> realPart(const FieldDataset& s)
{
    if (Status v = needsValid(s); !v)
        return Result<FieldDataset>::failure(v.message());
    if (!s.complex)
        return Result<FieldDataset>::failure("the dataset is real already");
    Spec spec;
    spec.quantity = derivedQuantity(s, "real", "real part", s.metadata.quantity.unit);
    spec.layout = s.layout;
    spec.operation = "real part Re{x}";
    if (s.metadata.time.kind == TimeKind::Harmonic)
        spec.time = staticOf(s.metadata.time, "the real part (the instantaneous value at omega t = 0)");
    const int n = s.layout.components();
    return build(s, spec, [&](std::size_t f, std::size_t t, Values& out) {
        for (int c = 0; c < n; ++c)
            out[static_cast<std::size_t>(c)] = s.value(f, t, c).real();
        return true;
    });
}

Result<FieldDataset> imaginaryPart(const FieldDataset& s)
{
    if (Status v = needsValid(s); !v)
        return Result<FieldDataset>::failure(v.message());
    if (!s.complex)
        return Result<FieldDataset>::failure("a real dataset has no imaginary part");
    Spec spec;
    spec.quantity = derivedQuantity(s, "imaginary", "imaginary part", s.metadata.quantity.unit);
    spec.layout = s.layout;
    spec.operation = "imaginary part Im{x}";
    if (s.metadata.time.kind == TimeKind::Harmonic)
        spec.time = staticOf(s.metadata.time, "the imaginary part");
    const int n = s.layout.components();
    return build(s, spec, [&](std::size_t f, std::size_t t, Values& out) {
        for (int c = 0; c < n; ++c)
            out[static_cast<std::size_t>(c)] = s.value(f, t, c).imag();
        return true;
    });
}

Result<FieldDataset> phase(const FieldDataset& s)
{
    if (Status v = needsValid(s); !v)
        return Result<FieldDataset>::failure(v.message());
    if (!s.complex)
        return Result<FieldDataset>::failure("a real dataset has a sign, not a phase");
    if (s.layout.rank != 0)
        return Result<FieldDataset>::failure("a vector or tensor has one phase per component: take a component first");
    Spec spec;
    spec.quantity = derivedQuantity(s, "phase", "phase", "rad");
    spec.operation = "phase arg x, wrapped to (-pi, pi]" +
                     (s.metadata.time.phaseConvention.empty() ? std::string() : " under the convention " + s.metadata.time.phaseConvention);
    spec.invalidReason = "zero amplitude: no phase";
    if (s.metadata.time.kind == TimeKind::Harmonic)
        spec.time = staticOf(s.metadata.time, "the phase");
    return build(s, spec, [&](std::size_t f, std::size_t t, Values& out) {
        const std::complex<double> x = s.value(f, t);
        if (x == std::complex<double>(0.0, 0.0))
            return false;
        out[0] = wrapPhase(std::arg(x));
        return true;
    });
}

Result<FieldDataset> instantaneous(const FieldDataset& s, double phaseRadians)
{
    if (Status v = needsValid(s); !v)
        return Result<FieldDataset>::failure(v.message());
    if (s.metadata.time.kind != TimeKind::Harmonic)
        return Result<FieldDataset>::failure("an instantaneous value at a phase needs harmonic phasors");
    if (s.metadata.time.phaseConvention != "e^{+j omega t}")
        return Result<FieldDataset>::failure("the phasors use the convention '" + s.metadata.time.phaseConvention +
                                             "'; the instantaneous value here is defined for e^{+j omega t}");
    Spec spec;
    spec.quantity = derivedQuantity(s, "instantaneous", "instantaneous value", s.metadata.quantity.unit);
    spec.layout = s.layout;
    spec.operation = "instantaneous value Re{X e^{j phi}} at omega t = phi = " + number(phaseRadians) + " rad";
    TimeInfo t;
    t.kind = TimeKind::Static;
    t.meaning = "the instantaneous state at omega t = " + number(phaseRadians) + " rad of the " + number(s.metadata.time.frequencyHz) + " Hz " +
                s.metadata.time.amplitude + " phasors";
    spec.time = t;
    const std::complex<double> rotation = std::polar(1.0, phaseRadians);
    const int n = s.layout.components();
    return build(s, spec, [&](std::size_t f, std::size_t tuple, Values& out) {
        for (int c = 0; c < n; ++c)
            out[static_cast<std::size_t>(c)] = (s.value(f, tuple, c) * rotation).real();
        return true;
    });
}

Result<FieldDataset> component(const FieldDataset& s, const std::string& label)
{
    if (Status v = needsValid(s); !v)
        return Result<FieldDataset>::failure(v.message());
    int index = -1;
    for (int c = 0; c < s.layout.components(); ++c)
        if (s.layout.labels[static_cast<std::size_t>(c)] == label)
            index = c;
    if (index < 0)
        return Result<FieldDataset>::failure("the dataset stores no component '" + label + "'");
    Spec spec;
    const bool shear = s.layout.rank == 2 && s.layout.engineeringShear && label.size() == 2 && label[0] != label[1];
    spec.quantity = derivedQuantity(s, label, std::string(shear ? "engineering shear component " : "component ") + label, s.metadata.quantity.unit);
    spec.complex = s.complex;
    spec.operation = "component " + label + " in the frame '" + s.metadata.frame + "'" + (shear ? " (engineering shear: twice the tensor component)" : "");
    return build(s, spec, [&](std::size_t f, std::size_t t, Values& out) {
        out[0] = s.value(f, t, index);
        return true;
    });
}

Result<FieldDataset> vonMises(const FieldDataset& s)
{
    if (Status v = needsValid(s); !v)
        return Result<FieldDataset>::failure(v.message());
    if (Status v = needsRealSymmetricTensor(s, "the von Mises equivalent"); !v)
        return Result<FieldDataset>::failure(v.message());
    if (!isStress(s.metadata.quantity.unit))
        return Result<FieldDataset>::failure("the von Mises equivalent here is the equivalent stress: '" + s.metadata.quantity.unit + "' is not a stress");
    Spec spec;
    spec.quantity = derivedQuantity(s, "von_mises", "von Mises equivalent", s.metadata.quantity.unit);
    spec.operation = "von Mises equivalent sqrt(((s1 - s2)^2 + (s2 - s3)^2 + (s3 - s1)^2) / 2 + 3 (s12^2 + s23^2 + s31^2))";
    return build(s, spec, [&](std::size_t f, std::size_t t, Values& out) {
        const Eigen::Matrix3d m = s.tensor(f, t).real();
        const double a = m(0, 0) - m(1, 1), b = m(1, 1) - m(2, 2), c = m(2, 2) - m(0, 0);
        out[0] = std::sqrt(0.5 * (a * a + b * b + c * c) + 3.0 * (m(0, 1) * m(0, 1) + m(1, 2) * m(1, 2) + m(2, 0) * m(2, 0)));
        return true;
    });
}

Result<FieldDataset> principalValue(const FieldDataset& s, int k)
{
    if (Status v = needsValid(s); !v)
        return Result<FieldDataset>::failure(v.message());
    if (Status v = needsRealSymmetricTensor(s, "a principal value"); !v)
        return Result<FieldDataset>::failure(v.message());
    if (k < 0 || k > 2)
        return Result<FieldDataset>::failure("the principal values are numbered 0 (largest) to 2 (smallest)");
    Spec spec;
    const std::string n = std::to_string(k + 1);
    spec.quantity = derivedQuantity(s, "principal_" + n, "principal value " + n + " (" + (k == 0 ? "largest" : k == 1 ? "middle" : "smallest") + ")",
                                    s.metadata.quantity.unit);
    spec.operation = "principal value " + n + " of " + std::string(s.layout.engineeringShear ? "the tensor strain (shear halved) " : "") +
                     "by symmetric eigen-decomposition, descending";
    return build(s, spec, [&](std::size_t f, std::size_t t, Values& out) {
        out[0] = principal(s, f, t).first(k);
        return true;
    });
}

Result<FieldDataset> principalDirection(const FieldDataset& s, int k)
{
    if (Status v = needsValid(s); !v)
        return Result<FieldDataset>::failure(v.message());
    if (Status v = needsRealSymmetricTensor(s, "a principal direction"); !v)
        return Result<FieldDataset>::failure(v.message());
    if (k < 0 || k > 2)
        return Result<FieldDataset>::failure("the principal directions are numbered 0 (largest value) to 2 (smallest)");
    Spec spec;
    const std::string n = std::to_string(k + 1);
    spec.quantity = derivedQuantity(s, "principal_direction_" + n, "principal direction " + n, "1");
    spec.layout = ComponentLayout::vector();
    spec.operation = "unit eigenvector of principal value " + n + " (its sign is arbitrary: an axis, not an arrow)";
    spec.invalidReason = "a repeated principal value: its direction is not unique";
    return build(s, spec, [&](std::size_t f, std::size_t t, Values& out) {
        const auto [values, vectors] = principal(s, f, t);
        const double scale = std::max(values.cwiseAbs().maxCoeff(), 1e-300);
        for (int j = 0; j < 3; ++j)
            if (j != k && std::abs(values(j) - values(k)) <= 1e-9 * scale)
                return false;
        for (int c = 0; c < 3; ++c)
            out[static_cast<std::size_t>(c)] = vectors(c, k);
        return true;
    });
}

Result<FieldDataset> trace(const FieldDataset& s)
{
    if (Status v = needsValid(s); !v)
        return Result<FieldDataset>::failure(v.message());
    if (s.layout.rank != 2)
        return Result<FieldDataset>::failure("the trace needs a second-order tensor");
    Spec spec;
    spec.quantity = derivedQuantity(s, "trace", "trace", s.metadata.quantity.unit);
    spec.complex = s.complex;
    spec.operation = "trace t_xx + t_yy + t_zz (invariant under rotation)";
    return build(s, spec, [&](std::size_t f, std::size_t t, Values& out) {
        out[0] = s.tensor(f, t).trace();
        return true;
    });
}

Result<FieldDataset> invariant(const FieldDataset& s, int k)
{
    if (Status v = needsValid(s); !v)
        return Result<FieldDataset>::failure(v.message());
    if (s.layout.rank != 2)
        return Result<FieldDataset>::failure("invariants belong to a second-order tensor");
    if (k < 1 || k > 3)
        return Result<FieldDataset>::failure("the invariants are I1, I2 and I3");
    const std::string& u = s.metadata.quantity.unit;
    const bool compound = u.find_first_of(" /*^(") != std::string::npos;
    std::string unit = u;
    if (k > 1)
        unit = u == "1" ? "1" : (compound ? "(" + u + ")" : u) + "^" + std::to_string(k);
    if (!unitIsValid(unit))
        return Result<FieldDataset>::failure("the unit of I" + std::to_string(k) + " ('" + unit + "') does not parse");
    Spec spec;
    spec.quantity = derivedQuantity(s, "I" + std::to_string(k), std::string(k == 1 ? "first" : k == 2 ? "second" : "third") + " invariant I" + std::to_string(k), unit);
    spec.complex = s.complex;
    spec.operation = k == 1 ? "first invariant I1 = tr T" : k == 2 ? "second invariant I2 = ((tr T)^2 - tr(T T)) / 2" : "third invariant I3 = det T";
    spec.operation += std::string(s.layout.engineeringShear ? " of the tensor strain (shear halved)" : "") + ", invariant under rotation";
    return build(s, spec, [&](std::size_t f, std::size_t t, Values& out) {
        const Eigen::Matrix3cd m = s.tensor(f, t);
        const std::complex<double> tr = m.trace();
        out[0] = k == 1 ? tr : k == 2 ? 0.5 * (tr * tr - (m * m).trace()) : m.determinant();
        return true;
    });
}

Result<FieldDataset> deviatorNorm(const FieldDataset& s)
{
    if (Status v = needsValid(s); !v)
        return Result<FieldDataset>::failure(v.message());
    if (Status v = needsRealSymmetricTensor(s, "the norm of the deviator"); !v)
        return Result<FieldDataset>::failure(v.message());
    Spec spec;
    spec.quantity = derivedQuantity(s, "deviator_norm", "norm of the deviator", s.metadata.quantity.unit);
    spec.operation = "|dev T| = sqrt(dev T : dev T), dev T = T - (tr T / 3) I";
    return build(s, spec, [&](std::size_t f, std::size_t t, Values& out) {
        Eigen::Matrix3d m = s.tensor(f, t).real();
        m.diagonal().array() -= m.trace() / 3.0;
        out[0] = std::sqrt((m.array() * m.array()).sum());
        return true;
    });
}

Result<FieldDataset> decibels(const FieldDataset& s, double reference, LevelKind kind)
{
    if (Status v = needsValid(s); !v)
        return Result<FieldDataset>::failure(v.message());
    if (s.layout.rank != 0)
        return Result<FieldDataset>::failure("a level is taken of a scalar: take the magnitude or a component first");
    if (!(reference > 0.0) || !std::isfinite(reference))
        return Result<FieldDataset>::failure("a level needs a positive reference value");
    if (s.metadata.quantity.unit == "dB")
        return Result<FieldDataset>::failure("the dataset is a level already");
    if (kind == LevelKind::Power && s.complex)
        return Result<FieldDataset>::failure("a power quantity is real: complex values are root-power (field) quantities");
    Spec spec;
    spec.quantity = {s.metadata.quantity.id + ".level", "level of " + s.metadata.quantity.name, "dB"};
    spec.operation = (kind == LevelKind::RootPower ? "level 20 log10(|x| / " : "level 10 log10(x / ") + number(reference) + " " + s.metadata.quantity.unit + ")";
    spec.invalidReason = kind == LevelKind::RootPower ? "zero amplitude: no level" : "zero or negative power: no level";
    if (s.metadata.time.kind == TimeKind::Harmonic)
        spec.time = staticOf(s.metadata.time, "the level of the amplitude");
    return build(s, spec, [&](std::size_t f, std::size_t t, Values& out) {
        if (kind == LevelKind::RootPower) {
            const double a = std::abs(s.value(f, t));
            if (!(a > 0.0))
                return false;
            out[0] = 20.0 * std::log10(a / reference);
        } else {
            const double p = s.real(f, t);
            if (!(p > 0.0))
                return false;
            out[0] = 10.0 * std::log10(p / reference);
        }
        return true;
    });
}

}  // namespace resonant::visualization
