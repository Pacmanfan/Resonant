#include "coupling/FpcmOptimization.h"

#include "mechanics/PiezoelectricMaterials.h"
#include "optimization/Persistence.h"
#include "optimization/SceneBindings.h"
#include "project/Project.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>

namespace resonant::coupling {

using nlohmann::json;
namespace opt = optimization;

namespace {

constexpr const char* kPrefix = "fpcm/cell/";
constexpr const char* kDesignSnapshot = "optimization-design";
constexpr const char* kModel = "fpcm.plate-wave";

int shuntCode(const std::string& kind)
{
    if (kind == "short")
        return 0;
    if (kind == "open")
        return 1;
    if (kind == "resistance")
        return 2;
    if (kind == "capacitance")
        return 3;
    return -1;
}

const char* shuntKind(int code)
{
    switch (code) {
    case 0: return "short";
    case 1: return "open";
    case 2: return "resistance";
    case 3: return "capacitance";
    }
    return "";
}

// The resistance that maximizes a cell's loss at `frequency`: omega R C^T sqrt(1 - k31^2) = 1.
Result<double> optimalResistance(const fpcm::FieldResponsiveMaterial& m, double thickness, double area, double frequency)
{
    auto k = fpcmPiezoConstants(m);
    if (!k)
        return Result<double>::failure(k.message());
    const double CT = k.value().eps33T * area / thickness;
    return 1.0 / (2.0 * std::numbers::pi * frequency * CT * std::sqrt(1.0 - k.value().k31Squared));
}

class FpcmAdapter final : public opt::SnapshotAdapter {
public:
    FpcmAdapter(json snapshot, json configuration, fpcm::Workspace workspace, FpcmPlate plate, FpcmWaveSource source, std::vector<FpcmWaveTarget> targets,
                FpcmWaveTarget search, std::vector<std::string> choices, double resistance, FpcmWaveField baseline, double seconds)
        : SnapshotAdapter(std::move(snapshot), std::move(configuration)), workspace_(std::move(workspace)), plate_(plate), source_(source),
          targets_(std::move(targets)), search_(search), choices_(std::move(choices)), resistance_(resistance), baseline_(std::move(baseline))
    {
        region_ = configuration_.value("region", std::string());
        frequency_ = configuration_.value("frequency", 0.0);
        baselineChoice_ = configuration_.value("baseline", std::string("short"));
        const fpcm::ProgrammableRegion* r = workspace_.region(region_);
        capabilities_.adapterId = kFpcmAdapterId;
        capabilities_.domain = "mechanical";
        capabilities_.version = "1";
        for (int iy = 0; iy < r->cellsY; ++iy)
            for (int ix = 0; ix < r->cellsX; ++ix) {
                opt::DesignVariable v;
                v.id = std::string(kPrefix) + std::to_string(ix) + "," + std::to_string(iy);
                v.binding = v.id;
                v.label = "cell (" + std::to_string(ix) + ", " + std::to_string(iy) + ") shunt";
                v.kind = opt::VariableKind::Categorical;
                v.choices = choices_;
                v.lower = 0.0;
                v.upper = double(choices_.size() - 1);
                const auto it = std::find(choices_.begin(), choices_.end(), baselineChoice_);
                v.initial = it == choices_.end() ? 0.0 : double(it - choices_.begin());
                v.group = "cells";
                capabilities_.variables.push_back(v);
            }
        auto quantity = [&](std::string key, std::string label, std::string unit, std::string definition) {
            opt::QuantityInfo q;
            q.key = std::move(key);
            q.label = std::move(label);
            q.unit = std::move(unit);
            q.definition = std::move(definition);
            capabilities_.quantities.push_back(q);
        };
        for (const auto& t : targets_) {
            quantity("target." + t.id + ".energy", "Kinetic energy in " + t.id, "J", "time-averaged kinetic energy 1/4 m'' omega^2 |w|^2 over the target");
            quantity("target." + t.id + ".ratio", "Energy ratio in " + t.id, "", "E_configured / E_baseline over the target (the baseline: every cell " + baselineChoice_ + ")");
            quantity("target." + t.id + ".suppression", "Suppression in " + t.id, "", "1 - E_configured / E_baseline over the target");
            quantity("target." + t.id + ".share", "Share of the energy in " + t.id, "", "the target's kinetic energy over the plate's");
        }
        quantity("total.energy", "Kinetic energy of the plate", "J", "time-averaged kinetic energy over the plate");
        quantity("inputPower", "Input power", "W", "1/2 Re(F* v) of the source");
        quantity("dissipatedPower", "Dissipated power", "W", "1/2 omega u^H K_eta u: the patches' shunts, the substrate and the absorbing border");
        quantity("switchedCells", "Switched cells", "", "the cells not in the baseline state (the control's complexity)");
        quantity("peak.x", "Peak x", "m", "where the energy density is largest within the search region");
        quantity("peak.y", "Peak y", "m", "where the energy density is largest within the search region");
        opt::ModelInfo model;
        model.id = kModel;
        model.name = "Programmable plate, flexural waves (Kirchhoff finite elements)";
        model.version = "1";
        model.fidelity = opt::Fidelity::Reduced;
        model.assumptions = baseline_.assumptions;
        model.typicalSeconds = seconds;
        capabilities_.models = {model};
        capabilities_.limitations = {"a cell takes only the shunts of the configuration's choices: states the mechanism cannot produce are not offered",
                                     "Kirchhoff plates; equivalent isotropic cells; the absorbing border reflects a little",
                                     "an optimized configuration is a prediction of the model, not a validated device"};
        capabilities_.threadSafe = true;
        finishBinding();
    }

