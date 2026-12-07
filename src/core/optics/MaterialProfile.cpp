#include "optics/MaterialProfile.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace resonant::optics {

namespace {

using json = nlohmann::json;

const char* kHandbook = "a typical handbook value for the kind of material (an order of magnitude), not a measurement of a batch";

MaterialQuantity nominal(double value, const char* source = kHandbook)
{
    return MaterialQuantity{value, "nominal", source};
}

json quantityJson(const MaterialQuantity& q)
{
    json j = {{"basis", q.basis}};
    if (q.known())
        j["value"] = q.value;
    if (!q.source.empty())
        j["source"] = q.source;
    return j;
}

Result<MaterialQuantity> quantityFromJson(const json& j, const char* key)
{
    MaterialQuantity q;
    if (j.is_null())
        return q;
    if (!j.is_object())
        return Result<MaterialQuantity>::failure(std::string(key) + " is {value, basis, source}");
    q.basis = j.value("basis", std::string(j.contains("value") ? "nominal" : "unknown"));
    if (q.basis != "nominal" && q.basis != "manufacturer" && q.basis != "measured" && q.basis != "unknown")
        return Result<MaterialQuantity>::failure(std::string(key) + ": the basis is nominal, manufacturer, measured or unknown");
    if (q.known()) {
        if (!j.contains("value") || !j["value"].is_number())
            return Result<MaterialQuantity>::failure(std::string(key) + ": a known value needs its number");
        q.value = j["value"].get<double>();
        if (!std::isfinite(q.value))
            return Result<MaterialQuantity>::failure(std::string(key) + " must be finite");
    }
    q.source = j.value("source", std::string());
    return q;
}

const char* kindName(DispersionKind k)
{
    switch (k) {
    case DispersionKind::Constant:
        return "constant";
    case DispersionKind::Sellmeier1:
        return "sellmeier1";
    case DispersionKind::Sellmeier2:
        return "sellmeier2";
    case DispersionKind::Gas6:
        return "gas6";
    case DispersionKind::TabulatedNK:
        return "tabulated";
    }
    return "constant";
}

std::optional<DispersionKind> kindFrom(const std::string& s)
{
    for (DispersionKind k : {DispersionKind::Constant, DispersionKind::Sellmeier1, DispersionKind::Sellmeier2, DispersionKind::Gas6,
                             DispersionKind::TabulatedNK})
        if (s == kindName(k))
            return k;
    return std::nullopt;
}

struct Thermal {
    double conductivity, expansion, service, glass, density, heat;
};

MaterialProfile fromCatalogue(const char* reference, const char* category, Thermal t, std::vector<std::string> processes,
                              std::vector<std::string> roles)
{
    MaterialProfile m;
    const ReferenceOpticalMaterial* r = findReferenceOpticalMaterial(reference);
    m.id = reference;
    m.name = r ? r->name : reference;
    m.category = category;
    m.reference = reference;
    m.opticalSource = r ? r->source : std::string();
    m.conductivity = nominal(t.conductivity);
    m.expansion = nominal(t.expansion);
    if (t.service > 0.0)
        m.maxServiceTemperature = nominal(t.service);
    if (t.glass > 0.0)
        m.glassTransition = nominal(t.glass);
    m.density = nominal(t.density);
    m.specificHeat = nominal(t.heat);
    m.processes = std::move(processes);
    m.replicationRoles = std::move(roles);
    m.limitations = {"Generic profile: the optics are the catalogue's (cited); the thermal values are handbook orders of magnitude. "
                     "A batch's values are measured, and its processing values belong to the machine they were measured on."};
    return m;
}

MaterialProfile ownIndex(const char* id, const char* name, const char* category, double n, double lo, double hi, const char* indexSource,
                         Thermal t, std::vector<std::string> processes, std::vector<std::string> roles, double shrinkage,
                         std::vector<std::string> limitations)
{
    MaterialProfile m;
    m.id = id;
    m.name = name;
    m.category = category;
    DispersionModel d;
    d.kind = DispersionKind::Constant;
    d.coefficients = {n, 0.0};
    d.minWavelength = lo;
    d.maxWavelength = hi;
    m.dispersion = d;
    m.opticalSource = indexSource;
    m.conductivity = nominal(t.conductivity);
    m.expansion = nominal(t.expansion);
    if (t.service > 0.0)
        m.maxServiceTemperature = nominal(t.service);
    if (t.glass > 0.0)
        m.glassTransition = nominal(t.glass);
    m.density = nominal(t.density);
    m.specificHeat = nominal(t.heat);
    m.processes = std::move(processes);
    m.replicationRoles = std::move(roles);
    if (shrinkage > 0.0)
        m.cureShrinkage = nominal(shrinkage, "a typical linear cure shrinkage for the kind of resin, not a measurement of a batch");
    m.limitations = std::move(limitations);
    m.limitations.push_back("Not in the reference catalogue: its index is one nominal value (no dispersion, no absorption) until a "
                            "batch is measured.");
    return m;
}

}  // namespace

