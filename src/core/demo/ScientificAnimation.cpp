#include "demo/ScientificAnimation.h"

#include "visualization/Exploration.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <set>
#include <sstream>

namespace resonant::demo {

namespace vis = resonant::visualization;
using json = nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 2.0 * kPi;
constexpr double kMaxPlaybackSeconds = 3600.0;

double wrapPhase(double a)
{
    double w = std::fmod(a, kTwoPi);
    if (w < 0.0)
        w += kTwoPi;
    if (w >= kTwoPi)
        w = 0.0;
    return w;
}

// The smallest angle between two phases (rad).
double phaseDistance(double a, double b)
{
    const double d = wrapPhase(a - b);
    return std::min(d, kTwoPi - d);
}

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

// "mode" or "modes" as a word ("model" is not a mode).
bool mentionsMode(const std::string& text)
{
    const std::string t = lower(text);
    for (std::size_t at = t.find("mode"); at != std::string::npos; at = t.find("mode", at + 1)) {
        const bool startsWord = at == 0 || !std::isalpha(static_cast<unsigned char>(t[at - 1]));
        const std::size_t after = at + 4;
        const bool endsWord = after >= t.size() || !std::isalpha(static_cast<unsigned char>(t[after])) ||
                              (t[after] == 's' && (after + 1 >= t.size() || !std::isalpha(static_cast<unsigned char>(t[after + 1]))));
        if (startsWord && endsWord)
            return true;
    }
    return false;
}

// A series whose times count the phase of a steady field, or whose values are Re{X e^{j omega t}} of phasors.
bool madeFromPhasors(const vis::Metadata& m)
{
    std::vector<std::string> texts = {lower(m.time.origin)};
    for (const std::string& d : m.derivation)
        texts.push_back(lower(d));
    for (const std::string& t : texts) {
        if (t.find("phasor") != std::string::npos || t.find("steady") != std::string::npos)
            return true;
        if ((t.find("re{") != std::string::npos || t.find("re(") != std::string::npos) && t.find("e^{j") != std::string::npos)
            return true;
    }
    return false;
}

std::string number(double v, int digits = 4)
{
    std::ostringstream s;
    s << std::setprecision(digits) << v;
    return s.str();
}

std::string timeText(double seconds)
{
    const double a = std::abs(seconds);
    std::ostringstream s;
    s << std::fixed;
    if (a == 0.0)
        return "0 s";
    if (a < 1e-3)
        s << std::setprecision(2) << seconds * 1e6 << " us";
    else if (a < 1.0)
        s << std::setprecision(3) << seconds * 1e3 << " ms";
    else
        s << std::setprecision(3) << seconds << " s";
    return s.str();
}

std::string frequencyText(double hz)
{
    return hz >= 1e3 ? number(hz / 1e3, 5) + " kHz" : number(hz, 5) + " Hz";
}

std::string degrees(double radians)
{
    std::ostringstream s;
    s << std::fixed << std::setprecision(1) << radians * 180.0 / kPi << " deg";
    return s.str();
}

bool isNumber(const json& v)
{
    return v.is_number() && std::isfinite(v.get<double>());
}

bool isPoint(const json& v)
{
    return v.is_array() && v.size() == 3 && std::all_of(v.begin(), v.end(), [](const json& x) { return isNumber(x); });
}

Vec3 pointOf(const json& v)
{
    return Vec3(v[0].get<double>(), v[1].get<double>(), v[2].get<double>());
}

std::vector<double> frameTimes(const vis::FieldDataset* field, const vis::ParticleDataset* particles)
{
    std::vector<double> t;
    if (field)
        for (const vis::FieldFrame& f : field->frames)
            t.push_back(f.time);
    if (particles)
        for (const vis::ParticleFrame& f : particles->frames)
            t.push_back(f.time);
    return t;
}

std::size_t atOrBefore(const std::vector<double>& times, double t)
{
    std::size_t f = 0;
    for (std::size_t i = 0; i < times.size(); ++i)
        if (times[i] <= t)
            f = i;
    return f;
}

// The period a reconstructed series covers: n frames evenly spaced from 0 over one period (0: not such a series).
double periodOf(const std::vector<double>& times)
{
    if (times.size() < 2 || std::abs(times[0]) > 1e-15)
        return 0.0;
    const double dt = times[1] - times[0];
    if (!(dt > 0.0))
        return 0.0;
    for (std::size_t i = 1; i < times.size(); ++i)
        if (std::abs((times[i] - times[i - 1]) - dt) > 1e-9 * dt)
            return 0.0;
    return dt * static_cast<double>(times.size());
}

bool sameFrequency(double a, double b)
{
    return std::abs(a - b) <= 1e-6 * std::max(std::abs(a), std::abs(b));
}

double largestMagnitude(const vis::FieldDataset& d)
{
    if (d.frames.empty() || d.layout.rank != 0 || d.frames[0].components.empty())
        return 0.0;
    double top = 0.0;
    for (std::size_t t = 0; t < d.tupleCount(); ++t)
        if (d.valid(t))
            top = std::max(top, std::abs(d.value(0, t, 0)));
    return top;
}

const std::set<std::string>& playbackKeys()
{
    static const std::set<std::string> keys = {"op",     "kind",         "from",   "to",      "rate",   "seconds",
                                               "frequency", "phase",     "phaseReference", "cyclesPerSecond", "cycles", "amplitudeScale",
                                               "mode",   "modes",        "result", "dataset", "graph",  "overlay"};
    return keys;
}

}  // namespace

