#include "coupling/AtomisticBridge.h"

#include "atomistic/ForceField.h"
#include "materials/TensorAnalysis.h"

#include <algorithm>
#include <cmath>

namespace resonant::coupling {

using nlohmann::json;

json BridgeWorkflow::toJson() const
{
    json list = json::array(), props = json::array();
    for (const auto& s : steps)
        list.push_back({{"step", s.number}, {"name", s.name}, {"status", s.status}, {"detail", s.detail}, {"data", s.data}});
    for (const auto& p : properties)
        props.push_back(p.toJson());
    return {{"engine", engine},
            {"steps", list},
            {"properties", props},
            {"complete", complete},
            {"note", "A property exists only when an engine ran and its result was validated. Nothing is invented for an engine that is not available."}};
}

const BridgeStep* BridgeWorkflow::step(int number) const
{
    for (const auto& s : steps)
        if (s.number == number)
            return &s;
    return nullptr;
}

BridgeWorkflow runBridgeWorkflow(const std::string& engine, const AtomisticTask& task, const json& options)
{
    BridgeWorkflow out;
    out.engine = engine;
    static const char* names[6] = {"define", "execute", "validate", "extract", "uncertainty", "units"};
    auto add = [&](int number, const std::string& status, const std::string& detail, json data = json::object()) {
        out.steps.push_back({number, names[number - 1], status, detail, std::move(data)});
    };
    auto skipFrom = [&](int number, const std::string& why) {
        for (int k = number; k <= 6; ++k)
            add(k, "skipped", why);
    };
    // 1. The model.
    auto adapter = engineAdapter(engine);
    if (!adapter) {
        add(1, "refused", "there is no adapter for the engine '" + engine + "'");
        skipFrom(2, "no model was defined");
        return out;
    }
    json composition = json::object();
    for (const auto& [species, count] : task.structure.composition())
        composition[species] = count;
    json model{{"atoms", task.structure.atoms.size()}, {"composition", composition}, {"periodic", task.structure.periodic}, {"forceField", task.forceField},
               {"temperature", task.temperature}, {"pressure", task.pressure}, {"property", task.property}, {"strain", task.strain}};
    const atomistic::ForceField* field = atomistic::findForceField(task.forceField);
    if (field) {
        const auto uncovered = atomistic::incompatibleSpecies(*field, task.structure);
        if (!uncovered.empty()) {
            std::string list;
            for (const auto& s : uncovered)
                list += (list.empty() ? "" : ", ") + s;
            add(1, "refused", "the force field '" + task.forceField + "' does not cover the species " + list +
                                  ": an empirical force field describes only what it was fitted to", model);
            skipFrom(2, "no model was defined");
            return out;
        }
    }
    add(1, "done", "the structure, the force field and the conditions of the calculation", model);
    // 2. The calculation.
    if (Status available = adapter->available(); !available) {
        add(2, "not-available", available.message());
        skipFrom(3, "the engine did not run: no result exists, and none is invented");
        return out;
    }
    auto run = adapter->run(task, options.value("workDirectory", std::string()));
    if (!run) {
        add(2, "refused", run.message());
        skipFrom(3, "the engine gave no result");
        return out;
    }
    std::vector<TransferredProperty> properties = run.value();
    add(2, "done", "the engine ran the task", {{"properties", properties.size()}, {"applicability", adapter->applicability().toJson()}});
    // 3. Convergence and physical scope.
    json validation = json::object();
    std::vector<std::string> scope;
    bool refused = false;
    std::string refusal;
    double change = 0.0;
    bool studied = false;
    if (task.property == "elastic-constants" && !properties.empty() && properties.front().values.size() == 21) {
        AtomisticTask coarse = task;
        coarse.strain = options.value("coarseStrain", 2.0 * task.strain);
        auto second = adapter->run(coarse, options.value("workDirectory", std::string()));
        if (second && !second.value().empty() && second.value().front().values.size() == 21) {
            studied = true;
            const auto& a = properties.front().values;
            const auto& b = second.value().front().values;
            const double scale = *std::max_element(a.begin(), a.end(), [](double x, double y) { return std::abs(x) < std::abs(y); });
            for (size_t i = 0; i < a.size(); ++i)
                if (std::abs(a[i]) > 0.01 * std::abs(scale))
                    change = std::max(change, std::abs(b[i] - a[i]) / std::abs(a[i]));
            validation["convergence"] = {{"strain", task.strain}, {"coarseStrain", coarse.strain}, {"largestRelativeChange", change}};
        }
        const Eigen::Matrix<double, 6, 6> c = materials::tensorOf(materials::FieldRank::Stiffness6, Eigen::Map<const Eigen::VectorXd>(properties.front().values.data(), 21));
        const auto stable = materials::checkStiffness(c);
        validation["mechanicallyStable"] = stable.valid;
        if (!stable.valid) {
            refused = true;
            refusal = "the elastic constants are not those of a stable solid: " + stable.message();
        }
        const auto symmetry = materials::classifyStiffness(c, 1e-4);
        validation["symmetry"] = symmetry.symmetry;
        // The Cauchy relation C12 = C44 holds for central forces in a centrosymmetric lattice at rest.
        if (std::abs(c(0, 1)) > 0.0 && std::abs(c(0, 1) - c(3, 3)) < 1e-3 * std::abs(c(0, 1))) {
            validation["cauchyRelation"] = true;
            scope.push_back("C12 = C44: the Cauchy relation of central forces holds, so these are the constants of the pair potential; they are not a "
                            "prediction for a solid whose bonding is not central (metals, covalent solids)");
        }
    }
    if (task.temperature == 0.0)
        scope.push_back("a static lattice at 0 K: no thermal softening, no zero-point motion");
    scope.push_back("a perfect, infinite crystal: grains, defects, surfaces and impurities of an engineering material are not in the model");
    validation["scope"] = scope;
    const double tolerance = options.value("tolerance", 0.01);
    validation["tolerance"] = tolerance;
    if (refused) {
        add(3, "refused", refusal, validation);
        skipFrom(4, "the result was not validated");
        return out;
    }
    if (studied && change > tolerance) {
        add(3, "refused", "the result changes by " + std::to_string(change) + " between the two strain amplitudes, above the tolerance of " + std::to_string(tolerance) +
                              ": it is not converged", validation);
        skipFrom(4, "the result was not validated");
        return out;
    }
    add(3, studied ? "done" : "not-assessed",
        studied ? "converged in the strain amplitude; the physical scope is stated" : "no convergence study exists for this property: the physical scope is stated, the convergence is not assessed",
        validation);
    // 4. The properties, each with its method.
    json extracted = json::array();
    for (const auto& p : properties)
        extracted.push_back({{"quantity", p.quantity}, {"method", p.method}, {"values", p.values.size()}, {"forceField", p.forceField}, {"engine", p.engine + " " + p.engineVersion}});
    add(4, "done", "the properties, each with the method that derived it", {{"properties", extracted}});
    // 5. Uncertainty: the convergence study's change where the engine gave none.
    json uncertainties = json::array();
    for (auto& p : properties) {
        std::string origin = "the engine's own (" + p.uncertaintyKind + ")";
        if ((p.uncertaintyKind == "none" || p.uncertainty.empty()) && studied && p.quantity == "elastic-constants") {
            p.uncertainty.assign(p.values.size(), 0.0);
            for (size_t i = 0; i < p.values.size(); ++i)
                p.uncertainty[i] = change * std::abs(p.values[i]);
            p.uncertaintyKind = "numerical";
            origin = "the change between the two strain amplitudes";
        } else if (p.uncertaintyKind == "none" || p.uncertainty.empty()) {
            origin = "not estimated";
        }
        uncertainties.push_back({{"quantity", p.quantity}, {"kind", p.uncertaintyKind}, {"origin", origin}});
    }
    add(5, "done", "numerical uncertainty; the uncertainty of the force field itself is not in it", {{"properties", uncertainties}});
    // 6. Units and frames.
    json units = json::array();
    for (const auto& p : properties)
        units.push_back({{"quantity", p.quantity}, {"unit", p.unit}, {"representation", p.representation}, {"frame", p.frame}});
    add(6, "done", "SI units; tensors in the mechanics order with their axes named", {{"properties", units}});
    out.properties = std::move(properties);
    out.complete = true;
    return out;
}

Result<json> bridgeTransferPlan(const matter::Architecture& a, const BridgeWorkflow& workflow, const std::string& regionId, const std::string& sourceName)
{
    using R = Result<json>;
    if (!workflow.complete || workflow.properties.empty()) {
        std::string why = "the workflow is not complete";
        for (const auto& s : workflow.steps)
            if (s.status == "refused" || s.status == "not-available") {
                why = "step " + std::to_string(s.number) + " (" + s.name + "): " + s.detail;
                break;
            }
        return R::failure("there is no atomistic result to transfer: " + why);
    }
    if (!a.region(regionId))
        return R::failure("the properties are assigned to a region: '" + regionId + "' is not one");
    matter::Architecture changed = a;
    matter::Transfer transfer;
    transfer.id = "transfer-" + sourceName + "-atomistic";
    for (const auto& existing : a.transfers)
        if (existing.id == transfer.id)
            return R::failure("the architecture already holds the transfer '" + transfer.id + "'");
    transfer.source = sourceName;
    transfer.sourceKind = "atomistic";
    transfer.region = regionId;
    transfer.validity = "not-assessed";
    json summary = json::object(), quantities = json::array();
    for (const auto& p : workflow.properties) {
        auto field = p.toMaterialField(transfer.id + "." + p.quantity, regionId);
        if (!field)
            continue;  // a quantity with no continuum field (a cohesive energy): kept in the record, not assigned
        std::erase_if(changed.materialFields, [&](const materials::MaterialField& old) { return old.region == regionId && old.property == field.value().property; });
        changed.materialFields.push_back(field.value());
        transfer.assigned.push_back(field.value().id);
        transfer.method = p.engine + " " + p.engineVersion + ", " + p.forceField + ", " + p.method;
        transfer.modelKey = p.inputDigest;
        transfer.property = transfer.property.empty() ? p.quantity : transfer.property + ", " + p.quantity;
        quantities.push_back({{"quantity", p.quantity}, {"unit", p.unit}, {"uncertaintyKind", p.uncertaintyKind}, {"temperature", p.temperature}});
    }
    if (transfer.assigned.empty())
        return R::failure("none of the properties has a continuum field: there is nothing to assign to a region");
    summary["quantities"] = quantities;
    if (const BridgeStep* validation = workflow.step(3))
        summary["validation"] = validation->data;
    summary["engine"] = workflow.engine;
    transfer.summary = summary;
    transfer.note = "atomistic constants taken as the region's own, with the crystal's axes as the region's: the region is treated as one perfect crystal";
    changed.transfers.push_back(transfer);
    json warnings = json::array({"the region is treated as a single perfect crystal with the calculation's axes: a polycrystal needs an average over orientations "
                                 "(the RVE derivations), and its defects and temperature are not in these constants"});
    if (const BridgeStep* validation = workflow.step(3); validation && validation->status == "not-assessed")
        warnings.push_back("the convergence of the atomistic result was not assessed");
    return json{{"architecture", changed.toJson()},
                {"request", {{"reason", "derived"}, {"basis", "the atomistic calculation of '" + sourceName + "' (" + transfer.method + "), input " + transfer.modelKey}}},
                {"transfer", changed.toJson()["transfers"].back()},
                {"warnings", warnings},
                {"note", "Nothing was changed. Accept by deriving a revision (DeriveArchitectureRevision) with this architecture document and request."}};
}

}  // namespace resonant::coupling
