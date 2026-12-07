#include "LumaFabrication.h"

#include "LumaScene.h"

#include "foundation/Id.h"
#include "foundation/Time.h"
#include "laboratory/Sha256.h"
#include "optics/OpticalMaterialData.h"
#include "optics/OpticalMedium.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace lumaforge {

using nlohmann::json;
namespace fab = resonant::fabrication;
namespace optics = resonant::optics;

namespace {

std::string materialName(const std::string& id)
{
    if (id == kCustomMaterial)
        return "your own material";
    for (const auto& m : optics::referenceOpticalMaterials())
        if (m.id == id)
            return m.name;
    return id;
}

bool flatField(const optics::AssemblyFace& f)
{
    if (f.isFlat())
        return true;
    return f.field.maxZ() - f.field.minZ() <= 1e-12;
}

std::string baseNameOf(const std::string& name)
{
    std::string out;
    for (char c : name) {
        const auto u = static_cast<unsigned char>(c);
        if (std::isalnum(u))
            out += char(std::tolower(u));
        else if (!out.empty() && out.back() != '-')
            out += '-';
    }
    while (!out.empty() && out.back() == '-')
        out.pop_back();
    return out.empty() ? std::string("lumaforge") : out;
}

Status writeAtomically(const std::filesystem::path& path, const std::string& bytes)
{
    std::filesystem::path temporary = path;
    temporary += ".partial";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out)
            return Status::failure("cannot write " + temporary.string());
        out.write(bytes.data(), std::streamsize(bytes.size()));
        if (!out)
            return Status::failure("cannot write " + temporary.string());
    }
    std::error_code ec;
    std::filesystem::rename(temporary, path, ec);
    if (ec) {
        std::filesystem::remove(temporary, ec);
        return Status::failure("cannot write " + path.string() + ": " + ec.message());
    }
    return Status::success();
}

}  // namespace

Result<fab::FabricationOptions> fabricationOptions(const LumaProject& project, const json& overrides)
{
    using R = Result<fab::FabricationOptions>;
    fab::FabricationOptions o;
    if (project.fabrication.workflow == "negative-mold" || project.fabrication.workflow == "positive-master")
        o.workflow = project.fabrication.workflow;
    auto withAdvanced = fab::FabricationOptions::fromJson(project.fabrication.advanced, o);
    if (!withAdvanced)
        return R::failure("fabrication.advanced: " + withAdvanced.message());
    o = withAdvanced.take();
    json extra = overrides.value("options", json::object());
    if (!extra.is_object())
        return R::failure("options: an object of fabrication options");
    if (overrides.contains("workflow")) {
        if (!overrides["workflow"].is_string())
            return R::failure("workflow: negative-mold or positive-master");
        extra["workflow"] = overrides["workflow"];
    }
    auto withOverrides = fab::FabricationOptions::fromJson(extra, o);
    if (!withOverrides)
        return R::failure(withOverrides.message());
    return withOverrides.take();
}

Status validateFabricationAdvanced(const FabricationSettings& settings)
{
    if (settings.advanced.contains("workflow"))
        return Status::failure("fabrication.advanced: the workflow is chosen with fabrication.workflow");
    auto o = fab::FabricationOptions::fromJson(settings.advanced, {});
    return o ? Status::success() : Status::failure("fabrication.advanced: " + o.message());
}