// --- kinds and natures ---------------------------------------------------------------------------

std::string_view toString(AnimationKind kind)
{
    switch (kind) {
    case AnimationKind::Transient: return "transient";
    case AnimationKind::Harmonic: return "harmonic";
    case AnimationKind::Modal: return "modal";
    }
    return "transient";
}

std::optional<AnimationKind> animationKindFromString(std::string_view text)
{
    for (AnimationKind k : {AnimationKind::Transient, AnimationKind::Harmonic, AnimationKind::Modal})
        if (toString(k) == text)
            return k;
    return std::nullopt;
}

std::string_view toString(TemporalNature nature)
{
    switch (nature) {
    case TemporalNature::Static: return "static";
    case TemporalNature::Transient: return "transient";
    case TemporalNature::Reconstructed: return "reconstructed";
    case TemporalNature::Harmonic: return "harmonic";
    case TemporalNature::Modal: return "modal";
    }
    return "static";
}

TemporalNature temporalNature(const vis::Metadata& m)
{
    switch (m.time.kind) {
    case vis::TimeKind::Static: return TemporalNature::Static;
    case vis::TimeKind::Series: return madeFromPhasors(m) ? TemporalNature::Reconstructed : TemporalNature::Transient;
    case vis::TimeKind::Harmonic:
        return mentionsMode(m.quantity.id) || mentionsMode(m.quantity.name) || mentionsMode(m.time.meaning) ? TemporalNature::Modal
                                                                                                             : TemporalNature::Harmonic;
    }
    return TemporalNature::Static;
}

std::string natureStatement(TemporalNature nature)
{
    switch (nature) {
    case TemporalNature::Static: return "a single state: nothing in it changes with time";
    case TemporalNature::Transient: return "a transient simulation: every frame is an instant the solver computed in time";
    case TemporalNature::Reconstructed:
        return "reconstructed from a time-harmonic (steady-state) solution as Re{X e^{j omega t}}: not a transient simulation";
    case TemporalNature::Harmonic:
        return "a time-harmonic (steady-state) solution: its motion is the reconstruction Re{X e^{j omega t}}, not a transient simulation";
    case TemporalNature::Modal:
        return "a mode shape at its natural frequency: its amplitude is arbitrary, and its motion is not a transient response";
    }
    return {};
}

// --- the plan and the clock ----------------------------------------------------------------------

double AnimationPlan::playbackSeconds() const
{
    switch (kind) {
    case AnimationKind::Transient:
        if (rate > 0.0 && from && to)
            return (*to - *from) / rate;
        return seconds;
    case AnimationKind::Harmonic: return cyclesPerSecond > 0.0 ? cycles / cyclesPerSecond : 0.0;
    case AnimationKind::Modal: return cyclesPerSecond > 0.0 ? static_cast<double>(modes.size()) * cycles / cyclesPerSecond : 0.0;
    }
    return 0.0;
}

