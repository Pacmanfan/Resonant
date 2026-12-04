#include "coupling/MatterMicrostructure.h"

#include "coupling/MultiscaleDerivations.h"
#include "electromagnetics/EmMaterial.h"
#include "materials/TensorAnalysis.h"
#include "matter/ArchitectureElements.h"
#include "laboratory/Sha256.h"
#include "matter/Families.h"
#include "matter/ScaleSeparation.h"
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

Result<MicrostructureFields> microstructureLocalFields(const MicrostructureModel& model, const Project& project, const json& options)
{
    using R = Result<MicrostructureFields>;
    const std::string solve = options.value("solve", std::string());
    MicrostructureFields out;
    out.electrostatic = solve == "electrostatic";
    if (solve != "thermal" && !out.electrostatic)
        return R::failure("the local fields of '" + solve + "' are not computed here (thermal: steady conduction; electrostatic: insulating phases)");
    const bool electrostatic = out.electrostatic;
    std::vector<double>& k = out.coefficient;
    k.assign(model.rve.phases.size(), 0.0);
    json& conductivities = out.coefficients;
    for (size_t p = 0; p < k.size(); ++p) {
        const std::string material = p < model.phaseMaterials.size() ? model.phaseMaterials[p] : std::string();
        if (electrostatic) {
            // Electrostatics of insulating phases (REQ-CHAT-20261128-106): the relative permittivity; an empty phase is vacuum.
            if (material == "void") {
                k[p] = 1.0;
                conductivities.push_back({{"phase", model.rve.phases[p]}, {"relativePermittivity", 1.0}, {"origin", "an empty phase: the permittivity of vacuum"}});
                continue;
            }
            const Material* m = material.empty() ? nullptr : project.materials.find(Id(material));
            if (!m)
                return R::failure("the phase '" + model.rve.phases[p] + "' names no library material: its permittivity is missing, and none is assumed");
            auto e = em::emMaterialOf(*m, options.value("frequency", 0.0));
            if (!e)
                return R::failure("'" + m->name() + "': " + e.message());
            if (e.value().conductivity > 0.0)
                out.warnings.push_back("the phase '" + model.rve.phases[p] + "' conducts: the static field in a conducting composite is not set by its permittivities");
            k[p] = e.value().relativePermittivity;
            conductivities.push_back({{"phase", model.rve.phases[p]}, {"relativePermittivity", k[p]}, {"origin", "library material " + material}});
            continue;
        }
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
    if (options.contains("gradient") && options["gradient"].is_array() && options["gradient"].size() == 3)
        out.gradient = Eigen::Vector3d(options["gradient"][0].get<double>(), options["gradient"][1].get<double>(), options["gradient"][2].get<double>());
    auto fields = multiscale::periodicLocalFields(problem, out.gradient, options.value("tolerance", 1e-9));
    if (!fields)
        return R::failure(fields.message());
    out.fields = std::move(fields.value());
    return out;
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
    const bool electrostatic = solve == "electrostatic";
    if (solve == "thermal" || electrostatic) {
        auto solved = microstructureLocalFields(model, project, options);
        if (!solved)
            return R::failure(solved.message());
        for (const std::string& w : solved.value().warnings)
            warnings.push_back(w);
        const std::vector<double>& k = solved.value().coefficient;
        const json& conductivities = solved.value().coefficients;
        const Eigen::Vector3d gradient = solved.value().gradient;
        const multiscale::LocalFields& lf = solved.value().fields;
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
        // The electric field is minus the potential gradient: its concentration is the largest |grad| over the mean.
        double largestGradient = 0.0;
        for (const auto& g : lf.gradient)
            largestGradient = std::max(largestGradient, g.norm());
        out["localFields"] = {{"physics", electrostatic ? "electrostatics of insulating phases, periodic" : "steady heat conduction, periodic"},
                              {"gradient", {gradient.x(), gradient.y(), gradient.z()}},
                              {"gradientUnit", electrostatic ? "V/m" : "K/m"},
                              {"fluxUnit", electrostatic ? "C/m^2 divided by the permittivity of vacuum" : "W/m^2"},
                              {"largestGradient", largestGradient},
                              {"fieldConcentration", gradient.norm() > 0.0 ? largestGradient / gradient.norm() : 0.0},
                              {electrostatic ? "permittivities" : "conductivities", conductivities},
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
        return R::failure("the local fields of '" + solve + "' are not computed here (thermal: steady conduction; electrostatic: insulating phases)");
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

    // Partly filled voxels, for a feature of a family: thirty-two levels of solid share.
    const int levels = 32;
    std::vector<int> level;  // per voxel, 0 (empty) .. levels (full); empty when not used
    if (options.value("partialVolumes", false)) {
        if (!feature || !family)
            return R::failure("partly filled voxels are those of a feature of a family");
        auto parameters = matter::familyParametersOf(*feature);
        if (!parameters)
            return R::failure(parameters.message());
        auto shares = matter::voxelSolidFractions({{feature->family, parameters.value()}}, model.rve.n[0], 4);
        if (!shares)
            return R::failure(shares.message());
        for (double share : shares.value())
            level.push_back(static_cast<int>(std::lround(share * levels)));
        out["partialVolumes"] = {{"levels", levels}, {"pointsPerVoxel", 64},
                                 {"note", "voxels cut by a surface carry the solid's property times their solid share"}};
    }
    if (property == "elastic") {
        // The model as a transient representation of the multiscale derivation.
        multiscale::Representation r;
        r.id = "matter:" + a.id;
        r.name = model.source;
        r.scale = multiscale::Scale::Microstructure;
        r.kind = "rve.voxel";
        json data = json::array();
        if (level.empty()) {
            for (auto v : model.rve.phase)
                data.push_back(static_cast<int>(v));
            r.data = {{"rve",
                       {{"generator", "voxels"}, {"voxels", model.rve.n}, {"size", model.rve.size}, {"phases", model.rve.phases}, {"data", data},
                        {"periodic", model.rve.periodic}}},
                      {"phaseMaterials", model.phaseMaterials}};
        } else {
            json phases = json::array({"void"}), materials = json::array({"void"});
            for (int k = 1; k <= levels; ++k) {
                phases.push_back("solid-" + std::to_string(k) + "/" + std::to_string(levels));
                materials.push_back({{"material", model.phaseMaterials.back()}, {"fraction", static_cast<double>(k) / levels}});
            }
            for (int v : level)
                data.push_back(v);
            r.data = {{"rve", {{"generator", "voxels"}, {"voxels", model.rve.n}, {"size", model.rve.size}, {"phases", phases}, {"data", data}, {"periodic", true}}},
                      {"phaseMaterials", materials}};
        }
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
        // With partly filled voxels the phases are levels of solid share, not geometry: what the
        // model resolves is judged on the plain voxels below, not on those levels.
        if (!level.empty())
            settings["requiredVoxels"] = 1;
        auto derived = derive(r, project, "rve.elastic-stiffness", settings, nullptr);
        if (!derived)
            return R::failure(derived.message());
        json d = derived.value();
        if (!level.empty()) {
            const multiscale::ResolutionReport plain = multiscale::resolutionOf(model.rve, required);
            d["resolution"] = plain.toJson();
            d["resolution"]["elements"] = "trilinear hexahedra, one per voxel; voxels cut by a surface partly filled";
            if (!plain.resolved) {
                d["reliability"].push_back("the voxel model does not resolve every phase (" + std::to_string(required) +
                                           " voxels across are required): thin members are too stiff in bending");
                d["reliable"] = false;
            }
        }
        // The feature's own smallest dimension against the voxel: a strut thinner than the required
        // voxels is not resolved, whatever the voxels happen to hold of it.
        if (model.nominalFeature) {
            const double edge = std::min({model.rve.voxel(0), model.rve.voxel(1), model.rve.voxel(2)});
            if (!multiscale::resolves(*model.nominalFeature, edge, required)) {
                d["reliability"].push_back("the feature's smallest dimension spans " + std::to_string(*model.nominalFeature / edge) + " voxels, below the " +
                                           std::to_string(required) + " required: the model does not resolve it");
                d["reliable"] = false;
            }
        }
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
        if (level.empty()) {
            for (auto phase : model.rve.phase)
                problem.K.push_back(Eigen::Matrix3d::Identity() * k[phase]);
        } else {
            // The solid and the pore of a partly filled voxel conduct side by side.
            for (int v : level) {
                const double share = static_cast<double>(v) / levels;
                problem.K.push_back(Eigen::Matrix3d::Identity() * (share * k.back() + (1.0 - share) * k.front()));
            }
        }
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

std::string modelKey(const MicrostructureModel& model)
{
    json content{{"n", model.rve.n}, {"size", model.rve.size}, {"phases", model.rve.phases}, {"materials", model.phaseMaterials}, {"periodic", model.rve.periodic}};
    std::string voxels(model.rve.phase.size(), '0');
    for (size_t v = 0; v < model.rve.phase.size(); ++v)
        voxels[v] = static_cast<char>('0' + (model.rve.phase[v] % 64));
    return laboratory::sha256Hex(content.dump() + voxels).substr(0, 16);
}

namespace {

// The smallest dimension of a region when its extent gives one.
std::optional<double> smallestDimensionOf(const matter::Architecture& a, const std::string& regionId)
{
    const matter::FunctionalRegion* r = a.region(regionId);
    if (!r)
        return std::nullopt;
    if (r->extent == "subvolume") {
        const json mn = r->subvolume.value("min", json::array()), mx = r->subvolume.value("max", json::array());
        if (mn.is_array() && mx.is_array() && mn.size() == 3 && mx.size() == 3) {
            double least = 1e300;
            for (size_t k = 0; k < 3; ++k)
                least = std::min(least, mx[k].get<double>() - mn[k].get<double>());
            return least;
        }
    }
    for (const auto& s : a.stacks)
        for (const auto& l : s.layers)
            if (l.region == regionId) {
                double least = l.thickness;
                if (s.length > 0.0)
                    least = std::min(least, s.length);
                if (s.width > 0.0)
                    least = std::min(least, s.width);
                return least;
            }
    return std::nullopt;
}

std::string hostRegionOf(const matter::Architecture& a, const json& options)
{
    if (const matter::Feature* f = a.feature(options.value("feature", std::string())))
        return f->region;
    return options.value("region", std::string());
}

}  // namespace

Result<json> scaleSeparationOf(const matter::Architecture& a, const Project& project, const json& options)
{
    using R = Result<json>;
    auto built = microstructureModel(a, project, options.contains("voxels") ? options : [&] {
        json o = options;
        o["voxels"] = 8;  // only the cell's size and periodicity are needed here
        return o;
    }());
    if (!built)
        return R::failure(built.message());
    const MicrostructureModel& model = built.value();
    matter::ScaleInputs in;
    json origins = json::object();
    in.cellSize = std::max({model.rve.size[0], model.rve.size[1], model.rve.size[2]});
    origins["cellSize"] = "the model's cell";
    auto number = [&](const char* key, std::optional<double>& into) {
        if (options.contains(key) && options[key].is_number()) {
            into = options[key].get<double>();
            origins[key] = "stated";
        }
    };
    number("componentSize", in.componentSize);
    number("frequency", in.frequency);
    number("waveSpeed", in.waveSpeed);
    number("firstResonance", in.firstResonance);
    number("gradingLength", in.gradingLength);
    number("contrast", in.contrast);
    number("anisotropy", in.anisotropy);
    const std::string host = hostRegionOf(a, options);
    if (!in.componentSize)
        if (auto size = smallestDimensionOf(a, host)) {
            in.componentSize = *size;
            origins["componentSize"] = "the smallest dimension of the region '" + host + "'";
        }
    if (const matter::Feature* f = a.feature(options.value("feature", std::string()))) {
        if (f->distribution != "unstated") {
            in.periodic = f->distribution == "periodic";
            origins["periodic"] = "the feature's distribution (" + f->distribution + ")";
        }
    } else {
        in.periodic = model.rve.periodic && model.rve.generator != "spheres" && model.rve.generator != "voronoi";
        origins["periodic"] = "the RVE's generator (" + model.rve.generator + ")";
    }
    if (options.contains("periodic") && options["periodic"].is_boolean()) {
        in.periodic = options["periodic"].get<bool>();
        origins["periodic"] = "stated";
    }
    const matter::ScaleAssessment assessment = matter::assessScaleSeparation(in);
    json out = assessment.toJson();
    out["source"] = model.source;
    out["inputs"] = {{"cellSize", in.cellSize},
                     {"componentSize", in.componentSize ? json(*in.componentSize) : json(nullptr)},
                     {"frequency", in.frequency ? json(*in.frequency) : json(nullptr)},
                     {"waveSpeed", in.waveSpeed ? json(*in.waveSpeed) : json(nullptr)},
                     {"firstResonance", in.firstResonance ? json(*in.firstResonance) : json(nullptr)},
                     {"gradingLength", in.gradingLength ? json(*in.gradingLength) : json(nullptr)},
                     {"contrast", in.contrast ? json(*in.contrast) : json(nullptr)},
                     {"anisotropy", in.anisotropy ? json(*in.anisotropy) : json(nullptr)},
                     {"periodic", in.periodic ? json(*in.periodic) : json(nullptr)},
                     {"origins", origins}};
    return out;
}

Result<json> finiteCellStudy(const matter::Architecture& a, const Project& project, const json& options)
{
    using R = Result<json>;
    json o = options;
    if (!o.contains("voxels"))
        o["voxels"] = 8;
    auto built = microstructureModel(a, project, o);
    if (!built)
        return R::failure(built.message());
    const MicrostructureModel& model = built.value();
    std::vector<double> k(model.rve.phases.size(), 0.0);
    for (size_t p = 0; p < k.size(); ++p) {
        const std::string material = p < model.phaseMaterials.size() ? model.phaseMaterials[p] : std::string();
        if (material == "void") {
            if (!options.contains("voidConductivity") || !options["voidConductivity"].is_number() || !(options["voidConductivity"].get<double>() > 0.0))
                return R::failure("the empty phase '" + model.rve.phases[p] + "' has no conductivity of its own: state \"voidConductivity\"");
            k[p] = options["voidConductivity"].get<double>();
            continue;
        }
        const Material* m = material.empty() ? nullptr : project.materials.find(Id(material));
        if (!m)
            return R::failure("the phase '" + model.rve.phases[p] + "' names no library material: its conductivity is missing");
        auto t = thermal::thermalMaterial(*m);
        if (!t)
            return R::failure("'" + m->name() + "': " + t.message());
        k[p] = t.value().conductivity;
    }
    const std::vector<int> counts = options.value("counts", std::vector<int>{1, 2, 3});
    const int nx = model.rve.n[0], ny = model.rve.n[1], nz = model.rve.n[2];
    auto tiled = [&](int N) {
        multiscale::PotentialProblem p;
        p.n = {nx * N, ny * N, nz * N};
        p.size = {model.rve.size[0] * N, model.rve.size[1] * N, model.rve.size[2] * N};
        p.periodic = model.rve.periodic;
        p.K.reserve(static_cast<size_t>(nx) * ny * nz * N * N * N);
        for (int kk = 0; kk < nz * N; ++kk)
            for (int j = 0; j < ny * N; ++j)
                for (int i = 0; i < nx * N; ++i)
                    p.K.push_back(Eigen::Matrix3d::Identity() * k[model.rve.phase[model.rve.index(i % nx, j % ny, kk % nz)]]);
        return p;
    };
    const double tolerance = options.value("solverTolerance", 1e-9);
    auto periodic = multiscale::homogenize(tiled(1), multiscale::Boundary::Periodic, tolerance);
    if (!periodic)
        return R::failure(periodic.message());
    const double reference = periodic.value().effective(0, 0);
    json rows = json::array();
    for (int N : counts) {
        if (N < 1 || static_cast<long long>(nx) * ny * nz * N * N * N > 400000)
            return R::failure("a count of " + std::to_string(N) + " cells per edge is outside what this study solves (400 000 voxels at most)");
        const multiscale::PotentialProblem p = tiled(N);
        auto upper = multiscale::homogenize(p, multiscale::Boundary::Linear, tolerance);
        auto lower = multiscale::homogenize(p, multiscale::Boundary::Flux, tolerance);
        if (!upper || !lower)
            return R::failure(!upper ? upper.message() : lower.message());
        const double hi = upper.value().effective(0, 0), lo = lower.value().effective(0, 0);
        rows.push_back({{"cells", N},
                        {"uniformGradient", hi},
                        {"uniformFlux", lo},
                        {"relativeGap", (hi - lo) / reference},
                        {"surfaceCellShare", matter::surfaceCellShare({N, N, N})}});
    }
    return json{{"source", model.source},
                {"property", "thermal conductivity along x"},
                {"unit", "W/(m K)"},
                {"periodic", reference},
                {"finite", rows},
                {"note", "A block of N x N x N cells conducts between its uniform-flux (lower) and uniform-gradient (upper) apparent values, whatever "
                         "its surroundings; the periodic value is the limit of many cells. The gap is the size of the boundary effect."}};
}

Result<json> transferPlan(const matter::Architecture& a, const Project& project, const json& options)
{
    using R = Result<json>;
    auto built = microstructureModel(a, project, options);
    if (!built)
        return R::failure(built.message());
    const MicrostructureModel& model = built.value();
    const std::string property = options.value("property", std::string("elastic"));
    const std::string regionId = options.contains("to") ? options.value("to", std::string()) : hostRegionOf(a, options);
    if (!a.region(regionId))
        return R::failure("the effective description is assigned to a region: '" + regionId + "' is not one");
    auto homogenized = homogenizeMicrostructure(a, project, options);
    if (!homogenized)
        return R::failure(homogenized.message());
    auto validity = scaleSeparationOf(a, project, options);
    if (!validity)
        return R::failure(validity.message());
    const std::string verdict = validity.value()["verdict"].get<std::string>();
    if (verdict == "invalid" && !options.value("acceptInvalid", false))
        return R::failure("the homogenized description is not valid where it would be used (" +
                          [&] {
                              std::string why;
                              for (const json& c : validity.value()["criteria"])
                                  if (c["status"] == "violated")
                                      why += (why.empty() ? "" : "; ") + c["message"].get<std::string>();
                              return why;
                          }() +
                          "): it is not transferred. The structure has to be resolved there.");
    matter::Architecture changed = a;
    matter::Transfer transfer;
    const std::string source = options.contains("feature") ? options.value("feature", std::string()) : options.value("region", std::string());
    transfer.source = source;
    transfer.sourceKind = options.contains("feature") ? "feature" : "region";
    transfer.property = property;
    transfer.modelKey = modelKey(model);
    transfer.region = regionId;
    transfer.validity = verdict;
    transfer.id = options.value("id", "transfer-" + source + "-" + property);
    for (const auto& existing : a.transfers)
        if (existing.id == transfer.id)
            return R::failure("the architecture already holds the transfer '" + transfer.id + "': derive from the revision without it, or give this one another id");
    auto field = [&](const std::string& key, const std::string& fieldProperty, materials::FieldRank rank, const std::string& unit, std::vector<double> values) {
        materials::MaterialField f;
        f.id = transfer.id + "." + key;
        f.region = regionId;
        f.property = fieldProperty;
        f.rank = rank;
        f.unit = unit;
        f.form = "analytic";
        f.profile = "constant";
        f.source = "computed";
        f.provenance = "homogenized";
        f.value0 = std::move(values);
        // One description of a property per region: a transferred field replaces an earlier one of the same property.
        std::erase_if(changed.materialFields, [&](const materials::MaterialField& old) { return old.region == regionId && old.property == fieldProperty; });
        changed.materialFields.push_back(f);
        transfer.assigned.push_back(f.id);
    };
    json summary{{"source", model.source}};
    if (options.contains("voxels"))
        summary["voxels"] = options["voxels"];  // so that the same model is rebuilt when the transfer is checked
    if (property == "elastic") {
        const json& d = homogenized.value()["derivation"];
        std::vector<double> upper;
        for (int i = 0; i < 6; ++i)
            for (int j = i; j < 6; ++j)
                upper.push_back(0.5 * (d["tensor"][static_cast<size_t>(i)][static_cast<size_t>(j)].get<double>() +
                                       d["tensor"][static_cast<size_t>(j)][static_cast<size_t>(i)].get<double>()));
        field("stiffness", "mechanical.stiffness", materials::FieldRank::Stiffness6, "Pa", upper);
        for (const json& prop : d["properties"])
            if (prop["key"] == "density")
                field("density", "mechanical.density", materials::FieldRank::Scalar, "kg/m^3", {prop["value"].get<double>()});
        transfer.method = "rve.elastic-stiffness";
        summary["symmetry"] = d["symmetry"]["class"];
        summary["engineeringConstants"] = d["engineeringConstants"];
        summary["reliable"] = d["reliable"];
        summary["reliability"] = d["reliability"];
        summary["resolved"] = d["resolution"]["resolved"];
        if (d.contains("emptyPhase"))
            summary["emptyPhaseSensitivity"] = d["emptyPhase"]["changeWithTenTimesTheRatio"];
    } else if (property == "thermal") {
        const json& t = homogenized.value()["tensor"];
        field("conductivity", "thermal.conductivity", materials::FieldRank::Symmetric3, "W/(m K)",
              {t[0][0].get<double>(), t[1][1].get<double>(), t[2][2].get<double>(), 0.5 * (t[0][1].get<double>() + t[1][0].get<double>()),
               0.5 * (t[1][2].get<double>() + t[2][1].get<double>()), 0.5 * (t[2][0].get<double>() + t[0][2].get<double>())});
        transfer.method = "multiscale.potential-fe (periodic)";
        summary["principal"] = homogenized.value().value("principal", json::object());
        summary["reliable"] = homogenized.value()["reliable"];
        summary["resolved"] = homogenized.value()["resolution"]["resolved"];
    } else {
        return R::failure("'" + property + "' is not transferred here (elastic, thermal)");
    }
    summary["validity"] = validity.value();
    transfer.summary = summary;
    transfer.note = "the effective description of the " + transfer.sourceKind + " '" + source + "', assigned to the region '" + regionId +
                    "' as computed material fields; inside the region nothing local is known from it";
    changed.transfers.push_back(transfer);
    json warnings = json::array();
    if (verdict != "valid")
        warnings.push_back("the validity of the homogenized description is '" + verdict + "': see the criteria");
    if (summary.value("reliable", true) == false)
        warnings.push_back("the homogenization is not marked reliable: see its reliability notes");
    return json{{"architecture", changed.toJson()},
                {"request",
                 {{"reason", "derived"},
                  {"basis", "the " + property + " homogenization (" + transfer.method + ") of the " + transfer.sourceKind + " '" + source + "', model " + transfer.modelKey}}},
                {"transfer", changed.toJson()["transfers"].back()},
                {"homogenized", homogenized.value()},
                {"validity", validity.value()},
                {"warnings", warnings},
                {"note", "Nothing was changed. Accept by deriving a revision (DeriveArchitectureRevision) with this architecture document and request; "
                         "the source architecture stays as it is."}};
}

json transferStatus(const matter::Architecture& a, const Project& project)
{
    json rows = json::array();
    int stale = 0;
    for (const auto& t : a.transfers) {
        json row{{"id", t.id}, {"source", t.source}, {"sourceKind", t.sourceKind}, {"property", t.property}, {"method", t.method}, {"region", t.region},
                 {"assigned", t.assigned}, {"validity", t.validity}, {"recordedModel", t.modelKey}};
        if (t.sourceKind == "atomistic") {
            // An atomistic result has no detailed model inside the architecture to compare with: its
            // input is recorded by digest, and it is checked by running the bridge workflow again.
            row["current"] = nullptr;
            row["reason"] = "an atomistic result: its input is recorded by digest and is not re-derived here";
            rows.push_back(row);
            continue;
        }
        json options{{t.sourceKind, t.source}};
        if (t.summary.contains("voxels"))
            options["voxels"] = t.summary["voxels"];
        auto model = microstructureModel(a, project, options);
        if (!model) {
            row["current"] = false;
            row["reason"] = "the detailed model can no longer be built: " + model.message();
            ++stale;
        } else {
            const std::string now = modelKey(model.value());
            row["currentModel"] = now;
            row["current"] = now == t.modelKey;
            if (now != t.modelKey) {
                row["reason"] = "the detailed model has changed since the transfer: the effective description no longer describes it";
                ++stale;
            }
        }
        rows.push_back(row);
    }
    return {{"architecture", a.id},
            {"transfers", rows},
            {"stale", stale},
            {"note", "A transfer is current while the detailed model it came from is unchanged. To look inside a region that holds an effective "
                     "description, return to the detailed model: the microstructure evaluation with the macroscopic gradient found at that place."}};
}

}  // namespace resonant::coupling