Result<FabricationSource> fabricationSource(const LumaProject& project, const std::string& component)
{
    using R = Result<FabricationSource>;
    auto assembly = projectAssembly(project);
    if (!assembly)
        return R::failure(assembly.message());
    const optics::OpticalAssembly& a = assembly.value();
    const optics::AssemblyComponent* c = nullptr;
    if (!component.empty()) {
        c = a.find(component);
        if (!c)
            return R::failure("the assembly has no component '" + component + "'");
    } else {
        for (const auto& candidate : a.components)
            if (candidate.kind == "plate") {
                c = &candidate;
                break;
            }
        if (!c && !a.components.empty())
            c = &a.components.front();
    }
    if (!c)
        return R::failure("the assembly has no component to make");
    if (c->kind == "lens")
        return R::failure("'" + c->id + "' is a lens: round spherical lenses cannot be made into geometry yet; LumaForge makes plates with "
                                          "flat or freeform faces");
    if (c->kind == "mirror")
        return R::failure("'" + c->id + "' is a mirror: a mirror is a coated substrate, and this version makes refractive plates only");
    if (c->kind != "plate")
        return R::failure("'" + c->id + "' is a " + c->kind + ": only plates can be made into geometry");

    FabricationSource s;
    s.componentId = c->id;
    s.componentName = c->name;
    s.material = c->material;
    s.blank = isBlank(a);
    s.designHash = resonant::laboratory::sha256Hex(c->toJson().dump());
    s.pose = {{"position", {c->position.x(), c->position.y(), c->position.z()}},
              {"axis", {c->axis.x(), c->axis.y(), c->axis.z()}},
              {"up", {c->up.x(), c->up.y(), c->up.z()}}};
    fab::PlateOptic& o = s.optic;
    o.name = c->id;
    o.width = c->width;
    o.height = c->height;
    o.thickness = c->thickness;
    const optics::HeightField front = c->front.isFlat() ? optics::HeightField::flat(2, 2, c->width, c->height) : c->front.field;
    const optics::HeightField back = c->back.isFlat() ? optics::HeightField::flat(2, 2, c->width, c->height) : c->back.field;
    o.front.nx = front.nx;
    o.front.ny = front.ny;
    o.front.flat = flatField(c->front);
    o.front.height = [front](double x, double y) { return front.at(x, y); };
    o.back.nx = back.nx;
    o.back.ny = back.ny;
    o.back.flat = flatField(c->back);
    // The back face's frame is the front's turned half a turn about y.
    o.back.height = [back](double x, double y) { return back.at(-x, y); };
    o.source = {{"component", c->id},
                {"name", c->name},
                {"material", c->material},
                {"designHash", s.designHash},
                {"heights", "the optical engine's height fields (HeightField::at), the surface the forward simulation traces"}};

    if (s.blank)
        s.notes.push_back("No optical design has been calculated yet: this is the unshaped blank of the optic, which does not form your image. "
                          "Calculate the design (step 5) before you make the real object.");
    std::string index;
    if (auto medium = c->material == kCustomMaterial ? projectMedium(project) : optics::OpticalMedium::fromReference(c->material)) {
        char b[48];
        std::snprintf(b, sizeof b, " (refractive index %.4f at 550 nm)", medium.value().index(550e-9).real());
        index = b;
    }
    s.notes.push_back("The design assumes " + materialName(c->material) + index +
                      ": make the optic in that material, or one with the same refractive index; a different material needs the design "
                      "calculated for it.");
    s.notes.push_back("Between the design's samples the faces follow the optical engine's interpolation of its height fields, the surface the "
                      "forward simulation traced.");
    return s;
}

std::string fabricationKey(const LumaProject& p)
{
    const json key = {{"assembly", p.assembly},
                      {"design", {{"material", p.design.material}, {"architecture", p.design.architecture}, {"advanced", p.design.advanced}}},
                      {"target", {{"width", p.target.width}, {"height", p.target.height}}},
                      {"projection", p.projection.preset},
                      {"fabrication", toJson(p.fabrication)}};
    return resonant::laboratory::sha256Hex(key.dump());
}

Result<GeneratedGeometry> generateGeometry(const LumaProject& project, const json& overrides)
{
    using R = Result<GeneratedGeometry>;
    if (!overrides.is_object())
        return R::failure("the arguments must be an object");
    auto options = fabricationOptions(project, overrides);
    if (!options)
        return R::failure(options.message());
    const std::string component = overrides.value("component", std::string());
    auto source = fabricationSource(project, component);
    if (!source)
        return R::failure(source.message());
    auto result = fab::generateFabrication(source.value().optic, options.value());
    if (!result)
        return R::failure(result.message());
    GeneratedGeometry g;
    g.source = source.take();
    g.options = options.take();
    g.result = result.take();
    g.createdUtc = resonant::utcNowIso8601();
    g.configurationKey = fabricationKey(project);
    return g;
}

bool geometryCurrent(const LumaProject& project, const GeneratedGeometry& geometry)
{
    return geometry.configurationKey == fabricationKey(project);
}

json GeneratedGeometry::report(const LumaProject& project) const
{
    json r = result.report(source.optic, options, createdUtc);
    r["project"] = {{"id", project.info.id}, {"name", project.info.name}};
    r["design"] = {{"component", source.componentId},
                   {"componentName", source.componentName},
                   {"material", source.material},
                   {"blank", source.blank},
                   {"designHash", source.designHash},
                   {"pose", source.pose}};
    r["application"] = "LumaForge";
    json notes = r["notes"];
    for (const std::string& n : source.notes)
        notes.push_back(n);
    r["notes"] = notes;
    return r;
}

json GeneratedGeometry::summary() const
{
    json solids = json::array();
    for (const auto& s : result.solids) {
        json surfaces = json::array();
        for (const auto& t : s.surfaces)
            surfaces.push_back(t.toJson());
        solids.push_back({{"role", s.role},
                          {"label", s.label},
                          {"name", s.solid.name},
                          {"triangles", s.mesh.triangles},
                          {"vertices", s.mesh.vertices},
                          {"closed", s.mesh.closed()},
                          {"manifold", s.mesh.manifold()},
                          {"selfIntersectionsChecked", s.mesh.selfIntersectionsChecked},
                          {"selfIntersections", s.mesh.selfIntersections},
                          {"valid", s.mesh.valid()},
                          {"volume", s.mesh.volume},
                          {"size", {s.mesh.max.x() - s.mesh.min.x(), s.mesh.max.y() - s.mesh.min.y(), s.mesh.max.z() - s.mesh.min.z()}},
                          {"opticalSurfaces", surfaces}});
    }
    json notes = result.notes;
    for (const std::string& n : source.notes)
        notes.push_back(n);
    return {{"workflow", result.workflow},
            {"createdUtc", createdUtc},
            {"component", source.componentId},
            {"blank", source.blank},
            {"scale", result.scale},
            {"geometryValid", result.geometryValid()},
            {"solids", solids},
            {"steps", result.steps},
            {"intendedChanges", result.intendedChanges},
            {"geometryWarnings", result.geometryWarnings},
            {"surfaceWarnings", result.surfaceWarnings},
            {"notes", notes},
            {"figures", result.figures},
            {"options", options.toJson()}};
}

