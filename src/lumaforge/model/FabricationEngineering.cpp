#include "FabricationEngineering.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <system_error>

namespace lumaforge {

using nlohmann::json;
using resonant::Result;
using resonant::Status;
namespace fab = resonant::fabrication;
namespace optics = resonant::optics;
namespace fs = std::filesystem;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;

std::string fmt(const char* f, double a)
{
    char b[160];
    std::snprintf(b, sizeof b, f, a);
    return b;
}

template <class T>
std::string idOf(const T& t)
{
    return t.id;
}

template <class T>
void put(std::vector<T>& list, const T& item)
{
    for (T& x : list)
        if (idOf(x) == idOf(item)) {
            x = item;
            return;
        }
    list.push_back(item);
}

// A profile of a kind from JSON, as its own type, and back.
Result<json> parseProfile(const std::string& kind, const json& j, std::string* id)
{
    auto done = [&](const auto& r) -> Result<json> {
        if (!r)
            return Result<json>::failure(kind + ": " + r.message());
        if (id)
            *id = r.value().id;
        return r.value().toJson();
    };
    if (kind == "device")
        return done(fab::deviceProfileFromJson(j));
    if (kind == "process") {
        auto p = fab::processProfileFromJson(j);
        if (p && p.value().id.empty())
            return Result<json>::failure("process: a process profile needs an id");
        return done(p);
    }
    if (kind == "material")
        return done(optics::materialProfileFromJson(j));
    if (kind == "chain")
        return done(fab::replicationChainFromJson(j));
    if (kind == "calibration")
        return done(fab::calibrationFromJson(j));
    return Result<json>::failure("a profile's kind is device, process, material, chain or calibration");
}

const char* sectionKey(const std::string& kind)
{
    if (kind == "device")
        return "devices";
    if (kind == "process")
        return "processes";
    if (kind == "material")
        return "materials";
    if (kind == "chain")
        return "chains";
    return "calibrations";
}

void addTo(FabricationLibrary& l, const std::string& kind, const json& normalized, const std::string& origin)
{
    if (kind == "device")
        put(l.devices, fab::deviceProfileFromJson(normalized).value());
    else if (kind == "process")
        put(l.processes, fab::processProfileFromJson(normalized).value());
    else if (kind == "material")
        put(l.materials, optics::materialProfileFromJson(normalized).value());
    else if (kind == "chain")
        put(l.chains, fab::replicationChainFromJson(normalized).value());
    else
        put(l.calibrations, fab::calibrationFromJson(normalized).value());
    l.origins[kind + ":" + normalized.value("id", std::string())] = origin;
}

bool safeId(const std::string& id)
{
    if (id.empty() || id.size() > 96 || id.front() == '.')
        return false;
    for (char c : id)
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == '.'))
            return false;
    return true;
}

int nextVersion(const std::string& version)
{
    try {
        return std::stoi(version) + 1;
    } catch (...) {
        return 2;
    }
}

template <class T>
const T* find(const std::vector<T>& list, const std::string& id)
{
    for (const T& x : list)
        if (x.id == id)
            return &x;
    return nullptr;
}

}  // namespace

const std::vector<std::string>& fabricationProfileKinds()
{
    static const std::vector<std::string> k = {"device", "process", "material", "chain", "calibration"};
    return k;
}

Result<json> normalizeFabricationProfile(const std::string& kind, const json& profile)
{
    return parseProfile(kind, profile, nullptr);
}

