#include "visualization/DatasetJson.h"

#include <cmath>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string>

namespace resonant::visualization {

using nlohmann::json;

namespace {

// --- numbers and value views ---------------------------------------------------------------------

json number(double v)
{
    if (std::isnan(v))
        return "nan";
    if (std::isinf(v))
        return v > 0 ? "inf" : "-inf";
    return v;
}

double numberFrom(const json& v)
{
    if (v.is_string()) {
        const std::string s = v.get<std::string>();
        if (s == "nan")
            return std::numeric_limits<double>::quiet_NaN();
        if (s == "inf")
            return std::numeric_limits<double>::infinity();
        if (s == "-inf")
            return -std::numeric_limits<double>::infinity();
        throw std::runtime_error("'" + s + "' is not a number");
    }
    return v.get<double>();
}

json vec(const Vec3& v) { return json::array({number(v.x()), number(v.y()), number(v.z())}); }
Vec3 vecFrom(const json& v)
{
    if (!v.is_array() || v.size() != 3)
        throw std::runtime_error("a position is three numbers");
    return {numberFrom(v[0]), numberFrom(v[1]), numberFrom(v[2])};
}

json viewToJson(const ValueView& view)
{
    json values = json::array();
    for (std::size_t i = 0; i < view.size(); ++i) {
        if (view.complex()) {
            const std::complex<double> c = view.value(i);
            values.push_back(number(c.real()));
            values.push_back(number(c.imag()));
        } else {
            values.push_back(number(view.real(i)));
        }
    }
    return {{"type", std::string(toString(view.type()))}, {"values", values}};
}

ValueView viewFromJson(const json& v)
{
    const auto type = scalarTypeFromString(v.at("type").get<std::string>());
    if (!type)
        throw std::runtime_error("unknown value type '" + v.at("type").get<std::string>() + "'");
    const json& values = v.at("values");
    if (!values.is_array())
        throw std::runtime_error("values are an array");
    const std::size_t n = values.size();
    const auto real = [&](std::size_t i) { return numberFrom(values[i]); };
    switch (*type) {
    case ScalarType::Float32: {
        std::vector<float> out(n);
        for (std::size_t i = 0; i < n; ++i)
            out[i] = static_cast<float>(real(i));
        return ValueView::own(std::move(out));
    }
    case ScalarType::Float64: {
        std::vector<double> out(n);
        for (std::size_t i = 0; i < n; ++i)
            out[i] = real(i);
        return ValueView::own(std::move(out));
    }
    case ScalarType::ComplexFloat32:
    case ScalarType::ComplexFloat64: {
        if (n % 2 != 0)
            throw std::runtime_error("complex values are pairs of numbers");
        if (*type == ScalarType::ComplexFloat32) {
            std::vector<std::complex<float>> out(n / 2);
            for (std::size_t i = 0; i < n / 2; ++i)
                out[i] = {static_cast<float>(real(2 * i)), static_cast<float>(real(2 * i + 1))};
            return ValueView::own(std::move(out));
        }
        std::vector<std::complex<double>> out(n / 2);
        for (std::size_t i = 0; i < n / 2; ++i)
            out[i] = {real(2 * i), real(2 * i + 1)};
        return ValueView::own(std::move(out));
    }
    case ScalarType::UInt8: {
        std::vector<std::uint8_t> out(n);
        for (std::size_t i = 0; i < n; ++i)
            out[i] = static_cast<std::uint8_t>(real(i));
        return ValueView::own(std::move(out));
    }
    case ScalarType::Int32: {
        std::vector<std::int32_t> out(n);
        for (std::size_t i = 0; i < n; ++i)
            out[i] = static_cast<std::int32_t>(real(i));
        return ValueView::own(std::move(out));
    }
    }
    throw std::runtime_error("unknown value type");
}

json quantityToJson(const QuantityInfo& q) { return {{"id", q.id}, {"name", q.name}, {"unit", q.unit}}; }
QuantityInfo quantityFromJson(const json& v)
{
    return {v.at("id").get<std::string>(), v.at("name").get<std::string>(), v.at("unit").get<std::string>()};
}

json strings(const std::vector<std::string>& list) { return list; }
std::vector<std::string> stringsFrom(const json& v, const char* key)
{
    if (!v.contains(key))
        return {};
    return v.at(key).get<std::vector<std::string>>();
}

json layoutToJson(const ComponentLayout& l)
{
    return {{"rank", l.rank}, {"labels", l.labels}, {"symmetric", l.symmetric}, {"engineeringShear", l.engineeringShear}};
}
ComponentLayout layoutFromJson(const json& v)
{
    ComponentLayout l;
    l.rank = v.at("rank").get<int>();
    l.labels = v.at("labels").get<std::vector<std::string>>();
    l.symmetric = v.value("symmetric", false);
    l.engineeringShear = v.value("engineeringShear", false);
    return l;
}

template <typename E>
E parseEnum(const std::optional<E>& value, const std::string& text, const char* what)
{
    if (!value)
        throw std::runtime_error(std::string("unknown ") + what + " '" + text + "'");
    return *value;
}

void checkHeader(const json& v, const char* type)
{
    if (v.value("format", std::string()) != "resonant.vis-dataset")
        throw std::runtime_error("not a resonant.vis-dataset document");
    const int version = v.value("version", 0);
    if (version < 1 || version > kDatasetFormatVersion)
        throw std::runtime_error("format version " + std::to_string(version) + " is not supported (this build reads 1.." +
                                 std::to_string(kDatasetFormatVersion) + ")");
    if (v.value("type", std::string()) != type)
        throw std::runtime_error(std::string("the document is not a ") + type + " dataset");
}

Metadata metadataFrom(const json& v)
{
    Metadata m;
    m.sourceSolver = v.value("sourceSolver", std::string());
    m.sourceResult = v.value("sourceResult", std::string());
    m.quantity = quantityFromJson(v.at("quantity"));
    m.frame = v.at("frame").get<std::string>();
    const json& t = v.at("time");
    const std::string kind = t.at("kind").get<std::string>();
    m.time.kind = parseEnum(timeKindFromString(kind), kind, "time kind");
    m.time.frequencyHz = t.contains("frequencyHz") ? numberFrom(t.at("frequencyHz")) : 0.0;
    m.time.phaseConvention = t.value("phaseConvention", std::string());
    m.time.amplitude = t.value("amplitude", std::string());
    m.time.origin = t.value("origin", std::string());
    m.time.meaning = t.value("meaning", std::string());
    m.spacing = v.contains("spacing") ? numberFrom(v.at("spacing")) : 0.0;
    m.resolution = v.value("resolution", std::string());
    const std::string interpolation = v.at("interpolation").get<std::string>();
    m.interpolation = parseEnum(interpolationFromString(interpolation), interpolation, "interpolation");
    m.computedPrecision = v.value("computedPrecision", std::string());
    const std::string provenance = v.at("provenance").get<std::string>();
    m.provenance = parseEnum(provenanceFromString(provenance), provenance, "provenance");
    if (v.contains("uncertainty"))
        for (const json& u : v.at("uncertainty")) {
            UncertaintyEntry e;
            const std::string category = u.at("category").get<std::string>();
            e.category = parseEnum(uncertaintyCategoryFromString(category), category, "uncertainty category");
            e.description = u.at("description").get<std::string>();
            e.standard = u.contains("standard") ? numberFrom(u.at("standard")) : 0.0;
            e.relative = u.contains("relative") ? numberFrom(u.at("relative")) : 0.0;
            if (u.contains("perSample"))
                e.perSample = viewFromJson(u.at("perSample"));
            m.uncertainty.push_back(std::move(e));
        }
    m.assumptions = stringsFrom(v, "assumptions");
    m.derivation = stringsFrom(v, "derivation");
    m.representation = v.value("representation", std::string());
    m.scale = v.value("scale", std::string());
    if (v.contains("unknowns"))
        for (const json& u : v.at("unknowns"))
            m.unknowns.push_back({u.at("fact").get<std::string>(), u.at("reason").get<std::string>()});
    return m;
}

json pointsToJson(const std::shared_ptr<const std::vector<Vec3>>& points)
{
    json out = json::array();
    if (points)
        for (const Vec3& p : *points)
            out.push_back(vec(p));
    return out;
}

std::shared_ptr<const std::vector<Vec3>> pointsFrom(const json& v)
{
    auto out = std::make_shared<std::vector<Vec3>>();
    for (const json& p : v)
        out->push_back(vecFrom(p));
    return out;
}

Geometry geometryFrom(const json& v)
{
    Geometry g;
    const std::string kind = v.at("kind").get<std::string>();
    g.kind = parseEnum(geometryKindFromString(kind), kind, "geometry kind");
    switch (g.kind) {
    case GeometryKind::Points: g.points = pointsFrom(v.at("points")); break;
    case GeometryKind::Grid: {
        const json& grid = v.at("grid");
        g.grid.origin = vecFrom(grid.at("origin"));
        g.grid.axisU = vecFrom(grid.at("axisU"));
        g.grid.axisV = vecFrom(grid.at("axisV"));
        g.grid.axisW = vecFrom(grid.at("axisW"));
        g.grid.nu = grid.at("nu").get<int>();
        g.grid.nv = grid.at("nv").get<int>();
        g.grid.nw = grid.at("nw").get<int>();
        break;
    }
    case GeometryKind::Mesh: {
        const json& mesh = v.at("mesh");
        g.mesh.points = pointsFrom(mesh.at("points"));
        for (const json& t : mesh.at("types")) {
            const std::string name = t.get<std::string>();
            g.mesh.types.push_back(parseEnum(cellTypeFromString(name), name, "cell type"));
        }
        g.mesh.connectivity = mesh.at("connectivity").get<std::vector<std::uint32_t>>();
        g.mesh.offsets = mesh.at("offsets").get<std::vector<std::uint32_t>>();
        if (mesh.contains("cellRegion"))
            g.mesh.cellRegion = mesh.at("cellRegion").get<std::vector<std::int32_t>>();
        break;
    }
    case GeometryKind::Axis: {
        const json& axis = v.at("axis");
        g.axis.quantity = quantityFromJson(axis.at("quantity"));
        g.axis.count = axis.at("count").get<std::size_t>();
        g.axis.start = numberFrom(axis.at("start"));
        g.axis.step = numberFrom(axis.at("step"));
        if (axis.contains("values"))
            g.axis.values = viewFromJson(axis.at("values"));
        break;
    }
    }
    if (v.contains("regions"))
        for (const json& r : v.at("regions"))
            g.regions.push_back({r.at("id").get<std::string>(), r.value("label", std::string()), r.value("material", std::string()), r.value("kind", std::string())});
    if (v.contains("features"))
        for (const json& f : v.at("features")) {
            Feature feature;
            const std::string fk = f.at("kind").get<std::string>();
            feature.kind = parseEnum(featureKindFromString(fk), fk, "feature kind");
            feature.id = f.value("id", std::string());
            feature.label = f.value("label", std::string());
            feature.description = f.value("description", std::string());
            for (const json& s : f.at("segments")) {
                if (!s.is_array() || s.size() != 2)
                    throw std::runtime_error("a segment is two positions");
                feature.segments.push_back({vecFrom(s[0]), vecFrom(s[1])});
            }
            g.features.push_back(std::move(feature));
        }
    return g;
}

template <typename T>
Result<T> guarded(const std::function<T()>& parse)
{
    try {
        return parse();
    } catch (const std::exception& e) {
        return Result<T>::failure(std::string("not a valid visualization dataset: ") + e.what());
    }
}

}  // namespace

json toJson(const Metadata& m)
{
    json time = {{"kind", std::string(toString(m.time.kind))}};
    if (m.time.kind == TimeKind::Harmonic) {
        time["frequencyHz"] = number(m.time.frequencyHz);
        time["phaseConvention"] = m.time.phaseConvention;
        time["amplitude"] = m.time.amplitude;
    }
    if (!m.time.origin.empty())
        time["origin"] = m.time.origin;
    if (!m.time.meaning.empty())
        time["meaning"] = m.time.meaning;
    json uncertainty = json::array();
    for (const UncertaintyEntry& u : m.uncertainty) {
        json e = {{"category", std::string(toString(u.category))}, {"description", u.description}, {"standard", number(u.standard)},
                  {"relative", number(u.relative)}};
        if (u.perSample)
            e["perSample"] = viewToJson(*u.perSample);
        uncertainty.push_back(std::move(e));
    }
    json unknowns = json::array();
    for (const Unknown& u : m.unknowns)
        unknowns.push_back({{"fact", u.fact}, {"reason", u.reason}});
    json out = {{"sourceSolver", m.sourceSolver},
            {"sourceResult", m.sourceResult},
            {"quantity", quantityToJson(m.quantity)},
            {"frame", m.frame},
            {"time", time},
            {"spacing", number(m.spacing)},
            {"resolution", m.resolution},
            {"interpolation", std::string(toString(m.interpolation))},
            {"computedPrecision", m.computedPrecision},
            {"provenance", std::string(toString(m.provenance))},
            {"uncertainty", uncertainty},
            {"assumptions", strings(m.assumptions)},
            {"derivation", strings(m.derivation)},
            {"unknowns", unknowns}};
    // Written only when stated, so the datasets that are no multiscale description keep their form.
    if (!m.representation.empty())
        out["representation"] = m.representation;
    if (!m.scale.empty())
        out["scale"] = m.scale;
    return out;
}

Result<Metadata> metadataFromJson(const json& v)
{
    return guarded<Metadata>([&] { return metadataFrom(v); });
}

json toJson(const Geometry& g)
{
    json out = {{"kind", std::string(toString(g.kind))}, {"domainDimension", g.domainDimension()}};
    switch (g.kind) {
    case GeometryKind::Points: out["points"] = pointsToJson(g.points); break;
    case GeometryKind::Grid:
        out["grid"] = {{"origin", vec(g.grid.origin)}, {"axisU", vec(g.grid.axisU)}, {"axisV", vec(g.grid.axisV)}, {"axisW", vec(g.grid.axisW)},
                       {"nu", g.grid.nu},          {"nv", g.grid.nv},             {"nw", g.grid.nw}};
        break;
    case GeometryKind::Mesh: {
        json types = json::array();
        for (CellType t : g.mesh.types)
            types.push_back(std::string(toString(t)));
        out["mesh"] = {{"points", pointsToJson(g.mesh.points)}, {"types", types}, {"connectivity", g.mesh.connectivity}, {"offsets", g.mesh.offsets}};
        if (!g.mesh.cellRegion.empty())
            out["mesh"]["cellRegion"] = g.mesh.cellRegion;
        break;
    }
    case GeometryKind::Axis:
        out["axis"] = {{"quantity", quantityToJson(g.axis.quantity)}, {"count", g.axis.count}, {"start", number(g.axis.start)}, {"step", number(g.axis.step)}};
        if (g.axis.values)
            out["axis"]["values"] = viewToJson(*g.axis.values);
        break;
    }
    json regions = json::array();
    for (const Region& r : g.regions)
        regions.push_back({{"id", r.id}, {"label", r.label}, {"material", r.material}, {"kind", r.kind}});
    json features = json::array();
    for (const Feature& f : g.features) {
        json segments = json::array();
        for (const auto& [a, b] : f.segments)
            segments.push_back(json::array({vec(a), vec(b)}));
        features.push_back(
            {{"kind", std::string(toString(f.kind))}, {"id", f.id}, {"label", f.label}, {"description", f.description}, {"segments", segments}});
    }
    out["regions"] = regions;
    out["features"] = features;
    return out;
}

Result<Geometry> geometryFromJson(const json& v)
{
    return guarded<Geometry>([&] { return geometryFrom(v); });
}

json toJson(const FieldDataset& d)
{
    json frames = json::array();
    for (const FieldFrame& f : d.frames) {
        json components = json::array();
        for (const ValueView& c : f.components)
            components.push_back(viewToJson(c));
        frames.push_back({{"time", number(f.time)}, {"components", components}});
    }
    json out = {{"format", "resonant.vis-dataset"},
                {"version", kDatasetFormatVersion},
                {"type", "field"},
                {"id", d.id},
                {"name", d.name},
                {"metadata", toJson(d.metadata)},
                {"geometry", d.geometry ? toJson(*d.geometry) : json()},
                {"association", std::string(toString(d.association))},
                {"layout", layoutToJson(d.layout)},
                {"complex", d.complex},
                {"categories", d.categories},
                {"frames", frames}};
    if (d.mask)
        out["mask"] = {{"nonzeroIsValid", d.mask->nonzeroIsValid}, {"reason", d.mask->reason}, {"values", viewToJson(d.mask->values)}};
    return out;
}

Result<FieldDataset> fieldDatasetFromJson(const json& v)
{
    auto parsed = guarded<FieldDataset>([&] {
        checkHeader(v, "field");
        FieldDataset d;
        d.id = v.value("id", std::string());
        d.name = v.value("name", std::string());
        d.metadata = metadataFrom(v.at("metadata"));
        d.geometry = std::make_shared<const Geometry>(geometryFrom(v.at("geometry")));
        const std::string association = v.at("association").get<std::string>();
        d.association = parseEnum(associationFromString(association), association, "association");
        d.layout = layoutFromJson(v.at("layout"));
        d.complex = v.at("complex").get<bool>();
        d.categories = stringsFrom(v, "categories");
        for (const json& f : v.at("frames")) {
            FieldFrame frame;
            frame.time = numberFrom(f.at("time"));
            for (const json& c : f.at("components"))
                frame.components.push_back(viewFromJson(c));
            d.frames.push_back(std::move(frame));
        }
        if (v.contains("mask")) {
            const json& m = v.at("mask");
            d.mask = Mask{viewFromJson(m.at("values")), m.at("nonzeroIsValid").get<bool>(), m.at("reason").get<std::string>()};
        }
        return d;
    });
    if (!parsed)
        return parsed;
    if (Status s = parsed.value().validate(); !s)
        return Result<FieldDataset>::failure("the dataset read is not valid: " + s.message());
    return parsed;
}

json toJson(const ParticleDataset& d)
{
    json frames = json::array();
    for (const ParticleFrame& f : d.frames)
        frames.push_back({{"time", number(f.time)},
                          {"count", f.count},
                          {"x", viewToJson(f.position[0])},
                          {"y", viewToJson(f.position[1])},
                          {"z", viewToJson(f.position[2])}});
    json attributes = json::array();
    for (const ParticleAttribute& a : d.attributes) {
        json perFrame = json::array();
        for (const auto& frame : a.frames) {
            json components = json::array();
            for (const ValueView& c : frame)
                components.push_back(viewToJson(c));
            perFrame.push_back(components);
        }
        attributes.push_back({{"quantity", quantityToJson(a.quantity)}, {"layout", layoutToJson(a.layout)}, {"categories", a.categories}, {"frames", perFrame}});
    }
    return {{"format", "resonant.vis-dataset"},
            {"version", kDatasetFormatVersion},
            {"type", "particles"},
            {"id", d.id},
            {"name", d.name},
            {"metadata", toJson(d.metadata)},
            {"simulated", d.simulated},
            {"tracedField", d.tracedField},
            {"persistentIdentity", d.persistentIdentity},
            {"representation", d.representation},
            {"frames", frames},
            {"attributes", attributes}};
}

Result<ParticleDataset> particleDatasetFromJson(const json& v)
{
    auto parsed = guarded<ParticleDataset>([&] {
        checkHeader(v, "particles");
        ParticleDataset d;
        d.id = v.value("id", std::string());
        d.name = v.value("name", std::string());
        d.metadata = metadataFrom(v.at("metadata"));
        d.simulated = v.at("simulated").get<bool>();
        d.tracedField = v.value("tracedField", std::string());
        d.persistentIdentity = v.value("persistentIdentity", true);
        d.representation = v.value("representation", std::string());
        for (const json& f : v.at("frames")) {
            ParticleFrame frame;
            frame.time = numberFrom(f.at("time"));
            frame.count = f.at("count").get<std::size_t>();
            frame.position = {viewFromJson(f.at("x")), viewFromJson(f.at("y")), viewFromJson(f.at("z"))};
            d.frames.push_back(std::move(frame));
        }
        for (const json& a : v.at("attributes")) {
            ParticleAttribute attribute;
            attribute.quantity = quantityFromJson(a.at("quantity"));
            attribute.layout = layoutFromJson(a.at("layout"));
            attribute.categories = stringsFrom(a, "categories");
            for (const json& frame : a.at("frames")) {
                std::vector<ValueView> components;
                for (const json& c : frame)
                    components.push_back(viewFromJson(c));
                attribute.frames.push_back(std::move(components));
            }
            d.attributes.push_back(std::move(attribute));
        }
        return d;
    });
    if (!parsed)
        return parsed;
    if (Status s = parsed.value().validate(); !s)
        return Result<ParticleDataset>::failure("the dataset read is not valid: " + s.message());
    return parsed;
}

}  // namespace resonant::visualization
