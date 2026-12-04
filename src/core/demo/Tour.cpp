// Tours (RES-DEMO-016, ADR-000246): several demonstrations walked in sequence. Data only; the
// controller runs each stop as an ordinary demonstration.
#include "demo/Demo.h"

#include <algorithm>
#include <fstream>
#include <set>

namespace resonant::demo {

using json = nlohmann::json;

Status DemoTour::validate() const
{
    if (id.empty() || name.empty())
        return Status::failure("a tour needs an id and a name");
    if (entries.empty())
        return Status::failure("the tour '" + id + "' names no demonstration");
    std::set<std::string> seen;
    for (const TourEntry& e : entries) {
        if (e.demo.empty())
            return Status::failure(id + ": a stop needs its demonstration's id");
        if (!seen.insert(e.demo).second)
            return Status::failure(id + ": the demonstration '" + e.demo + "' is named twice");
        // An introduction is words only: it is said before anything is computed.
        DemoStep intro;
        intro.narration.text = e.narration;
        if (const std::string problem = narrationProblem(intro); !problem.empty())
            return Status::failure(id + "/" + e.demo + ": the introduction - " + problem);
    }
    return Status::success();
}

Result<DemoTour> tourFromJson(const json& input)
{
    using R = Result<DemoTour>;
    try {
        if (input.value("format", std::string()) != kTourFormat)
            return R::failure(std::string("not a demonstration tour (format must be '") + kTourFormat + "')");
        // Its version through the migrations (RES-DEMO-030); tours have one version so far.
        json j = input;
        if (auto m = migrateDocument(j, kTourFormat); !m)
            return R::failure(m.message());
        DemoTour t;
        t.id = j.at("id").get<std::string>();
        t.name = j.value("name", t.id);
        t.description = j.value("description", std::string());
        for (const json& e : j.at("demos")) {
            TourEntry entry;
            if (e.is_string())
                entry.demo = e.get<std::string>();
            else if (e.is_object()) {
                entry.demo = e.value("demo", std::string());
                entry.optional = e.value("optional", false);
                entry.narration = e.value("narration", std::string());
            } else
                return R::failure(t.id + ": a stop is a demonstration id or {demo, optional, narration}");
            t.entries.push_back(std::move(entry));
        }
        if (Status st = t.validate(); !st)
            return R::failure(st.message());
        return t;
    } catch (const std::exception& e) {
        return R::failure(std::string("demonstration tour: ") + e.what());
    }
}

json toJson(const DemoTour& t)
{
    json demos = json::array();
    for (const TourEntry& e : t.entries) {
        if (!e.optional && e.narration.empty()) {
            demos.push_back(e.demo);
            continue;
        }
        json entry = {{"demo", e.demo}};
        if (e.optional)
            entry["optional"] = true;
        if (!e.narration.empty())
            entry["narration"] = e.narration;
        demos.push_back(entry);
    }
    return {{"format", kTourFormat}, {"version", kFormatVersion}, {"id", t.id}, {"name", t.name}, {"description", t.description}, {"demos", demos}};
}

const DemoTour* DemoLibrary::findTour(const std::string& id) const
{
    for (const DemoTour& t : tours)
        if (t.id == id)
            return &t;
    return nullptr;
}

void loadTours(const std::filesystem::path& root, DemoLibrary& library)
{
    std::error_code error;
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(root / "demos" / "tours", error))
        if (entry.path().extension() == ".json")
            files.push_back(entry.path());
    // No tours folder is not an error: a library may have none.
    std::sort(files.begin(), files.end());
    for (const auto& file : files) {
        try {
            auto t = tourFromJson(json::parse(std::ifstream(file)));
            if (!t) {
                library.errors.push_back(file.filename().string() + ": " + t.message());
                continue;
            }
            // A tour that cannot be resolved (a stop that is not optional is missing) is reported.
            if (auto stops = resolveTour(t.value(), library); !stops) {
                library.errors.push_back(file.filename().string() + ": " + stops.message());
                continue;
            }
            library.tours.push_back(t.take());
        } catch (const std::exception& e) {
            library.errors.push_back(file.filename().string() + ": " + e.what());
        }
    }
}

Result<std::vector<TourStop>> resolveTour(const DemoTour& tour, const DemoLibrary& library)
{
    using R = Result<std::vector<TourStop>>;
    std::vector<TourStop> stops;
    for (const TourEntry& e : tour.entries) {
        TourStop stop{e, false, {}};
        const LoadedDemo* d = library.find(e.demo);
        if (!d)
            stop.reason = "the demonstration '" + e.demo + "' is not in this installation";
        else if (d->profile.status == "planned")
            stop.reason = "the demonstration '" + e.demo + "' is planned, not implemented";
        else
            stop.plays = true;
        if (!stop.plays && !e.optional)
            return R::failure(tour.id + ": " + stop.reason + " (and the stop is not optional)");
        stops.push_back(std::move(stop));
    }
    if (std::none_of(stops.begin(), stops.end(), [](const TourStop& s) { return s.plays; }))
        return R::failure(tour.id + ": none of its demonstrations can be run");
    return stops;
}

DemoSequence withTourIntroduction(const LoadedDemo& demo, const TourEntry& entry)
{
    DemoSequence s = demo.sequence;
    DemoStep intro;
    intro.id = kTourIntroductionStep;
    intro.action = "pause";
    intro.description = "Introduce " + demo.profile.name;
    intro.narration.text = entry.narration.empty() ? demo.profile.name : entry.narration;
    // A name such as "B. Acoustic focusing" holds no number; one that does is said as its name only.
    if (!narrationProblem(intro).empty())
        intro.narration.text = "The next demonstration.";
    intro.params = {{"text", intro.narration.text}};
    s.steps.insert(s.steps.begin(), std::move(intro));
    return s;
}

}  // namespace resonant::demo