FabricationLibrary FabricationLibrary::assemble(const fs::path& userDirectory, const json& section, const json& calibrations)
{
    FabricationLibrary l;
    for (const fab::DeviceProfile& d : fab::deviceTemplates())
        addTo(l, "device", d.toJson(), "builtin");
    for (const fab::ProcessProfile& p : fab::genericProcessProfiles())
        addTo(l, "process", p.toJson(), "builtin");
    for (const optics::MaterialProfile& m : optics::materialProfiles())
        addTo(l, "material", m.toJson(), "builtin");
    for (const fab::ReplicationChain& c : fab::replicationChains())
        addTo(l, "chain", c.toJson(), "builtin");
    std::error_code ec;
    if (!userDirectory.empty() && fs::is_directory(userDirectory, ec))
        for (const std::string& kind : fabricationProfileKinds()) {
            const fs::path dir = userDirectory / (kind + "s");
            if (!fs::is_directory(dir, ec))
                continue;
            std::vector<fs::path> files;
            for (const auto& e : fs::directory_iterator(dir, ec))
                if (e.path().extension() == ".json")
                    files.push_back(e.path());
            std::sort(files.begin(), files.end());
            for (const fs::path& f : files) {
                std::ifstream in(f);
                json j = json::parse(in, nullptr, false);
                if (j.is_discarded()) {
                    l.problems.push_back(f.string() + ": not JSON");
                    continue;
                }
                auto n = parseProfile(kind, j, nullptr);
                if (!n) {
                    l.problems.push_back(f.string() + ": " + n.message());
                    continue;
                }
                addTo(l, kind, n.value(), "user");
            }
        }
    if (section.is_object())
        for (const std::string& kind : {std::string("device"), std::string("process"), std::string("material"), std::string("chain")})
            for (const json& j : section.value(sectionKey(kind), json::array()))
                if (auto n = parseProfile(kind, j, nullptr))
                    addTo(l, kind, n.value(), "project");
    if (calibrations.is_array())
        for (const json& j : calibrations)
            if (auto n = parseProfile("calibration", j, nullptr))
                addTo(l, "calibration", n.value(), "project");
    return l;
}

std::string FabricationLibrary::origin(const std::string& kind, const std::string& id) const
{
    const auto it = origins.find(kind + ":" + id);
    return it == origins.end() ? std::string() : it->second;
}

json FabricationLibrary::toJson() const
{
    auto list = [&](const auto& items, const std::string& kind) {
        json out = json::array();
        for (const auto& x : items) {
            json j = x.toJson();
            j["origin"] = origin(kind, x.id);
            out.push_back(j);
        }
        return out;
    };
    return {{"devices", list(devices, "device")},
            {"processes", list(processes, "process")},
            {"materials", list(materials, "material")},
            {"chains", list(chains, "chain")},
            {"calibrations", list(calibrations, "calibration")},
            {"problems", problems},
            {"note", "Built-in profiles are generic templates (nominal orders of magnitude, nothing demonstrated); the 20 W 1064 nm fiber "
                     "laser states only its wavelength and power. A demonstrated value comes only from a calibration of that machine, "
                     "process and material."}};
}

Status validateFabricationEngineering(const json& section, const json& calibrations)
{
    if (!section.is_object())
        return Status::failure("fabricationEngineering must be an object");
    for (const auto& [key, value] : section.items()) {
        if (key == "selection") {
            if (auto s = fabricationSelectionFromJson(value); !s)
                return Status::failure("fabricationEngineering.selection: " + s.message());
            continue;
        }
        std::string kind;
        for (const std::string& k : {std::string("device"), std::string("process"), std::string("material"), std::string("chain")})
            if (key == sectionKey(k))
                kind = k;
        if (kind.empty())
            return Status::failure("fabricationEngineering has an unknown section '" + key + "'");
        if (!value.is_array())
            return Status::failure("fabricationEngineering." + key + " must be an array");
        for (const json& j : value)
            if (auto n = parseProfile(kind, j, nullptr); !n)
                return Status::failure("fabricationEngineering." + key + ": " + n.message());
    }
    if (!calibrations.is_array())
        return Status::failure("calibrations must be an array");
    for (const json& j : calibrations)
        if (auto n = parseProfile("calibration", j, nullptr); !n)
            return Status::failure("calibrations: " + n.message());
    return Status::success();
}

