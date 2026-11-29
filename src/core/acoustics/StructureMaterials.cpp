#include "acoustics/StructureMaterials.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace resonant::acoustics {

namespace {
// Higher: less certain. The view reports the least certain origin among its values.
int rank(Provenance p)
{
    switch (p) {
    case Provenance::Measured: return 0;
    case Provenance::ManufacturerSupplied: return 1;
    case Provenance::Database: return 2;
    case Provenance::LiteratureDerived: return 3;
    case Provenance::Fitted: return 4;
    case Provenance::Computed: return 5;
    case Provenance::Homogenized: return 6;
    case Provenance::Theoretical: return 7;
    case Provenance::Surrogate: return 8;
    case Provenance::Illustrative: return 9;
    }
    return 9;
}

bool outside(const ValidityRange& v, double f)
{
    return f > 0.0 && ((v.minFrequencyHz && f < *v.minFrequencyHz) || (v.maxFrequencyHz && f > *v.maxFrequencyHz));
}
}  // namespace

std::optional<double> StructureMaterial::impedanceUncertainty() const
{
    if (!densityUncertainty || !soundSpeedUncertainty)
        return std::nullopt;
    return impedance() * std::hypot(*densityUncertainty / density, *soundSpeedUncertainty / soundSpeed);
}

std::optional<double> StructureMaterial::bulkModulusUncertainty() const
{
    if (!densityUncertainty || !soundSpeedUncertainty)
        return std::nullopt;
    return bulkModulus() * std::hypot(*densityUncertainty / density, 2.0 * *soundSpeedUncertainty / soundSpeed);
}

nlohmann::json StructureMaterial::toJson() const
{
    nlohmann::json j{{"id", id}, {"name", name}, {"density", density}, {"soundSpeed", soundSpeed}, {"attenuation", attenuation},
                     {"impedance", impedance()}, {"bulkModulus", bulkModulus()}, {"frequencyHz", frequencyHz},
                     {"provenance", std::string(toString(provenance))}, {"sources", sources}, {"frequencyDependent", frequencyDependent},
                     {"outsideValidity", outsideValidity}, {"anisotropic", false}, {"notes", notes}};
    nlohmann::json by = nlohmann::json::object();
    for (const auto& [key, p] : provenanceByProperty)
        by[key] = std::string(toString(p));
    j["provenanceByProperty"] = by;
    nlohmann::json u = nlohmann::json::object();
    if (densityUncertainty) u["density"] = *densityUncertainty;
    if (soundSpeedUncertainty) u["soundSpeed"] = *soundSpeedUncertainty;
    if (attenuationUncertainty) u["attenuation"] = *attenuationUncertainty;
    if (auto z = impedanceUncertainty()) u["impedance"] = *z;
    if (auto k = bulkModulusUncertainty()) u["bulkModulus"] = *k;
    j["uncertainty"] = u;
    return j;
}

const StructureMaterial* StructureMaterials::find(std::string_view id) const
{
    const auto it = byId.find(id);
    return it == byId.end() ? nullptr : &it->second;
}

nlohmann::json StructureMaterials::toJson() const
{
    nlohmann::json ms = nlohmann::json::array();
    for (const auto& [id, m] : byId)
        ms.push_back(m.toJson());
    nlohmann::json us = nlohmann::json::array();
    for (const MaterialUse& u : uses)
        us.push_back({{"material", u.materialId}, {"level", u.level}, {"target", u.target}, {"cells", u.cells}});
    return {{"materials", ms}, {"uses", us}, {"notes", notes}};
}

const Material* findStructureMaterial(const MaterialLibrary& library, std::string_view reference)
{
    if (reference.empty())
        return nullptr;
    if (const Material* m = library.find(Id(std::string(reference))))
        return m;
    return library.findByName(reference);
}

Result<StructureMaterial> acousticStructureMaterial(const Material& material, double frequencyHz)
{
    using R = Result<StructureMaterial>;
    const PropertyValue* density = material.property(PhysicsDomain::Acoustic, "density");
    const PropertyValue* speed = material.property(PhysicsDomain::Acoustic, "soundSpeed");
    const PropertyValue* attenuation = material.property(PhysicsDomain::Acoustic, "attenuation");
    if (!density || !speed)
        return R::failure("the material '" + material.name() + "' has no acoustic density and speed of sound");
    StructureMaterial m;
    m.id = material.id().str();
    m.name = material.name();
    m.frequencyHz = frequencyHz;
    int worst = -1;
    const auto take = [&](const char* key, const PropertyValue& v, double& value, std::optional<double>& uncertainty) {
        value = frequencyHz > 0.0 ? v.valueAt(frequencyHz) : v.value;
        uncertainty = v.uncertainty;
        m.provenanceByProperty[key] = v.provenance;
        if (rank(v.provenance) > worst) {
            worst = rank(v.provenance);
            m.provenance = v.provenance;
        }
        if (!v.source.empty() && std::find(m.sources.begin(), m.sources.end(), v.source) == m.sources.end())
            m.sources.push_back(v.source);
        if (!v.frequencyTable.empty()) {
            m.frequencyDependent = true;
            if (frequencyHz > 0.0 && (frequencyHz < v.frequencyTable.front().frequencyHz || frequencyHz > v.frequencyTable.back().frequencyHz))
                m.notes.push_back(std::string(key) + ": " + std::to_string(frequencyHz) + " Hz lies outside its frequency table; the nearest end is used");
        }
        if (outside(v.validity, frequencyHz)) {
            m.outsideValidity = true;
            m.notes.push_back(std::string(key) + ": " + std::to_string(frequencyHz) + " Hz lies outside the range the value is stated for");
        }
    };
    take("density", *density, m.density, m.densityUncertainty);
    take("soundSpeed", *speed, m.soundSpeed, m.soundSpeedUncertainty);
    if (attenuation)
        take("attenuation", *attenuation, m.attenuation, m.attenuationUncertainty);
    if (!(m.density > 0.0) || !(m.soundSpeed > 0.0) || m.attenuation < 0.0)
        return R::failure("the material '" + material.name() + "' has no usable acoustic values at " + std::to_string(frequencyHz) + " Hz");
    if (m.frequencyDependent)
        m.notes.push_back(frequencyHz > 0.0 ? "frequency-dependent: read at " + std::to_string(frequencyHz) +
                                                  " Hz; a time-domain run uses this one value at every frequency of its signal"
                                            : "frequency-dependent: the nominal values are used");
    return m;
}