json MaterialProfile::toJson() const
{
    json j = {{"id", id},
              {"name", name},
              {"version", version},
              {"category", category},
              {"provenance", provenance},
              {"reference", reference},
              {"opticalSource", opticalSource},
              {"conductivity", quantityJson(conductivity)},
              {"expansion", quantityJson(expansion)},
              {"maxServiceTemperature", quantityJson(maxServiceTemperature)},
              {"glassTransition", quantityJson(glassTransition)},
              {"density", quantityJson(density)},
              {"specificHeat", quantityJson(specificHeat)},
              {"processes", processes},
              {"replicationRoles", replicationRoles},
              {"cureShrinkage", quantityJson(cureShrinkage)},
              {"processedOn", processedOn},
              {"ablationThreshold", quantityJson(ablationThreshold)},
              {"laserAbsorptance", quantityJson(laserAbsorptance)},
              {"limitations", limitations}};
    if (dispersion) {
        json nk = json::array();
        for (const auto& row : dispersion->nk)
            nk.push_back({row[0], row[1], row[2]});
        j["dispersion"] = {{"kind", kindName(dispersion->kind)},
                           {"coefficients", dispersion->coefficients},
                           {"nk", nk},
                           {"minWavelength", dispersion->minWavelength},
                           {"maxWavelength", dispersion->maxWavelength}};
    }
    return j;
}

Status validateMaterialProfile(const MaterialProfile& m)
{
    if (m.id.empty())
        return Status::failure("a material profile needs an id");
    if (m.provenance != "generic" && m.provenance != "manufacturer" && m.provenance != "measured")
        return Status::failure("a material's provenance is generic, manufacturer or measured");
    if (!m.reference.empty() && !findReferenceOpticalMaterial(m.reference))
        return Status::failure("the catalogue has no material '" + m.reference + "'");
    if (!m.reference.empty() && m.dispersion)
        return Status::failure("a material's optics are the catalogue's or its own, not both");
    if (m.dispersion) {
        const DispersionModel& d = *m.dispersion;
        if (d.kind == DispersionKind::TabulatedNK ? d.nk.size() < 2 : d.coefficients.empty())
            return Status::failure("an own dispersion needs its coefficients (or two rows of n and k)");
        if (!(d.maxWavelength > d.minWavelength) || d.minWavelength <= 0.0)
            return Status::failure("an own dispersion states the wavelength range it holds for");
        const double n = d.index(0.5 * (d.minWavelength + d.maxWavelength)).real();
        if (!(n >= 1.0 && n < 5.0) && m.category != "metal")
            return Status::failure("an own dispersion gives an index between 1 and 5 for a dielectric");
    }
    for (const MaterialQuantity* q : {&m.conductivity, &m.expansion, &m.maxServiceTemperature, &m.glassTransition, &m.density,
                                      &m.specificHeat, &m.ablationThreshold})
        if (q->known() && q->value < 0.0)
            return Status::failure("a material's physical values are not negative");
    if (m.cureShrinkage.known() && !(m.cureShrinkage.value >= 0.0 && m.cureShrinkage.value < 0.5))
        return Status::failure("a cure shrinkage lies in [0, 0.5)");
    if (m.laserAbsorptance.known() && !(m.laserAbsorptance.value >= 0.0 && m.laserAbsorptance.value <= 1.0))
        return Status::failure("an absorptance lies in [0, 1]");
    if ((m.ablationThreshold.basis == "measured" || m.laserAbsorptance.basis == "measured") && m.processedOn.empty())
        return Status::failure("measured processing values name the machine they were measured on (processedOn)");
    for (const std::string& r : m.replicationRoles)
        if (r != "master" && r != "mold" && r != "cast")
            return Status::failure("a replication role is master, mold or cast");
    return Status::success();
}