Status AnimationPlan::validate() const
{
    if (kind == AnimationKind::Transient) {
        if (!from || !to || !std::isfinite(*from) || !std::isfinite(*to) || !(*to > *from))
            return Status::failure("a transient animation plays from one simulated time to a later one");
        if (!(rate > 0.0) || !std::isfinite(rate))
            return Status::failure("a transient animation needs a rate (simulated seconds per second of playback) above zero");
    } else {
        if (!(cyclesPerSecond > 0.0 && cyclesPerSecond <= 20.0))
            return Status::failure("the animation speed is above 0 and at most 20 periods per second of playback");
        if (!(cycles > 0.0 && cycles <= 1000.0))
            return Status::failure("the cycle count is above 0 and at most 1000");
        if (!(amplitudeScale > 0.0 && amplitudeScale <= 1e6))
            return Status::failure("the amplitude scale is above 0 (1: the computed amplitude)");
        if (!std::isfinite(phase) || !std::isfinite(phaseReference))
            return Status::failure("the phase and the phase reference are finite angles");
        if (kind == AnimationKind::Harmonic && !(frequencyHz > 0.0))
            return Status::failure("a frequency-domain animation needs the frequency of a time-harmonic solution (none is shown at a frequency)");
        if (kind == AnimationKind::Modal) {
            if (modes.empty())
                return Status::failure("a modal animation needs at least one mode");
            for (const AnimatedMode& m : modes)
                if (m.number < 1 || !(m.frequencyHz > 0.0))
                    return Status::failure("mode " + std::to_string(m.number) + " has no natural frequency in the data");
        }
    }
    if (!(playbackSeconds() > 0.0) || playbackSeconds() > kMaxPlaybackSeconds)
        return Status::failure("an animation plays for more than 0 and at most 3600 seconds");
    return Status::success();
}

json AnimationPlan::toJson() const
{
    json j = {{"kind", std::string(toString(kind))}, {"playbackSeconds", playbackSeconds()}};
    if (kind == AnimationKind::Transient) {
        j["from"] = from.value_or(0.0);
        j["to"] = to.value_or(0.0);
        j["rate"] = rate;
        j["statement"] = natureStatement(TemporalNature::Transient);
        return j;
    }
    j["phaseDeg"] = phase * 180.0 / kPi;
    j["phaseReferenceDeg"] = phaseReference * 180.0 / kPi;
    j["phaseReference"] = referenceLabel;
    j["cyclesPerSecond"] = cyclesPerSecond;
    j["cycles"] = cycles;
    j["amplitudeScale"] = amplitudeScale;
    if (kind == AnimationKind::Harmonic) {
        j["frequency"] = frequencyHz;
        j["statement"] = natureStatement(TemporalNature::Harmonic);
    } else {
        json modesJson = json::array();
        for (const AnimatedMode& m : modes)
            modesJson.push_back({{"mode", m.number},
                                 {"frequency", m.frequencyHz},
                                 {"ratioToFirst", modes.front().frequencyHz > 0.0 ? m.frequencyHz / modes.front().frequencyHz : 0.0}});
        j["modes"] = modesJson;
        j["statement"] = natureStatement(TemporalNature::Modal);
    }
    return j;
}

json ClockReading::toJson() const
{
    json j = {{"playback", playback}, {"time", time}, {"statement", statement}};
    if (frequencyHz > 0.0) {
        j["phase"] = phase;
        j["applied"] = applied;
        j["cycle"] = cycle;
        j["frequency"] = frequencyHz;
    }
    if (mode >= 0)
        j["mode"] = mode;
    return j;
}

ClockReading readClock(const AnimationPlan& plan, double playback)
{
    ClockReading r;
    const double length = plan.playbackSeconds();
    r.playback = std::clamp(playback, 0.0, std::max(0.0, length));
    if (plan.kind == AnimationKind::Transient) {
        const double from = plan.from.value_or(0.0), to = plan.to.value_or(from);
        r.time = std::min(to, from + plan.rate * r.playback);
        if (r.playback >= length)
            r.time = to;  // the end is exact, whatever the frames add up to
        r.headline = "Transient simulation";
        r.statement = "t = " + timeText(r.time) + " (simulated; 1 s of playback = " + timeText(plan.rate) + " of simulated time)";
        return r;
    }
    double local = r.playback;
    r.frequencyHz = plan.frequencyHz;
    if (plan.kind == AnimationKind::Modal && !plan.modes.empty()) {
        const double per = plan.cycles / plan.cyclesPerSecond;
        const int n = static_cast<int>(plan.modes.size());
        r.mode = std::clamp(static_cast<int>(std::floor(r.playback / per)), 0, n - 1);
        local = r.playback - per * r.mode;
        r.frequencyHz = plan.modes[static_cast<std::size_t>(r.mode)].frequencyHz;
    }
    r.cycle = plan.cyclesPerSecond * local;
    r.phase = wrapPhase(plan.phase + kTwoPi * r.cycle);
    r.applied = wrapPhase(r.phase - plan.phaseReference);
    r.time = r.frequencyHz > 0.0 ? r.applied / (kTwoPi * r.frequencyHz) : 0.0;
    if (plan.kind == AnimationKind::Harmonic) {
        r.headline = "Time-harmonic solution at " + frequencyText(r.frequencyHz) + " (reconstructed)";
        r.statement = "omega t = " + degrees(r.phase) + " (reference: " + plan.referenceLabel + "); Re{X e^{j omega t}} of the steady-state solution, " +
                      "not a transient simulation";
    } else {
        const AnimatedMode& m = plan.modes[static_cast<std::size_t>(std::max(0, r.mode))];
        r.headline = "Mode " + std::to_string(m.number) + " (" + std::to_string(r.mode + 1) + " of " + std::to_string(plan.modes.size()) +
                     "): " + frequencyText(m.frequencyHz);
        r.statement = "omega t = " + degrees(r.phase) + "; a mode shape: its amplitude is arbitrary, not a transient response";
    }
    return r;
}