Result<json> saveProjectProfile(json& section, json& calibrations, const std::string& kind, const json& profile,
                                const FabricationLibrary& library, const std::string& change, const std::string& date)
{
    using R = Result<json>;
    std::string id;
    auto normalized = parseProfile(kind, profile, &id);
    if (!normalized)
        return normalized;
    if (!safeId(id))
        return R::failure("a profile's id is letters, digits, '-', '_' and '.' (at most 96)");
    json saved = normalized.value();
    if (kind == "device") {
        if (const fab::DeviceProfile* previous = find(library.devices, id)) {
            auto revised = fab::reviseDevice(*previous, fab::deviceProfileFromJson(saved).value(),
                                             change.empty() ? std::string("edited") : change, date);
            if (!revised)
                return R::failure(revised.message());
            saved = revised.value().toJson();
        }
    } else if (kind == "process" || kind == "material") {
        const std::string previousVersion = kind == "process" ? (find(library.processes, id) ? find(library.processes, id)->version : "")
                                                              : (find(library.materials, id) ? find(library.materials, id)->version : "");
        if (!previousVersion.empty())
            saved["version"] = std::to_string(nextVersion(previousVersion));
    }
    json& list = kind == "calibration" ? calibrations : section[sectionKey(kind)];
    if (!list.is_array())
        list = json::array();
    bool replaced = false;
    for (json& x : list)
        if (x.value("id", std::string()) == id) {
            x = saved;
            replaced = true;
        }
    if (!replaced)
        list.push_back(saved);
    return saved;
}

Result<fs::path> saveUserProfile(const fs::path& directory, const std::string& kind, const json& profile)
{
    using R = Result<fs::path>;
    if (directory.empty())
        return R::failure("no user library folder is set");
    std::string id;
    auto normalized = parseProfile(kind, profile, &id);
    if (!normalized)
        return R::failure(normalized.message());
    if (!safeId(id))
        return R::failure("a profile's id is letters, digits, '-', '_' and '.' (at most 96)");
    const fs::path dir = directory / (kind + "s");
    std::error_code ec;
    fs::create_directories(dir, ec);
    const fs::path file = dir / (id + ".json"), temporary = dir / (id + ".json.partial");
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        out << normalized.value().dump(2) << "\n";
        if (!out)
            return R::failure("cannot write " + file.string());
    }
    fs::rename(temporary, file, ec);
    if (ec)
        return R::failure("cannot write " + file.string() + ": " + ec.message());
    return file;
}

json FabricationSelection::toJson() const
{
    return {{"process", process}, {"device", device}, {"material", material}, {"chain", chain}, {"job", job}};
}

Result<FabricationSelection> fabricationSelectionFromJson(const json& j)
{
    using R = Result<FabricationSelection>;
    FabricationSelection s;
    if (j.is_null())
        return s;
    if (!j.is_object())
        return R::failure("a selection is {process, device, material, chain, job}");
    for (auto [key, target] : {std::pair<const char*, std::string*>{"process", &s.process},
                               {"device", &s.device},
                               {"material", &s.material},
                               {"chain", &s.chain}}) {
        if (!j.contains(key) || j[key].is_null())
            continue;
        if (!j[key].is_string())
            return R::failure(std::string(key) + " is an id");
        *target = j[key].get<std::string>();
    }
    s.job = j.value("job", json::object());
    if (!s.job.is_object())
        return R::failure("job is the job's settings");
    if (auto settings = fab::jobSettingsFromJson(s.job); !settings)
        return R::failure("job: " + settings.message());
    return s;
}

json ResolvedProcess::toJson() const
{
    json j = {{"profile", profile.toJson()}, {"statements", statements}};
    j["device"] = device ? device->toJson() : json(nullptr);
    j["material"] = material ? material->toJson() : json(nullptr);
    j["depthPerPass"] = depthPerPass > 0.0 ? json(depthPerPass) : json(nullptr);
    return j;
}

