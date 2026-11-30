#include "coupling/HarvesterMaterials.h"

#include "matter/Families.h"
#include "matter/Mixing.h"
#include "matter/PropertyField.h"

#include <algorithm>
#include <cmath>

namespace resonant::coupling {

using nlohmann::json;

namespace {

double positive(const json& j, const char* key, std::string& missing)
{
    const double v = j.value(key, 0.0);
    if (!(v > 0.0) || !std::isfinite(v))
        missing = key;
    return v;
}

}  // namespace

json ArchitectedLayer::toJson() const
{
    json subs = json::array();
    for (const auto& s : sublayers)
        subs.push_back({{"name", s.name}, {"thickness", s.thickness}, {"youngsModulus", s.youngsModulus}, {"poissonRatio", s.poissonRatio},
                        {"density", s.density}, {"lossFactor", s.lossFactor}});
    return {{"layer", layer}, {"kind", kind}, {"sublayers", subs}, {"fidelity", std::string(toString(fidelity))}, {"method", method},
            {"assumptions", assumptions}, {"validity", validity}};
}

Result<ArchitectedLayer> architectedLayer(const BellLayer& base, const HarvesterLayerArchitecture& a)
{
    using R = Result<ArchitectedLayer>;
    ArchitectedLayer out;
    out.layer = a.layer;
    out.kind = a.kind;
    const json& p = a.parameters;
    std::string missing;
    if (a.kind == "homogeneous") {
        out.sublayers = {base};
        out.fidelity = HarvesterFidelity::Analytical;
        out.method = "the layer's constants as given";
        return out;
    }
    if (a.kind != "graded" && a.kind != "lattice")
        return R::failure("the layer architecture '" + a.kind + "' is not implemented: homogeneous, graded, lattice");
    const double loss = p.value("lossFactor", -1.0);
    if (!(loss >= 0.0) || !std::isfinite(loss))
        return R::failure("an architected layer states its loss factor: no estimator gives it from the architecture (it depends on the microstructure)");
    if (a.kind == "graded") {
        const json constituents = p.value("constituents", json::array());
        if (constituents.size() != 2)
            return R::failure("a graded layer has two constituents: the one at its lower face and the one at its upper face");
        const int n = p.value("sublayers", 0);
        const std::string method = p.value("method", std::string("hill"));
        if (n < 2 || n > 400)
            return R::failure("a graded layer is resolved by 2 to 400 sublayers");
        if (method != "voigt" && method != "reuss" && method != "hill" && method != "hashin-shtrikman")
            return R::failure("a graded layer's modulus is mixed by 'voigt', 'reuss', 'hill' or 'hashin-shtrikman' (the mean of the Walpole bounds)");
        struct Constituent {
            std::string name;
            double E, nu, rho;
        };
        std::vector<Constituent> c;
        for (const json& x : constituents) {
            Constituent k{x.value("name", std::string()), positive(x, "youngsModulus", missing), x.value("poissonRatio", 0.3), positive(x, "density", missing)};
            if (!missing.empty())
                return R::failure("a graded layer's constituent needs a positive '" + missing + "'");
            c.push_back(k);
        }
        // The volume fraction of the upper face's constituent through the layer, s = 0 at its lower face: a grading function of
        // matter/PropertyField (power law, polynomial, steps, expression, combined), the matter module's own.
        json fractionForm = p.value("fraction", json::object());
        if (!fractionForm.is_object() || fractionForm.empty())
            return R::failure("a graded layer states the volume fraction of its upper constituent through its thickness (a property field)");
        if (!fractionForm.contains("id"))
            fractionForm["id"] = "grading";
        if (!fractionForm.contains("region"))
            fractionForm["region"] = base.name;
        if (!fractionForm.contains("property"))
            fractionForm["property"] = "fraction:" + c[1].name;
        auto field = matter::PropertyField::fromJson(fractionForm);
        if (!field)
            return R::failure("the graded layer's fraction: " + field.message());
        if (field.value().minimum() < -1e-12 || field.value().maximum() > 1.0 + 1e-12)
            return R::failure("a volume fraction lies between 0 and 1: the graded layer's fraction leaves that range");
        for (int i = 0; i < n; ++i) {
            const double s = (i + 0.5) / n;
            const double vu = std::clamp(field.value().at(s), 0.0, 1.0), vl = 1.0 - vu;
            std::vector<matter::PhaseProperty> phases(2);
            phases[0] = {c[0].name, vl, c[0].E, c[0].nu, c[0].rho, 0.0};
            phases[1] = {c[1].name, vu, c[1].E, c[1].nu, c[1].rho, 0.0};
            double E = 0.0, nu = 0.0;
            if (method == "hill") {
                auto v = matter::combine("mechanical.youngsModulus", phases, "voigt");
                auto r = matter::combine("mechanical.youngsModulus", phases, "reuss");
                if (!v || !r)
                    return R::failure(!v ? v.message() : r.message());
                E = 0.5 * (v.value().value + r.value().value);
                nu = 0.5 * (v.value().poisson + r.value().poisson);
            } else if (method == "hashin-shtrikman") {
                auto lo = matter::combine("mechanical.youngsModulus", phases, "hashin-shtrikman-lower");
                auto hi = matter::combine("mechanical.youngsModulus", phases, "hashin-shtrikman-upper");
                if (!lo || !hi)
                    return R::failure(!lo ? lo.message() : hi.message());
                E = 0.5 * (lo.value().value + hi.value().value);
                nu = 0.5 * (lo.value().poisson + hi.value().poisson);
            } else {
                auto e = matter::combine("mechanical.youngsModulus", phases, method);
                if (!e)
                    return R::failure(e.message());
                E = e.value().value;
                nu = e.value().poisson;
            }
            BellLayer sub;
            sub.name = base.name + " (graded " + std::to_string(i + 1) + "/" + std::to_string(n) + ")";
            sub.material = c[0].name + "-" + c[1].name;
            sub.thickness = base.thickness / n;
            sub.youngsModulus = E;
            sub.poissonRatio = std::isfinite(nu) ? nu : vl * c[0].nu + vu * c[1].nu;
            sub.density = vl * c[0].rho + vu * c[1].rho;  // exact
            sub.lossFactor = loss;
            out.sublayers.push_back(sub);
        }
        out.fidelity = HarvesterFidelity::Analytical;
        out.method = "a " + field.value().kind + " grading of the fraction of " + c[1].name + " (matter/PropertyField) resolved by " + std::to_string(n) +
                     " sublayers at their mid-depths; modulus by " + method + ", density by the exact volume average";
        out.assumptions = {"the constituents are mixed at each depth by a named method of matter/Mixing: the local microstructure is not resolved",
                           "the grading is through the thickness only; the layer is uniform along the beam"};
        out.validity = {"the sublayers converge to the graded layer as their number grows (laminate integrals of the bending stiffness)"};
        return out;
    }
    if (a.kind == "lattice") {
        const std::string id = p.value("family", std::string());
        const matter::Family* family = matter::findFamily(id);
        if (!family)
            return R::failure("the lattice family '" + id + "' is not in the catalog (matter/Families)");
        const matter::ScalingLaw* law = nullptr;
        for (const auto& l : family->laws)
            if (l.property == "stiffness")
                law = &l;
        if (!law)
            return R::failure("the " + family->title + " has no stiffness relation: its modulus depends on its joints and must be computed or measured");
        const double rel = positive(p, "relativeDensity", missing);
        const json solid = p.value("solid", json::object());
        const double Es = positive(solid, "youngsModulus", missing), rhos = positive(solid, "density", missing);
        if (!missing.empty())
            return R::failure("a lattice layer needs a positive '" + missing + "'");
        if (!(rel < 1.0))
            return R::failure("a lattice's relative density is below one");
        BellLayer sub;
        sub.name = base.name + " (" + family->title + ")";
        sub.material = solid.value("name", std::string("solid")) + " " + family->id + " lattice";
        sub.thickness = base.thickness;
        sub.youngsModulus = law->at(rel) * Es;
        sub.poissonRatio = p.value("poissonRatio", 0.3);
        sub.density = rel * rhos;
        sub.lossFactor = loss;
        out.sublayers = {sub};
        out.fidelity = HarvesterFidelity::Homogenized;
        out.method = "homogenized: " + law->expression + " along " + law->direction + " (" + law->source + "), the density the solid's times " +
                     std::to_string(rel).substr(0, 5);
        out.assumptions = {"the layer is a homogeneous medium of the lattice's effective constants: the cells are not resolved",
                           "the stiffness relation's direction is the beam's axis", "the lattice's Poisson ratio is stated, not derived"};
        out.validity = {law->validity, "scale separation: the cells small against the layer's thickness and the beam's length"};
        const double cell = p.value("cellSize", 0.0);
        if (cell > 0.0 && !(cell < 0.2 * base.thickness))
            return R::failure("the lattice's cells (" + std::to_string(cell * 1e3).substr(0, 5) + " mm) are not small against the layer's thickness: the "
                              "homogenized constants do not apply");
        return out;
    }
    return R::failure("the layer architecture '" + a.kind + "' is not implemented: homogeneous, graded, lattice");
}

Result<ElectricBellSystem> harvesterSystem(const HarvesterDevice& device)
{
    using R = Result<ElectricBellSystem>;
    ElectricBellSystem s = device.system;
    if (device.architecture.empty())
        return s;
    std::vector<BellLayer> layers;
    std::vector<int> newIndex(device.system.resonator.layers.size(), -1);
    for (int i = 0; i < int(device.system.resonator.layers.size()); ++i) {
        const HarvesterLayerArchitecture* a = nullptr;
        for (const auto& x : device.architecture)
            if (x.layer == i)
                a = &x;
        newIndex[size_t(i)] = int(layers.size());
        if (!a || a->kind == "homogeneous") {
            layers.push_back(device.system.resonator.layers[size_t(i)]);
            continue;
        }
        for (const auto& t : device.system.transducers)
            if (t.layer == i)
                return R::failure("a transducer layer is homogeneous: its piezoelectric constants are those of one material");
        auto arch = architectedLayer(device.system.resonator.layers[size_t(i)], *a);
        if (!arch)
            return R::failure("the layer " + std::to_string(i) + ": " + arch.message());
        for (const auto& sub : arch.value().sublayers)
            layers.push_back(sub);
    }
    s.resonator.layers = layers;
    for (auto& t : s.transducers)
        t.layer = newIndex[size_t(t.layer)];
    if (Status v = s.validate(); !v)
        return R::failure(v.message());
    return s;
}

}  // namespace resonant::coupling