Result<MaterialProfile> materialProfileFromJson(const json& j)
{
    using R = Result<MaterialProfile>;
    if (!j.is_object())
        return R::failure("a material profile is a JSON object");
    MaterialProfile m;
    try {
        m.id = j.value("id", std::string());
        m.name = j.value("name", m.id);
        m.version = j.value("version", std::string("1"));
        m.category = j.value("category", std::string());
        m.provenance = j.value("provenance", std::string("generic"));
        m.reference = j.value("reference", std::string());
        m.opticalSource = j.value("opticalSource", std::string());
        m.processes = j.value("processes", std::vector<std::string>());
        m.replicationRoles = j.value("replicationRoles", std::vector<std::string>());
        m.processedOn = j.value("processedOn", std::string());
        m.limitations = j.value("limitations", std::vector<std::string>());
        struct Field {
            const char* key;
            MaterialQuantity* q;
        };
        for (const Field& f : {Field{"conductivity", &m.conductivity}, Field{"expansion", &m.expansion},
                               Field{"maxServiceTemperature", &m.maxServiceTemperature}, Field{"glassTransition", &m.glassTransition},
                               Field{"density", &m.density}, Field{"specificHeat", &m.specificHeat}, Field{"cureShrinkage", &m.cureShrinkage},
                               Field{"ablationThreshold", &m.ablationThreshold}, Field{"laserAbsorptance", &m.laserAbsorptance}}) {
            auto q = quantityFromJson(j.value(f.key, json()), f.key);
            if (!q)
                return R::failure(q.message());
            *f.q = q.value();
        }
        if (j.contains("dispersion") && !j["dispersion"].is_null()) {
            const json& d = j["dispersion"];
            DispersionModel model;
            const auto kind = kindFrom(d.value("kind", std::string("constant")));
            if (!kind)
                return R::failure("a dispersion's kind is constant, sellmeier1, sellmeier2, gas6 or tabulated");
            model.kind = *kind;
            model.coefficients = d.value("coefficients", std::vector<double>());
            for (const json& row : d.value("nk", json::array()))
                model.nk.push_back({row.at(0).get<double>(), row.at(1).get<double>(), row.at(2).get<double>()});
            model.minWavelength = d.value("minWavelength", 0.0);
            model.maxWavelength = d.value("maxWavelength", 0.0);
            m.dispersion = model;
        }
    } catch (const json::exception& e) {
        return R::failure(std::string("a material profile field has the wrong type: ") + e.what());
    }
    if (Status v = validateMaterialProfile(m); !v)
        return R::failure(v.message());
    return m;
}