Result<ResolvedProcess> resolveProcess(const FabricationLibrary& library, const std::string& processId, const std::string& deviceId,
                                       const std::string& materialId)
{
    using R = Result<ResolvedProcess>;
    const fab::ProcessProfile* process = find(library.processes, processId);
    if (!process)
        return R::failure("no process profile '" + processId + "' (fabrication.library lists them)");
    ResolvedProcess r;
    r.profile = *process;
    if (!materialId.empty()) {
        const optics::MaterialProfile* m = find(library.materials, materialId);
        if (!m)
            return R::failure("no material profile '" + materialId + "'");
        r.material = *m;
    }
    if (deviceId.empty()) {
        r.statements.push_back("No device chosen: the process is judged on its family's nominal values.");
        return r;
    }
    const fab::DeviceProfile* device = find(library.devices, deviceId);
    if (!device)
        return R::failure("no device profile '" + deviceId + "'");
    auto effective = fab::effectiveProcess(*process, *device);
    if (!effective)
        return R::failure(effective.message());
    r.profile = effective.value().profile;
    r.device = *device;
    r.statements = effective.value().statements;
    if (r.material) {
        optics::MaterialUse use = optics::materialForDevice(*r.material, device->id);
        r.material = use.material;
        r.statements.insert(r.statements.end(), use.statements.begin(), use.statements.end());
    }
    // The device's calibration on this process and material: the one it names, else the library's.
    const fab::CalibrationProfile* calibration = nullptr;
    std::vector<const fab::CalibrationProfile*> other;
    for (const fab::CalibrationProfile& c : library.calibrations)
        if (c.device == device->id && c.process == process->id) {
            if (c.material == materialId && (!calibration || c.id == device->calibration))
                calibration = &c;
            else if (c.material != materialId)
                other.push_back(&c);
        }
    if (calibration) {
        auto applied = fab::applyCalibration(r.profile, r.device.value(), *calibration, materialId);
        if (!applied)
            return R::failure(applied.message());
        r.profile = applied.value().profile;
        if (r.material)
            r.profile.material = r.material->name;
        r.device = applied.value().device;
        r.depthPerPass = applied.value().depthPerPass;
        r.statements.insert(r.statements.end(), applied.value().statements.begin(), applied.value().statements.end());
    } else {
        for (const fab::CalibrationProfile* c : other)
            r.statements.push_back("The calibration '" + c->id + "' was measured on " + c->material + ", not on " +
                                   (materialId.empty() ? std::string("the chosen material (none)") : materialId) +
                                   ": not applied (a characterization of one material is never reused for another).");
        if (other.empty())
            r.statements.push_back("No calibration of this device on this process and material: nothing is demonstrated.");
    }
    return r;
}

fab::AssessmentNeeds needsOf(const ResolvedProcess& resolved, double maxRoughness)
{
    fab::AssessmentNeeds n;
    if (resolved.material)
        n.material = resolved.material->name;
    n.maxRoughness = maxRoughness;
    return n;
}

json ReplicationAssessment::toJson(bool withValues) const
{
    json j = assessment.toJson(withValues);
    j["replication"] = chain.toJson(false);
    j["statements"] = statements;
    return j;
}