    opt::Evaluation evaluate(const std::map<std::string, double, std::less<>>& bindings, const std::string& modelId, JobContext*) const override
    {
        using clock = std::chrono::steady_clock;
        const auto start = clock::now();
        opt::Evaluation e;
        auto fail = [&](opt::Evaluation::Status status, const std::string& message) {
            e.status = status;
            e.message = message;
            return e;
        };
        if (modelId != kModel)
            return fail(opt::Evaluation::Status::Refused, std::string("the programmable plate is evaluated by ") + kModel + ", not '" + modelId + "'");
        auto project = build(bindings);
        if (!project)
            return fail(opt::Evaluation::Status::InvalidDesign, project.message());
        auto w = fpcm::workspaceOf(*project.value());
        if (!w)
            return fail(opt::Evaluation::Status::Failed, w.message());
        FpcmConfiguration cfg;
        const fpcm::StateSnapshot* design = nullptr;
        for (const auto& s : w.value().history)
            if (s.id == kDesignSnapshot)
                design = &s;
        if (design) {
            auto c = configurationFromSnapshot(w.value(), *design, frequency_);
            if (!c)
                return fail(opt::Evaluation::Status::InvalidDesign, c.message());
            cfg = c.take();
        } else {
            cfg = baselineConfiguration();
        }
        auto field = solvePlateWave(w.value(), cfg, plate_, source_, targets_, frequency_);
        if (!field)
            return fail(opt::Evaluation::Status::Failed, field.message());
        const FpcmWaveField& f = field.value();
        auto cmp = compareWaveFields(baseline_, f, search_);
        if (!cmp)
            return fail(opt::Evaluation::Status::Failed, cmp.message());
        for (const auto& t : cmp.value().targets) {
            e.quantities["target." + t.id + ".energy"] = t.configured;
            e.quantities["target." + t.id + ".ratio"] = t.ratio;
            e.quantities["target." + t.id + ".suppression"] = t.suppression;
            e.quantities["target." + t.id + ".share"] = t.configuredShare;
        }
        e.quantities["total.energy"] = f.totalEnergy;
        e.quantities["inputPower"] = f.inputPower;
        e.quantities["dissipatedPower"] = f.dissipatedPower;
        int switched = 0;
        for (const auto& c : cfg.cells)
            switched += c.shunt && c.shunt->kind != baselineChoice_;
        e.quantities["switchedCells"] = switched;
        e.quantities["peak.x"] = cmp.value().configuredPeakX;
        e.quantities["peak.y"] = cmp.value().configuredPeakY;
        e.warnings = f.warnings;
        e.warnings.push_back("an optimized configuration is a prediction of the model, not a validated device");
        e.model.modelId = kModel;
        e.model.modelName = "Programmable plate, flexural waves";
        e.model.version = "1";
        e.model.fidelity = opt::Fidelity::Reduced;
        e.model.assumptions = f.assumptions;
        e.model.settings = {{"frequency", frequency_}, {"elementsPerWavelength", f.elementsPerWavelength}};
        e.model.adapterId = kFpcmAdapterId;
        e.model.adapterVersion = "1";
        e.model.snapshotKey = snapshotKey();
        e.details = {{"configuration", cfg.toJson()}, {"cellLossFactor", f.cellLossFactor}};
        e.seconds = std::chrono::duration<double>(clock::now() - start).count();
        return e;
    }

protected:
    Result<bool> applyDomainBinding(Project& project, std::string_view key, double value) const override
    {
        if (key.substr(0, std::string_view(kPrefix).size()) != kPrefix)
            return false;
        const std::string cell(key.substr(std::string_view(kPrefix).size()));
        const auto comma = cell.find(',');
        if (comma == std::string::npos)
            return Result<bool>::failure("'" + std::string(key) + "' names no cell (fpcm/cell/<ix>,<iy>)");
        const int ix = std::stoi(cell.substr(0, comma)), iy = std::stoi(cell.substr(comma + 1));
        const fpcm::ProgrammableRegion* r = workspace_.region(region_);
        if (ix < 0 || iy < 0 || ix >= r->cellsX || iy >= r->cellsY)
            return Result<bool>::failure("the cell (" + cell + ") is not in the region '" + region_ + "'");
        const double index = std::round(value);
        if (index < 0.0 || index >= double(choices_.size()) || std::abs(value - index) > 1e-9)
            return Result<bool>::failure("'" + std::string(key) + "' is a choice index from 0 to " + std::to_string(choices_.size() - 1));
        auto w = fpcm::workspaceOf(project);
        if (!w)
            return Result<bool>::failure(w.message());
        fpcm::Workspace ws = w.take();
        fpcm::StateSnapshot* design = nullptr;
        for (auto& s : ws.history)
            if (s.id == kDesignSnapshot)
                design = &s;
        if (!design) {
            auto s = snapshotFromConfiguration(ws, baselineConfiguration(), kDesignSnapshot, std::string(kModel) + " (the optimization's design)");
            if (!s)
                return Result<bool>::failure(s.message());
            ws.history.push_back(s.take());
            design = &ws.history.back();
        }
        const std::string& kind = choices_[size_t(index)];
        auto& point = design->cells[size_t(iy * r->cellsX + ix)];
        point["shunt"] = {double(shuntCode(kind))};
        point["shuntValue"] = {kind == "resistance" ? cellResistance() : 0.0};
        fpcm::storeWorkspace(project, ws);
        return true;
    }

private:
    double cellResistance() const
    {
        if (resistance_ > 0.0)
            return resistance_;
        const fpcm::ProgrammableRegion* r = workspace_.region(region_);
        auto R = optimalResistance(*workspace_.material(r->material), r->thickness, (r->length / r->cellsX) * (r->width / r->cellsY), frequency_);
        return R ? R.value() : 0.0;
    }
    FpcmConfiguration baselineConfiguration() const
    {
        const fpcm::ProgrammableRegion* r = workspace_.region(region_);
        FpcmConfiguration c;
        c.region = region_;
        c.frequency = frequency_;
        for (int i = 0; i < r->cellCount(); ++i)
            c.cells.push_back({{}, FpcmShunt{baselineChoice_, 0.0, baselineChoice_ == "resistance" ? cellResistance() : 0.0}});
        return c;
    }

