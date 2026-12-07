#include "ChoiceCatalog.h"

#include "optics/OpticalMaterialData.h"
#include "optics/OpticsFidelity.h"

#include <cstdio>

namespace lumaforge {

namespace {

std::string format(const char* pattern, double a, double b = 0.0, double c = 0.0)
{
    char buffer[256];
    std::snprintf(buffer, sizeof buffer, pattern, a, b, c);
    return buffer;
}

nlohmann::json toJson(const std::vector<Choice>& choices)
{
    nlohmann::json out = nlohmann::json::array();
    for (const Choice& c : choices) {
        nlohmann::json item = {{"id", c.id}, {"label", c.label}, {"description", c.description}, {"detail", c.detail}};
        if (!c.group.empty())
            item["group"] = c.group;
        out.push_back(std::move(item));
    }
    return out;
}

}  // namespace

const std::vector<Choice>& lightPresets()
{
    static const std::vector<Choice> list = {
        {"sunlight", "Sunlight", "Direct sunlight. Bright and free, but it arrives from a disc in the sky, so images blur a little more the farther they are projected.",
         "The optical engine's sun source: directions spread uniformly over the solar disc (angular radius 4.65 mrad; limb darkening not modelled), "
         "with a broad visible spectrum. The disc's size sets the blur: about 9.3 mm per metre of projection distance."},
        {"laser", "Laser", "A narrow, single-colour beam. Gives the sharpest patterns of any source.",
         "The engine's laser source: a Gaussian beam traced as rays (1/e^2 waist radius, M^2 beam quality, far-field divergence), at one wavelength. "
         "Geometric optics only: diffraction, interference and speckle are not calculated."},
        {"flashlight", "Flashlight", "A small torch held near the optic. Its beam is wide, which lowers contrast.",
         "The engine's LED source with a narrow cos^m beam: a finite emitting disc and an angular intensity distribution, so its size and spread both blur the image."},
        {"white-led", "White LED", "A bare white LED. A wide, soft light with a blue-and-yellow spectrum.",
         "The engine's LED source: a small Lambertian emitting disc (cos^m, m = 1) with a phosphor-converted white spectrum (a blue die at 450 nm and a broad phosphor band)."},
        {"ambient", "Ambient light", "Light from a bright sky or a lit room, coming from many directions. Patterns stay faint and soft.",
         "A broad angular distribution: the engine's extended Lambertian emitter over a large area, so light arrives from a wide cone of directions."},
        {"custom", "Custom source", "Describe your own source: its position, direction, size, spread, colour and power.",
         "Any engine source kind (directional, sun, point, extended, spotlight, LED, laser) with every parameter in the advanced settings."},
    };
    return list;
}

const std::vector<Choice>& projectionPresets()
{
    static const std::vector<Choice> list = {
        {"flat-screen", "Image onto a flat screen", "A wall, a sheet of paper or a table top, facing the optic.",
         "A plane target at the chosen distance, perpendicular to the optical axis; irradiance recorded on a grid over the image size."},
        {"curved-surface", "Image onto a curved surface", "A bowl, a column or a dome.", "A spherical-cap target surface (advanced settings: radius and orientation)."},
        {"custom-surface", "Image onto a custom 3D surface", "Any shape you import as a mesh.", "A triangle-mesh target; irradiance recorded per triangle."},
        {"beam", "Circular or rectangular beam", "An evenly lit spot or rectangle.", "A uniform target distribution over a disc or rectangle (beam shaping)."},
        {"ring-or-line", "Ring or line", "A thin ring of light or a bright line.", "A ring or line target distribution."},
        {"multiple-regions", "Multiple focal regions", "Several separate bright spots or patches.",
         "Several target regions, each with its share of the power; reported as ray concentration, not as a volumetric image."},
        {"custom-pattern", "Custom illumination pattern", "Your own distribution of light, defined region by region.", "A user-defined target distribution."},
        {"reflective", "Reflective projection", "The light bounces off a shaped mirror instead of passing through a clear optic.",
         "A reflective design: one freeform mirror surface with a metal's complex refractive index."},
    };
    return list;
}

const std::vector<Choice>& architectures()
{
    static const std::vector<Choice> list = {
        {"recommended", "Let LumaForge choose", "LumaForge picks the simplest optical object that can produce your result, and tells you why.",
         "The recommendation follows from the projection preset and the target (DesignWorkflow::recommendArchitecture)."},
        {"single-freeform", "Single-surface freeform refractive optic", "One clear plate with one shaped face. The simplest object to make.",
         "A plate of the chosen material with a flat face toward the source and a freeform height field toward the target."},
        {"two-sided-freeform", "Two-sided freeform refractive optic", "A clear plate shaped on both faces, for gentler surfaces.",
         "Two freeform height fields share the deflection, which lowers each surface's slopes."},
        {"compound", "Compound optical assembly", "Several optical parts working together.", "An assembly of several components in sequence."},
        {"reflective", "Reflective optic", "A shaped mirror.", "One freeform reflecting surface."},
        {"multi-component", "Multi-component optical assembly", "Separate components for separate jobs, such as collimating and shaping.",
         "Several components with their own materials and poses, traced together."},
    };
    return list;
}

const std::vector<Choice>& goalChoices()
{
    static const std::vector<Choice> list = {
        {"balanced", "Balanced design", "A good image, good brightness and a surface that is reasonable to make.", "Equal weight on image similarity, efficiency and surface smoothness."},
        {"best-image", "Best image quality", "The closest match to your target, even if the surface becomes more complex.",
         "Weights favour image similarity, contrast and edge sharpness over smoothness."},
        {"best-brightness", "Best brightness", "As much of the light as possible lands on the target.", "Weights favour energy efficiency and target coverage."},
        {"simplest", "Simplest optical object", "The gentlest surface that still shows your target.", "Weights favour surface smoothness and low geometric complexity."},
    };
    return list;
}

const std::vector<Choice>& qualityChoices()
{
    static const std::vector<Choice> list = [] {
        using resonant::optics::Fidelity;
        // The rounds are LumaForge's design rounds (LumaDesign: the quality's correction rounds plus
        // the first), each checked by a forward simulation.
        auto detail = [](Fidelity f, int rounds) {
            const auto& p = resonant::optics::fidelityPreset(f);
            return "The optical engine's '" + p.name + "' fidelity: " + std::to_string(p.rays) + " rays, a " +
                   std::to_string(p.targetResolution) + " x " + std::to_string(p.targetResolution) + " target grid, " +
                   std::to_string(p.designResolution) + " x " + std::to_string(p.designResolution) + " surface nodes, " +
                   std::to_string(rounds) + " design rounds, each checked by a forward simulation. The physics is the same at every level; "
                   "only the sampling changes.";
        };
        return std::vector<Choice>{
            {"preview", "Preview", "Fast feedback while you change things.", detail(Fidelity::Preview, 2)},
            {"design", "Design", "The normal level for creating a design.", detail(Fidelity::Standard, 3)},
            {"validation", "Validation", "A careful final check with many more rays. Slower.",
             detail(Fidelity::High, 4) + " Validation also samples the source's full extent and spectrum and runs an independent forward simulation."},
        };
    }();
    return list;
}

const std::vector<Choice>& patternChoices()
{
    static const std::vector<Choice> list = {
        {"spot", "Round spot", "An evenly lit disc.", "A uniform disc, 70% of the target's smaller side across."},
        {"ring", "Ring", "A thin bright ring.", "An annulus: outer radius 40% of the smaller side, width 8%."},
        {"rectangle", "Rectangle", "An evenly lit rectangle.", "A uniform rectangle, 70% of the target in each direction."},
        {"line", "Line", "A bright straight line.", "A line 80% of the target's width long and 6% of its smaller side wide."},
        {"dot-grid", "Grid of dots", "A regular grid of small bright dots.",
         "Gaussian spots on a grid (4 along the smaller side), each with an equal share of the power."},
        {"two-spots", "Two bright regions", "Two separate round spots side by side.",
         "Two uniform discs: several focal regions from one optic."},
        {"soft-spot", "Soft glow", "A spot that fades out towards its edge.",
         "A Gaussian of standard deviation 20% of the smaller side: a grayscale target.", "grayscale"},
        {"gradient", "Gradient", "Light that grows brighter from left to right.",
         "A linear ramp from 10% to 100% across the target: a grayscale target.", "grayscale"},
    };
    return list;
}

const std::vector<Choice>& fabricationChoices()
{
    static const std::vector<Choice> list = {
        {"none", "Not yet", "Decide later how you want to make the object.", ""},
        {"negative-mold", "Direct negative mold", "Print a mold and cast the clear optic in it.",
         "An open mold whose cavity floor is the optic's shaped face turned down, exactly as designed at the design's samples, with a floor, a "
         "rim, pouring and venting channels and posts that align a flat cover plate on the fill level. For an optic with one shaped face."},
        {"positive-master", "Positive master, then mold", "Print or machine the optic's shape, then make a mold from it.",
         "The optic's shape as a master on a support base (with optional registration keys), and a mold box to pour the secondary "
         "(silicone) mold around it; an optic shaped on both faces also gets a parting plate for a two-part mold."},
    };
    return list;
}

const std::vector<Choice>& targetKindChoices()
{
    static const std::vector<Choice> list = {
        {"text", "Text", "Type a word or a short phrase.", "Text drawn by the optical engine's font reader into a target distribution."},
        {"image", "Image", "Import a PNG, JPEG or SVG: a logo, a symbol, a drawing or a photograph.",
         "Read by the optical engine's image readers, then adjusted by LumaForge's processing steps."},
        {"pattern", "Pattern", "Choose a ready-made shape such as a ring or a grid of dots.", "A geometric target distribution."},
        {"custom", "Custom definition", "Shapes, spots or values given as a target specification (Advanced).",
         "An optical engine target specification of kind shapes, points or values, in metres on the target."},
    };
    return list;
}

const std::vector<Choice>& materialChoices()
{
    static const std::vector<Choice> list = [] {
        std::vector<Choice> out;
        for (const auto& m : resonant::optics::referenceOpticalMaterials()) {
            if (m.category == "gas")
                continue;
            const bool metal = m.category == "metal";
            const auto n = m.model.index(550e-9);
            std::string detail = metal ? format("n + ik = %.3g + %.3gi at 550 nm. ", n.real(), n.imag())
                                       : format("Refractive index %.4f at 550 nm. ", n.real());
            detail += "Published data: " + m.source + " (" + m.dataset + (m.conditions.empty() ? "" : ", " + m.conditions) + "); valid " +
                      format("%.0f to %.0f nm.", m.model.minWavelength * 1e9, m.model.maxWavelength * 1e9);
            std::string description = metal ? "A reflective metal for mirrors." : "A clear " + m.category + ".";
            out.push_back({m.id, m.name, description, detail, metal ? "reflective" : "transparent"});
        }
        // A clear material of the user's own (LumaScene's CustomMaterial, REQ-CHAT-20261206-019).
        out.push_back({"custom", "Your own material", "A clear material you describe by its refractive index and absorption.",
                       "One refractive index at every wavelength (no dispersion) and an absorption coefficient at 550 nm, both entered in "
                       "the design's advanced settings; the optical engine traces it as a constant medium.",
                       "transparent"});
        return out;
    }();
    return list;
}

const Choice* findChoice(const std::vector<Choice>& choices, const std::string& id)
{
    for (const Choice& c : choices)
        if (c.id == id)
            return &c;
    return nullptr;
}

std::string fidelityOfQuality(const std::string& quality)
{
    if (quality == "preview")
        return "preview";
    if (quality == "validation")
        return "high";
    return "standard";
}

nlohmann::json choicesJson()
{
    return {{"light", toJson(lightPresets())},           {"projection", toJson(projectionPresets())},
            {"architecture", toJson(architectures())},    {"goal", toJson(goalChoices())},
            {"quality", toJson(qualityChoices())},        {"pattern", toJson(patternChoices())},
            {"fabrication", toJson(fabricationChoices())}, {"targetKind", toJson(targetKindChoices())},
            {"material", toJson(materialChoices())}};
}

}  // namespace lumaforge
