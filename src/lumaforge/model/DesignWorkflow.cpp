#include "DesignWorkflow.h"

#include "LumaDesign.h"

#include "CapabilityMatrix.h"
#include "ChoiceCatalog.h"

#include <cmath>
#include <cstdio>

namespace lumaforge {

using nlohmann::json;

namespace {

std::string length(double metres)
{
    char buffer[64];
    if (metres < 1.0)
        std::snprintf(buffer, sizeof buffer, "%.3g cm", metres * 100.0);
    else
        std::snprintf(buffer, sizeof buffer, "%.3g m", metres);
    return buffer;
}

std::string labelOf(const std::vector<Choice>& choices, const std::string& id)
{
    const Choice* c = findChoice(choices, id);
    return c ? c->label : id;
}

// A material's name without its parenthesis: "PMMA (poly(methyl methacrylate), acrylic)" -> "PMMA".
std::string shortMaterial(const std::string& id)
{
    const std::string label = labelOf(materialChoices(), id);
    const auto cut = label.find(" (");
    return cut == std::string::npos ? label : label.substr(0, cut);
}

// The newest design, validated by a forward simulation and calculated from the configuration
// as it is now (LumaDesign).
bool hasValidatedDesign(const LumaProject& p)
{
    const json* d = latestDesign(p);
    return d && d->value("validated", false) && designCurrent(p, *d);
}

std::string effectiveArchitecture(const LumaProject& p)
{
    return p.design.architecture == "recommended" ? recommendArchitecture(p).architecture : p.design.architecture;
}

}  // namespace

const std::vector<StageInfo>& workflowStages()
{
    static const std::vector<StageInfo> stages = {
        {1, "target", "Create your target", "What do you want to create?",
         "Type a word, pick a pattern or import an image: this is what the light will draw."},
        {2, "light", "Choose your light", "What should illuminate it?",
         "Sunlight, a laser, a flashlight, an LED or ambient light: each behaves differently."},
        {3, "projection", "Choose the projection", "Where should the light go?",
         "Say what the light lands on, how far away it is and how large the image should be."},
        {4, "design", "Choose the optical design", "What optical object will do it?",
         "LumaForge recommends an optical object and a material. You can keep its choice."},
        {5, "calculate", "Calculate and preview", "Calculate the optical design.",
         "LumaForge calculates the surface, simulates the light through it and compares the result with your target."},
        {6, "fabricate", "Prepare your physical object", "How will you make it?",
         "Generate a mold to cast the optic, or a master shape to make a mold from, and export it."},
    };
    return stages;
}

const StageInfo* findStage(const std::string& id)
{
    for (const StageInfo& s : workflowStages())
        if (s.id == id)
            return &s;
    return nullptr;
}

json Explanation::toJson() const
{
    return {{"summary", summary}, {"detail", detail}, {"basis", basis}};
}

json WorkflowStatus::toJson() const
{
    json list = json::array();
    for (const StageStatus& s : stages)
        list.push_back({{"number", s.number},
                        {"id", workflowStages()[std::size_t(s.number - 1)].id},
                        {"state", s.state},
                        {"complete", s.complete},
                        {"available", s.available},
                        {"summary", s.summary},
                        {"missing", s.missing}});
    return {{"stages", list}, {"current", current}, {"nextStep", nextStep}};
}

WorkflowStatus evaluateWorkflow(const LumaProject& p)
{
    WorkflowStatus status;
    auto confirmed = [&](int n) { return p.confirmed.count(n) > 0; };
    for (const StageInfo& info : workflowStages()) {
        StageStatus s;
        s.number = info.number;
        switch (info.number) {
        case 1: {
            const TargetSettings& t = p.target;
            const std::string tone = t.mode == "grayscale" ? "grayscale" : "black-and-white";
            if (t.kind == "text")
                s.summary = t.hasContent() ? "The text \"" + t.text + "\", " + tone : "Text (not typed yet)";
            else if (t.kind == "image")
                s.summary = t.hasContent() ? "The image " + (t.imageName.empty() ? t.image : t.imageName) + ", " + tone : "An image (not imported yet)";
            else if (t.kind == "pattern")
                s.summary = t.hasContent() ? labelOf(patternChoices(), t.pattern) + ", " + tone : "A pattern (not chosen yet)";
            else if (t.kind == "custom")
                s.summary = t.hasContent() ? "A custom definition (" + t.definition.value("kind", std::string()) + "), " + tone
                                           : "A custom definition (not given yet)";
            else
                s.summary = "No target yet";
            if (t.hasContent() && !t.processing.empty())
                s.summary += ", " + std::to_string(t.processing.size()) + (t.processing.size() == 1 ? " adjustment" : " adjustments");
            if (t.hasContent())
                s.summary += ", " + length(t.width) + " x " + length(t.height);
            s.complete = t.hasContent() && confirmed(1);
            s.missing = !t.hasContent() ? "a word, a pattern or an image" : (s.complete ? "" : "your confirmation");
            break;
        }
        case 2:
            s.summary = labelOf(lightPresets(), p.light.preset);
            if (!p.light.sources.empty())
                s.summary += " and " + std::to_string(p.light.sources.size()) + " more source(s)";
            s.complete = confirmed(2);
            s.missing = s.complete ? "" : "your confirmation";
            break;
        case 3:
            s.summary = labelOf(projectionPresets(), p.projection.preset) + ", " + length(p.projection.distance) + " away, " +
                        length(p.projection.size) + " wide";
            s.complete = confirmed(3);
            s.missing = s.complete ? "" : "your confirmation";
            break;
        case 4: {
            const std::string arch = effectiveArchitecture(p);
            s.summary = (p.design.architecture == "recommended" ? "Recommended: " : "") + labelOf(architectures(), arch) + " in " +
                        shortMaterial(p.design.material) + "; " + labelOf(goalChoices(), p.design.goal);
            s.complete = confirmed(4);
            s.missing = s.complete ? "" : "your confirmation";
            break;
        }
        case 5: {
            s.complete = hasValidatedDesign(p);
            const json* d = latestDesign(p);
            if (s.complete) {
                const std::string verdict = d->value("analysis", json::object()).value("verdict", std::string());
                s.summary = "A design validated by forward simulation" + (verdict.empty() ? std::string() : " (" + verdict + " match)");
            } else {
                s.summary = d ? "The configuration changed after the design: calculate it again" : "Not calculated yet";
            }
            s.missing = s.complete ? "" : (d ? "a design of the current configuration" : "a calculated design");
            break;
        }
        case 6: {
            // Complete with an export of a designed optic; an export of the unshaped blank is
            // kept (it checks the workflow, the printer and the mold) but does not complete it.
            int designed = 0, blanks = 0;
            for (const json& e : p.exports)
                if (e.is_object())
                    ++(e.value("blank", true) ? blanks : designed);
            s.complete = designed > 0;
            if (designed > 0)
                s.summary = std::to_string(designed) + " export(s) of the designed optic";
            else if (blanks > 0)
                s.summary = std::to_string(blanks) + " export(s) of the unshaped blank; none of a designed optic yet";
            else
                s.summary = "No physical geometry yet";
            s.missing = s.complete ? "" : "exported geometry of the designed optic";
            break;
        }
        }
        status.stages.push_back(s);
    }
    bool previousComplete = true;
    status.current = 7;
    bool configured = true;  // stages 1 to 4
    for (StageStatus& s : status.stages) {
        s.available = previousComplete;
        // Step 6 opens once the configuration is complete: until a design is calculated it can
        // make the unshaped blank (clearly labelled) to try the workflow, the printer and the mold
        // (REQ-CHAT-20261206-017, ADR-000337 decision 5).
        if (s.number == 6)
            s.available = configured;
        if (!s.complete && status.current == 7)
            status.current = s.number;
        previousComplete = previousComplete && s.complete;
        if (s.number <= 4)
            configured = configured && s.complete;
    }
    for (StageStatus& s : status.stages)
        s.state = s.complete ? "complete" : (s.number == status.current ? "current" : (s.available ? "open" : "locked"));

    const TargetSettings& t = p.target;
    switch (status.current) {
    case 1:
        if (t.kind == "none")
            status.nextStep = "Start by telling LumaForge what the light should draw: type a word, choose a pattern or import an image.";
        else if (!t.hasContent())
            status.nextStep = t.kind == "text" ? "Type the text the light should write."
                              : t.kind == "image" ? "Import the image the light should draw."
                                                  : "Choose a pattern.";
        else
            status.nextStep = "Check your target, then continue.";
        break;
    case 2:
        status.nextStep = "Choose the light that will shine through your optic, then continue.";
        break;
    case 3:
        status.nextStep = "Say where the light should land and how far away, then continue.";
        break;
    case 4:
        status.nextStep = "Review the recommended optical design, then continue.";
        break;
    case 5:
        status.nextStep = designCalculationAvailable()
                              ? "Calculate the optical design."
                              : "Your configuration is complete. This version of LumaForge cannot calculate the optical design yet; "
                                "save the project to keep your configuration.";
        break;
    case 6:
        status.nextStep = "Choose how you want to make the object, then export its geometry.";
        break;
    default:
        status.nextStep = "Your design is complete. Save it, or try a variation.";
    }
    return status;
}

Recommendation recommendArchitecture(const LumaProject& p)
{
    Recommendation r;
    if (p.projection.preset == "reflective") {
        r.architecture = "reflective";
        r.why.summary = "We selected a reflective optic because you asked for a reflective projection.";
        r.why.detail = "A shaped mirror redistributes the light by reflection. Its surface is designed so that each part of the "
                       "incoming beam is sent to the part of the target that should receive it.";
        r.why.basis = {"projection: " + labelOf(projectionPresets(), p.projection.preset)};
        return r;
    }
    r.architecture = "single-freeform";
    r.why.summary = "We selected a single-surface freeform refractive optic because your target is a projected pattern: "
                    "one shaped face of a clear plate is the simplest object that can redistribute the light.";
    r.why.detail = "The light passes through a flat face, then a freeform face whose local slopes bend each part of the beam "
                   "toward the part of the target that should receive it (refraction by Snell's law).";
    r.why.basis = {"projection: " + labelOf(projectionPresets(), p.projection.preset), "target: " + p.target.kind + ", " + p.target.mode};
    if (p.target.mode == "grayscale")
        r.why.basis.push_back("This design requires a more complex surface to reproduce the grayscale target.");
    return r;
}

std::vector<Explanation> configurationNotes(const LumaProject& p)
{
    std::vector<Explanation> notes;
    const std::string light = p.light.preset;
    if (light == "sunlight") {
        const double blur = 2.0 * 4.65e-3 * p.projection.distance;  // the solar disc's angular diameter times the distance
        char text[256];
        std::snprintf(text, sizeof text,
                      "Sunlight arrives from a disc in the sky about half a degree wide, so at %s every point of the image is "
                      "spread over about %.3g mm.",
                      length(p.projection.distance).c_str(), blur * 1000.0);
        notes.push_back({text, "The sun's angular diameter is about 9.3 mrad; a point of the optic sends a cone of that angle to the target.",
                         {"light: sunlight", "distance: " + length(p.projection.distance)}});
        if (blur > 0.05 * p.projection.size)
            notes.push_back({"The current projection distance is likely to produce a blurred result with sunlight. A shorter distance or a "
                             "larger image keeps it sharper.",
                             "", {"blur: about " + std::to_string(int(std::lround(blur * 1000.0))) + " mm", "image width: " + length(p.projection.size)}});
    } else if (light == "flashlight" || light == "white-led") {
        notes.push_back({std::string("Your selected ") + (light == "flashlight" ? "flashlight" : "LED") +
                             " has a relatively wide beam and a finite size. This may reduce image contrast.",
                         "Light from different points of the emitter, and in different directions, crosses the optic at different "
                         "angles, which blurs the projected pattern.",
                         {"light: " + labelOf(lightPresets(), light)}});
    } else if (light == "ambient") {
        notes.push_back({"Ambient light comes from many directions at once, so patterns made with it are faint and soft.",
                         "Each direction forms its own displaced copy of the pattern; together they wash it out.", {"light: ambient"}});
    } else if (light == "laser") {
        notes.push_back({"Laser light is simulated as rays: the result shows where the light goes, but not diffraction, interference or speckle.",
                         "LumaForge uses geometric optics. Effects of the light's wave nature are a future capability.", {"light: laser"}});
    }
    if (p.target.mode == "grayscale")
        notes.push_back({"A clear optic can only move light around: it cannot make any part of the image brighter than the light allows, "
                         "nor perfectly dark. Fine shades are reproduced approximately.",
                         "Energy is conserved: the projected irradiance integrates to the power that passes the optic.",
                         {"target: grayscale"}});
    const Choice* material = findChoice(materialChoices(), p.design.material);
    if (effectiveArchitecture(p) == "reflective" && material && material->group != "reflective")
        notes.push_back({"A mirror needs a reflective material. Choose aluminium, stainless steel or gold in the design stage; "
                         + material->label + " is used only for refractive designs.",
                         "", {"material: " + material->label}});
    return notes;
}

}  // namespace lumaforge