    fpcm::Workspace workspace_;
    FpcmPlate plate_;
    FpcmWaveSource source_;
    std::vector<FpcmWaveTarget> targets_;
    FpcmWaveTarget search_;
    std::vector<std::string> choices_;
    double resistance_ = 0.0;
    FpcmWaveField baseline_;
    std::string region_, baselineChoice_;
    double frequency_ = 0.0;
};

}  // namespace

Result<FpcmPlate> plateFromJson(const json& j)
{
    if (!j.is_object())
        return Result<FpcmPlate>::failure("the plate is an object");
    FpcmPlate p;
    p.length = j.value("length", 0.0);
    p.width = j.value("width", 0.0);
    p.regionX = j.value("regionX", 0.0);
    p.regionY = j.value("regionY", 0.0);
    p.youngsModulus = j.value("youngsModulus", 0.0);
    p.poissonRatio = j.value("poissonRatio", 0.0);
    p.density = j.value("density", 0.0);
    p.thickness = j.value("thickness", 0.0);
    p.lossFactor = j.value("lossFactor", 0.0);
    p.substrate = j.value("substrate", std::string("substrate"));
    p.provenance = j.value("provenance", std::string());
    p.elementsPerCell = j.value("elementsPerCell", 2);
    p.border = j.value("border", 0.0);
    p.borderLoss = j.value("borderLoss", 0.5);
    if (Status v = p.validate(); !v)
        return Result<FpcmPlate>::failure(v.message());
    return p;
}

Result<FpcmWaveSource> sourceFromJson(const json& j)
{
    if (!j.is_object())
        return Result<FpcmWaveSource>::failure("the source is an object");
    return FpcmWaveSource{j.value("kind", std::string("line")), j.value("position", 0.0), j.value("y", 0.0), j.value("amplitude", 1.0)};
}

Result<std::vector<FpcmWaveTarget>> targetsFromJson(const json& j)
{
    std::vector<FpcmWaveTarget> out;
    if (!j.is_array())
        return Result<std::vector<FpcmWaveTarget>>::failure("the targets are an array");
    for (const auto& t : j) {
        FpcmWaveTarget x{t.value("id", std::string()), t.value("x0", 0.0), t.value("y0", 0.0), t.value("x1", 0.0), t.value("y1", 0.0)};
        if (x.id.empty() || !(x.x1 > x.x0) || !(x.y1 > x.y0))
            return Result<std::vector<FpcmWaveTarget>>::failure("a target needs an id and a rectangle (x0 < x1, y0 < y1)");
        out.push_back(x);
    }
    return out;
}

Result<fpcm::StateSnapshot> snapshotFromConfiguration(const fpcm::Workspace& w, const FpcmConfiguration& cfg, const std::string& id, const std::string& modelConfiguration)
{
    using R = Result<fpcm::StateSnapshot>;
    const fpcm::ProgrammableRegion* r = w.region(cfg.region);
    if (!r)
        return R::failure("there is no programmable region '" + cfg.region + "'");
    const fpcm::FieldResponsiveMaterial* m = w.material(r->material);
    for (const char* key : {"shunt", "shuntValue"})
        if (std::none_of(m->state.begin(), m->state.end(), [&](const materialstate::StateVariable& v) { return v.key == key; }))
            return R::failure("'" + m->id + "' has no state variable '" + key + "' to hold a cell's shunt");
    if (int(cfg.cells.size()) != r->cellCount())
        return R::failure("the configuration does not command every cell");
    fpcm::StateSnapshot s;
    s.id = id;
    s.region = r->id;
    s.kind = "commanded";
    s.materialRevision = m->revision();
    s.modelConfiguration = modelConfiguration;
    s.source = cfg.source.empty() ? "coupling/FpcmOptimization" : cfg.source;
    for (const auto& c : cfg.cells) {
        if (!c.shunt)
            return R::failure("a cell has no shunt");
        const int code = shuntCode(c.shunt->kind);
        if (code < 0)
            return R::failure("the shunt '" + c.shunt->kind + "' is not one a snapshot can hold");
        const double value = c.shunt->kind == "resistance" ? c.shunt->resistance : c.shunt->kind == "capacitance" ? c.shunt->capacitance : 0.0;
        s.cells.push_back({{"shunt", {double(code)}}, {"shuntValue", {value}}});
    }
    return s;
}

Result<FpcmConfiguration> configurationFromSnapshot(const fpcm::Workspace& w, const fpcm::StateSnapshot& s, double frequency)
{
    using R = Result<FpcmConfiguration>;
    const fpcm::ProgrammableRegion* r = w.region(s.region);
    if (!r)
        return R::failure("there is no programmable region '" + s.region + "'");
    if (s.kind != "commanded")
        return R::failure("a configuration is commanded; the snapshot '" + s.id + "' is " + s.kind);
    FpcmConfiguration c;
    c.id = s.id;
    c.region = s.region;
    c.frequency = frequency;
    c.source = "the commanded snapshot '" + s.id + "'";
    for (const auto& p : s.cells) {
        auto it = p.find("shunt");
        if (it == p.end() || it->second.empty())
            return R::failure("a cell of '" + s.id + "' holds no shunt");
        const char* kind = shuntKind(int(std::round(it->second[0])));
        if (!*kind)
            return R::failure("a cell of '" + s.id + "' holds an unknown shunt code");
        auto v = p.find("shuntValue");
        const double value = v == p.end() || v->second.empty() ? 0.0 : v->second[0];
        FpcmShunt sh{kind, 0.0, 0.0};
        if (sh.kind == "resistance")
            sh.resistance = value;
        if (sh.kind == "capacitance")
            sh.capacitance = value;
        c.cells.push_back({{}, sh});
    }
    return c;
}

Result<std::vector<FpcmCellSensitivity>> cellSensitivity(const fpcm::Workspace& w, const FpcmConfiguration& cfg, const FpcmPlate& plate, const FpcmWaveSource& source,
                                                         const FpcmWaveTarget& target, double frequency, const std::vector<FpcmShunt>& alternatives)
{
    using R = Result<std::vector<FpcmCellSensitivity>>;
    auto nominal = solvePlateWave(w, cfg, plate, source, {target}, frequency);
    if (!nominal)
        return R::failure(nominal.message());
    const double e0 = nominal.value().targetEnergy.at(target.id);
    if (!(e0 > 0.0))
        return R::failure("the target holds no energy: its sensitivity is undefined");
    std::vector<FpcmCellSensitivity> out;
    for (size_t c = 0; c < cfg.cells.size(); ++c)
        for (const auto& alt : alternatives) {
            if (cfg.cells[c].shunt && cfg.cells[c].shunt->kind == alt.kind)
                continue;
            FpcmConfiguration changed = cfg;
            changed.cells[c].shunt = alt;
            auto f = solvePlateWave(w, changed, plate, source, {target}, frequency);
            if (!f)
                return R::failure(f.message());
            out.push_back({int(c), cfg.cells[c].shunt ? cfg.cells[c].shunt->kind : "", alt.kind, (f.value().targetEnergy.at(target.id) - e0) / e0});
        }
    return out;
}

Result<std::shared_ptr<const opt::DesignEvaluator>> bindFpcmAdapter(const json& snapshot, const json& configuration)
{
    using R = Result<std::shared_ptr<const opt::DesignEvaluator>>;
    auto project = opt::projectFromSnapshot(snapshot);
    if (!project)
        return R::failure(project.message());
    auto w = fpcm::workspaceOf(*project.value());
    if (!w)
        return R::failure(w.message());
    const std::string regionId = configuration.value("region", std::string());
    const fpcm::ProgrammableRegion* r = w.value().region(regionId);
    if (!r)
        return R::failure("the project has no programmable region '" + regionId + "'");
    const fpcm::FieldResponsiveMaterial* m = w.value().material(r->material);
    if (!m || m->mechanism != "piezoelectric.shunt-stiffness")
        return R::failure("the programmable plate's cells are shunted piezoelectric patches (mechanism piezoelectric.shunt-stiffness)");
    const double frequency = configuration.value("frequency", 0.0);
    if (!(frequency > 0.0))
        return R::failure("the configuration needs the frequency (Hz)");
    auto plate = plateFromJson(configuration.value("plate", json()));
    if (!plate)
        return R::failure(plate.message());
    auto source = sourceFromJson(configuration.value("source", json()));
    if (!source)
        return R::failure(source.message());
    auto targets = targetsFromJson(configuration.value("targets", json::array()));
    if (!targets)
        return R::failure(targets.message());
    if (targets.value().empty())
        return R::failure("at least one target region");
    const json s = configuration.value("search", json::object());
    FpcmWaveTarget search{"search", s.value("x0", 0.0), s.value("y0", 0.0), s.value("x1", plate.value().length), s.value("y1", plate.value().width)};
    std::vector<std::string> choices = configuration.value("choices", std::vector<std::string>{"short", "open"});
    for (const auto& c : choices)
        if (c != "short" && c != "open" && c != "resistance")
            return R::failure("a cell's choices are short, open and resistance (a capacitance is a continuous choice not offered here), not '" + c + "'");
    if (choices.size() < 2)
        return R::failure("at least two choices per cell");
    const std::string baselineChoice = configuration.value("baseline", std::string("short"));
    if (std::find(choices.begin(), choices.end(), baselineChoice) == choices.end())
        return R::failure("the baseline state is one of the choices");
    double resistance = configuration.value("resistance", 0.0);
    if (resistance <= 0.0) {
        auto opt = optimalResistance(*m, r->thickness, (r->length / r->cellsX) * (r->width / r->cellsY), frequency);
        if (!opt)
            return R::failure(opt.message());
        resistance = opt.value();
    }
    // The baseline field, once: every cell in the baseline state.
    FpcmConfiguration base;
    base.region = regionId;
    base.frequency = frequency;
    for (int i = 0; i < r->cellCount(); ++i)
        base.cells.push_back({{}, FpcmShunt{baselineChoice, 0.0, baselineChoice == "resistance" ? resistance : 0.0}});
    const auto start = std::chrono::steady_clock::now();
    auto baseline = solvePlateWave(w.value(), base, plate.value(), source.value(), targets.value(), frequency);
    if (!baseline)
        return R::failure("the baseline field: " + baseline.message());
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    json cfg = configuration;
    cfg["resistance"] = resistance;
    return R(std::make_shared<FpcmAdapter>(snapshot, cfg, w.take(), plate.value(), source.value(), targets.take(), search, choices, resistance, baseline.take(), seconds));
}

void registerFpcmOptimization(opt::AdapterRegistry& registry)
{
    registry.add(kFpcmAdapterId, "Field-programmable material: the cells of a programmable plate", bindFpcmAdapter);
}

}  // namespace resonant::coupling
