#include "coupling/MatterMicrostructure.h"

#include "coupling/MultiscaleDerivations.h"
#include "materials/TensorAnalysis.h"
#include "matter/ArchitectureElements.h"
#include "matter/Families.h"
#include "multiscale/PotentialHomogenization.h"
#include "multiscale/Representation.h"
#include "multiscale/Resolution.h"
#include "project/Project.h"
#include "thermal/ThermalMaterial.h"

#include <algorithm>
#include <cmath>

namespace resonant::coupling {

using nlohmann::json;

Result<MicrostructureModel> microstructureModel(const matter::Architecture& a, const Project& project, const json& options)
{
    using R = Result<MicrostructureModel>;
    MicrostructureModel out;
    const std::string featureId = options.value("feature", std::string());
    const std::string regionId = options.value("region", std::string());
    if (!featureId.empty()) {
        const matter::Feature* f = a.feature(featureId);
        if (!f)
            return R::failure("the architecture has no feature '" + featureId + "'");
        auto parameters = matter::familyParametersOf(*f);
        if (!parameters)
            return R::failure("the feature '" + featureId + "' has no geometry to resolve here: " + parameters.message());
        const int n = options.value("voxels", 32);
        const std::string solid = f->materialId.empty() ? (f->substance.empty() ? std::string("solid") : f->substance) : f->materialId;
        auto spec = matter::rveSpecification({{f->family, parameters.value()}}, n, solid, "void");
        if (!spec)
            return R::failure(spec.message());
        auto rve = multiscale::generateRve(spec.value());
        if (!rve)
            return R::failure(rve.message());
        out.rve = rve.value();
        out.source = "the " + f->family + " cell of the feature '" + f->id + "', " + std::to_string(n) + " voxels per edge";
        out.phaseMaterials = {"void", f->materialId.empty() ? std::string("void") : f->materialId};
        out.nominalFeature = matter::smallestDimension(*f);
        return out;
    }
    if (!regionId.empty()) {
        const matter::FunctionalRegion* r = a.region(regionId);
        if (!r)
            return R::failure("the architecture has no region '" + regionId + "'");
        if (!r->microstructure || r->microstructure->representation.empty())
            return R::failure("the region '" + regionId + "' names no multiscale representation of its microstructure: there is nothing explicit to resolve");
        auto model = multiscale::modelOf(project);
        if (!model)
            return R::failure(model.message());
        const multiscale::MultiscaleModel& m = model.value();
        const multiscale::Representation* representation = m.find(r->microstructure->representation);
        if (!representation)
            return R::failure("the representation '" + r->microstructure->representation + "' of the region '" + regionId + "' does not exist");
        if (representation->kind != "rve.voxel")
            return R::failure("the representation '" + representation->id + "' is a " + representation->kind + ", not a voxel RVE: it holds no explicit geometry");
        auto rve = multiscale::generateRve(representation->data.value("rve", json::object()));
        if (!rve)
            return R::failure(rve.message());
        out.rve = rve.value();
        out.source = "the voxel RVE '" + representation->id + "' (revision " + representation->revision() + ", " + representation->provenance + ")";
        const json materials = representation->data.value("phaseMaterials", json::array());
        for (size_t p = 0; p < out.rve.phases.size(); ++p) {
            if (p < materials.size() && materials[p].is_string())
                out.phaseMaterials.push_back(materials[p].get<std::string>());
            else
                out.phaseMaterials.push_back(out.rve.phases[p] == "void" ? "void" : "");
        }
        return out;
    }
    return R::failure("name the feature or the region whose microstructure is to be resolved");
}

Result<json> explicitMicrostructure(const matter::Architecture& a, const Project& project, const json& options)
{
    using R = Result<json>;
    auto built = microstructureModel(a, project, options);
    if (!built)
        return R::failure(built.message());
    const MicrostructureModel& model = built.value();
    const int required = options.value("requiredVoxels", 4);
    const multiscale::ResolutionReport report = multiscale::resolutionOf(model.rve, required);
    json warnings = json::array();
    json out{{"fidelity", "resolved: the internal geometry is in the model, to the voxel size stated; nothing is homogenized"},
             {"source", model.source},
             {"resolution", report.toJson()},
             {"resolved", report.resolved}};
    json phases = json::array();
    const auto fractions = model.rve.volumeFractions();
    for (size_t p = 0; p < model.rve.phases.size(); ++p)
        phases.push_back({{"phase", model.rve.phases[p]}, {"material", p < model.phaseMaterials.size() ? model.phaseMaterials[p] : std::string()},
                          {"fraction", p < fractions.size() ? fractions[p] : 0.0}});
    out["phases"] = phases;
    if (model.nominalFeature) {
        const double edge = std::min({report.voxel[0], report.voxel[1], report.voxel[2]});
        const bool ok = multiscale::resolves(*model.nominalFeature, edge, required);
        out["nominalFeature"] = {{"size", *model.nominalFeature}, {"voxelsAcross", *model.nominalFeature / edge}, {"resolved", ok}};
        if (!ok)
            warnings.push_back("the feature's smallest stated dimension spans " + std::to_string(*model.nominalFeature / edge) + " voxels, below the " +
                               std::to_string(required) + " required: this model does not resolve it");
    }
    if (!report.resolved)
        warnings.push_back("the model is under-resolved: it is a voxel picture of the microstructure, and fields inside the thin phases are not meaningful");

    const std::string solve = options.value("solve", std::string());
    if (solve == "thermal") {
        std::vector<double> k(model.rve.phases.size(), 0.0);
        json conductivities = json::array();
        for (size_t p = 0; p < k.size(); ++p) {
            const std::string material = p < model.phaseMaterials.size() ? model.phaseMaterials[p] : std::string();
            if (material == "void") {
                if (!options.contains("voidConductivity") || !options["voidConductivity"].is_number() || !(options["voidConductivity"].get<double>() > 0.0))
                    return R::failure("the empty phase '" + model.rve.phases[p] + "' has no conductivity of its own: state \"voidConductivity\" (still air: 0.026 W/(m K)); "
                                      "with none the conduction problem is singular");
                k[p] = options["voidConductivity"].get<double>();
                conductivities.push_back({{"phase", model.rve.phases[p]}, {"conductivity", k[p]}, {"origin", "stated for the empty phase"}});
                continue;
            }
            const Material* m = material.empty() ? nullptr : project.materials.find(Id(material));
            if (!m)
                return R::failure("the phase '" + model.rve.phases[p] + "' names no library material: its conductivity is missing, and none is assumed");
            auto t = thermal::thermalMaterial(*m);
            if (!t)
                return R::failure("'" + m->name() + "': " + t.message());
            k[p] = t.value().conductivity;
            conductivities.push_back({{"phase", model.rve.phases[p]}, {"conductivity", k[p]}, {"origin", "library material " + material}});
        }
        multiscale::PotentialProblem problem;
        problem.n = model.rve.n;
        problem.size = model.rve.size;
        problem.periodic = model.rve.periodic;
        problem.K.reserve(model.rve.count());
        for (auto phase : model.rve.phase)
            problem.K.push_back(Eigen::Matrix3d::Identity() * k[phase]);
        Eigen::Vector3d gradient(1.0, 0.0, 0.0);
        if (options.contains("gradient") && options["gradient"].is_array() && options["gradient"].size() == 3)
            gradient = Eigen::Vector3d(options["gradient"][0].get<double>(), options["gradient"][1].get<double>(), options["gradient"][2].get<double>());
        auto fields = multiscale::periodicLocalFields(problem, gradient, options.value("tolerance", 1e-9));
        if (!fields)
            return R::failure(fields.message());
        const multiscale::LocalFields& lf = fields.value();
        // Per phase: the mean gradient and flux, and the largest flux magnitude.
        std::vector<Eigen::Vector3d> meanGradient(k.size(), Eigen::Vector3d::Zero()), meanFlux(k.size(), Eigen::Vector3d::Zero());
        std::vector<double> largest(k.size(), 0.0);
        std::vector<size_t> count(k.size(), 0);
        for (size_t v = 0; v < model.rve.count(); ++v) {
            const size_t p = model.rve.phase[v];
            meanGradient[p] += lf.gradient[v];
            meanFlux[p] += lf.flux[v];
            largest[p] = std::max(largest[p], lf.flux[v].norm());
            ++count[p];
        }
        json perPhase = json::array();
        for (size_t p = 0; p < k.size(); ++p) {
            if (!count[p])
                continue;
            const Eigen::Vector3d g = meanGradient[p] / static_cast<double>(count[p]), q = meanFlux[p] / static_cast<double>(count[p]);
            const bool resolved = p < report.phases.size() && report.phases[p].resolved;
            perPhase.push_back({{"phase", model.rve.phases[p]},
                                {"meanGradient", {g.x(), g.y(), g.z()}},
                                {"meanFlux", {q.x(), q.y(), q.z()}},
                                {"largestFlux", largest[p]},
                                {"resolved", resolved}});
        }
        const size_t v = lf.largestFluxVoxel;
        const int i = static_cast<int>(v % static_cast<size_t>(model.rve.n[0]));
        const int j = static_cast<int>((v / static_cast<size_t>(model.rve.n[0])) % static_cast<size_t>(model.rve.n[1]));
        const int kk = static_cast<int>(v / (static_cast<size_t>(model.rve.n[0]) * static_cast<size_t>(model.rve.n[1])));
        const double meanFluxNorm = lf.meanFlux.norm();
        out["localFields"] = {{"physics", "steady heat conduction, periodic"},
                              {"gradient", {gradient.x(), gradient.y(), gradient.z()}},
                              {"gradientUnit", "K/m"},
                              {"fluxUnit", "W/m^2"},
                              {"conductivities", conductivities},
                              {"meanFlux", {lf.meanFlux.x(), lf.meanFlux.y(), lf.meanFlux.z()}},
                              {"phases", perPhase},
                              {"largestFlux", lf.largestFlux},
                              {"largestFluxAt", {(i + 0.5) * report.voxel[0], (j + 0.5) * report.voxel[1], (kk + 0.5) * report.voxel[2]}},
                              {"largestFluxPhase", model.rve.phases[model.rve.phase[v]]},
                              {"concentration", meanFluxNorm > 0.0 ? lf.largestFlux / meanFluxNorm : 0.0},
                              {"sampling", "per voxel: the mean over each voxel of the piecewise trilinear solution"},
                              {"residual", lf.residual},
                              {"iterations", lf.iterations},
                              {"unknowns", model.rve.count()}};
        if (!report.resolved)
            warnings.push_back("the local fields are those of an under-resolved model: they show where the flux goes, not its value inside the thin phases");
    } else if (!solve.empty()) {
        return R::failure("the local fields of '" + solve + "' are not computed here (thermal: steady conduction)");
    }
    json limitations = json::array();
    for (const auto& l : report.limitations)
        limitations.push_back(l);
    for (const auto& n : model.notes)
        limitations.push_back(n);
    out["limitations"] = limitations;
    out["warnings"] = warnings;
    return out;
}

Result<json> homogenizeMicrostructure(const matter::Architecture& a, const Project& project, const json& options)
{
    using R = Result<json>;
    auto built = microstructureModel(a, project, options);
    if (!built)
        return R::failure(built.message());
    const MicrostructureModel& model = built.value();
    const std::string property = options.value("property", std::string("elastic"));
    const int required = options.value("requiredVoxels", 4);
    json out{{"source", model.source},
             {"fidelity", "homogenized: an effective property of the cell replaces its geometry; no local stress, strain or flux inside the cell is given"}};
    // The family's own relation beside the computed value, for a feature of a family.
    const matter::Feature* feature = options.contains("feature") ? a.feature(options.value("feature", std::string())) : nullptr;
    const matter::Family* family = feature ? matter::findFamily(feature->family) : nullptr;
    const auto fractions = model.rve.volumeFractions();
    const double solidFraction = fractions.size() > 1 ? fractions[1] : 1.0;
    auto relation = [&](const std::string& what, double computedRelative) {
        json rows = json::array();
        if (family)
            for (const auto& law : family->laws)
                if (law.property == what)
                    rows.push_back({{"expression", law.expression}, {"direction", law.direction}, {"value", law.at(solidFraction)},
                                    {"computed", computedRelative}, {"validity", law.validity}, {"source", law.source}});
        return rows;
    };

    if (property == "elastic") {
        // The model as a transient representation of the multiscale derivation.
        multiscale::Representation r;
        r.id = "matter:" + a.id;
        r.name = model.source;
        r.scale = multiscale::Scale::Microstructure;
        r.kind = "rve.voxel";
        json data = json::array();
        for (auto v : model.rve.phase)
            data.push_back(static_cast<int>(v));
        r.data = {{"rve",
                   {{"generator", "voxels"}, {"voxels", model.rve.n}, {"size", model.rve.size}, {"phases", model.rve.phases}, {"data", data},
                    {"periodic", model.rve.periodic}}},
                  {"phaseMaterials", model.phaseMaterials}};
        for (const auto& m : model.phaseMaterials)
            if (m != "void" && !m.empty())
                r.constituents.push_back(m);
        for (const auto& m : model.phaseMaterials)
            if (m.empty())
                return R::failure("a phase of the model names no library material: its stiffness is missing, and none is assumed");
        json settings = json::object();
        for (const char* key : {"voidStiffnessRatio", "requiredVoxels", "tolerance", "solverTolerance"})
            if (options.contains(key))
                settings[key] = options[key];
        auto derived = derive(r, project, "rve.elastic-stiffness", settings, nullptr);
        if (!derived)
            return R::failure(derived.message());
        json d = derived.value();
        d["inputs"].erase("rve");  // the voxels are the model's own: not repeated in the report
        out["derivation"] = d;
        // Relative to the solid: the stiffest phase's modulus.
        double solidModulus = 0.0;
        for (const auto& m : model.phaseMaterials)
            if (m != "void")
                if (const Material* material = project.materials.find(Id(m)))
                    if (const PropertyValue* v = material->property(PhysicsDomain::Mechanical, "youngsModulus"))
                        solidModulus = std::max(solidModulus, v->value);
        if (solidModulus > 0.0)
            out["familyRelations"] = relation("stiffness", d["engineeringConstants"]["E1"].get<double>() / solidModulus);
        out["property"] = "elastic";
        return out;
    }
    if (property == "thermal") {
        std::vector<double> k(model.rve.phases.size(), 0.0);
        double solid = 0.0;
        for (size_t p = 0; p < k.size(); ++p) {
            const std::string material = p < model.phaseMaterials.size() ? model.phaseMaterials[p] : std::string();
            if (material == "void") {
                if (!options.contains("voidConductivity") || !options["voidConductivity"].is_number() || !(options["voidConductivity"].get<double>() > 0.0))
                    return R::failure("the empty phase '" + model.rve.phases[p] + "' has no conductivity of its own: state \"voidConductivity\" (still air: 0.026 W/(m K))");
                k[p] = options["voidConductivity"].get<double>();
                continue;
            }
            const Material* m = material.empty() ? nullptr : project.materials.find(Id(material));
            if (!m)
                return R::failure("the phase '" + model.rve.phases[p] + "' names no library material: its conductivity is missing, and none is assumed");
            auto t = thermal::thermalMaterial(*m);
            if (!t)
                return R::failure("'" + m->name() + "': " + t.message());
            k[p] = t.value().conductivity;
            solid = std::max(solid, k[p]);
        }
        multiscale::PotentialProblem problem;
        problem.n = model.rve.n;
        problem.size = model.rve.size;
        problem.periodic = model.rve.periodic;
        for (auto phase : model.rve.phase)
            problem.K.push_back(Eigen::Matrix3d::Identity() * k[phase]);
        auto solved = multiscale::homogenize(problem, model.rve.periodic ? multiscale::Boundary::Periodic : multiscale::Boundary::Linear,
                                             options.value("solverTolerance", 1e-9));
        if (!solved)
            return R::failure(solved.message());
        const Eigen::Matrix3d K = solved.value().effective;
        json tensor = json::array();
        for (int i = 0; i < 3; ++i)
            tensor.push_back({K(i, 0), K(i, 1), K(i, 2)});
        out["property"] = "thermal";
        out["tensor"] = tensor;
        out["unit"] = "W/(m K)";
        out["boundary"] = multiscale::toString(solved.value().boundary);
        out["hillMandel"] = solved.value().hillMandel;
        if (auto principal = materials::principalDirections(0.5 * (K + K.transpose()), 1e-6); principal)
            out["principal"] = {{"values", {principal.value().values[0], principal.value().values[1], principal.value().values[2]}},
                                {"symmetry", principal.value().symmetry}};
        const multiscale::ResolutionReport resolution = multiscale::resolutionOf(model.rve, required);
        out["resolution"] = resolution.toJson();
        out["reliable"] = resolution.resolved;
        json warnings = json::array();
        if (!resolution.resolved)
            warnings.push_back("the voxel model does not resolve every phase: the effective value is that of the voxel picture");
        out["warnings"] = warnings;
        if (solid > 0.0)
            out["familyRelations"] = relation("conductivity", K(0, 0) / solid);
        return out;
    }
    return R::failure("'" + property + "' is not homogenized here (elastic, thermal); electrical conductivity and static permittivity are the multiscale "
                      "derivations of a stored representation");
}

}  // namespace resonant::coupling
