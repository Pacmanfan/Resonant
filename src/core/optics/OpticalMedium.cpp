#include "optics/OpticalMedium.h"

#include "materials/Material.h"

#include <algorithm>
#include <cmath>

namespace resonant::optics {

namespace {
constexpr double kPi = 3.14159265358979323846;

double tableAt(const std::vector<std::pair<double, double>>& t, double f, double fallback)
{
    if (t.empty())
        return fallback;
    if (f <= t.front().first)
        return t.front().second;
    if (f >= t.back().first)
        return t.back().second;
    const auto hi = std::lower_bound(t.begin(), t.end(), f, [](const auto& row, double v) { return row.first < v; });
    const auto lo = hi - 1;
    const double s = (f - lo->first) / (hi->first - lo->first);
    return lo->second + s * (hi->second - lo->second);
}
}  // namespace

OpticalMedium OpticalMedium::vacuum()
{
    return OpticalMedium();
}

OpticalMedium OpticalMedium::constant(std::string id, double n, double k)
{
    OpticalMedium m;
    m.id_ = id;
    m.name_ = std::move(id);
    m.origin_ = "constant";
    m.n_ = n;
    m.k_ = k;
    return m;
}

Result<OpticalMedium> OpticalMedium::fromReference(std::string_view referenceId)
{
    const ReferenceOpticalMaterial* r = findReferenceOpticalMaterial(referenceId);
    if (!r)
        return Result<OpticalMedium>::failure("the optical catalogue has no material '" + std::string(referenceId) + "'");
    OpticalMedium m;
    m.id_ = r->id;
    m.name_ = r->name;
    m.origin_ = "reference catalogue";
    m.source_ = r->source + " (" + r->dataset + "; " + r->conditions + ")";
    m.minWavelength_ = r->model.minWavelength;
    m.maxWavelength_ = r->model.maxWavelength;
    m.model_ = r->model;
    return m;
}

Result<OpticalMedium> OpticalMedium::fromMaterial(const Material& material)
{
    const PropertyValue* n = material.property(PhysicsDomain::Optical, "refractiveIndex");
    if (!n)
        return Result<OpticalMedium>::failure("the material '" + material.name() + "' has no optical refractive index");
    const PropertyValue* k = material.property(PhysicsDomain::Optical, "extinctionCoefficient");
    OpticalMedium m;
    m.id_ = material.id().str();
    m.name_ = material.name();
    m.origin_ = "library material";
    m.source_ = n->source;
    m.n_ = n->value;
    m.k_ = k ? k->value : 0.0;
    for (const auto& s : n->frequencyTable)
        m.nTable_.push_back({s.frequencyHz, s.value});
    if (k)
        for (const auto& s : k->frequencyTable)
            m.kTable_.push_back({s.frequencyHz, s.value});
    if (n->validity.minFrequencyHz && n->validity.maxFrequencyHz) {
        m.minWavelength_ = kSpeedOfLight / *n->validity.maxFrequencyHz;
        m.maxWavelength_ = kSpeedOfLight / *n->validity.minFrequencyHz;
    } else if (!m.nTable_.empty()) {
        m.minWavelength_ = kSpeedOfLight / m.nTable_.back().first;
        m.maxWavelength_ = kSpeedOfLight / m.nTable_.front().first;
    }
    return m;
}

std::complex<double> OpticalMedium::index(double wavelength) const
{
    if (model_)
        return model_->index(wavelength);
    if (nTable_.empty() && kTable_.empty())
        return {n_, k_};
    const double f = kSpeedOfLight / wavelength;
    return {tableAt(nTable_, f, n_), tableAt(kTable_, f, k_)};
}

double OpticalMedium::absorptionCoefficient(double wavelength) const
{
    return 4.0 * kPi * std::max(index(wavelength).imag(), 0.0) / wavelength;
}

bool OpticalMedium::opaque(double wavelength) const
{
    return absorptionCoefficient(wavelength) > 1e6;
}

nlohmann::json OpticalMedium::describe(double wavelength) const
{
    const auto idx = index(wavelength);
    return {{"id", id_},     {"name", name_},       {"origin", origin_},    {"source", source_},
            {"n", idx.real()}, {"k", idx.imag()},  {"wavelength", wavelength}, {"inRange", inRange(wavelength)},
            {"validWavelengths", {minWavelength_, maxWavelength_}}};
}

}  // namespace resonant::optics