Result<ReplicationAssessment> assessReplication(const DiffractiveDesign& design, const ResolvedProcess& process,
                                                const fab::ReplicationChain& chain, const std::vector<fab::ProcessProfile>& library,
                                                bool precompensate, bool preview, resonant::compute::ThreadPool* pool)
{
    using R = Result<ReplicationAssessment>;
    if (Status v = fab::validateReplicationChain(chain); !v)
        return R::failure(v.message());
    double period = 0.0;
    if (auto d = withRecommendedStructure(design, pool); d && d.value().structure.primitive.find("grating") != std::string::npos)
        period = d.value().structure.period;
    std::optional<fab::ReplicationResult> captured;
    std::string failure;
    fab::ReplicationChain inverting = chain;  // the chain without shrinkage: the part's polarity only
    for (fab::ReplicationStep& s : inverting.steps)
        s.shrinkage = s.depthShrinkage = 0.0;
    FabricationRoute route;
    route.needs = needsOf(process);
    route.madeTitle = "The copy (" + chain.name + ") of the master " + process.profile.name + " would make";
    route.make = [&](const fab::MicroRelief& ideal, const fab::ProcessProfile& p) {
        fab::AsMade out;
        out.relief = ideal;
        auto part = fab::precompensate(ideal, precompensate ? chain : inverting);
        if (!part) {
            failure = part.message();
            return out;
        }
        for (const std::string& s : part.value().statements)
            out.changes.push_back("The part made: " + s);
        const fab::AsMade made = fab::asMadeRelief(part.value().part, p);
        for (const std::string& c : made.changes)
            out.changes.push_back("The part made: " + c);
        auto copy = fab::replicate(made.relief, chain, period, design.wavelength);
        if (!copy) {
            failure = copy.message();
            return out;
        }
        for (const fab::ReplicationStage& stage : copy.value().stages)
            for (const std::string& c : stage.changes)
                out.changes.push_back(stage.label + ": " + c);
        for (const fab::ReplicationWarning& w : copy.value().warnings)
            out.changes.push_back("Warning: " + w.message);
        out.relief = copy.value().copy;
        // The copy's heights on the master's grid: its lateral scale moves no figure of a thin
        // element, only the angles and the pattern's size (stated beside).
        out.relief.dx = ideal.dx;
        out.relief.dy = ideal.dy;
        captured = copy.value();
        return out;
    };
    auto a = assessFabrication(design, process.profile, library, preview, pool, route);
    if (!a)
        return R::failure(a.message());
    if (!failure.empty())
        return R::failure(failure);
    if (!captured)
        return R::failure("the replication was not computed");
    ReplicationAssessment out;
    out.assessment = a.take();
    out.chain = *captured;
    out.statements = captured->statements;
    out.statements.push_back("The copy's figure is simulated on the master's grid with the copy's heights (its depth, rounding and lost "
                             "detail); its lateral scale " +
                             fmt("%.5f", captured->lateralScale) +
                             " changes no figure of a thin element in scalar optics, only the angles and the pattern's size (above).");
    if (!precompensate)
        out.statements.push_back("Not precompensated: the master has the design's own scale and depth.");
    out.statements.push_back("Replication: " + captured->summary);
    return out;
}

json FabricationVariant::toJson() const
{
    return {{"id", id},
            {"label", label},
            {"tradeoff", tradeoff},
            {"levels", design.levels},
            {"deflection", design.deflection},
            {"separation", design.separation},
            {"assessment", assessment.toJson(false)}};
}

json FabricationOptimization::toJson() const
{
    json list = json::array();
    for (const FabricationVariant& v : variants)
        list.push_back(v.toJson());
    return {{"variants", list}, {"recommended", recommended}, {"originalIdeal", originalIdeal}, {"statements", statements}};
}