// --- the step's parameters -----------------------------------------------------------------------

Result<AnimationPlan> playbackPlanFromJson(const json& p)
{
    using R = Result<AnimationPlan>;
    if (!p.is_object())
        return R::failure("a playback step's parameters are an object");
    for (const auto& [key, value] : p.items())
        if (!playbackKeys().count(key))
            return R::failure("a playback step does not know '" + key + "'");
    const auto kindIt = p.find("kind");
    if (kindIt == p.end() || !kindIt->is_string() || !animationKindFromString(kindIt->get<std::string>()))
        return R::failure("a playback step's kind is transient, harmonic or modal");
    AnimationPlan plan;
    plan.kind = *animationKindFromString(kindIt->get<std::string>());
    const auto readNumber = [&](const char* key, double& into) -> Status {
        const auto it = p.find(key);
        if (it == p.end())
            return Status::success();
        if (!isNumber(*it))
            return Status::failure(std::string(key) + " is a number");
        into = it->get<double>();
        return Status::success();
    };
    if (const auto r = p.find("result"); r != p.end()) {
        if (!r->is_number_integer() || r->get<int>() < 0)
            return R::failure("'result' is the index of a structural result (0, 1, ...)");
        plan.result = r->get<int>();
    }
    const std::vector<std::string> transientOnly = {"from", "to", "rate", "seconds"};
    const std::vector<std::string> phaseOnly = {"frequency", "phase", "phaseReference", "cyclesPerSecond", "cycles", "amplitudeScale"};
    if (plan.kind == AnimationKind::Transient) {
        for (const std::string& key : phaseOnly)
            if (p.contains(key))
                return R::failure("'" + key + "' belongs to a frequency-domain or modal animation, not a transient one");
        for (const char* key : {"mode", "modes", "dataset"})
            if (p.contains(key))
                return R::failure(std::string("'") + key + "' belongs to a frequency-domain or modal animation, not a transient one");
        double from = 0.0, to = 0.0;
        if (Status s = readNumber("from", from); !s)
            return R::failure(s.message());
        if (Status s = readNumber("to", to); !s)
            return R::failure(s.message());
        if (p.contains("from"))
            plan.from = from;
        if (p.contains("to"))
            plan.to = to;
        if (plan.from && plan.to && !(*plan.to > *plan.from))
            return R::failure("a transient animation plays forward: 'to' comes after 'from'");
        if (Status s = readNumber("rate", plan.rate); !s)
            return R::failure(s.message());
        if (Status s = readNumber("seconds", plan.seconds); !s)
            return R::failure(s.message());
        if (p.contains("rate") == p.contains("seconds"))
            return R::failure("a transient animation gives either its rate (simulated seconds per second of playback) or its playback seconds");
        if (p.contains("rate") && !(plan.rate > 0.0))
            return R::failure("the rate is above zero");
        if (p.contains("seconds") && !(plan.seconds > 0.0 && plan.seconds <= kMaxPlaybackSeconds))
            return R::failure("a transient animation plays for more than 0 and at most 3600 seconds");
        if (plan.from && plan.to && plan.rate > 0.0 && (*plan.to - *plan.from) / plan.rate > kMaxPlaybackSeconds)
            return R::failure("a transient animation plays for at most 3600 seconds");
        return plan;
    }
    for (const std::string& key : transientOnly)
        if (p.contains(key))
            return R::failure("'" + key + "' belongs to a transient animation");
    double degreesValue = 0.0;
    if (Status s = readNumber("phase", degreesValue); !s)
        return R::failure(s.message());
    plan.phase = degreesValue * kPi / 180.0;
    if (Status s = readNumber("frequency", plan.frequencyHz); !s)
        return R::failure(s.message());
    if (p.contains("frequency") && !(plan.frequencyHz > 0.0))
        return R::failure("the frequency is above zero");
    if (Status s = readNumber("cyclesPerSecond", plan.cyclesPerSecond); !s)
        return R::failure(s.message());
    if (Status s = readNumber("cycles", plan.cycles); !s)
        return R::failure(s.message());
    if (Status s = readNumber("amplitudeScale", plan.amplitudeScale); !s)
        return R::failure(s.message());
    if (!(plan.cyclesPerSecond > 0.0 && plan.cyclesPerSecond <= 20.0))
        return R::failure("the animation speed (cyclesPerSecond) is above 0 and at most 20 periods per second of playback");
    if (!(plan.cycles > 0.0 && plan.cycles <= 1000.0))
        return R::failure("the cycle count is above 0 and at most 1000");
    if (!(plan.amplitudeScale > 0.0 && plan.amplitudeScale <= 1e6))
        return R::failure("the amplitude scale is above 0 (1: the computed amplitude)");
    if (const auto ref = p.find("phaseReference"); ref != p.end()) {
        if (isNumber(*ref)) {
            plan.phaseReference = ref->get<double>() * kPi / 180.0;
            plan.referenceLabel = "omega t = " + number(ref->get<double>()) + " deg of the solution's phase convention";
        } else if (ref->is_object()) {
            for (const auto& [key, value] : ref->items())
                if (key != "point" && key != "dataset")
                    return R::failure("a phase reference is an angle (deg) or {point, dataset}; '" + key + "' is not known");
            if (!isPoint(ref->value("point", json())))
                return R::failure("a phase reference at a point needs the point [x, y, z] in metres");
            if (ref->contains("dataset") && (!(*ref)["dataset"].is_string() || (*ref)["dataset"].get<std::string>().empty()))
                return R::failure("a phase reference's dataset is a dataset id");
            plan.referencePoint = pointOf((*ref)["point"]);
            plan.referenceDataset = ref->value("dataset", std::string());
        } else {
            return R::failure("a phase reference is an angle (deg) or {point, dataset}");
        }
    }
    if (const auto d = p.find("dataset"); d != p.end()) {
        if (!d->is_string() || d->get<std::string>().empty())
            return R::failure("'dataset' is the id of a dataset of the visualization workspace");
        plan.dataset = d->get<std::string>();
    }
    if (plan.kind == AnimationKind::Harmonic) {
        if (p.contains("mode") || p.contains("modes"))
            return R::failure("modes belong to a modal animation: a time-harmonic solution is not a mode shape");
        return plan;
    }
    if (p.contains("frequency"))
        return R::failure("a modal animation shows each mode at its own natural frequency: name the modes, not a frequency");
    std::vector<int> numbers;
    if (const auto m = p.find("mode"); m != p.end()) {
        if (!m->is_number_integer() || m->get<int>() < 1)
            return R::failure("'mode' is a mode number (1 is the first)");
        numbers.push_back(m->get<int>());
    }
    if (const auto m = p.find("modes"); m != p.end()) {
        if (!numbers.empty())
            return R::failure("a modal animation names 'mode' or 'modes', not both");
        if (!m->is_array() || m->empty() || m->size() > 24)
            return R::failure("'modes' lists 1 to 24 mode numbers");
        for (const json& n : *m) {
            if (!n.is_number_integer() || n.get<int>() < 1)
                return R::failure("'modes' lists mode numbers (1 is the first)");
            numbers.push_back(n.get<int>());
        }
    }
    if (numbers.empty() && plan.dataset.empty())
        numbers.push_back(1);
    for (int n : numbers)
        plan.modes.push_back({n, 0.0});
    if (plan.playbackSeconds() > kMaxPlaybackSeconds)
        return R::failure("an animation plays for at most 3600 seconds");
    return plan;
}

