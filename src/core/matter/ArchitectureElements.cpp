#include "matter/ArchitectureElements.h"

#include "matter/Families.h"
#include "project/Project.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <numbers>
#include <set>

namespace resonant::matter {

using nlohmann::json;

namespace {

bool contains(const std::vector<std::string>& v, const std::string& s)
{
    return std::find(v.begin(), v.end(), s) != v.end();
}

std::string number(double v)
{
    char buffer[40];
    std::snprintf(buffer, sizeof buffer, "%.6g", v);
    return buffer;
}

const SourcedValue* dimension(const Feature& f, const std::string& key)
{
    auto it = f.dimensions.find(key);
    return it == f.dimensions.end() ? nullptr : &it->second;
}

}  // namespace

const std::vector<FeatureKind>& featureKinds()
{
    static const std::vector<std::string> bodies{"sphere", "ellipsoid", "cylinder", "box", "custom"};
    static const std::vector<std::string> networks{"strut-network", "sheet-network", "custom"};
    static const std::vector<FeatureKind> kinds{
        {"inclusion", "Inclusion", true, bodies, "bodies of another material inside the host region"},
        {"void", "Void", false, bodies, "empty bodies (pores) inside the host region; the substance is void"},
        {"channel", "Channel", false, {"cylinder", "box", "custom"}, "a passage through the host region, empty or holding a named fluid"},
        {"lattice", "Lattice", true, networks, "a network of struts or sheets filling the host region"},
        {"cellular", "Cellular zone", true, networks, "an open- or closed-cell zone of the host region"},
        {"resonator", "Embedded resonator", true, bodies, "a body meant to resonate inside the host; its resonance is computed by an analysis, not declared"},
        {"reinforcement", "Reinforcement", true, {"cylinder", "sphere", "ellipsoid", "box", "layer", "custom"}, "fibres, particles or plies that stiffen or strengthen the host"},
        {"coating", "Coating", true, {"layer"}, "a layer of another material on the host region's surface"},
    };
    return kinds;
}

const FeatureKind* findFeatureKind(const std::string& id)
{
    for (const auto& k : featureKinds())
        if (k.id == id)
            return &k;
    return nullptr;
}

const std::vector<FeatureShape>& featureShapes()
{
    static const std::vector<FeatureShape> shapes{
        {"sphere", "Sphere", {"radius"}, "4/3 pi r^3"},
        {"ellipsoid", "Ellipsoid", {"semiAxisA", "semiAxisB", "semiAxisC"}, "4/3 pi a b c"},
        {"cylinder", "Cylinder", {"radius", "length"}, "pi r^2 L"},
        {"box", "Box", {"length", "width", "height"}, "L W H"},
        {"strut-network", "Strut network", {"cellSize", "strutDiameter"}, ""},
        {"sheet-network", "Sheet network", {"cellSize", "wallThickness"}, ""},
        {"layer", "Layer", {"thickness"}, ""},
        {"custom", "Custom geometry", {}, ""},
    };
    return shapes;
}

const FeatureShape* findFeatureShape(const std::string& id)
{
    for (const auto& s : featureShapes())
        if (s.id == id)
            return &s;
    return nullptr;
}

const std::vector<std::string>& featureDistributions()
{
    static const std::vector<std::string> d{"unstated", "single", "periodic", "random", "aligned", "graded"};
    return d;
}

const std::vector<std::string>& revisionReasons()
{
    static const std::vector<std::string> r{"original", "edited", "alternative", "calibrated", "optimized", "derived", "as-built"};
    return r;
}

json conditionsJson(const Conditions& c)
{
    json j = json::object();
    if (c.temperature)
        j["temperature"] = *c.temperature;
    if (c.frequency)
        j["frequency"] = *c.frequency;
    if (!c.orientation.empty())
        j["orientation"] = c.orientation;
    if (!c.state.empty())
        j["state"] = c.state;
    return j;
}

Result<Conditions> conditionsFrom(const json& j)
{
    Conditions c;
    if (j.is_null())
        return c;
    if (!j.is_object())
        return Result<Conditions>::failure("the conditions of a value are an object {\"temperature\" (K), \"frequency\" (Hz), \"orientation\", \"state\"}");
    if (j.contains("temperature") && j["temperature"].is_number())
        c.temperature = j["temperature"].get<double>();
    if (j.contains("frequency") && j["frequency"].is_number())
        c.frequency = j["frequency"].get<double>();
    c.orientation = j.value("orientation", std::string());
    c.state = j.value("state", std::string());
    if (c.temperature && !(*c.temperature > 0.0))
        return Result<Conditions>::failure("a temperature that is not positive (K)");
    if (c.frequency && !(*c.frequency >= 0.0))
        return Result<Conditions>::failure("a negative frequency");
    return c;
}

json featureJson(const Feature& f)
{
    json dims = json::object();
    for (const auto& [key, v] : f.dimensions)
        dims[key] = v.toJson();
    json j{{"id", f.id},
           {"name", f.name},
           {"kind", f.kind},
           {"region", f.region},
           {"materialId", f.materialId},
           {"substance", f.substance},
           {"shape", f.shape},
           {"dimensions", dims},
           {"volumeFraction", f.volumeFraction ? f.volumeFraction->toJson() : json(nullptr)},
           {"count", f.count ? json(*f.count) : json(nullptr)},
           {"distribution", f.distribution},
           {"position", f.position},
           {"unitCell", f.unitCell},
           {"family", f.family},
           {"geometrySource", f.geometrySource},
           {"geometryRevision", f.geometryRevision},
           {"function", f.function},
           {"note", f.note}};
    if (f.orientation)
        j["orientation"] = {{"phi1", f.orientation->phi1}, {"Phi", f.orientation->Phi}, {"phi2", f.orientation->phi2}, {"frame", f.orientation->frame}};
    else
        j["orientation"] = nullptr;
    return j;
}

Result<Feature> featureFrom(const json& j)
{
    using R = Result<Feature>;
    if (!j.is_object())
        return R::failure("a feature is an object");
    Feature f;
    f.id = j.value("id", std::string());
    f.name = j.value("name", f.id);
    f.kind = j.value("kind", std::string());
    f.region = j.value("region", std::string());
    f.materialId = j.value("materialId", std::string());
    f.substance = j.value("substance", std::string());
    f.shape = j.value("shape", std::string());
    if (j.contains("dimensions") && j["dimensions"].is_object()) {
        const json dims = j["dimensions"];
        for (const auto& [key, value] : dims.items()) {
            auto v = SourcedValue::fromJson(value);
            if (!v)
                return R::failure("the dimension '" + key + "' of the feature '" + f.id + "': " + v.message());
            f.dimensions[key] = v.value();
        }
    }
    if (j.contains("volumeFraction") && !j["volumeFraction"].is_null()) {
        auto v = SourcedValue::fromJson(j["volumeFraction"]);
        if (!v)
            return R::failure("the volume fraction of the feature '" + f.id + "': " + v.message());
        f.volumeFraction = v.value();
    }
    if (j.contains("count") && j["count"].is_number())
        f.count = j["count"].get<double>();
    f.distribution = j.value("distribution", std::string("unstated"));
    if (j.contains("orientation") && j["orientation"].is_object()) {
        const json o = j["orientation"];
        Orientation orientation;
        orientation.phi1 = o.value("phi1", 0.0);
        orientation.Phi = o.value("Phi", 0.0);
        orientation.phi2 = o.value("phi2", 0.0);
        orientation.frame = o.value("frame", std::string("stack"));
        f.orientation = orientation;
    }
    f.position = j.contains("position") && j["position"].is_object() ? j["position"] : json::object();
    f.unitCell = j.value("unitCell", std::string());
    f.family = j.value("family", std::string());
    f.geometrySource = j.value("geometrySource", std::string());
    f.geometryRevision = j.value("geometryRevision", std::string());
    f.function = j.value("function", std::string());
    f.note = j.value("note", std::string());
    return f;
}

json revisionRecordJson(const RevisionRecord& r)
{
    return {{"revision", r.revision}, {"from", r.from}, {"reason", r.reason}, {"date", r.date}, {"basis", r.basis},
            {"evidence", r.evidence}, {"changes", r.changes}, {"note", r.note}};
}

RevisionRecord revisionRecordFrom(const json& j)
{
    RevisionRecord r;
    if (!j.is_object())
        return r;
    r.revision = j.value("revision", std::string());
    r.from = j.value("from", std::string());
    r.reason = j.value("reason", std::string());
    r.date = j.value("date", std::string());
    r.basis = j.value("basis", std::string());
    const json evidence = j.value("evidence", json::array());
    for (const json& e : evidence)
        if (e.is_string())
            r.evidence.push_back(e.get<std::string>());
    const json changes = j.value("changes", json::array());
    for (const json& c : changes)
        if (c.is_string())
            r.changes.push_back(c.get<std::string>());
    r.note = j.value("note", std::string());
    return r;
}

Result<double> bodyVolume(const Feature& f)
{
    using R = Result<double>;
    const FeatureShape* shape = findFeatureShape(f.shape);
    if (!shape)
        return R::failure("the feature '" + f.id + "' has no known shape");
    if (shape->volume.empty())
        return R::failure("a " + f.shape + " has no single body whose volume could be given");
    std::map<std::string, double> d;
    for (const auto& key : shape->dimensions) {
        const SourcedValue* v = dimension(f, key);
        if (!v || !(v->value > 0.0))
            return R::failure("the feature '" + f.id + "' states no positive " + key);
        d[key] = v->value;
    }
    const double pi = std::numbers::pi;
    if (f.shape == "sphere")
        return 4.0 / 3.0 * pi * d["radius"] * d["radius"] * d["radius"];
    if (f.shape == "ellipsoid")
        return 4.0 / 3.0 * pi * d["semiAxisA"] * d["semiAxisB"] * d["semiAxisC"];
    if (f.shape == "cylinder")
        return pi * d["radius"] * d["radius"] * d["length"];
    return d["length"] * d["width"] * d["height"];
}

std::optional<double> smallestDimension(const Feature& f)
{
    std::optional<double> smallest;
    for (const auto& [key, v] : f.dimensions) {
        if (!(v.value > 0.0) || key == "cellSize")
            continue;
        // A radius or a semi-axis is half the size across the body.
        const bool half = key == "radius" || key.rfind("semiAxis", 0) == 0;
        const double size = half ? 2.0 * v.value : v.value;
        if (!smallest || size < *smallest)
            smallest = size;
    }
    return smallest;
}

std::optional<double> regionVolume(const Architecture& a, const std::string& regionId)
{
    const FunctionalRegion* r = a.region(regionId);
    if (!r)
        return std::nullopt;
    if (r->extent == "subvolume") {
        const json mn = r->subvolume.value("min", json::array()), mx = r->subvolume.value("max", json::array());
        if (!mn.is_array() || !mx.is_array() || mn.size() != 3 || mx.size() != 3)
            return std::nullopt;
        double v = 1.0;
        for (size_t k = 0; k < 3; ++k) {
            if (!mn[k].is_number() || !mx[k].is_number())
                return std::nullopt;
            v *= mx[k].get<double>() - mn[k].get<double>();
        }
        return v > 0.0 ? std::optional<double>(v) : std::nullopt;
    }
    for (const auto& s : a.stacks) {
        const int layer = s.layerOf(regionId);
        if (layer < 0 || !(s.length > 0.0) || !(s.width > 0.0))
            continue;
        double thickness = 0.0;
        for (const auto& l : s.layers)
            if (l.region == regionId)
                thickness += l.thickness;
        if (thickness > 0.0)
            return s.length * s.width * thickness;
    }
    return std::nullopt;
}

FeatureFraction featureFraction(const Architecture& a, const Feature& f)
{
    FeatureFraction out;
    if (f.volumeFraction) {
        out.value = f.volumeFraction->value;
        out.basis = "stated";
        out.note = "the feature's own volume fraction (" + f.volumeFraction->provenance + ")";
        return out;
    }
    // A lattice or a cellular zone of a family fills its host region with its relative density.
    if (!f.family.empty()) {
        auto density = familyDensityOf(f);
        if (density) {
            out.value = density.value().value;
            out.basis = "family";
            out.note = "the relative density of the " + f.family + " family, " + density.value().method;
        } else {
            out.note = density.message();
        }
        return out;
    }
    auto body = bodyVolume(f);
    const auto host = regionVolume(a, f.region);
    if (body && f.count && host) {
        out.value = *f.count * body.value() / *host;
        out.basis = "computed";
        out.note = number(*f.count) + " bodies of " + number(body.value()) + " m^3 in a host region of " + number(*host) + " m^3";
        return out;
    }
    if (!body)
        out.note = body.message();
    else if (!f.count)
        out.note = "the number of bodies is not stated";
    else
        out.note = "the host region's volume is not given by its extent";
    return out;
}

void validateFeatures(const Architecture& a, const Project* project, std::vector<Issue>& out)
{
    auto error = [&](const std::string& code, const std::string& element, const std::string& message) { out.push_back({"error", code, element, message}); };
    auto warning = [&](const std::string& code, const std::string& element, const std::string& message) { out.push_back({"warning", code, element, message}); };
    std::set<std::string> ids;
    std::map<std::string, double> fractionOf;
    std::map<std::string, double> voidOf;
    for (const auto& f : a.features) {
        if (f.id.empty())
            error("missing-id", "feature", "a feature needs an id");
        else if (!ids.insert(f.id).second)
            error("duplicate-id", f.id, "the feature id '" + f.id + "' is used twice");
        const FeatureKind* kind = findFeatureKind(f.kind);
        if (!kind) {
            error("unknown-feature-kind", f.id, "'" + f.kind + "' is not a kind of feature");
            continue;
        }
        if (!a.region(f.region))
            error("unknown-region", f.id, "the feature '" + f.id + "' lies in the region '" + f.region + "', which the architecture does not define");
        // The material assignment.
        if (f.kind == "void") {
            if (!f.materialId.empty() || (!f.substance.empty() && f.substance != "void"))
                error("void-with-material", f.id, "the void '" + f.id + "' is assigned a material: a filled body is an inclusion");
        } else if (f.materialId.empty() && f.substance.empty()) {
            if (kind->needsMaterial)
                error("feature-without-material", f.id, "the " + f.kind + " '" + f.id + "' names neither a library material nor a substance");
            else
                out.push_back({"info", "empty-channel", f.id, "the channel '" + f.id + "' names no fluid: it is treated as empty"});
        }
        if (!f.materialId.empty() && project && !project->materials.find(Id(f.materialId)))
            error("unknown-material", f.id, "the library has no material '" + f.materialId + "'");
        // The physical definition.
        const FeatureShape* shape = findFeatureShape(f.shape);
        if (!shape) {
            error("unknown-feature-shape", f.id, "'" + f.shape + "' is not a shape of a feature");
        } else {
            if (!contains(kind->shapes, f.shape))
                error("shape-not-of-kind", f.id, "a " + f.kind + " is not a " + f.shape);
            for (const auto& key : shape->dimensions) {
                const SourcedValue* v = dimension(f, key);
                if (!v)
                    error("feature-without-dimension", f.id, "the " + f.shape + " '" + f.id + "' states no " + key);
            }
            if (f.shape == "custom" && f.unitCell.empty() && f.geometrySource.empty())
                error("feature-without-definition", f.id,
                      "the custom feature '" + f.id + "' names neither the unit cell nor the geometry that defines it");
            if (f.shape == "strut-network" || f.shape == "sheet-network") {
                const SourcedValue* cell = dimension(f, "cellSize");
                const SourcedValue* wall = dimension(f, f.shape == "strut-network" ? "strutDiameter" : "wallThickness");
                if (cell && wall && wall->value >= cell->value)
                    error("bad-dimension", f.id, "the struts or walls of '" + f.id + "' are not thinner than its cell");
            }
        }
        if (!f.family.empty() && findFamily(f.family))
            if (auto parameters = familyParametersOf(f); !parameters)
                error("family-does-not-fit", f.id, parameters.message());
        for (const auto& [key, v] : f.dimensions) {
            if (!(v.value > 0.0))
                error("bad-dimension", f.id, "the " + key + " of '" + f.id + "' is not positive");
            if (!v.unit.empty() && v.unit != "m")
                error("bad-unit", f.id, "the " + key + " of '" + f.id + "' is in '" + v.unit + "': dimensions are in m");
        }
        if (!contains(featureDistributions(), f.distribution))
            error("unknown-distribution", f.id, "'" + f.distribution + "' is not a distribution of features");
        if (f.count && !(*f.count > 0.0))
            error("bad-count", f.id, "the number of bodies of '" + f.id + "' is not positive");
        if (f.volumeFraction && !(f.volumeFraction->value > 0.0 && f.volumeFraction->value <= 1.0))
            error("bad-fraction", f.id, "the volume fraction of '" + f.id + "' lies outside (0, 1]");
        const FeatureFraction fraction = featureFraction(a, f);
        if (fraction.value && f.kind != "coating") {
            if (fraction.basis == "computed" && *fraction.value > 1.0)
                error("feature-larger-than-host", f.id, "the bodies of '" + f.id + "' take " + number(*fraction.value) + " of their host region");
            fractionOf[f.region] += *fraction.value;
            if (f.kind == "void")
                voidOf[f.region] += *fraction.value;
        } else if (!fraction.value && f.kind != "coating") {
            out.push_back({"info", "fraction-unknown", f.id, "the volume fraction of '" + f.id + "' is unknown: " + fraction.note});
        }
    }
    for (const auto& [region, sum] : fractionOf)
        if (sum > 1.0 + 1e-9)
            error("features-exceed-host", region, "the features of '" + region + "' take " + number(sum) + " of it, more than the whole region");
    // A porosity stated on the microstructure and by the voids, differently.
    for (const auto& [region, porosity] : voidOf) {
        const FunctionalRegion* r = a.region(region);
        if (!r || !r->microstructure || !r->microstructure->porosity)
            continue;
        const SourcedValue& stated = *r->microstructure->porosity;
        const double tolerance = std::max(stated.uncertainty.value_or(0.0), 1e-6);
        if (std::abs(stated.value - porosity) > tolerance)
            warning("porosity-disagrees", region,
                    "the microstructure of '" + region + "' states a porosity of " + number(stated.value) + ", its voids take " + number(porosity));
    }
}

json elementsReport(const Architecture& a)
{
    json regions = json::array();
    for (const auto& r : a.regions) {
        json features = json::array();
        double taken = 0.0;
        bool complete = true;
        std::optional<double> smallest;
        for (const auto& f : a.features) {
            if (f.region != r.id)
                continue;
            const FeatureFraction fraction = featureFraction(a, f);
            const auto size = smallestDimension(f);
            if (size && (!smallest || *size < *smallest))
                smallest = size;
            if (f.kind != "coating") {
                if (fraction.value)
                    taken += *fraction.value;
                else
                    complete = false;
            }
            features.push_back({{"id", f.id},
                                {"kind", f.kind},
                                {"shape", f.shape},
                                {"material", f.kind == "void" ? std::string("void") : (f.materialId.empty() ? f.substance : f.materialId)},
                                {"volumeFraction", fraction.value ? json(*fraction.value) : json(nullptr)},
                                {"fractionBasis", fraction.basis},
                                {"fractionNote", fraction.note},
                                {"smallestDimension", size ? json(*size) : json(nullptr)},
                                {"definedBy", !f.unitCell.empty() ? "unit cell " + f.unitCell : (!f.geometrySource.empty() ? "geometry " + f.geometrySource : "shape and dimensions")}});
        }
        if (features.empty())
            continue;
        const auto volume = regionVolume(a, r.id);
        regions.push_back({{"region", r.id},
                           {"hostMaterial", r.materialId},
                           {"volume", volume ? json(*volume) : json(nullptr)},
                           {"features", features},
                           {"featureFraction", complete ? json(taken) : json(nullptr)},
                           {"hostFraction", complete ? json(1.0 - taken) : json(nullptr)},
                           {"smallestDimension", smallest ? json(*smallest) : json(nullptr)}});
    }
    return {{"architecture", a.id},
            {"regions", regions},
            {"featureCount", a.features.size()},
            {"note", "Geometry and material assignment only. A fraction is stated, computed from the bodies and the host volume, or unknown; "
                     "what the features do to a property is given by an analysis or a derivation, not by this report."}};
}

json propertyOrigins(const Architecture& a)
{
    json values = json::array();
    std::map<std::string, int> by;
    int unstated = 0, withoutUncertainty = 0;
    auto add = [&](const std::string& element, const std::string& kind, const std::string& key, const SourcedValue& v) {
        values.push_back({{"element", element},
                          {"kind", kind},
                          {"key", key},
                          {"value", v.value},
                          {"unit", v.unit},
                          {"provenance", v.provenance},
                          {"source", v.source},
                          {"uncertainty", v.uncertainty ? json(*v.uncertainty) : json(nullptr)},
                          {"conditions", conditionsJson(v.conditions)}});
        ++by[v.provenance];
        if (v.provenance == "unstated")
            ++unstated;
        if (!v.uncertainty)
            ++withoutUncertainty;
    };
    for (const auto& r : a.regions) {
        for (const auto& [key, v] : r.properties)
            add(r.id, "region", key, v);
        for (const auto& [kind, set] : r.anisotropic)
            for (const auto& [key, v] : set.values)
                add(r.id, "region", kind + "." + key, v);
        if (r.microstructure) {
            if (r.microstructure->grainSize)
                add(r.id, "microstructure", "grainSize", *r.microstructure->grainSize);
            if (r.microstructure->porosity)
                add(r.id, "microstructure", "porosity", *r.microstructure->porosity);
        }
    }
    for (const auto& i : a.interfaces) {
        for (const auto& m : i.models)
            for (const auto& [key, v] : m.parameters)
                add(i.id, "interface", m.kind + "." + key, v);
        if (i.adhesionEnergy)
            add(i.id, "interface", "adhesionEnergy", *i.adhesionEnergy);
        if (i.residualStress)
            add(i.id, "interface", "residualStress", *i.residualStress);
    }
    for (const auto& f : a.features) {
        for (const auto& [key, v] : f.dimensions)
            add(f.id, "feature", key, v);
        if (f.volumeFraction)
            add(f.id, "feature", "volumeFraction", *f.volumeFraction);
    }
    json fields = json::array();
    for (const auto& f : a.fields) {
        fields.push_back({{"field", f.id}, {"region", f.region}, {"property", f.property}, {"provenance", f.provenance}, {"realizable", f.realizable}});
        ++by[f.provenance];
        if (f.provenance == "unstated")
            ++unstated;
    }
    for (const auto& f : a.materialFields) {
        fields.push_back({{"field", f.id}, {"region", f.region}, {"property", f.property}, {"provenance", f.provenance}, {"source", f.source}});
        ++by[f.provenance];
        if (f.provenance == "unstated")
            ++unstated;
    }
    json counts = json::object();
    for (const auto& [provenance, n] : by)
        counts[provenance] = n;
    return {{"architecture", a.id},
            {"values", values},
            {"fields", fields},
            {"byProvenance", counts},
            {"unstated", unstated},
            {"withoutUncertainty", withoutUncertainty},
            {"note", "A value that states no provenance is listed as unstated; none is given one. Library materials keep their own provenance per property."}};
}

std::vector<std::string> describeChanges(const Architecture& before, const Architecture& after)
{
    static const std::set<std::string> identity{"id", "name", "parent", "history"};
    std::vector<std::string> out;
    const json a = before.toJson(), b = after.toJson();
    std::set<std::string> keys;
    for (const auto& [key, value] : a.items())
        keys.insert(key);
    for (const auto& [key, value] : b.items())
        keys.insert(key);
    for (const auto& key : keys) {
        if (identity.count(key))
            continue;
        const json va = a.value(key, json()), vb = b.value(key, json());
        if (va == vb)
            continue;
        const auto elements = [](const json& list) {
            std::map<std::string, json> byId;
            bool ok = list.is_array();
            if (ok)
                for (const json& e : list) {
                    if (!e.is_object() || !e.contains("id") || !e["id"].is_string()) {
                        ok = false;
                        break;
                    }
                    byId[e["id"].get<std::string>()] = e;
                }
            return std::make_pair(ok, byId);
        };
        const auto [okA, ea] = elements(va.is_null() ? json::array() : va);
        const auto [okB, eb] = elements(vb.is_null() ? json::array() : vb);
        if (!okA || !okB) {
            out.push_back(key + " changed");
            continue;
        }
        for (const auto& [id, e] : eb) {
            auto it = ea.find(id);
            if (it == ea.end()) {
                out.push_back(key + ": '" + id + "' added");
            } else if (it->second != e) {
                std::string members;
                for (const auto& [member, value] : e.items())
                    if (it->second.value(member, json()) != value)
                        members += (members.empty() ? "" : ", ") + member;
                for (const auto& [member, value] : it->second.items())
                    if (!e.contains(member))
                        members += (members.empty() ? "" : ", ") + member;
                out.push_back(key + ": '" + id + "' changed (" + members + ")");
            }
        }
        for (const auto& [id, e] : ea)
            if (!eb.count(id))
                out.push_back(key + ": '" + id + "' removed");
    }
    return out;
}

Result<Architecture> deriveRevision(const Architecture& source, Architecture changed, const RevisionRequest& request)
{
    using R = Result<Architecture>;
    if (request.newId.empty())
        return R::failure("a new revision needs an id of its own");
    if (request.newId == source.id)
        return R::failure("the revision cannot take the id of its source '" + source.id + "': the source is never overwritten");
    if (request.reason == "original" || !contains(revisionReasons(), request.reason))
        return R::failure("'" + request.reason + "' is not a reason for a revision (edited, alternative, calibrated, optimized, derived, as-built)");
    if ((request.reason == "calibrated" || request.reason == "optimized" || request.reason == "derived") && request.basis.empty())
        return R::failure("a " + request.reason + " revision names what it rests on (the calibration, the optimization run or the derivation)");
    const std::vector<std::string> changes = describeChanges(source, changed);
    if (changes.empty() && request.reason != "alternative")
        return R::failure("nothing differs from '" + source.id + "': there is no revision to record");
    changed.id = request.newId;
    changed.name = request.name.empty() ? source.name + " (" + request.reason + ")" : request.name;
    changed.parent = source.id;
    changed.history = source.history;
    if (changed.history.empty()) {
        RevisionRecord original;
        original.revision = revision(source);
        original.reason = "original";
        original.note = "the definition of '" + source.id + "' this lineage starts from";
        changed.history.push_back(original);
    }
    RevisionRecord record;
    record.revision = revision(changed);
    record.from = source.id + "@" + revision(source);
    record.reason = request.reason;
    record.date = request.date;
    record.basis = request.basis;
    record.evidence = request.evidence;
    record.changes = changes;
    record.note = request.note;
    changed.history.push_back(record);
    return changed;
}

}  // namespace resonant::matter