Result<FabricationOptimization> optimizeForProcess(const DiffractiveDesign& design, const ResolvedProcess& process,
                                                   const std::vector<fab::ProcessProfile>& library, bool preview,
                                                   resonant::compute::ThreadPool* pool)
{
    using R = Result<FabricationOptimization>;
    FabricationOptimization out;
    std::vector<FabricationVariant> candidates;
    FabricationVariant original;
    original.id = "original";
    original.label = "As designed";
    original.tradeoff = "none: the design as it is";
    original.design = design;
    candidates.push_back(original);
    const bool levelled = design.goal != "two-images" && design.goal != "structural-colour";
    if (levelled) {
        std::vector<int> levels;
        for (int l : {16, 8, 4, 2})
            if ((design.levels == 0 || l < design.levels) && (process.profile.maxLevels == 0 || l <= process.profile.maxLevels ||
                                                               process.profile.continuousRelief))
                levels.push_back(l);
        if (process.profile.maxLevels > 0 && !process.profile.continuousRelief && levels.size() > 2)
            levels.erase(levels.begin(), levels.end() - 2);
        else if (levels.size() > 2)
            levels = {levels.front(), levels.back()};
        for (int l : levels) {
            FabricationVariant v;
            v.id = "levels-" + std::to_string(l);
            v.label = std::to_string(l) + " levels";
            v.tradeoff = "coarser phase steps (" + (design.levels == 0 ? std::string("continuous") : std::to_string(design.levels) + " levels") +
                         " → " + std::to_string(l) + "): deeper single steps, fewer exposures or passes";
            v.design = design;
            v.design.levels = l;
            candidates.push_back(v);
        }
    }
    if (design.goal == "grating" || design.goal == "split") {
        for (double scale : {1.5, 2.0}) {
            FabricationVariant v;
            v.design = design;
            v.id = "period-" + fmt("%.1f", scale);
            v.label = "Period ×" + fmt("%.1f", scale);
            if (design.goal == "grating") {
                v.design.deflection = std::asin(std::sin(design.deflection) / scale);
                v.tradeoff = "larger features; the first order leaves at " + fmt("%.2f°", v.design.deflection * 180.0 / kPi) + " instead of " +
                             fmt("%.2f°", design.deflection * 180.0 / kPi);
            } else {
                v.design.separation = std::asin(std::sin(design.separation) / scale);
                v.tradeoff = "larger features; the beams are " + fmt("%.2f°", v.design.separation * 180.0 / kPi) + " apart instead of " +
                             fmt("%.2f°", design.separation * 180.0 / kPi);
            }
            candidates.push_back(v);
        }
    }
    const FabricationRoute route{needsOf(process), {}, {}};
    double best = -1.0;
    for (FabricationVariant& v : candidates) {
        if (Status s = validateDiffractiveDesign(v.design); !s)
            continue;
        auto a = assessFabrication(v.design, process.profile, library, preview, pool, route);
        if (!a) {
            if (v.id == "original")
                return R::failure(a.message());
            out.statements.push_back(v.label + ": " + a.message());
            continue;
        }
        v.assessment = a.take();
        if (v.id == "original")
            out.originalIdeal = v.assessment.ideal;
        const std::string& c = v.assessment.assessment.classification;
        if ((c == "feasible" || c == "feasible-reduced" || c == "experimental") && v.assessment.made > best * (1.0 + 1e-9)) {
            best = v.assessment.made;
            out.recommended = v.id;
        }
        out.variants.push_back(std::move(v));
    }
    if (!levelled)
        out.statements.push_back("No variant applies to this goal: its relief is designed for its conditions as a whole.");
    if (out.recommended.empty())
        out.statements.push_back("No variant is made by this process: choose another process (the alternatives) or change the design.");
    else
        out.statements.push_back("Every variant is simulated as designed and as made by the same model; none replaces the design until "
                                 "it is chosen.");
    if (design.goal == "beam-shape" || design.goal == "image" || design.goal == "hologram")
        out.statements.push_back("Larger cells for an inverse-designed element re-run its design: change the cells and design again.");
    return out;
}

json PreparedJob::toJson(bool withHatch, bool withValues) const
{
    return {{"job", job.toJson(withHatch)},
            {"preflight", preflight.toJson()},
            {"inspection", fab::inspectRelief(relief).toJson()},
            {"view", reliefView(relief, "job-relief", "The relief the job makes").toJson(withValues)},
            {"statements", statements}};
}

namespace {

Result<PreparedJob> prepareFor(const fab::MicroRelief& relief, const ResolvedProcess& process, const json& settings)
{
    using R = Result<PreparedJob>;
    if (!process.device)
        return R::failure("a job is prepared for a device: choose one (fabrication.library lists them)");
    auto s = fab::jobSettingsFromJson(settings.is_null() ? json::object() : settings);
    if (!s)
        return R::failure(s.message());
    PreparedJob out;
    fab::JobSettings js = s.value();
    if (js.material.empty() && process.material)
        js.material = process.material->name;
    if (js.depthPerPass <= 0.0 && process.depthPerPass > 0.0) {
        js.depthPerPass = process.depthPerPass;
        out.statements.push_back("The depth per pass is the calibration's (" + fmt("%.3g µm", process.depthPerPass * 1e6) + ").");
    }
    auto job = fab::prepareJob(relief, *process.device, process.profile, js);
    if (!job)
        return R::failure(job.message());
    out.relief = relief;
    out.job = job.take();
    out.preflight = fab::preflightJob(out.job, *process.device, process.profile, fab::inspectRelief(relief));
    return out;
}

}  // namespace