Status validatePlayback(const json& p)
{
    if (!p.is_object())
        return Status::failure("a playback step's parameters are an object");
    const std::string op = p.value("op", std::string("play"));
    if (op == "close") {
        for (const auto& [key, value] : p.items())
            if (key != "op")
                return Status::failure("a playback 'close' takes no other parameter ('" + key + "')");
        return Status::success();
    }
    if (op != "play")
        return Status::failure("a playback step's op is play (the default) or close");
    auto plan = playbackPlanFromJson(p);
    if (!plan)
        return Status::failure(plan.message());
    if (const auto g = p.find("graph"); g != p.end()) {
        if (!g->is_object())
            return Status::failure("a playback graph is {dataset, point, component}");
        for (const auto& [key, value] : g->items())
            if (key != "dataset" && key != "point" && key != "component")
                return Status::failure("a playback graph does not know '" + key + "'");
        if (!g->value("dataset", json()).is_string() || g->value("dataset", std::string()).empty())
            return Status::failure("a playback graph names the dataset it reads");
        if (!isPoint(g->value("point", json())))
            return Status::failure("a playback graph reads its dataset at a point [x, y, z] in metres");
        if (g->contains("component") && (!(*g)["component"].is_number_integer() || (*g)["component"].get<int>() < 0))
            return Status::failure("a playback graph's component is an index (0 is the first)");
    }
    if (p.contains("overlay") && !p["overlay"].is_boolean())
        return Status::failure("'overlay' is true or false");
    return Status::success();
}