Result<json> exportGeometry(LumaProject& project, const GeneratedGeometry& geometry, const ExportRequest& request)
{
    using R = Result<json>;
    if (request.directory.empty())
        return R::failure("directory: where to write the files");
    if (request.formats.empty())
        return R::failure("formats: at least one of stl-binary, stl-ascii, obj, ply, 3mf, step");
    std::vector<fab::MeshFormat> formats;
    for (const std::string& id : request.formats) {
        const auto f = fab::meshFormatFromId(id);
        if (!f)
            return R::failure("unknown format '" + id + "' (stl-binary, stl-ascii, obj, ply, 3mf, step)");
        if (std::find(formats.begin(), formats.end(), *f) == formats.end())
            formats.push_back(*f);
    }
    if (geometry.result.solids.empty())
        return R::failure("there is no geometry to export");
    const std::filesystem::path dir(request.directory);
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (!std::filesystem::is_directory(dir))
        return R::failure("cannot create the directory " + dir.string());
    const std::string base = request.baseName.empty() ? baseNameOf(project.info.name) : baseNameOf(request.baseName);

    const std::string id = resonant::Id::generate().str();
    json files = json::array();
    fab::ExportHeader header;
    header.title = project.info.name + ": " + geometry.result.workflow;
    header.description = "LumaForge " + geometry.result.workflow + " geometry derived from the optical design of '" + project.info.name + "'";
    header.timestamp = geometry.createdUtc;
    header.software = "LumaForge (RESONANT)";
    for (const auto& solid : geometry.result.solids) {
        for (fab::MeshFormat f : formats) {
            const auto& info = fab::meshFormatInfo(f);
            const std::string name = base + "-" + solid.role + (f == fab::MeshFormat::StlAscii ? "-ascii" : "") + "." + info.extension;
            auto bytes = fab::writeMesh({solid.solid}, f, header);
            if (!bytes)
                return R::failure(name + ": " + bytes.message());
            // Read the file's bytes back: the same closed solid, or the export is refused.
            auto back = fab::readMesh(bytes.value(), f);
            if (!back || back.value().size() != 1 || back.value().front().triangles.size() != solid.solid.triangles.size())
                return R::failure(name + ": the written file does not read back as the solid" + (back ? std::string() : ": " + back.message()));
            fab::ValidationOptions v;
            v.weldTolerance = f == fab::MeshFormat::StlBinary ? 1e-8 : 1e-10;
            v.selfIntersections = false;
            const fab::MeshReport check = fab::validateSolid(back.value().front(), v);
            if (solid.mesh.closed() && !check.closed())
                return R::failure(name + ": the written file is not closed although the solid is");
            if (Status st = writeAtomically(dir / name, bytes.value()); !st)
                return R::failure(st.message());
            files.push_back({{"name", name},
                             {"role", solid.role},
                             {"format", info.id},
                             {"units", info.units},
                             {"bytes", bytes.value().size()},
                             {"sha256", resonant::laboratory::sha256Hex(bytes.value())},
                             {"readBack", true},
                             {"closed", check.closed()}});
        }
    }
    json report = geometry.report(project);
    report["export"] = {{"id", id}, {"directory", std::filesystem::absolute(dir).string()}, {"files", files}};
    const std::string reportText = report.dump(2) + "\n";
    const std::string reportName = base + "-fabrication-report.json";
    if (Status st = writeAtomically(dir / reportName, reportText); !st)
        return R::failure(st.message());
    files.push_back({{"name", reportName},
                     {"role", "report"},
                     {"format", "json"},
                     {"bytes", reportText.size()},
                     {"sha256", resonant::laboratory::sha256Hex(reportText)}});

    const std::string blob = "fabrication/" + id + "/report.json";
    project.blobs[blob] = reportText;
    json entry = {{"kind", "physical-geometry"},
                  {"id", id},
                  {"createdUtc", resonant::utcNowIso8601()},
                  {"generatedUtc", geometry.createdUtc},
                  {"workflow", geometry.result.workflow},
                  {"component", geometry.source.componentId},
                  {"blank", geometry.source.blank},
                  {"designHash", geometry.source.designHash},
                  {"geometryValid", geometry.result.geometryValid()},
                  {"scale", geometry.result.scale},
                  {"directory", std::filesystem::absolute(dir).string()},
                  {"files", files},
                  {"report", blob},
                  {"options", geometry.options.toJson()}};
    project.exports.push_back(entry);
    return entry;
}

}  // namespace lumaforge
