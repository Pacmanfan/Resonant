// The optical engine's operations as documents (REQ-CHAT-20261206-006, RES-COPT-031). See the header.
#include "coupling/OpticsOperations.h"

#include "fabrication/MeshExport.h"
#include "fabrication/ReliefSolid.h"
#include "materials/Material.h"
#include "optics/OpticalMaterialData.h"
#include "optics/OpticsFidelity.h"
#include "simulation/Job.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

namespace resonant::coupling {

using nlohmann::json;
namespace fs = std::filesystem;
using namespace resonant::optics;

namespace {

bool hasOpticsExamples(const fs::path& root)
{
    std::error_code ec;
    return !root.empty() && fs::is_directory(root / "examples" / "optics", ec);
}

std::string examplesUnder(const fs::path& root)
{
    std::error_code ec;
    const fs::path p = fs::weakly_canonical(root / "examples" / "optics", ec);
    return (ec ? (root / "examples" / "optics").lexically_normal() : p).string();
}

json readJsonFile(const fs::path& path, std::string& error)
{
    std::ifstream in(path);
    if (!in) {
        error = "cannot read '" + path.string() + "'";
        return {};
    }
    json j = json::parse(in, nullptr, false);
    if (j.is_discarded() || !j.is_object()) {
        error = "'" + path.string() + "' is not a JSON object";
        return {};
    }
    return j;
}

std::string fileId(const std::string& id)
{
    std::string s;
    for (char ch : id)
        s += (std::isalnum(static_cast<unsigned char>(ch)) || ch == '-' || ch == '_' || ch == '.') ? ch : '-';
    return s.empty() ? std::string("map") : s;
}

// ---- result documents ---------------------------------------------------------------------------

json mapOf(const IrradianceMap& m, const std::string& id)
{
    json j = {{"id", id},       {"target", m.target}, {"layout", m.layout},   {"nx", m.nx},       {"ny", m.ny},
              {"width", m.width}, {"height", m.height}, {"quantity", "power per cell"}, {"unit", "W"},
              {"total", m.total()}, {"peakIrradiance", m.peak()}, {"meanIrradiance", m.mean()},
              {"rays", m.rays()},  {"values", m.power}};
    if (m.layout == "grid")
        j["cellArea"] = m.cellArea.empty() ? 0.0 : m.cellArea.front();
    else
        j["cellAreas"] = m.cellArea;
    j["rowOrder"] = "row 0 at y = -height/2, x to the right as seen from the light's side";
    return j;
}

json rasterMapOf(const Raster& r, const std::string& id, double width, double height, const std::string& quantity,
                 const std::string& unit)
{
    double total = 0, peak = 0;
    for (double v : r.v) {
        total += v;
        peak = std::max(peak, v);
    }
    const double cellArea = (r.nx > 0 && r.ny > 0) ? width * height / (double(r.nx) * r.ny) : 0.0;
    return {{"id", id},         {"layout", "grid"}, {"nx", r.nx},      {"ny", r.ny},      {"width", width},
            {"height", height}, {"quantity", quantity}, {"unit", unit}, {"total", total}, {"peak", peak},
            {"cellArea", cellArea}, {"values", r.v},
            {"rowOrder", "row 0 at y = -height/2, x to the right as seen from the light's side"}};
}

json targetMapOf(const TargetDistribution& t, const std::string& id)
{
    json j = rasterMapOf(t.raster(), id, t.width, t.height, "relative irradiance (peak 1)", "1");
    j["litFraction"] = t.litFraction();
    return j;
}

json geometryOf(const HeightField& f, const json& element)
{
    const std::string type = element.value("type", std::string("plate"));
    return {{"nx", f.nx},
            {"ny", f.ny},
            {"width", f.width},
            {"height", f.height},
            {"unit", "m"},
            {"element", type},
            {"thickness", element.value("thickness", 0.0)},
            {"minHeight", f.minZ()},
            {"maxHeight", f.maxZ()},
            {"sag", f.maxZ() - f.minZ()},
            {"meaning", type == "mirror" ? "the mirror's surface heights along its normal"
                                         : "the designed face's heights along its outward normal, from the face of the flat plate"},
            {"rowOrder", "z[j * nx + i] at x = -width/2 + i width/(nx-1), y = -height/2 + j height/(ny-1)"},
            {"heights", f.z}};
}

json analysisOf(const DesignResult& d, int inset, const json& spots, double spotRadius, const std::string& which)
{
    json a = json::object();
    const IrradianceMap* m = (which == "initial" ? d.initialTrace : d.finalTrace).map(d.spec.target.id);
    if (!m)
        return a;
    const double emitted = (which == "initial" ? d.initialTrace : d.finalTrace).ledger.incident;
    a["map"] = which;
    a["beam"] = analyseBeam(*m, d.target, emitted, inset).toJson();
    std::vector<Spot> list;
    if (spots.is_array() && !spots.empty())
        list = spotsOf(json{{"kind", "points"}, {"points", spots}}, spotRadius);
    else {
        const std::string kind = d.target.spec.value("kind", std::string());
        if (kind == "points" || kind == "grid")
            list = spotsOf(d.target.spec, spotRadius);
    }
    if (!list.empty()) {
        json s = json::array();
        for (const SpotMetrics& sm : analyseSpots(*m, list))
            s.push_back(sm.toJson());
        a["spots"] = s;
    }
    return a;
}

void addCausticDesign(json& out, const DesignResult& d, const std::string& prefix = {})
{
    out["maps"].push_back(targetMapOf(d.target, prefix + "target"));
    if (const IrradianceMap* m = d.initialTrace.map(d.spec.target.id))
        out["maps"].push_back(mapOf(*m, prefix + "initial"));
    if (const IrradianceMap* m = d.finalTrace.map(d.spec.target.id))
        out["maps"].push_back(mapOf(*m, prefix + "final"));
    if (prefix.empty()) {
        out["geometry"] = geometryOf(d.surface.field, d.spec.element);
        out["scene"] = d.finalScene.toJson();
        out["analysis"] = analysisOf(d, 1, json(), 2e-3, "final");
        out["analysis"]["before"] = analysisOf(d, 1, json(), 2e-3, "initial")["beam"];
    }
}

// ---- documents -----------------------------------------------------------------------------------

Status applyOverrides(OpticsDocument& d, const json& request)
{
    if (request.contains("fidelity")) {
        const std::string f = request.value("fidelity", std::string());
        if (!fidelityFromString(f))
            return Status::failure("fidelity '" + f + "': preview, standard or high");
        d.document["settings"]["fidelity"] = f;
    }
    if (request.contains("rays")) {
        // A whole number however it arrives: a JSON integer, or a double from a protobuf Struct.
        const json& r = request["rays"];
        const double v = r.is_number() ? r.get<double>() : 0.0;
        if (!(v >= 1.0) || v != std::floor(v) || v > 1e12)
            return Status::failure("rays: a positive whole number");
        d.document["settings"]["rays"] = static_cast<std::uint64_t>(v);
    }
    if (request.contains("selected") && d.origin.rfind("example:", 0) != 0) {
        const std::string s = request.value("selected", std::string());
        if (!d.document.contains("targets") || !d.document["targets"].is_object() || !d.document["targets"].contains(s))
            return Status::failure("selected: the document has no named target '" + s + "'");
        d.document["selected"] = s;
    }
    return Status::success();
}

Result<OpticsRun> finish(json out, std::shared_ptr<OpticsRunObjects> objects, JobContext* job)
{
    if (job && job->cancelRequested())
        return Result<OpticsRun>::failure("cancelled");
    OpticsRun run;
    run.document = std::move(out);
    run.objects = std::move(objects);
    return run;
}

// Reads the "result" a request names: its document and objects.
Result<OpticsPrevious> previousOf(const json& request, const OpticsInputs& inputs)
{
    using R = Result<OpticsPrevious>;
    const std::string id = request.value("result", std::string());
    if (!inputs.previous)
        return R::failure("results are not available here");
    auto p = inputs.previous(id);
    if (!p)
        return R::failure("there is no optics result '" + id + "'");
    return *p;
}

std::optional<Raster> rasterOf(const json& map)
{
    if (!map.is_object() || map.value("layout", std::string("grid")) != "grid" || !map.contains("values"))
        return std::nullopt;
    Raster r(map.value("nx", 0), map.value("ny", 0));
    const auto& v = map["values"];
    if (!v.is_array() || v.size() != r.v.size() || r.v.empty())
        return std::nullopt;
    for (std::size_t i = 0; i < r.v.size(); ++i)
        r.v[i] = v[i].get<double>();
    return r;
}

const json* findMap(const json& document, const std::string& id)
{
    if (!document.contains("maps"))
        return nullptr;
    for (const json& m : document["maps"])
        if (m.value("id", std::string()) == id)
            return &m;
    return nullptr;
}

}  // namespace

// ---- examples and the catalog --------------------------------------------------------------------

std::string opticsExamplesDirectory()
{
    if (const char* root = std::getenv("RESONANT_RESOURCE_ROOT"); root && *root && hasOpticsExamples(root))
        return examplesUnder(root);
    std::vector<fs::path> starts;
    std::error_code ec;
    const fs::path exe = fs::read_symlink("/proc/self/exe", ec);
    if (!ec) {
        const fs::path share = exe.parent_path() / ".." / "share" / "resonant";
        if (hasOpticsExamples(share))
            return examplesUnder(share);
        starts.push_back(exe.parent_path());
    }
    const fs::path cwd = fs::current_path(ec);
    if (!ec)
        starts.push_back(cwd);
    for (fs::path p : starts)
        for (int up = 0; up < 8 && !p.empty(); ++up) {
            if (hasOpticsExamples(p))
                return examplesUnder(p);
            if (p == p.parent_path())
                break;
            p = p.parent_path();
        }
    return {};
}

Result<OpticsDocument> opticsExample(const std::string& id, const std::string& selected)
{
    using R = Result<OpticsDocument>;
    if (id.empty() || id.find('/') != std::string::npos || id.find('\\') != std::string::npos || id.find("..") != std::string::npos)
        return R::failure("example '" + id + "': an example's id is its file name without \".json\"");
    const std::string dir = opticsExamplesDirectory();
    if (dir.empty())
        return R::failure("the example configurations (examples/optics) were not found; set RESONANT_RESOURCE_ROOT");
    std::string error;
    json j = readJsonFile(fs::path(dir) / (id + ".json"), error);
    if (!error.empty())
        return R::failure("example '" + id + "': " + error);
    if (!selected.empty()) {
        if (!j.contains("targets") || !j["targets"].is_object() || !j["targets"].contains(selected))
            return R::failure("example '" + id + "' has no named target '" + selected + "'");
        j["selected"] = selected;
    }
    auto kind = opticsDocumentKind(j);
    if (!kind)
        return R::failure("example '" + id + "': " + kind.message());
    OpticsDocument d;
    d.kind = kind.value();
    d.document = std::move(j);
    d.baseDirectory = dir;
    d.origin = "example:" + id;
    return d;
}

json opticsCatalog(const MaterialLibrary* projectMaterials)
{
    json c = {{"format", "resonant.optics-catalog"}, {"version", 1}, {"statement", geometricOpticsStatement()}};
    c["operations"] = json::array({
        {{"id", "validate"}, {"meaning", "parse a document with the engine's own validation; nothing runs"}},
        {{"id", "forward"}, {"meaning", "trace a scene, or a design's scene with its element unmodified: irradiance maps, the energy ledger, probes and volumes"}},
        {{"id", "design"}, {"meaning", "the inverse design of a design document (caustic, chromatic study, multi-condition or spatial), validated by forward simulation"}},
        {{"id", "analysis"}, {"meaning", "beam-shaping and spot metrics of a caustic design's result (\"result\") or of a design run first"}},
        {{"id", "sensitivity"}, {"meaning", "a sweep of one parameter of a caustic design's result: direction, angular extent, position, distance, relief, index, wavelength or rays"}},
        {{"id", "compare"}, {"meaning", "several results' irradiance maps on one scale, and against a target"}},
    });
    c["documents"] = json::array({
        {{"kind", "scene"}, {"format", "resonant.optical-scene"}, {"meaning", "sources, media, elements, targets, volumes and probes"}},
        {{"kind", "caustic-design"}, {"format", "resonant.caustic-design"}, {"meaning", "one element designed for one target distribution"}},
        {{"kind", "chromatic-study"}, {"format", "resonant.caustic-design"}, {"meaning", "a caustic design with a \"chromatic\" block: traced at several wavelengths, with variants"}},
        {{"kind", "multi-condition-design"}, {"format", "resonant.multi-condition-design"}, {"meaning", "one element, several illumination conditions, a picture each"}},
        {{"kind", "spatial-design"}, {"format", "resonant.spatial-design"}, {"meaning", "light concentrated at points, along lines and on planes in three dimensions"}},
    });
    json fid = json::array();
    for (Fidelity f : {Fidelity::Preview, Fidelity::Standard, Fidelity::High}) {
        const FidelityPreset& p = fidelityPreset(f);
        fid.push_back({{"id", toString(f)},
                       {"rays", p.rays},
                       {"targetResolution", p.targetResolution},
                       {"designResolution", p.designResolution},
                       {"designIterations", p.designIterations},
                       {"recordedPaths", p.recordedPaths}});
    }
    c["fidelities"] = fid;
    c["sources"] = json::array({"directional", "sun", "point", "extended", "spotlight", "led", "laser"});
    c["elements"] = json::array({"plate", "mirror", "lens", "surface", "absorber"});
    c["surfaces"] = json::array({"plane", "sphere", "height-field", "mesh"});
    c["targets"] = json::array({"plane", "sphere", "mesh"});
    c["distributions"] = json::array({"text", "image", "svg", "shapes", "points", "grid", "values"});
    c["spatialParts"] = json::array({"point", "line", "curve", "plane"});
    json materials = json::array();
    for (const ReferenceOpticalMaterial& m : referenceOpticalMaterials())
        materials.push_back({{"id", m.id},
                             {"name", m.name},
                             {"category", m.category},
                             {"wavelengthRange", {m.model.minWavelength, m.model.maxWavelength}},
                             {"source", m.source},
                             {"use", json{{"reference", m.id}}}});
    c["materials"] = materials;
    json project = json::array();
    if (projectMaterials)
        for (const Material& m : projectMaterials->materials())
            if (m.appliesTo(PhysicsDomain::Optical))
                project.push_back({{"id", m.id().str()}, {"name", m.name()}, {"use", json{{"material", m.id().str()}}}});
    c["projectMaterials"] = project;
    json parameters = json::array();
    for (const auto& [name, unit] : sensitivityParameters())
        parameters.push_back({{"id", name}, {"unit", unit}});
    c["sensitivityParameters"] = parameters;
    c["exportFormats"] = json::array({
        {{"id", "json"}, {"meaning", "result.json: the whole result document"}},
        {{"id", "csv"}, {"meaning", "each irradiance map (W per cell) and the geometry (heights, m) as CSV"}},
        {{"id", "stl"}, {"meaning", "the designed element as a closed solid (binary STL)"}},
        {{"id", "obj"}, {"meaning", "the designed element as a closed solid (Wavefront OBJ)"}},
        {{"id", "engine"}, {"meaning", "the engine's own outputs: pictures, reports, VTK volumes and ray paths (while the run is kept)"}},
    });
    json examples = json::array();
    const std::string dir = opticsExamplesDirectory();
    if (!dir.empty()) {
        std::vector<fs::path> files;
        std::error_code ec;
        for (const auto& e : fs::directory_iterator(dir, ec))
            if (e.path().extension() == ".json")
                files.push_back(e.path());
        std::sort(files.begin(), files.end());
        for (const fs::path& f : files) {
            std::string error;
            const json j = readJsonFile(f, error);
            if (!error.empty())
                continue;
            auto kind = opticsDocumentKind(j);
            if (!kind)
                continue;
            json e = {{"id", f.stem().string()},
                      {"name", j.value("name", f.stem().string())},
                      {"kind", kind.value()},
                      {"description", j.value("description", std::string())}};
            if (j.contains("targets") && j["targets"].is_object()) {
                json names = json::array();
                for (const auto& [name, unused] : j["targets"].items())
                    names.push_back(name);
                e["targets"] = names;
                e["selected"] = j.value("selected", std::string());
            }
            examples.push_back(e);
        }
    }
    c["examples"] = examples;
    c["examplesDirectory"] = dir;
    return c;
}

// ---- documents -----------------------------------------------------------------------------------

Result<std::string> opticsDocumentKind(const json& document)
{
    using R = Result<std::string>;
    if (!document.is_object())
        return R::failure("a document is a JSON object");
    const std::string f = document.value("format", std::string());
    if (f == "resonant.optical-scene")
        return std::string("scene");
    if (f == "resonant.caustic-design")
        return std::string(document.contains("chromatic") ? "chromatic-study" : "caustic-design");
    if (f == "resonant.multi-condition-design")
        return std::string("multi-condition-design");
    if (f == "resonant.spatial-design")
        return std::string("spatial-design");
    return R::failure("format '" + f +
                      "' is not an optics document (resonant.optical-scene, resonant.caustic-design, "
                      "resonant.multi-condition-design, resonant.spatial-design)");
}

Status validateOpticsDocument(const OpticsDocument& d, const MaterialLibrary* materials)
{
    if (d.kind == "scene") {
        auto s = OpticalScene::fromJson(d.document);
        if (!s)
            return Status::failure(s.message());
        auto c = compile(s.value(), materials);
        return c ? Status::success() : Status::failure(c.message());
    }
    if (d.kind == "caustic-design") {
        auto s = DesignSpec::fromJson(d.document, d.baseDirectory);
        if (!s)
            return Status::failure(s.message());
        auto c = compile(s.value().scene(), materials);
        return c ? Status::success() : Status::failure(c.message());
    }
    if (d.kind == "chromatic-study") {
        auto s = ChromaticStudySpec::fromJson(d.document, d.baseDirectory);
        return s ? Status::success() : Status::failure(s.message());
    }
    if (d.kind == "multi-condition-design") {
        auto s = MultiConditionSpec::fromJson(d.document, d.baseDirectory);
        return s ? Status::success() : Status::failure(s.message());
    }
    if (d.kind == "spatial-design") {
        auto s = SpatialSpec::fromJson(d.document, d.baseDirectory);
        return s ? Status::success() : Status::failure(s.message());
    }
    return Status::failure("unknown document kind '" + d.kind + "'");
}

Result<OpticsDocument> resolveOpticsDocument(const json& request, const OpticsInputs& inputs)
{
    using R = Result<OpticsDocument>;
    int named = 0;
    for (const char* k : {"document", "example", "scene", "file"})
        named += request.contains(k) ? 1 : 0;
    if (named != 1)
        return R::failure("name one document: \"document\" (inline), \"example\" (an id), \"scene\" (a name the project keeps) or \"file\" (a path)");
    OpticsDocument d;
    if (request.contains("document")) {
        if (!request["document"].is_object())
            return R::failure("document: a JSON object");
        d.document = request["document"];
        d.baseDirectory = request.value("baseDirectory", d.document.value("baseDirectory", std::string()));
        d.origin = "document";
    } else if (request.contains("example")) {
        auto e = opticsExample(request.value("example", std::string()), request.value("selected", std::string()));
        if (!e)
            return R::failure(e.message());
        d = e.take();
    } else if (request.contains("scene")) {
        const std::string name = request.value("scene", std::string());
        if (!inputs.storedDocument)
            return R::failure("the project's documents are not available here");
        auto s = inputs.storedDocument(name);
        if (!s)
            return R::failure(s.message());
        d = s.take();
    } else {
        const fs::path path = request.value("file", std::string());
        std::string error;
        d.document = readJsonFile(path, error);
        if (!error.empty())
            return R::failure(error);
        d.baseDirectory = path.parent_path().string();
        d.origin = "file:" + path.string();
    }
    d.document.erase("baseDirectory");
    if (auto o = applyOverrides(d, request); !o)
        return R::failure(o.message());
    auto kind = opticsDocumentKind(d.document);
    if (!kind)
        return R::failure(kind.message());
    d.kind = kind.value();
    return d;
}

const DesignResult* OpticsRunObjects::causticDesign() const
{
    if (design)
        return &*design;
    if (chromatic && !chromatic->cases.empty())
        return &chromatic->cases.front().design;
    return nullptr;
}

// ---- operations ----------------------------------------------------------------------------------

Result<OpticsRun> runOptics(const json& request, const OpticsInputs& inputs, JobContext* job)
{
    using R = Result<OpticsRun>;
    if (!request.is_object())
        return R::failure("a request is a JSON object");
    const std::string op = request.value("operation", std::string());
    static const std::set<std::string> operations{"validate", "forward", "design", "analysis", "sensitivity", "compare"};
    if (!operations.count(op))
        return R::failure("operation '" + op + "': validate, forward, design, analysis, sensitivity or compare");

    TraceControl control;
    if (job) {
        control.cancelled = [job] { return job->cancelRequested(); };
        control.progress = [job, op](double f) { job->reportProgress(std::clamp(f, 0.0, 1.0), op); };
    }
    auto objects = std::make_shared<OpticsRunObjects>();
    objects->operation = op;
    json out = {{"format", "resonant.optics-result"}, {"version", 1}, {"operation", op}, {"maps", json::array()}};

    // compare: several earlier results, no document.
    if (op == "compare") {
        if (!request.contains("results") || !request["results"].is_array() || request["results"].size() < 1)
            return R::failure("results: the ids of the results to compare");
        const std::string which = request.value("map", std::string("final"));
        std::vector<std::pair<std::string, Raster>> rasters;
        json compared = json::array();
        for (const json& idj : request["results"]) {
            const std::string id = idj.is_string() ? idj.get<std::string>() : std::string();
            auto p = previousOf(json{{"result", id}}, inputs);
            if (!p)
                return R::failure(p.message());
            const json* m = findMap(p.value().document, which);
            if (!m)
                return R::failure("result '" + id + "' has no map '" + which + "'");
            auto r = rasterOf(*m);
            if (!r)
                return R::failure("result '" + id + "': map '" + which + "' is not a grid");
            rasters.emplace_back(id, *r);
            compared.push_back({{"result", id}, {"map", which}});
        }
        std::optional<Raster> target;
        if (request.contains("target")) {
            auto p = previousOf(json{{"result", request.value("target", std::string())}}, inputs);
            if (!p)
                return R::failure(p.message());
            const json* m = findMap(p.value().document, "target");
            if (!m || !(target = rasterOf(*m)))
                return R::failure("result '" + request.value("target", std::string()) + "' has no target map");
        }
        auto c = compareOnOneScale(rasters, target ? &*target : nullptr);
        if (!c)
            return R::failure(c.message());
        out["inputs"] = compared;
        out["comparison"] = c.value().toJson();
        objects->kind = "comparison";
        objects->comparison = c.take();
        return finish(std::move(out), objects, job);
    }

    // analysis and sensitivity of an earlier result, or of a design run first.
    const DesignResult* design = nullptr;
    std::shared_ptr<const OpticsRunObjects> previousObjects;
    if ((op == "analysis" || op == "sensitivity") && request.contains("result")) {
        auto p = previousOf(request, inputs);
        if (!p)
            return R::failure(p.message());
        previousObjects = p.value().objects;
        if (!previousObjects)
            return R::failure("result '" + request.value("result", std::string()) +
                              "' is no longer kept in memory (the session keeps the latest runs in full); run its design again");
        design = previousObjects->causticDesign();
        if (!design)
            return R::failure("result '" + request.value("result", std::string()) + "' holds no caustic design (" + op +
                              " works on caustic designs and chromatic studies)");
        out["input"] = {{"result", request.value("result", std::string())}};
        objects->kind = previousObjects->kind;
    }

    if (!design) {
        auto doc = resolveOpticsDocument(request, inputs);
        if (!doc)
            return R::failure(doc.message());
        objects->input = doc.value();
        objects->kind = doc.value().kind;
        out["kind"] = doc.value().kind;
        out["input"] = {{"origin", doc.value().origin}, {"name", doc.value().document.value("name", std::string())}};
        const OpticsDocument& d = doc.value();

        if (op == "validate") {
            auto v = validateOpticsDocument(d, inputs.materials);
            out["valid"] = bool(v);
            if (!v)
                out["error"] = v.message();
            return finish(std::move(out), objects, job);
        }

        if (op == "forward") {
            OpticalScene scene;
            if (d.kind == "scene") {
                auto s = OpticalScene::fromJson(d.document);
                if (!s)
                    return R::failure(s.message());
                scene = s.take();
            } else if (d.kind == "caustic-design" || d.kind == "chromatic-study") {
                json base = d.document;
                base.erase("chromatic");
                auto s = DesignSpec::fromJson(base, d.baseDirectory);
                if (!s)
                    return R::failure(s.message());
                scene = s.value().scene();
                if (d.document.contains("settings") && d.document["settings"].contains("fidelity"))
                    if (auto f = fidelityFromString(d.document["settings"].value("fidelity", std::string())))
                        scene.settings.fidelity = *f;
            } else if (d.kind == "multi-condition-design") {
                auto s = MultiConditionSpec::fromJson(d.document, d.baseDirectory);
                if (!s)
                    return R::failure(s.message());
                // Every condition's scene, unmodified, traced one after another.
                json conditions = json::array();
                for (std::size_t k = 0; k < s.value().designs.size(); ++k) {
                    auto c = compile(s.value().designs[k].scene(), inputs.materials);
                    if (!c)
                        return R::failure(c.message());
                    TraceResult t = trace(c.value(), control);
                    if (t.cancelled)
                        return R::failure("cancelled");
                    const std::string cid = s.value().conditions[k].id;
                    for (const IrradianceMap& m : t.maps)
                        out["maps"].push_back(mapOf(m, cid + ":" + m.target));
                    conditions.push_back({{"condition", cid}, {"trace", t.summary(c.value())}});
                }
                out["report"] = {{"conditions", conditions}};
                return finish(std::move(out), objects, job);
            } else {
                return R::failure("a spatial design is traced in three dimensions by its 'design' operation; trace its result's \"scene\" with 'forward'");
            }
            auto c = compile(scene, inputs.materials);
            if (!c)
                return R::failure(c.message());
            TraceResult t = trace(c.value(), control);
            if (t.cancelled)
                return R::failure("cancelled");
            out["report"] = t.summary(c.value());
            for (const IrradianceMap& m : t.maps)
                out["maps"].push_back(mapOf(m, m.target));
            json volumes = json::array();
            for (std::size_t v = 0; v < t.volumes.size() && v < c.value().volumes.size(); ++v) {
                const FluenceGrid& g = t.volumes[v];
                double peak = 0, energy = 0;
                for (std::size_t i = 0; i < g.energy.size(); ++i) {
                    peak = std::max(peak, g.energyDensity(i));
                    energy += g.energy[i];
                }
                volumes.push_back({{"id", c.value().volumes[v].id},
                                   {"cells", {g.nx, g.ny, g.nz}},
                                   {"peakEnergyDensity", peak},
                                   {"totalEnergy", energy},
                                   {"units", {{"energyDensity", "J/m^3"}, {"energy", "J"}}}});
            }
            out["volumes"] = volumes;
            objects->scene = c.take();
            objects->trace = std::move(t);
            return finish(std::move(out), objects, job);
        }

        // design (and analysis / sensitivity of a design run here)
        if (d.kind == "scene")
            return R::failure("a scene has nothing to design: give a design document (caustic, chromatic, multi-condition or spatial)");
        if (d.kind == "caustic-design") {
            auto s = DesignSpec::fromJson(d.document, d.baseDirectory);
            if (!s)
                return R::failure(s.message());
            auto r = runDesign(s.value(), control);
            if (job && job->cancelRequested())
                return R::failure("cancelled");
            if (!r)
                return R::failure(r.message());
            objects->design = r.take();
        } else if (d.kind == "chromatic-study") {
            auto s = ChromaticStudySpec::fromJson(d.document, d.baseDirectory);
            if (!s)
                return R::failure(s.message());
            auto r = runChromaticStudy(s.value(), request.value("fidelity", std::string()), control);
            if (job && job->cancelRequested())
                return R::failure("cancelled");
            if (!r)
                return R::failure(r.message());
            objects->chromatic = r.take();
        } else if (op != "design") {
            return R::failure(op + " works on caustic designs and chromatic studies, not on a " + d.kind);
        } else if (d.kind == "multi-condition-design") {
            auto s = MultiConditionSpec::fromJson(d.document, d.baseDirectory);
            if (!s)
                return R::failure(s.message());
            auto r = runMultiConditionDesign(s.value(), control);
            if (job && job->cancelRequested())
                return R::failure("cancelled");
            if (!r)
                return R::failure(r.message());
            objects->multiCondition = r.take();
        } else {
            auto s = SpatialSpec::fromJson(d.document, d.baseDirectory);
            if (!s)
                return R::failure(s.message());
            auto r = runSpatialDesign(s.value(), control);
            if (job && job->cancelRequested())
                return R::failure("cancelled");
            if (!r)
                return R::failure(r.message());
            objects->spatial = r.take();
        }

        if (op == "design") {
            if (objects->design) {
                out["report"] = objects->design->report;
                addCausticDesign(out, *objects->design);
            } else if (objects->chromatic) {
                out["report"] = objects->chromatic->report;
                if (!objects->chromatic->cases.empty())
                    addCausticDesign(out, objects->chromatic->cases.front().design);
            } else if (objects->multiCondition) {
                const MultiConditionResult& m = *objects->multiCondition;
                out["report"] = m.report;
                json scenes = json::object();
                for (const ConditionOutcome& c : m.conditions) {
                    out["maps"].push_back(targetMapOf(c.target, c.id + ":target"));
                    out["maps"].push_back(rasterMapOf(c.raster, c.id, c.target.width, c.target.height, "power per cell", "W"));
                    scenes[c.id] = c.scene.toJson();
                }
                json element = m.spec.designs.empty() ? json::object() : m.spec.designs.front().element;
                out["geometry"] = geometryOf(m.field, element);
                out["scenes"] = scenes;
            } else if (objects->spatial) {
                const SpatialResult& sp = *objects->spatial;
                out["report"] = sp.report;
                for (const SpatialPartResult& p : sp.parts)
                    if (p.part.kind == "plane") {
                        out["maps"].push_back(targetMapOf(p.target, p.part.id + ":target"));
                        out["maps"].push_back(rasterMapOf(p.result, p.part.id, p.target.width, p.target.height,
                                                          "power per cell", "W"));
                    }
                out["geometry"] = geometryOf(sp.field, sp.spec.base.element);
                out["scene"] = sp.scene.toJson();
            }
            return finish(std::move(out), objects, job);
        }
        design = objects->causticDesign();
    }

    if (op == "analysis") {
        const std::string which = request.value("map", std::string("final"));
        if (which != "final" && which != "initial")
            return R::failure("map: \"final\" or \"initial\"");
        out["analysis"] = analysisOf(*design, request.value("inset", 1), request.value("spots", json()),
                                     request.value("radius", 2e-3), which);
        if (!previousObjects)
            addCausticDesign(out, *design);
        return finish(std::move(out), objects, job);
    }

    // sensitivity
    const std::string parameter = request.value("parameter", std::string());
    if (!request.contains("values") || !request["values"].is_array() || request["values"].empty())
        return R::failure("values: the parameter's values to sweep");
    std::vector<double> values;
    for (const json& v : request["values"]) {
        if (!v.is_number())
            return R::failure("values: numbers");
        values.push_back(v.get<double>());
    }
    auto sweep = sweepSensitivity(*design, parameter, values, request.value("sweepRays", std::uint64_t(0)), control);
    if (job && job->cancelRequested())
        return R::failure("cancelled");
    if (!sweep)
        return R::failure(sweep.message());
    out["sensitivity"] = sweep.value().toJson();
    objects->sweep = sweep.take();
    if (!previousObjects)
        addCausticDesign(out, *design);
    return finish(std::move(out), objects, job);
}

json selectOpticsResult(const json& document, const json& include)
{
    std::set<std::string> wanted;
    if (include.is_string())
        wanted.insert(include.get<std::string>());
    else if (include.is_array())
        for (const json& i : include)
            if (i.is_string())
                wanted.insert(i.get<std::string>());
    if (wanted.count("all"))
        return document;
    json out = document;
    if (!wanted.count("maps") && out.contains("maps"))
        for (json& m : out["maps"]) {
            m.erase("values");
            m.erase("cellAreas");
        }
    if (!wanted.count("geometry") && out.contains("geometry"))
        out["geometry"].erase("heights");
    if (!wanted.count("scene")) {
        out.erase("scene");
        out.erase("scenes");
    }
    return out;
}

// ---- export --------------------------------------------------------------------------------------

namespace {

Status writeText(const fs::path& path, const std::string& text)
{
    std::ofstream f(path, std::ios::binary);
    if (!f)
        return Status::failure("cannot write '" + path.string() + "'");
    f << text;
    return f ? Status::success() : Status::failure("cannot write '" + path.string() + "'");
}

std::string csvOf(const json& values, int nx, int ny)
{
    std::ostringstream s;
    s.precision(10);
    for (int j = 0; j < ny; ++j) {
        for (int i = 0; i < nx; ++i) {
            if (i)
                s << ',';
            s << values[std::size_t(j) * nx + i].get<double>();
        }
        s << '\n';
    }
    return s.str();
}

// The element as a closed solid: a mirror's surface on a 2 mm backing; a plate with its designed
// face on top of its thickness and its flat back at z = 0.
Result<geometry::NamedSolid> solidOf(const json& g)
{
    using R = Result<geometry::NamedSolid>;
    HeightField f;
    f.nx = g.value("nx", 0);
    f.ny = g.value("ny", 0);
    f.width = g.value("width", 0.0);
    f.height = g.value("height", 0.0);
    if (f.nx < 2 || f.ny < 2 || !g.contains("heights") || g["heights"].size() != std::size_t(f.nx) * f.ny)
        return R::failure("the geometry has no heights");
    f.z = g["heights"].get<std::vector<double>>();
    const bool mirror = g.value("element", std::string()) == "mirror";
    const double thickness = g.value("thickness", 0.0);
    const double base = mirror ? 2e-3 - f.minZ() : thickness;
    if (base + f.minZ() <= 0)
        return R::failure("the designed face cuts through the plate (thickness " + std::to_string(thickness) + " m)");
    fabrication::ReliefGrid grid;
    for (int i = 0; i < f.nx; ++i)
        grid.xs.push_back(-f.width / 2 + f.width * i / (f.nx - 1));
    for (int j = 0; j < f.ny; ++j)
        grid.ys.push_back(-f.height / 2 + f.height * j / (f.ny - 1));
    grid.base = 0.0;
    grid.fill(fabrication::ReliefGrid::Cell::Surface);
    grid.surface = [f, base](double x, double y) { return base + f.at(x, y); };
    return fabrication::buildRelief(grid, mirror ? "designed mirror" : "designed element",
                                    "Resonant optics: the designed element (m)");
}

}  // namespace

Result<std::vector<std::string>> exportOptics(const json& document, const OpticsRunObjects* objects, const std::string& folder,
                                              const std::vector<std::string>& formats)
{
    using R = Result<std::vector<std::string>>;
    static const std::set<std::string> known{"json", "csv", "stl", "obj", "engine"};
    std::set<std::string> want(formats.begin(), formats.end());
    for (const std::string& f : want)
        if (!known.count(f))
            return R::failure("format '" + f + "': json, csv, stl, obj or engine");
    if (want.empty())
        want = known;
    if (folder.empty())
        return R::failure("folder: where to write");
    const fs::path dir(folder);
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec)
        return R::failure("cannot create '" + folder + "': " + ec.message());