// --- the workspace's layers ------------------------------------------------------------------------

std::string_view toString(LayerDriveMode mode)
{
    switch (mode) {
    case LayerDriveMode::SceneTime: return "time";
    case LayerDriveMode::Phase: return "phase";
    case LayerDriveMode::Held: return "held";
    }
    return "held";
}

LayerDrives planLayerDrives(const AnimationPlan& plan, const vis::LayerStack& stack, const vis::DatasetRegistry& registry)
{
    LayerDrives out;
    std::vector<std::size_t> transientOnSharedTime;  // harmonic: refused when the scene's time is set
    double reference = plan.frequencyHz;              // harmonic: the frequency the data must share
    for (const vis::Layer& layer : stack.layers()) {
        if (!layer.visible)
            continue;
        LayerDrive d;
        d.layer = layer.id;
        d.dataset = layer.dataset;
        const auto field = registry.field(layer.dataset);
        const auto particles = registry.particles(layer.dataset);
        if (!field && !particles) {
            d.note = "no dataset '" + layer.dataset + "'";
            out.layers.push_back(d);
            continue;
        }
        const vis::Metadata& m = field ? field->metadata : particles->metadata;
        d.nature = temporalNature(m);
        d.particles = particles != nullptr;
        const std::vector<double> times = frameTimes(field.get(), particles.get());
        if (!times.empty()) {
            d.first = times.front();
            d.last = times.back();
        }
        d.frequencyHz = m.time.kind == vis::TimeKind::Harmonic ? m.time.frequencyHz : 0.0;
        const bool shared = layer.timeSource != "fixed";
        const bool instantaneous = layer.quantity.derivation == "instantaneous";
        const std::string name = "layer '" + layer.id + "'";
        switch (plan.kind) {
        case AnimationKind::Transient:
            if (d.nature == TemporalNature::Transient && shared) {
                d.mode = LayerDriveMode::SceneTime;
                if (!out.hasRange) {
                    out.first = d.first;
                    out.last = d.last;
                    out.hasRange = true;
                } else {
                    out.first = std::max(out.first, d.first);
                    out.last = std::min(out.last, d.last);
                }
            } else if (d.nature == TemporalNature::Reconstructed && shared) {
                out.problems.push_back(name + " shows '" + (field ? field->name : particles->name) +
                                       "', reconstructed from a time-harmonic solution: a transient animation would present it as a transient " +
                                       "simulation (play it with kind harmonic, or hide it)");
            } else if (!shared) {
                d.note = "fixed at its own time " + timeText(layer.fixedTime);
            } else {
                d.note = std::string(toString(d.nature)) + " data: nothing to move in simulated time";
            }
            break;
        case AnimationKind::Harmonic:
            if (d.nature == TemporalNature::Modal && instantaneous) {
                out.problems.push_back(name + " shows a mode shape: a frequency-domain animation would present it as a steady-state response " +
                                       "(play it with kind modal)");
            } else if (d.nature == TemporalNature::Harmonic && instantaneous) {
                if (reference <= 0.0)
                    reference = d.frequencyHz;
                if (!sameFrequency(d.frequencyHz, reference)) {
                    out.problems.push_back(name + " shows a solution at " + frequencyText(d.frequencyHz) + "; the animation is at " + frequencyText(reference));
                } else {
                    d.mode = LayerDriveMode::Phase;
                    d.amplitude = field ? largestMagnitude(*field) : 0.0;
                    out.frequencies.push_back(d.frequencyHz);
                }
            } else if (d.nature == TemporalNature::Reconstructed && shared) {
                d.period = periodOf(times);
                if (!(d.period > 0.0)) {
                    out.problems.push_back(name + " is reconstructed from a harmonic solution, but its frames do not cover one period evenly from 0: " +
                                           "the phase it shows cannot be known");
                } else if (reference > 0.0 && !sameFrequency(1.0 / d.period, reference)) {
                    out.problems.push_back(name + " covers one period of " + frequencyText(1.0 / d.period) + "; the animation is at " + frequencyText(reference));
                } else {
                    if (reference <= 0.0)
                        reference = 1.0 / d.period;
                    d.mode = LayerDriveMode::SceneTime;
                    d.frequencyHz = 1.0 / d.period;
                    out.setsSceneTime = true;
                    out.frequencies.push_back(d.frequencyHz);
                }
            } else if (d.nature == TemporalNature::Transient && shared) {
                d.note = "a transient simulation, held at the scene's time";
                transientOnSharedTime.push_back(out.layers.size());
            } else {
                d.note = instantaneous || d.nature == TemporalNature::Static || d.nature == TemporalNature::Transient
                             ? std::string(toString(d.nature)) + " data: not moved by the phase"
                             : "shows '" + layer.quantity.derivation + "', which does not change with the phase";
            }
            break;
        case AnimationKind::Modal:
            if (d.nature == TemporalNature::Harmonic && instantaneous) {
                out.problems.push_back(name + " shows a time-harmonic solution, not a mode shape (play it with kind harmonic)");
            } else if (d.nature == TemporalNature::Modal && instantaneous) {
                d.mode = LayerDriveMode::Phase;
                d.amplitude = field ? largestMagnitude(*field) : 0.0;
                out.frequencies.push_back(d.frequencyHz);
            } else {
                d.note = std::string(toString(d.nature)) + " data: a modal animation moves no simulated time";
            }
            break;
        }
        out.layers.push_back(d);
    }
    if (plan.kind == AnimationKind::Transient)
        out.setsSceneTime = true;
    if (out.setsSceneTime && plan.kind == AnimationKind::Harmonic)
        for (std::size_t k : transientOnSharedTime)
            out.problems.push_back("layer '" + out.layers[k].layer + "' shows a transient simulation on the scene's time, which now stands for the phase " +
                                   "of a reconstruction: it would show a simulated instant that is not one (hide it or fix its time)");
    return out;
}

