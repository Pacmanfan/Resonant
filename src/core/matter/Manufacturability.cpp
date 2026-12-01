#include "matter/Manufacturability.h"

#include "matter/ArchitectureElements.h"
#include "matter/Families.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace resonant::matter {

using nlohmann::json;

namespace {

std::string number(double v)
{
    char buffer[40];
    std::snprintf(buffer, sizeof buffer, "%.3g", v);
    return buffer;
}

std::string micro(double metres)
{
    return number(metres * 1e6) + " um";
}

std::string degrees(double rad)
{
    return number(rad * 180.0 / 3.14159265358979323846) + " deg";
}

std::optional<double> numberOf(const Process& p, const char* key)
{
    if (p.constraints.contains(key) && p.constraints[key].is_number())
        return p.constraints[key].get<double>();
    return std::nullopt;
}

std::optional<bool> flagOf(const Process& p, const char* key)
{
    if (p.constraints.contains(key) && p.constraints[key].is_boolean())
        return p.constraints[key].get<bool>();
    return std::nullopt;
}

bool buildsInLayers(const Process& p)
{
    const ProcessKind* kind = findProcessKind(p.kind);
    return (kind && kind->category == "additive") || p.constraints.contains("minSelfSupportingAngle") || p.parameters.contains("buildDirection");
}

double value(const Feature& f, const char* key)
{
    auto it = f.dimensions.find(key);
    return it == f.dimensions.end() ? 0.0 : it->second.value;
}

struct Support {
    std::string status;  // satisfied, violated, not-assessed
    std::string message;
    json values = json::object();
};

// Whether the members of a feature of a family stand without support when built along `build`.
Support supportOf(const Feature& f, const Family& family, const Process& p, const std::array<double, 3>& build, double limit)
{
    Support out;
    const double a = value(f, "cellSize");
    const auto bridge = numberOf(p, "maxBridgeLength");
    json members = json::array();
    int unsupported = 0;
    if (family.topology == "strut") {
        for (const auto& m : strutInclinations(family, build)) {
            const double span = m.length * a;
            const bool flat = m.inclination < limit - 1e-9;
            // A strut lying in the layer may be bridged between its nodes when the process states how far it bridges.
            const bool bridged = flat && m.inclination < 1e-6 && bridge && span <= *bridge;
            if (flat && !bridged)
                unsupported += m.count;
            members.push_back({{"direction", m.direction}, {"inclination", m.inclination}, {"length", span}, {"count", m.count},
                               {"state", !flat ? "self-supporting" : bridged ? "bridged" : "unsupported"}});
        }
        out.values = {{"members", members}, {"unsupported", unsupported}, {"limit", limit}};
        if (unsupported == 0) {
            out.status = "satisfied";
            out.message = "every strut of the " + family.title + " is inclined at least " + degrees(limit) + " from the layers, or is bridged";
        } else {
            out.status = "violated";
            out.message = std::to_string(unsupported) + " strut(s) per cell of the " + family.title + " are inclined less than " + degrees(limit) +
                          " from the layers and are not bridged: they need support, which cannot be taken out of a lattice";
        }
        return out;
    }
    FamilyParameters parameters;
    for (const auto& [key, v] : f.dimensions)
        parameters[key] = v.value;
    auto share = flatAreaShare(family, parameters, build, limit);
    if (!share) {
        out.status = "not-assessed";
        out.message = "the inclination of the " + family.title + " is not assessed: " + share.message();
        return out;
    }
    out.values = {{"flatAreaShare", share.value()}, {"limit", limit}};
    if (family.topology == "closed-cell") {
        const double span = a - value(f, "wallThickness");
        out.values["span"] = span;
        if (share.value() <= 0.0) {
            out.status = "satisfied";
            out.message = "no wall of the cells lies in a layer for this build direction";
        } else if (bridge && span <= *bridge) {
            out.status = "satisfied";
            out.message = "the walls lying in a layer span " + micro(span) + ", within the " + micro(*bridge) + " the process bridges";
        } else {
            out.status = "violated";
            out.message = "a third of the cell walls lie in a layer and span " + micro(span) + (bridge ? ", beyond the " + micro(*bridge) + " the process bridges" : " without a stated bridge length") +
                          ": they need support inside closed cells";
        }
        return out;
    }
    // A sheet: a small share of nearly flat area is at the turning points of the surface.
    if (share.value() <= 0.02) {
        out.status = "satisfied";
        out.message = number(100.0 * share.value()) + " % of the sheet's area is inclined less than " + degrees(limit) + " from the layers: within what a sheet lattice builds";
    } else {
        out.status = "violated";
        out.message = number(100.0 * share.value()) + " % of the sheet's area is inclined less than " + degrees(limit) + " from the layers: it needs support inside the cells";
    }
    return out;
}

}  // namespace

