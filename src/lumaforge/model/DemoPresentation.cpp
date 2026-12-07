#include "DemoPresentation.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>

namespace lumaforge {

using json = nlohmann::json;
using resonant::Result;

namespace {

struct Placeholder {
    std::string kind, name, format;
};

const std::set<std::string>& placeholderKinds()
{
    static const std::set<std::string> kinds = {"value", "measurement", "criterion", "parameter", "criteria", "met"};
    return kinds;
}

const std::set<std::string>& placeholderFormats()
{
    static const std::set<std::string> formats = {"", "integer", "fixed1", "fixed2", "fixed3", "percent", "percent1"};
    return formats;
}

// "{kind:name|format}" without its braces.
Result<Placeholder> parsePlaceholder(const std::string& body)
{
    using R = Result<Placeholder>;
    Placeholder p;
    std::string rest = body;
    if (const size_t bar = rest.find('|'); bar != std::string::npos) {
        p.format = rest.substr(bar + 1);
        rest = rest.substr(0, bar);
    }
    if (const size_t colon = rest.find(':'); colon != std::string::npos) {
        p.name = rest.substr(colon + 1);
        rest = rest.substr(0, colon);
    }
    p.kind = rest;
    if (!placeholderKinds().count(p.kind))
        return R::failure("the placeholder {" + body + "} is of no known kind");
    if (!placeholderFormats().count(p.format))
        return R::failure("the placeholder {" + body + "} asks for the unknown format '" + p.format + "'");
    const bool named = p.kind == "value" || p.kind == "measurement" || p.kind == "criterion" || p.kind == "parameter";
    if (named == p.name.empty())
        return R::failure(named ? "the placeholder {" + body + "} names nothing" : "the placeholder {" + body + "} takes no name");
    return p;
}

// Calls `each` for every placeholder of `text` and `plain` for the text between them.
template <typename Each, typename Plain>
resonant::Status scan(const std::string& text, Each each, Plain plain)
{
    size_t at = 0;
    while (at < text.size()) {
        const size_t open = text.find('{', at);
        if (open == std::string::npos) {
            plain(text.substr(at));
            break;
        }
        plain(text.substr(at, open - at));
        const size_t close = text.find('}', open);
        if (close == std::string::npos)
            return resonant::Status::failure("a placeholder is not closed: " + text.substr(open, 24));
        auto parsed = parsePlaceholder(text.substr(open + 1, close - open - 1));
        if (!parsed)
            return resonant::Status::failure(parsed.message());
        if (resonant::Status s = each(parsed.value()); !s)
            return s;
        at = close + 1;
    }
    return resonant::Status::success();
}

bool hasDigit(const std::string& text)
{
    return std::any_of(text.begin(), text.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
}

std::string formatted(double value, const std::string& format)
{
    char buffer[64];
    if (format == "integer")
        std::snprintf(buffer, sizeof buffer, "%lld", std::llround(value));
    else if (format == "fixed1")
        std::snprintf(buffer, sizeof buffer, "%.1f", value);
    else if (format == "fixed2")
        std::snprintf(buffer, sizeof buffer, "%.2f", value);
    else if (format == "fixed3")
        std::snprintf(buffer, sizeof buffer, "%.3f", value);
    else if (format == "percent")
        std::snprintf(buffer, sizeof buffer, "%lld", std::llround(value * 100.0));
    else if (format == "percent1")
        std::snprintf(buffer, sizeof buffer, "%.1f", value * 100.0);
    else
        std::snprintf(buffer, sizeof buffer, "%.3g", value);
    std::string out = buffer;
    // Nothing is "minus zero": a value that rounds to zero is written without its sign.
    if (out.size() > 1 && out.front() == '-' && out.find_first_of("123456789") == std::string::npos)
        out.erase(0, 1);
    return out;
}

// "a.b" in an object of objects.
const json* member(const json& object, const std::string& path)
{
    const json* at = &object;
    size_t from = 0;
    while (from <= path.size()) {
        const size_t dot = path.find('.', from);
        const std::string key = path.substr(from, dot == std::string::npos ? std::string::npos : dot - from);
        if (!at->is_object() || !at->contains(key))
            return nullptr;
        at = &(*at)[key];
        if (dot == std::string::npos)
            break;
        from = dot + 1;
    }
    return at;
}

Result<std::string> filled(const Placeholder& p, const DemoRun& run)
{
    using R = Result<std::string>;
    const auto number = [&](double v) -> R {
        if (!std::isfinite(v))
            return R::failure("{" + p.kind + ":" + p.name + "} is not a finite number in this run");
        return formatted(v, p.format);
    };
    if (p.kind == "criteria")
        return number(static_cast<double>(run.criteria.size()));
    if (p.kind == "met")
        return number(static_cast<double>(std::count_if(run.criteria.begin(), run.criteria.end(), [](const DemoCriterion& c) { return c.result.passed; })));
    if (p.kind == "value") {
        const json* v = member(run.values, p.name);
        if (!v || !v->is_number())
            return R::failure("the run computed no value '" + p.name + "'");
        return number(v->get<double>());
    }
    if (p.kind == "measurement") {
        for (const json& m : run.measurements)
            if (m.value("id", std::string()) == p.name) {
                if (!m.contains("value") || !m["value"].is_number())
                    return R::failure("the measurement '" + p.name + "' is a table, not one number");
                return number(m["value"].get<double>());
            }
        return R::failure("the run has no measurement '" + p.name + "'");
    }
    if (p.kind == "criterion") {
        for (const DemoCriterion& c : run.criteria)
            if (c.criterion.id == p.name) {
                if (!c.result.value)
                    return R::failure("the criterion '" + p.name + "' measured no value in this run");
                return number(*c.result.value);
            }
        return R::failure("the demonstration has no criterion '" + p.name + "'");
    }
    // A setting: a number, or the word of a choice or a text.
    const json* v = member(run.parameters, p.name);
    if (!v)
        return R::failure("the run has no setting '" + p.name + "'");
    if (v->is_number())
        return number(v->get<double>());
    if (v->is_string() && p.format.empty())
        return v->get<std::string>();
    return R::failure("the setting '" + p.name + "' is not a number" + (p.format.empty() ? std::string() : " and cannot take the format '" + p.format + "'"));
}

}  // namespace

const std::vector<std::string>& presentationStepKinds()
{
    static const std::vector<std::string> kinds = {"title", "explanation", "settings", "run", "view", "criteria", "measurements", "details"};
    return kinds;
}

Result<DemoPresentation> presentationFromJson(const json& document, const DemoInfo& demo)
{
    using R = Result<DemoPresentation>;
    const std::string where = "the presentation of " + demo.id;
    if (!document.is_object() || document.value("format", std::string()) != kDemoPresentationFormat)
        return R::failure(where + " is not a " + kDemoPresentationFormat + " document");
    if (document.value("version", 0) != kDemoPresentationVersion)
        return R::failure(where + " is of version " + std::to_string(document.value("version", 0)) + "; this build reads version " +
                          std::to_string(kDemoPresentationVersion));
    if (!document.contains("steps") || !document["steps"].is_array() || document["steps"].empty())
        return R::failure(where + " has no steps");
    DemoPresentation out;
    out.demo = demo.id;
    std::set<std::string> ids;
    const auto& kinds = presentationStepKinds();
    bool ran = false;
    int thumbnails = 0;
    for (const json& s : document["steps"]) {
        PresentationStep step;
        step.id = s.value("id", std::string());
        step.show = s.value("show", std::string());
        step.view = s.value("view", std::string());
        step.narration = s.value("narration", std::string());
        step.thumbnail = s.value("thumbnail", false);
        const std::string at = where + ", step '" + step.id + "'";
        if (step.id.empty() || !ids.insert(step.id).second)
            return R::failure(where + ": a step has no id, or an id used before ('" + step.id + "')");
        if (std::find(kinds.begin(), kinds.end(), step.show) == kinds.end())
            return R::failure(at + ": '" + step.show + "' is not something a step can show");
        if (step.narration.empty())
            return R::failure(at + ": it has no narration");
        if ((step.show == "view") == step.view.empty())
            return R::failure(at + (step.show == "view" ? ": it names no view" : ": only a view step names a view"));
        if (out.steps.empty() != (step.show == "title"))
            return R::failure(at + ": the title card is the first step, and only the first");
        const bool result = step.show == "view" || step.show == "criteria" || step.show == "measurements" || step.show == "details";
        if (step.show == "run") {
            if (ran)
                return R::failure(at + ": the demonstration is run once");
        } else if (result && !ran) {
            return R::failure(at + ": it shows a result before the run");
        } else if (!result && ran) {
            return R::failure(at + ": the explanation and the settings come before the run");
        }
        // The line itself: placeholders that can be read, nothing typed, nothing foretold.
        std::string plain;
        bool foretold = false;
        const bool before = !ran && step.show != "run";
        const resonant::Status scanned = scan(
            step.narration,
            [&](const Placeholder& p) {
                if (p.kind != "parameter" && (before || step.show == "run"))
                    foretold = true;
                return resonant::Status::success();
            },
            [&](const std::string& text) { plain += text; });
        if (!scanned)
            return R::failure(at + ": " + scanned.message());
        if (hasDigit(plain))
            return R::failure(at + ": its narration holds a typed digit; a number comes from the run through a placeholder");
        if (foretold)
            return R::failure(at + ": it states a result before the run has computed it");
        if (step.show == "run")
            ran = true;
        thumbnails += step.thumbnail ? 1 : 0;
        if (step.thumbnail && step.show != "view")
            return R::failure(at + ": the still picture is taken at a view");
        out.steps.push_back(std::move(step));
    }
    if (!ran)
        return R::failure(where + " never runs the demonstration");
    if (thumbnails > 1)
        return R::failure(where + " takes its still picture at more than one step");
    if (out.steps.back().show == "run")
        return R::failure(where + " ends with the run: it shows no result");
    return out;
}

Result<DemoPresentation> loadDemoPresentation(const DemoInfo& demo)
{
    using R = Result<DemoPresentation>;
    const std::filesystem::path file = std::filesystem::path(demo.directory) / kDemoPresentationFile;
    std::ifstream in(file);
    if (!in)
        return R::failure("demonstration " + demo.id + " has no " + kDemoPresentationFile);
    json document;
    try {
        in >> document;
    } catch (const std::exception& e) {
        return R::failure("the presentation of " + demo.id + " cannot be read: " + e.what());
    }
    return presentationFromJson(document, demo);
}

Result<std::string> narrate(const std::string& text, const DemoRun& run)
{
    std::string out;
    std::string failure;
    const resonant::Status scanned = scan(
        text,
        [&](const Placeholder& p) {
            auto value = filled(p, run);
            if (!value)
                return resonant::Status::failure(value.message());
            out += value.value();
            return resonant::Status::success();
        },
        [&](const std::string& plain) { out += plain; });
    if (!scanned)
        return Result<std::string>::failure(scanned.message());
    return out;
}

Result<std::vector<std::string>> narrateAll(const DemoPresentation& presentation, const DemoRun& run)
{
    using R = Result<std::vector<std::string>>;
    std::vector<std::string> lines;
    for (const PresentationStep& step : presentation.steps) {
        if (step.show == "view" &&
            std::none_of(run.views.begin(), run.views.end(), [&](const DemoView& v) { return v.id == step.view; }))
            return R::failure("step '" + step.id + "': the run has no view '" + step.view + "'");
        auto line = narrate(step.narration, run);
        if (!line)
            return R::failure("step '" + step.id + "': " + line.message());
        lines.push_back(line.take());
    }
    return lines;
}

std::string typedDigits(const std::string& text)
{
    std::string digits;
    (void)scan(
        text, [](const Placeholder&) { return resonant::Status::success(); },
        [&](const std::string& plain) {
            for (unsigned char c : plain)
                if (std::isdigit(c))
                    digits += static_cast<char>(c);
        });
    return digits;
}

std::string demoVideoId(const DemoInfo& demo)
{
    std::string letter = demo.letter;
    std::transform(letter.begin(), letter.end(), letter.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return "lumaforge-" + letter + "-" + demo.id;
}

std::string demoVideoName(const DemoInfo& demo)
{
    return "LumaForge " + demo.letter + ". " + demo.title;
}

}  // namespace lumaforge
