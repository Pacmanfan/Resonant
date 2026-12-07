#include "LumaScene.h"

#include "LumaConditions.h"

#include "ChoiceCatalog.h"

#include "laboratory/Sha256.h"
#include "optics/OpticalMaterialData.h"
#include "optics/OpticsFidelity.h"

#include <algorithm>
#include <cmath>

namespace lumaforge {

using nlohmann::json;
namespace optics = resonant::optics;

namespace {

double advancedNumber(const json& advanced, const char* key, double fallback)
{
    const auto it = advanced.find(key);
    return it != advanced.end() && it->is_number() ? it->get<double>() : fallback;
}

std::string materialName(const std::string& id)
{
    if (id == kCustomMaterial)
        return "your own material";
    for (const auto& m : optics::referenceOpticalMaterials())
        if (m.id == id)
            return m.name;
    return id;
}

bool isMetal(const std::string& id)
{
    for (const Choice& c : materialChoices())
        if (c.id == id)
            return c.group == "reflective";
    return false;
}

}  // namespace

OpticGeometry opticGeometry(const LumaProject& project)
{
    OpticGeometry g;
    const json& a = project.design.advanced;
    g.width = advancedNumber(a, "opticWidth", g.width);
    const double aspect = project.target.width > 0 ? project.target.height / project.target.width : 1.0;
    g.height = advancedNumber(a, "opticHeight", g.width * aspect);
    g.thickness = advancedNumber(a, "thickness", g.thickness);
    return g;
}

Status validateDesignAdvanced(const DesignSettings& design)
{
    const json& a = design.advanced;
    auto check = [&](const char* key, double lo, double hi, const char* what) -> Status {
        const auto it = a.find(key);
        if (it == a.end())
            return Status::success();
        if (!it->is_number() || !std::isfinite(it->get<double>()) || it->get<double>() <= lo || it->get<double>() > hi)
            return Status::failure(std::string("design.advanced.") + key + ": " + what);
        return Status::success();
    };
    if (Status s = check("opticWidth", 0.0, 2.0, "the optic's width is more than 0 and at most 2 m"); !s)
        return s;
    if (Status s = check("opticHeight", 0.0, 2.0, "the optic's height is more than 0 and at most 2 m"); !s)
        return s;
    if (Status s = check("thickness", 0.0, 0.2, "the optic's thickness is more than 0 and at most 0.2 m"); !s)
        return s;
    if (const auto it = a.find("seed"); it != a.end() && (!it->is_number_integer() || it->get<std::int64_t>() < 1))
        return Status::failure("design.advanced.seed: a whole number of at least 1");
    // The inverse design's weights and surface limits (LumaDesign, REQ-CHAT-20261206-016).
    for (const char* key : {"weightNcc", "weightSsim", "weightRmse", "weightEfficiency"})
        if (Status s = check(key, -1e-12, 10.0, "an objective weight from 0 to 10"); !s)
            return s;
    if (Status s = check("smoothing", -1e-12, 100.0, "the surface smoothing from 0 to 100"); !s)
        return s;
    if (Status s = check("maxSlope", -1e-12, 5.0, "a slope limit from 0 (none) to 5"); !s)
        return s;
    if (Status s = check("maxSag", -1e-12, 0.1, "a relief limit from 0 (none) to 0.1 m"); !s)
        return s;
    if (Status s = check("floor", -1e-12, 0.5, "the target's floor from 0 to 0.5 of its peak"); !s)
        return s;
    if (const auto it = a.find("corrections"); it != a.end() && (!it->is_number_integer() || it->get<std::int64_t>() < 0 || it->get<std::int64_t>() > 10))
        return Status::failure("design.advanced.corrections: a whole number of correction rounds from 0 to 10");
    if (Status s = check("conditionWeight", 0.0999, 10.0, "the project's own light condition's weight from 0.1 to 10"); !s)
        return s;
    // Further illumination conditions (multi-condition design, LumaConditions).
    if (const auto it = a.find("conditions"); it != a.end())
        if (Status s = validateConditions(*it); !s)
            return s;
    // A material of the user's own (material "custom").
    if (const auto it = a.find("customMaterial"); it != a.end())
        if (auto m = customMaterial(*it); !m)
            return Status::failure(m.message());
    return Status::success();
}

Result<CustomMaterial> customMaterial(const json& j)
{
    using R = Result<CustomMaterial>;
    if (!j.is_object())
        return R::failure("design.advanced.customMaterial: {\"name\", \"index\", \"absorption\"}");
    CustomMaterial m;
    m.name = j.value("name", std::string("Custom material"));
    if (m.name.empty() || m.name.size() > 80)
        m.name = "Custom material";
    const json index = j.value("index", json(1.5)), absorption = j.value("absorption", json(0.0));
    if (!index.is_number() || !(index.get<double>() >= 1.2 && index.get<double>() <= 2.6))
        return R::failure("design.advanced.customMaterial.index: a refractive index from 1.2 to 2.6");
    if (!absorption.is_number() || !(absorption.get<double>() >= 0.0 && absorption.get<double>() <= 1000.0))
        return R::failure("design.advanced.customMaterial.absorption: an absorption coefficient from 0 to 1000 per metre");
    m.index = index.get<double>();
    m.absorption = absorption.get<double>();
    return m;
}

double CustomMaterial::extinction() const
{
    // k = alpha lambda / (4 pi) at 550 nm: the absorption is given at that wavelength.
    return absorption * 550e-9 / (4.0 * M_PI);
}

json CustomMaterial::medium() const
{
    return {{"id", kCustomMaterial}, {"name", name}, {"n", index}, {"k", extinction()}};
}

Result<optics::OpticalMedium> projectMedium(const LumaProject& project)
{
    if (project.design.material == kCustomMaterial) {
        auto m = customMaterial(project.design.advanced.value("customMaterial", json::object()));
        if (!m)
            return Result<optics::OpticalMedium>::failure(m.message());
        return optics::OpticalMedium::constant(kCustomMaterial, m.value().index, m.value().extinction());
    }
    return optics::OpticalMedium::fromReference(project.design.material);
}

json projectMedia(const LumaProject& project)
{
    json media = json::array();
    if (project.design.material == kCustomMaterial)
        if (auto m = customMaterial(project.design.advanced.value("customMaterial", json::object())))
            media.push_back(m.value().medium());
    return media;
}

Status validateProjectionAdvanced(const ProjectionSettings& projection)
{
    const auto it = projection.advanced.find("surfaceRadius");
    if (it != projection.advanced.end() && (!it->is_number() || !std::isfinite(it->get<double>()) || std::abs(it->get<double>()) < 0.01))
        return Status::failure("projection.advanced.surfaceRadius: a radius of at least 1 cm (negative: curving away from the optic)");
    return Status::success();
}

bool isReflective(const LumaProject& project)
{
    return project.projection.preset == "reflective" || project.design.architecture == "reflective";
}

Result<optics::OpticalAssembly> blankAssembly(const LumaProject& project)
{
    using R = Result<optics::OpticalAssembly>;
    const OpticGeometry g = opticGeometry(project);
    if (!(g.width > 0 && g.height > 0 && g.thickness > 0) || g.width > 2.0 || g.height > 2.0 || g.thickness > 0.2)
        return R::failure("design.advanced: the optic's width and height must lie between 0 and 2 m and its thickness between 0 and 0.2 m");
    optics::OpticalAssembly a;
    a.id = "assembly";
    a.name = "Blank optic";
    optics::AssemblyComponent c;
    c.position = Vec3::Zero();
    c.width = g.width;
    if (isReflective(project)) {
        if (!isMetal(project.design.material))
            return R::failure("a reflective optic needs a reflective material (a metal coating); '" + project.design.material +
                              "' is transparent: choose a metal in step 4");
        c.id = "mirror";
        c.name = "Mirror (" + materialName(project.design.material) + ")";
        c.kind = "mirror";
        c.material = project.design.material;
        c.axis = Vec3(0, 1, -1).normalized();
        c.up = Vec3(0, 1, 1).normalized();
        c.height = g.height * std::sqrt(2.0);
    } else {
        if (isMetal(project.design.material))
            return R::failure("a refractive optic needs a transparent material; '" + project.design.material +
                              "' is a metal: choose a transparent material in step 4, or a reflective projection");
        c.id = "optic";
        c.name = "Optic (" + materialName(project.design.material) + ")";
        c.kind = "plate";
        c.material = project.design.material;
        c.axis = Vec3(0, 0, -1);
        c.up = Vec3(0, 1, 0);
        c.height = g.height;
        c.thickness = g.thickness;
    }
    c.front.field = optics::HeightField::flat(2, 2, c.width, c.height);
    c.back.field = c.front.field;
    a.components.push_back(c);
    if (Status s = a.validate(); !s)
        return R::failure(s.message());
    return a;
}

Result<optics::OpticalAssembly> projectAssembly(const LumaProject& project)
{
    if (project.assembly.is_object() && project.assembly.contains("components") && !project.assembly["components"].empty())
        return optics::OpticalAssembly::fromJson(project.assembly);
    return blankAssembly(project);
}

bool isBlank(const optics::OpticalAssembly& assembly)
{
    for (const auto& c : assembly.components) {
        if (!c.front.isFlat() || !c.back.isFlat())
            return false;
        if (c.kind == "lens" && (c.frontRadius != 0.0 || c.backRadius != 0.0))
            return false;
    }
    return true;
}

Result<ScreenFrame> screenFrame(const LumaProject& project)
{
    using R = Result<ScreenFrame>;
    const ProjectionSettings& p = project.projection;
    if (!(p.distance > 0) || !(p.size > 0))
        return R::failure("projection: the distance and the image size must be positive");
    ScreenFrame s;
    const double aspect = project.target.width > 0 ? project.target.height / project.target.width : 1.0;
    s.imageWidth = p.size;
    s.imageHeight = p.size * aspect;
    s.width = 1.5 * s.imageWidth;
    s.height = 1.5 * s.imageHeight;
    if (p.preset == "custom-surface")
        return R::failure("a custom 3D projection surface needs an imported mesh, which this version cannot import yet (planned for a "
                          "later version); choose a flat or curved surface");
    if (isReflective(project)) {
        s.center = Vec3(0, p.distance, 0);
        s.normal = Vec3(0, -1, 0);
        s.up = Vec3(0, 0, 1);
    } else {
        s.center = Vec3(0, 0, p.distance);
        s.normal = Vec3(0, 0, -1);
        s.up = Vec3(0, 1, 0);
    }
    if (p.preset == "curved-surface") {
        s.shape = "sphere";
        s.radius = advancedNumber(p.advanced, "surfaceRadius", 0.6);
        if (!std::isfinite(s.radius) || std::abs(s.radius) < 0.5 * std::max(s.width, s.height) + 1e-6)
            return R::failure("projection.advanced.surfaceRadius: the curved surface's radius must exceed half the recorded region (" +
                              std::to_string(0.5 * std::max(s.width, s.height)) + " m)");
    }
    return s;
}

std::string configurationHash(const optics::OpticalScene& scene)
{
    json j = scene.toJson();
    if (j.contains("settings"))
        j["settings"].erase("threads");
    // The scene's identity is the project's, not its optics: a copy of a project (an example
    // opened, a duplicate) keeps its results current.
    j.erase("id");
    j.erase("name");
    return resonant::laboratory::sha256Hex(j.dump());
}

Result<BuiltScene> buildScene(const LumaProject& project, const SceneOptions& options)
{
    using R = Result<BuiltScene>;
    BuiltScene b;
    auto assembly = projectAssembly(project);
    if (!assembly)
        return R::failure(assembly.message());
    b.assembly = assembly.take();
    auto screen = screenFrame(project);
    if (!screen)
        return R::failure(screen.message());
    b.screen = screen.take();

    // The light-facing side of the optic, and the aperture the light is limited to.
    const optics::AssemblyComponent& optic = b.assembly.components.front();
    if (optic.kind == "mirror") {
        b.aperture.width = optic.width;
        b.aperture.height = optic.height / std::sqrt(2.0);
        b.aperture.front = -0.5 * b.aperture.height - 1e-3;
    } else {
        double front = 0.0;
        for (const auto& c : b.assembly.components) {
            const double reach = c.kind == "lens" ? 0.5 * c.thickness : 0.5 * c.thickness + std::max(0.0, c.front.isFlat() ? 0.0 : c.front.field.maxZ());
            front = std::min(front, c.position.z() - reach);
        }
        b.aperture.width = optic.kind == "lens" ? optic.diameter : optic.width;
        b.aperture.height = optic.kind == "lens" ? optic.diameter : optic.height;
        b.aperture.front = front;
    }

    auto source = buildSource(project.light, b.aperture);
    if (!source)
        return R::failure(source.message());

    b.quality = options.quality.empty() ? project.design.quality : options.quality;
    const auto fidelity = optics::fidelityFromString(fidelityOfQuality(b.quality));
    if (!fidelity)
        return R::failure("unknown quality '" + b.quality + "'");
    const optics::FidelityPreset& preset = optics::fidelityPreset(*fidelity);

    optics::OpticalScene& s = b.scene;
    s.id = project.info.id.empty() ? std::string("lumaforge") : project.info.id;
    s.name = project.info.name;
    s.ambient = "air";
    s.media = projectMedia(project);  // a custom material's constant medium
    b.assembly.addTo(s);
    s.sources.push_back(source.take());
    // Further lights shine together with the first (the design is calculated for the first).
    int extra = 0;
    for (const json& more : project.light.sources) {
        auto settings = lightFromJson(more, LightSettings{});
        if (!settings)
            return R::failure("light.sources[" + std::to_string(extra) + "]: " + settings.message());
        auto further = buildSource(settings.value(), b.aperture);
        if (!further)
            return R::failure("light.sources[" + std::to_string(extra) + "]: " + further.message());
        ++extra;
        optics::OpticalSource src = further.take();
        src.id = "light-" + std::to_string(extra + 1);
        s.sources.push_back(src);
    }

    optics::OpticalTarget t;
    t.id = "screen";
    t.name = "Projection surface";
    t.absorbs = true;
    if (b.screen.shape == "sphere")
        t.surface = optics::OpticalSurface::sphere(b.screen.center, b.screen.normal, b.screen.up, b.screen.radius, b.screen.width,
                                                   b.screen.height, "rectangle");
    else
        t.surface = optics::OpticalSurface::plane(b.screen.center, b.screen.normal, b.screen.up, b.screen.width, b.screen.height);
    const int across = options.resolution > 0 ? options.resolution : preset.targetResolution;
    t.nx = std::clamp(across, 8, 1024);
    t.ny = std::clamp(int(std::lround(across * b.screen.height / b.screen.width)), 8, 1024);
    s.targets.push_back(t);

    s.settings.fidelity = *fidelity;
    s.settings.rays = options.rays;
    s.settings.seed = options.seed > 0 ? options.seed : std::uint64_t(std::max(1.0, advancedNumber(project.design.advanced, "seed", 1.0)));
    s.settings.threads = options.threads;
    b.configurationHash = configurationHash(s);

    if (isBlank(b.assembly))
        b.notes.push_back(optic.kind == "mirror"
                              ? "The optic is a flat mirror: no design has been calculated, so this shows the light before a design."
                              : "The optic is an unshaped flat blank of " + materialName(optic.material) +
                                    ": no design has been calculated, so this shows the light before a design.");
    b.notes.push_back("The light: " + s.sources.front().model() + ".");
    for (std::size_t k = 1; k < s.sources.size(); ++k)
        b.notes.push_back("With it, light " + std::to_string(k + 1) + ": " + s.sources[k].model() + ".");
    if (project.design.material == kCustomMaterial)
        b.notes.push_back("The optic's material is your own: one refractive index at every wavelength (no dispersion), its absorption "
                          "given at 550 nm.");
    if (const LightPreset* lp = findLightPreset(project.light.preset))
        b.notes.push_back(lp->assumptions);
    return b;
}

}  // namespace lumaforge