Result<PreparedJob> prepareDesignJob(const DiffractiveDesign& design, const ResolvedProcess& process, const json& settings)
{
    auto relief = diffractiveRelief(design, false);
    if (!relief)
        return Result<PreparedJob>::failure(relief.message());
    auto out = prepareFor(relief.value(), process, settings);
    if (!out)
        return out;
    const double side = std::max(static_cast<double>(relief.value().nx) * relief.value().dx,
                                 static_cast<double>(relief.value().ny) * relief.value().dy);
    if (side < 0.99 * design.aperture)
        out.value().statements.push_back("The relief is a tile of the periodic structure (" + fmt("%.4g µm", side * 1e6) +
                                         " across); it repeats over the " + fmt("%.3g mm", design.aperture * 1e3) +
                                         " element: the job covers one tile, to be stepped and repeated.");
    return out;
}

Result<PreparedJob> prepareArtifactJob(const fab::CalibrationArtifact& artifact, const ResolvedProcess& process, const json& settings)
{
    auto out = prepareFor(artifact.relief, process, settings);
    if (out)
        out.value().statements.push_back("The calibration artifact '" + artifact.label + "': " + artifact.description);
    return out;
}

Result<fab::CalibrationProfile> recordCalibration(const FabricationLibrary& library, const json& args, const std::string& date)
{
    using R = Result<fab::CalibrationProfile>;
    const std::string id = args.value("id", std::string());
    if (!safeId(id))
        return R::failure("a calibration needs an id of letters, digits, '-', '_' and '.'");
    fab::CalibrationProfile previous;
    if (const fab::CalibrationProfile* c = find(library.calibrations, id)) {
        previous = *c;
    } else {
        previous.id = id;
        previous.name = args.value("name", id);
        previous.device = args.value("device", std::string());
        previous.process = args.value("process", std::string());
        previous.material = args.value("material", std::string());
        if (!find(library.devices, previous.device))
            return R::failure("a new calibration names its device (fabrication.library lists them)");
        if (!find(library.processes, previous.process))
            return R::failure("a new calibration names its process");
        if (!find(library.materials, previous.material))
            return R::failure("a new calibration names its material (a material profile's id)");
    }
    for (const char* key : {"device", "process", "material"})
        if (args.contains(key) && args[key].is_string() && !args[key].get<std::string>().empty()) {
            const std::string given = args[key].get<std::string>();
            const std::string& own = std::string(key) == "device" ? previous.device : std::string(key) == "process" ? previous.process : previous.material;
            if (given != own)
                return R::failure("the calibration '" + id + "' belongs to " + std::string(key) + " '" + own + "', not '" + given +
                                  "': a characterization is never reused for another");
        }
    if (!args.contains("measurements") || !args["measurements"].is_array() || args["measurements"].empty())
        return R::failure("'measurements' lists what was measured: [{quantity, value, artifact?, method?, by?, note?}]");
    std::vector<fab::Measurement> added;
    for (const json& m : args["measurements"]) {
        if (!m.is_object() || !m.contains("value") || !m["value"].is_number())
            return R::failure("a measurement is {quantity, value (SI), artifact?, method?, by?, note?}");
        fab::Measurement x;
        x.quantity = m.value("quantity", std::string());
        x.value = m["value"].get<double>();
        x.artifact = m.value("artifact", std::string());
        x.method = m.value("method", std::string("manual"));
        x.by = m.value("by", std::string());
        x.note = m.value("note", std::string());
        x.date = m.value("date", std::string());
        added.push_back(x);
    }
    return fab::addMeasurements(previous, added, date, args.value("note", std::string()));
}

}  // namespace lumaforge