const std::vector<MaterialProfile>& materialProfiles()
{
    static const std::vector<MaterialProfile> list = [] {
        std::vector<MaterialProfile> l;
        const std::vector<std::string> polymerLaser = {"uv-laser", "co2-laser", "ultrashort-laser", "diamond-turning"};
        l.push_back(fromCatalogue("pmma", "polymer", {0.19, 70e-6, 353.0, 378.0, 1180.0, 1420.0}, polymerLaser, {"master", "cast"}));
        l.push_back(fromCatalogue("polycarbonate", "polymer", {0.20, 65e-6, 388.0, 420.0, 1200.0, 1200.0}, {"uv-laser", "ultrashort-laser"},
                                  {"master", "cast"}));
        l.push_back(fromCatalogue("fused-silica", "glass", {1.38, 0.55e-6, 1273.0, 1473.0, 2200.0, 740.0},
                                  {"photolithography", "greyscale-lithography", "ultrashort-laser"}, {"master"}));
        l.push_back(fromCatalogue("n-bk7", "glass", {1.114, 7.1e-6, 0.0, 830.0, 2510.0, 858.0}, {"ultrashort-laser"}, {"master"}));
        l.push_back(fromCatalogue("borosilicate", "glass", {1.2, 3.25e-6, 723.0, 798.0, 2230.0, 830.0}, {"ultrashort-laser", "co2-laser"},
                                  {"master"}));
        l.push_back(fromCatalogue("stainless-steel", "metal", {16.2, 17.3e-6, 1073.0, 0.0, 8000.0, 500.0}, {"fiber-laser", "ultrashort-laser"},
                                  {"master", "mold"}));
        l.push_back(fromCatalogue("aluminium", "metal", {237.0, 23.1e-6, 573.0, 0.0, 2700.0, 897.0},
                                  {"fiber-laser", "ultrashort-laser", "diamond-turning"}, {"master", "mold"}));
        const char* typical = "a typical visible index for the kind of material (nominal), not a measurement of a batch";
        l.push_back(ownIndex("pdms", "PDMS silicone elastomer", "elastomer", 1.41, 400e-9, 1100e-9, typical,
                             {0.15, 310e-6, 473.0, 0.0, 1030.0, 1460.0}, {"replication-casting"}, {"mold", "cast"}, 0.01,
                             {"Flexible: demolds without draft; swells in some solvents."}));
        l.push_back(ownIndex("polyurethane-casting", "Polyurethane casting resin", "resin", 1.50, 400e-9, 1100e-9, typical,
                             {0.2, 100e-6, 353.0, 0.0, 1100.0, 1800.0}, {"replication-casting"}, {"cast"}, 0.005,
                             {"Optical clarity and yellowing differ between products: measure the batch."}));
        l.push_back(ownIndex("uv-curing-resin", "UV-curing resin (optical)", "resin", 1.52, 400e-9, 1100e-9, typical,
                             {0.2, 80e-6, 353.0, 0.0, 1150.0, 1500.0}, {"replication-casting"}, {"cast"}, 0.02,
                             {"Shrinks more in depth than across in thin layers."}));
        l.push_back(ownIndex("photopolymer-resin", "Generic photopolymer resin (MSLA, DLP)", "resin", 1.50, 400e-9, 1100e-9, typical,
                             {0.2, 80e-6, 333.0, 0.0, 1150.0, 1500.0}, {"resin-printing"}, {"master", "cast"}, 0.02,
                             {"A generic photopolymer resin is not an optical-grade material specification."}));
        return l;
    }();
    return list;
}

const MaterialProfile* findMaterialProfile(const std::vector<MaterialProfile>& list, const std::string& id)
{
    for (const MaterialProfile& m : list)
        if (m.id == id)
            return &m;
    return nullptr;
}

MaterialUse materialForDevice(const MaterialProfile& material, const std::string& device)
{
    MaterialUse u;
    u.material = material;
    const bool has = material.ablationThreshold.known() || material.laserAbsorptance.known();
    if (!has)
        return u;
    if (!material.processedOn.empty() && material.processedOn != device) {
        u.material.ablationThreshold = MaterialQuantity{};
        u.material.laserAbsorptance = MaterialQuantity{};
        u.statements.push_back("Its processing values (ablation threshold, absorptance) were measured on '" + material.processedOn +
                               "', not on '" + device + "': they are set aside (unknown) for this machine.");
    } else if (!material.processedOn.empty()) {
        u.statements.push_back("Its processing values were measured on this machine ('" + device + "').");
    }
    return u;
}

Result<std::complex<double>> materialIndex(const MaterialProfile& m, double wavelength)
{
    using R = Result<std::complex<double>>;
    if (!m.reference.empty()) {
        const ReferenceOpticalMaterial* r = findReferenceOpticalMaterial(m.reference);
        if (!r)
            return R::failure("the catalogue has no material '" + m.reference + "'");
        return r->model.index(wavelength);
    }
    if (m.dispersion)
        return m.dispersion->index(wavelength);
    return R::failure("the material '" + m.id + "' states no optics");
}

Result<OpticalMedium> materialMedium(const MaterialProfile& m, double wavelength, std::string* statement)
{
    using R = Result<OpticalMedium>;
    if (!m.reference.empty()) {
        if (statement)
            *statement = "the catalogue's " + m.reference + " (" + m.opticalSource + ")";
        return OpticalMedium::fromReference(m.reference);
    }
    if (!m.dispersion)
        return R::failure("the material '" + m.id + "' states no optics");
    const std::complex<double> n = m.dispersion->index(wavelength);
    if (statement) {
        char b[200];
        std::snprintf(b, sizeof b, "a constant medium n = %.4f + %.2gi at %.0f nm (its own dispersion, %s)", n.real(), n.imag(), wavelength * 1e9,
                      m.dispersion->kind == DispersionKind::Constant ? "a constant" : "evaluated at that wavelength");
        *statement = b;
    }
    return OpticalMedium::constant(m.id, n.real(), n.imag());
}

}  // namespace resonant::optics