Result<StructureMaterials> resolveStructureMaterials(const MaterialLibrary& library, const metastructure::ResolvedAssembly& structure, double frequencyHz)
{
    using R = Result<StructureMaterials>;
    using namespace metastructure;
    StructureMaterials out;
    std::map<std::tuple<std::string, std::string, std::string>, size_t> uses;  // material, level, target -> cells
    std::set<std::string> interfaceMaterials;
    std::string failure;
    const auto need = [&](const std::string& reference, const std::string& where) {
        if (out.byId.contains(reference) || !failure.empty())
            return;
        const Material* m = findStructureMaterial(library, reference);
        if (!m) {
            failure = "the material '" + reference + "' (" + where + ") is not in the project's library";
            return;
        }
        auto view = acousticStructureMaterial(*m, frequencyHz);
        if (!view) {
            failure = view.message() + " (" + where + ")";
            return;
        }
        view.value().id = reference;
        out.byId.emplace(reference, std::move(view.value()));
    };
    bool treated = false;
    const auto visit = [&](const UnitCell& cell, const std::string& where) {
        if (cell.matrixMaterialId.empty()) {
            if (failure.empty())
                failure = "the " + where + " has no background material";
            return;
        }
        need(cell.matrixMaterialId, "background of the " + where);
        ++uses[{cell.matrixMaterialId, "cell", ""}];
        for (const CellRegion& r : cell.regions) {
            if (r.treatment != "material") {
                treated = true;
                continue;
            }
            if (r.materialId.empty()) {
                if (failure.empty())
                    failure = "the region '" + r.id + "' of the " + where + " has no material; a void needs a material (the fluid that fills it) "
                              "or a rigid or pressure-release treatment";
                continue;
            }
            need(r.materialId, "region '" + r.id + "' of the " + where);
            const char* level = r.role == RegionRole::Inclusion || r.role == RegionRole::Resonator ? "inclusion" : r.role == RegionRole::Layer ? "layer" : "region";
            ++uses[{r.materialId, level, r.id}];
        }
        for (const CellInterface& i : cell.interfaces)
            if (!i.materialId.empty()) {
                need(i.materialId, "interface '" + i.id + "' of the " + where);
                ++uses[{i.materialId, "interface", i.id}];
                interfaceMaterials.insert(i.materialId);
            }
    };
    const auto counts = structure.counts();
    for (int k = 0; k < counts[2]; ++k)
        for (int j = 0; j < counts[1]; ++j)
            for (int i = 0; i < counts[0]; ++i)
                visit(structure.cell(i, j, k), "cell (" + std::to_string(i) + ", " + std::to_string(j) + ", " + std::to_string(k) + ")");
    for (const PlacedCell& p : structure.placed())
        visit(p.cell, "placed cell '" + p.cell.id + "'");
    if (!failure.empty())
        return R::failure(failure);
    for (const auto& [key, cells] : uses)
        out.uses.push_back({std::get<0>(key), std::get<1>(key), std::get<2>(key), cells});
    out.notes.push_back("acoustic properties are isotropic scalars (density, speed of sound, attenuation): an anisotropic material is not represented");
    bool dependent = false, outsideValidity = false;
    for (const auto& [id, m] : out.byId) {
        dependent = dependent || m.frequencyDependent;
        outsideValidity = outsideValidity || m.outsideValidity;
    }
    if (dependent)
        out.notes.push_back("frequency-dependent values are read at one frequency; dispersion within a run's bandwidth is not modeled");
    if (outsideValidity)
        out.notes.push_back("at least one value is used outside the frequency range it is stated for");
    if (!interfaceMaterials.empty())
        out.notes.push_back("interface materials are listed for traceability; the acoustic solvers apply continuity of pressure and normal "
                            "velocity at interfaces and do not model an interface layer");
    if (treated)
        out.notes.push_back("regions treated as rigid or pressure-release carry no material properties");
    return out;
}

}  // namespace resonant::acoustics