std::optional<double> sceneTimeAt(const LayerDrives& drives, const ClockReading& reading)
{
    if (!drives.setsSceneTime)
        return std::nullopt;
    return reading.time;
}

namespace {
bool drivenNow(const LayerDrive& d, const ClockReading& reading)
{
    if (d.mode != LayerDriveMode::Phase)
        return false;
    return reading.mode < 0 || sameFrequency(d.frequencyHz, reading.frequencyHz);  // modal: the mode shown now
}
}  // namespace

std::vector<vis::Layer> drivenLayers(const LayerDrives& drives, const ClockReading& reading, const AnimationPlan& plan, const vis::LayerStack& stack)
{
    std::vector<vis::Layer> out;
    for (const LayerDrive& d : drives.layers) {
        if (!drivenNow(d, reading))
            continue;
        const vis::Layer* now = stack.find(d.layer);
        if (!now)
            continue;
        vis::Layer l = *now;
        l.quantity.phase = reading.applied;
        if (d.amplitude > 0.0) {
            // One colour range over the whole period: a value means the same colour at every phase.
            l.scale.automaticRange = false;
            l.scale.minimum = -d.amplitude / plan.amplitudeScale;
            l.scale.maximum = d.amplitude / plan.amplitudeScale;
        }
        out.push_back(std::move(l));
    }
    return out;
}

json ParticipantReading::toJson() const
{
    json j = {{"id", id}, {"kind", kind}, {"nature", nature}, {"drive", drive}, {"agrees", agrees}};
    if (drive == "time" || kind == "graph" || frame >= 0)
        j["time"] = time;
    if (drive == "phase" || (kind == "graph" && phase != 0.0))
        j["phase"] = phase;
    if (frame >= 0)
        j["frame"] = frame;
    if (std::isfinite(value))
        j["value"] = value;
    if (!problem.empty())
        j["problem"] = problem;
    return j;
}

bool ClockSample::ok() const
{
    return std::all_of(participants.begin(), participants.end(), [](const ParticipantReading& p) { return p.agrees; });
}

json ClockSample::toJson() const
{
    json list = json::array();
    for (const ParticipantReading& p : participants)
        list.push_back(p.toJson());
    return {{"clock", clock.toJson()}, {"participants", list}, {"ok", ok()}};
}