    std::map<std::string, fs::file_time_type> before;
    for (const auto& e : fs::recursive_directory_iterator(dir, ec))
        if (e.is_regular_file())
            before[fs::relative(e.path(), dir).string()] = e.last_write_time();

    std::vector<std::string> written;
    auto add = [&](const std::string& name, const std::string& text) -> Status {
        auto s = writeText(dir / name, text);
        if (s)
            written.push_back(name);
        return s;
    };
    if (want.count("json"))
        if (auto s = add("result.json", document.dump(1)); !s)
            return R::failure(s.message());
    if (want.count("csv")) {
        if (document.contains("maps"))
            for (const json& m : document["maps"]) {
                if (m.value("layout", std::string("grid")) != "grid" || !m.contains("values"))
                    continue;
                if (auto s = add("map-" + fileId(m.value("id", std::string())) + ".csv", csvOf(m["values"], m.value("nx", 0), m.value("ny", 0)));
                    !s)
                    return R::failure(s.message());
            }
        if (document.contains("geometry") && document["geometry"].contains("heights")) {
            const json& g = document["geometry"];
            if (auto s = add("geometry-heights.csv", csvOf(g["heights"], g.value("nx", 0), g.value("ny", 0))); !s)
                return R::failure(s.message());
        }
    }
    if ((want.count("stl") || want.count("obj")) && document.contains("geometry") && document["geometry"].contains("heights")) {
        auto solid = solidOf(document["geometry"]);
        if (!solid)
            return R::failure(solid.message());
        for (const auto& [id, format, name] : {std::tuple{"stl", fabrication::MeshFormat::StlBinary, "element.stl"},
                                               std::tuple{"obj", fabrication::MeshFormat::Obj, "element.obj"}}) {
            if (!want.count(id))
                continue;
            if (auto s = fabrication::writeMeshFile(dir / name, {solid.value()}, format); !s)
                return R::failure(s.message());
            written.push_back(name);
        }
    }
    if (want.count("engine") && objects) {
        Status s = Status::success();
        if (objects->design)
            s = writeDesignOutputs(*objects->design, folder);
        else if (objects->chromatic)
            s = writeChromaticStudy(*objects->chromatic, folder);
        else if (objects->multiCondition)
            s = writeMultiConditionOutputs(*objects->multiCondition, folder);
        else if (objects->spatial)
            s = writeSpatialOutputs(*objects->spatial, folder);
        else if (objects->comparison)
            s = writeComparison(*objects->comparison, folder);
        if (!s)
            return R::failure(s.message());
        for (const auto& e : fs::recursive_directory_iterator(dir, ec)) {
            if (!e.is_regular_file())
                continue;
            const std::string rel = fs::relative(e.path(), dir).string();
            auto b = before.find(rel);
            if ((b == before.end() || b->second != e.last_write_time()) &&
                std::find(written.begin(), written.end(), rel) == written.end())
                written.push_back(rel);
        }
    }
    std::sort(written.begin(), written.end());
    return written;
}

}  // namespace resonant::coupling