json ManufacturabilityFinding::toJson() const
{
    return {{"question", question}, {"element", element}, {"status", status}, {"code", code}, {"message", message}, {"values", values}};
}

int ManufacturabilityReport::count(const std::string& question, const std::string& state) const
{
    return static_cast<int>(std::count_if(findings.begin(), findings.end(), [&](const ManufacturabilityFinding& f) {
        return (question.empty() || f.question == question) && f.status == state;
    }));
}

json ManufacturabilityReport::toJson() const
{
    json list = json::array();
    json byQuestion = json::object();
    for (const auto& f : findings) {
        list.push_back(f.toJson());
        json& q = byQuestion[f.question];
        if (q.is_null())
            q = {{"satisfied", 0}, {"violated", 0}, {"not-assessed", 0}, {"not-applicable", 0}};
        q[f.status] = q[f.status].get<int>() + 1;
    }
    return {{"status", status},
            {"findings", list},
            {"questions", byQuestion},
            {"orientations", orientations},
            {"layers", layers.toJson()},
            {"note", "Feasible means that every question could be assessed from the stated process descriptions and none is violated. "
                     "A question the descriptions do not answer is not assessed: valid geometry alone is never reported feasible."}};
}

ManufacturabilityReport manufacturabilityReport(const Architecture& a, const std::vector<ResidualStress>& residual)
{
    ManufacturabilityReport out;
    auto add = [&](const std::string& question, const std::string& element, const std::string& status, const std::string& code, const std::string& message,
                   json values = json::object()) { out.findings.push_back({question, element, status, code, message, std::move(values)}); };
    static const std::array<std::array<double, 3>, 7> candidates{{{0, 0, 1}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}, {1, 0, 1}, {0, 1, 1}, {1, 1, 1}}};
    for (const auto& f : a.features) {
        const FunctionalRegion* r = a.region(f.region);
        const Process* p = r && !r->process.empty() ? a.process(r->process) : nullptr;
        if (!p) {
            add("geometry", f.id, "not-assessed", "no-process",
                "the region '" + f.region + "' of the feature '" + f.id + "' names no process: how the feature is made is not assessed");
            continue;
        }
        const Family* family = f.family.empty() ? nullptr : findFamily(f.family);
        // --- can the process make this kind of feature at all
        if (p->constraints.contains("featureKinds") && p->constraints["featureKinds"].is_array()) {
            const json& kinds = p->constraints["featureKinds"];
            const bool makes = std::any_of(kinds.begin(), kinds.end(), [&](const json& k) { return k.is_string() && k.get<std::string>() == f.kind; });
            add("geometry", f.id, makes ? "satisfied" : "violated", makes ? "feature-kind-made" : "feature-kind-not-made",
                p->name + (makes ? " makes " : " does not make ") + "a " + f.kind + " (the feature '" + f.id + "')");
        } else {
            add("geometry", f.id, "not-assessed", "feature-kinds-not-stated",
                p->name + " does not state which kinds of internal feature it makes: whether it can make the " + f.kind + " '" + f.id + "' is not assessed");
        }
        // --- feature sizes
        struct Size {
            const char* dimension;
            const char* constraint;
            const char* what;
        };
        const Size strut{"strutDiameter", "minStrutDiameter", "strut"}, wall{"wallThickness", "minWallThickness", "wall"};
        const Size* own = f.shape == "strut-network" ? &strut : f.shape == "sheet-network" ? &wall : nullptr;
        const double size = own ? value(f, own->dimension) : smallestDimension(f).value_or(0.0);
        std::optional<double> limit = own ? numberOf(*p, own->constraint) : std::nullopt;
        std::string limitName = own ? own->constraint : "";
        if (!limit) {
            limit = numberOf(*p, f.shape == "layer" ? "minLayerThickness" : "minFeatureSize");
            limitName = f.shape == "layer" ? "minLayerThickness" : "minFeatureSize";
        }
        if (!(size > 0.0)) {
            add("feature-size", f.id, "not-assessed", "no-dimension", "the feature '" + f.id + "' states no dimension to hold against the process");
        } else if (!limit) {
            add("feature-size", f.id, "not-assessed", "no-minimum-stated",
                p->name + " states no minimum " + (own ? std::string(own->what) + " size" : std::string("feature size")) + ": the " + micro(size) + " of '" + f.id +
                    "' are not assessed");
        } else {
            const bool ok = size >= *limit;
            add("feature-size", f.id, ok ? "satisfied" : "violated", ok ? "feature-size-held" : "feature-too-small",
                "the " + std::string(own ? own->what : "feature") + " of '" + f.id + "' is " + micro(size) + ", " + (ok ? "at or above" : "below") + " the " + micro(*limit) +
                    " " + p->name + " makes (" + limitName + ")",
                {{"size", size}, {"limit", *limit}, {"margin", size / *limit}, {"constraint", limitName}});
        }
        // --- support: overhangs, bridges, enclosed voids
        const bool layered = buildsInLayers(*p);
        const bool enclosed = (family && enclosesVoids(*family)) || (f.kind == "void" && f.shape != "custom");
        if (enclosed) {
            const auto empties = flagOf(*p, "emptiesEnclosedVoids");
            if (!empties)
                add("support", f.id, layered ? "not-assessed" : "not-applicable", "enclosed-voids-not-stated",
                    "the feature '" + f.id + "' encloses voids; whether " + p->name + " can empty them (powder, resin, core) is not stated");
            else
                add("support", f.id, *empties ? "satisfied" : "violated", *empties ? "enclosed-voids-emptied" : "enclosed-voids-trapped",
                    *empties ? p->name + " empties the enclosed voids of '" + f.id + "'"
                             : "the enclosed voids of '" + f.id + "' cannot be emptied by " + p->name + ": powder, resin or core material stays trapped");
        }
        if (!layered) {
            add("support", f.id, "not-applicable", "not-built-in-layers", p->name + " does not build in layers: overhangs do not arise");
        } else if (!family || family->topology == "implicit") {
            add("support", f.id, "not-assessed", "no-family-geometry",
                "the feature '" + f.id + "' has no family geometry whose inclinations could be held against the build direction");
        } else {
            const auto build = buildDirectionOf(*p);
            const auto angle = numberOf(*p, "minSelfSupportingAngle");
            if (!build || !angle) {
                add("support", f.id, "not-assessed", !build ? "no-build-direction" : "no-overhang-limit",
                    p->name + (!build ? " states no build direction" : " states no overhang limit") + ": the support of '" + f.id + "' is not assessed");
            } else {
                Support s = supportOf(f, *family, *p, *build, *angle);
                if (s.status == "violated" && flagOf(*p, "supportsAllowed").value_or(false)) {
                    s.status = "not-assessed";
                    s.message += "; the process allows supports, but their removal from inside the feature is not assessed";
                }
                add("support", f.id, s.status, s.status == "satisfied" ? "self-supporting" : s.status == "violated" ? "unsupported" : "support-removal-not-assessed", s.message,
                    s.values);
                // --- orientation sensitivity: the same question for other build directions
                json tried = json::array();
                int free = 0;
                for (const auto& c : candidates) {
                    const double n = std::sqrt(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]);
                    const std::array<double, 3> unit{c[0] / n, c[1] / n, c[2] / n};
                    const Support other = supportOf(f, *family, *p, unit, *angle);
                    free += other.status == "satisfied";
                    tried.push_back({{"direction", c}, {"selfSupporting", other.status == "satisfied"}});
                }
                out.orientations.push_back({{"feature", f.id}, {"directions", tried}, {"selfSupportingDirections", free}});
                const bool sensitive = free > 0 && free < static_cast<int>(candidates.size());
                add("orientation", f.id, "satisfied", sensitive ? "orientation-sensitive" : "orientation-insensitive",
                    sensitive ? "the support of '" + f.id + "' depends on the build direction: " + std::to_string(free) + " of " + std::to_string(candidates.size()) +
                                    " directions tried build it without support"
                              : free == 0 ? "none of the " + std::to_string(candidates.size()) + " build directions tried builds '" + f.id + "' without support"
                                          : "every build direction tried builds '" + f.id + "' without support",
                    {{"selfSupportingDirections", free}, {"tried", candidates.size()}, {"sensitive", sensitive}});
            }
        }
        // --- access: tools
        const ProcessKind* kind = findProcessKind(p->kind);
        const bool cuts = (kind && kind->category == "subtractive") || p->constraints.contains("minToolDiameter");
        if (!cuts) {
            add("access", f.id, "not-applicable", "no-tool", p->name + " uses no cutting tool");
        } else if (enclosed || f.kind == "lattice" || f.kind == "cellular") {
            add("access", f.id, "violated", "no-tool-access", "a cutting tool has no path into the " + f.kind + " '" + f.id + "' inside its region");
        } else if (f.kind == "channel" && f.shape == "cylinder") {
            const double diameter = 2.0 * value(f, "radius"), depth = value(f, "length");
            const auto tool = numberOf(*p, "minToolDiameter");
            const auto reach = numberOf(*p, "maxToolDepthRatio");
            if (!tool || !reach) {
                add("access", f.id, "not-assessed", "tool-not-stated", p->name + " does not state its smallest tool and its reach: the channel '" + f.id + "' is not assessed");
            } else {
                const bool ok = diameter >= *tool && depth / diameter <= *reach;
                add("access", f.id, ok ? "satisfied" : "violated", ok ? "tool-reaches" : "tool-does-not-reach",
                    "the channel '" + f.id + "' is " + micro(diameter) + " wide and " + number(depth / diameter) + " diameters deep; " + p->name + " has tools from " +
                        micro(*tool) + " reaching " + number(*reach) + " diameters",
                    {{"diameter", diameter}, {"depthRatio", depth / diameter}, {"minToolDiameter", *tool}, {"maxToolDepthRatio", *reach}});
            }
        } else {
            add("access", f.id, "not-assessed", "access-not-modeled", "the tool access to the " + f.kind + " '" + f.id + "' is not assessed (channels and enclosed features are)");
        }
        // --- material: a second material in one build
        if (!f.materialId.empty() && r && !r->materialId.empty() && f.materialId != r->materialId) {
            const bool multi = p->kind == "multi-material-printing";
            add("material", f.id, multi ? "satisfied" : "not-assessed", multi ? "multi-material-process" : "second-material",
                multi ? p->name + " deposits several materials in one build"
                      : "the feature '" + f.id + "' is of another material than its region; whether " + p->name + " makes both in one build is not stated");
        }
        // --- expected dimensional deviation
        const auto absolute = numberOf(*p, "dimensionalTolerance");
        const auto relative = numberOf(*p, "repeatability");
        if (!(size > 0.0)) {
            // nothing to deviate
        } else if (!absolute && !relative) {
            add("deviation", f.id, "not-assessed", "no-tolerance-stated", p->name + " states no dimensional tolerance: the deviation of '" + f.id + "' as made is not known");
        } else {
            const double delta = absolute ? *absolute : *relative * size;
            json values{{"size", size}, {"deviation", delta}, {"relativeDeviation", delta / size}, {"basis", absolute ? "dimensionalTolerance" : "repeatability"}};
            std::string consequence;
            if (family && own && delta < size) {
                FamilyParameters lo, hi, nominal;
                for (const auto& [key, v] : f.dimensions)
                    lo[key] = hi[key] = nominal[key] = v.value;
                lo[own->dimension] = size - delta;
                hi[own->dimension] = size + delta;
                auto density = [&](const FamilyParameters& q) -> std::optional<double> {
                    if (family->exact || !family->closedForm.empty())
                        if (auto c = closedFormDensity(*family, q))
                            return c.value().value;
                    return std::nullopt;
                };
                const auto d0 = density(nominal), d1 = density(lo), d2 = density(hi);
                if (d0 && d1 && d2) {
                    values["solidFraction"] = {{"nominal", *d0}, {"low", *d1}, {"high", *d2}, {"method", family->exact ? "closed form (exact)" : "closed form (first order)"}};
                    consequence = "; the solid fraction then lies between " + number(*d1) + " and " + number(*d2) + " (nominal " + number(*d0) + ")";
                }
            }
            const bool ok = delta < size;
            add("deviation", f.id, ok ? "satisfied" : "violated", ok ? "deviation-expected" : "tolerance-as-large-as-feature",
                "the " + std::string(own ? own->what : "feature") + " of '" + f.id + "' (" + micro(size) + ") is made to within " + micro(delta) + consequence +
                    (ok ? "" : ": the deviation is as large as the feature"),
                values);
        }
    }
    // --- the layers: the manufacturing check of the stacks, unchanged
    out.layers = checkManufacturing(a, residual);
    for (const auto& v : out.layers.violations)
        add("layers", v.element, "violated", v.code, v.message);
    for (const auto& u : out.layers.unassessed)
        add("layers", u.element, "not-assessed", u.code, u.message);
    for (const auto& p : a.processes)
        for (const auto& i : describeProcess(p).issues)
            if (i.severity == "error")
                add("geometry", p.id, "violated", i.code, i.message);
    const bool violated = std::any_of(out.findings.begin(), out.findings.end(), [](const ManufacturabilityFinding& f) { return f.status == "violated"; });
    const bool unknown = std::any_of(out.findings.begin(), out.findings.end(), [](const ManufacturabilityFinding& f) { return f.status == "not-assessed"; });
    out.status = violated ? "infeasible" : unknown ? "not-assessed" : "feasible";
    return out;
}

}  // namespace resonant::matter