std::vector<ParticipantReading> readLayers(const LayerDrives& drives, const ClockReading& reading, double sceneTime, const vis::LayerStack& stack,
                                           const vis::DatasetRegistry& registry)
{
    std::vector<ParticipantReading> out;
    for (const LayerDrive& d : drives.layers) {
        ParticipantReading p;
        p.id = "layer:" + d.layer;
        p.kind = d.particles ? "particles" : "field";
        p.nature = std::string(toString(d.nature));
        p.drive = std::string(toString(d.mode));
        const vis::Layer* layer = stack.find(d.layer);
        if (!layer) {
            p.agrees = false;
            p.problem = "the layer is gone";
            out.push_back(p);
            continue;
        }
        if (d.mode == LayerDriveMode::SceneTime) {
            const auto field = registry.field(d.dataset);
            const auto particles = registry.particles(d.dataset);
            const std::vector<double> times = frameTimes(field.get(), particles.get());
            if (times.empty() || layer->timeSource == "fixed") {
                p.agrees = false;
                p.problem = times.empty() ? "no frames" : "fixed at its own time";
            } else {
                const std::size_t f = atOrBefore(times, sceneTime);
                p.frame = static_cast<long long>(f);
                p.time = times[f];
                const double span = std::max(1.0, std::abs(d.last));
                const double end = d.mode == LayerDriveMode::SceneTime && d.period > 0.0 ? d.period : d.last;
                if (sceneTime < d.first - 1e-12 * span || sceneTime > end + 1e-12 * span) {
                    p.agrees = false;
                    p.problem = "no frame at " + timeText(sceneTime) + ": its frames cover " + timeText(d.first) + " to " + timeText(d.last);
                }
                if (d.period > 0.0)
                    p.phase = kTwoPi * p.time / d.period;
            }
        } else if (d.mode == LayerDriveMode::Phase) {
            p.phase = layer->quantity.phase;
            if (!drivenNow(d, reading)) {
                p.drive = "held";  // a modal layer of another mode
            } else if (phaseDistance(layer->quantity.phase, reading.applied) > 1e-9) {
                p.agrees = false;
                p.problem = "shows the phase " + degrees(layer->quantity.phase) + ", the clock " + degrees(reading.applied);
            }
        }
        out.push_back(p);
    }
    return out;
}

// --- a graph on the clock ------------------------------------------------------------------------------

Result<ClockGraph> clockGraph(const vis::FieldDataset& d, const Vec3& point, int component)
{
    using R = Result<ClockGraph>;
    if (Status s = d.validate(); !s)
        return R::failure(s.message());
    if (component < 0 || component >= d.layout.components())
        return R::failure("'" + d.name + "' has no component " + std::to_string(component));
    ClockGraph g;
    g.dataset = d.id.empty() ? d.name : d.id;
    g.quantity = d.metadata.quantity.name + (d.layout.components() > 1 ? " (" + d.layout.labels[static_cast<std::size_t>(component)] + ")" : "");
    g.unit = d.metadata.quantity.unit;
    g.point = point;
    g.component = component;
    const TemporalNature nature = temporalNature(d.metadata);
    if (nature == TemporalNature::Static)
        return R::failure("'" + d.name + "' is a single state: it has no curve in time or phase");
    if (d.metadata.time.kind == vis::TimeKind::Series) {
        for (const vis::FieldFrame& f : d.frames) {
            const vis::Probe probed = vis::probe({&d}, point, f.time);
            if (probed.readings.empty() || !probed.readings[0].valid)
                return R::failure("'" + d.name + "' has no value at the graph's point at " + timeText(f.time) +
                                  (probed.readings.empty() ? std::string() : ": " + probed.readings[0].reason));
            g.x.push_back(f.time);
            g.y.push_back(probed.readings[0].values[static_cast<std::size_t>(component)].real());
        }
        g.note = std::string(toString(nature)) + ": the value at the point at every frame";
        return g;
    }
    const vis::Probe probed = vis::probe({&d}, point, 0.0);
    if (probed.readings.empty() || !probed.readings[0].valid)
        return R::failure("'" + d.name + "' has no value at the graph's point" + (probed.readings.empty() ? std::string() : ": " + probed.readings[0].reason));
    g.phasor = probed.readings[0].values[static_cast<std::size_t>(component)];
    g.phaseAxis = true;
    for (int k = 0; k <= 72; ++k) {
        const double theta = kTwoPi * k / 72.0;
        g.x.push_back(theta * 180.0 / kPi);
        g.y.push_back((g.phasor * std::polar(1.0, theta)).real());
    }
    g.note = std::string(toString(nature)) + ": Re{X e^{j theta}} at the point over one period (reconstructed)";
    return g;
}

std::pair<double, double> graphCursor(const ClockGraph& g, const ClockReading& reading)
{
    if (g.phaseAxis)
        return {reading.applied * 180.0 / kPi, (g.phasor * std::polar(1.0, reading.applied)).real()};
    if (g.x.empty())
        return {reading.time, std::numeric_limits<double>::quiet_NaN()};
    const std::size_t f = atOrBefore(g.x, reading.time);
    return {reading.time, g.y[f]};
}

}  // namespace resonant::demo
