#include "coupling/ProgrammableWaves.h"

#include "programmable/Configurations.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <numbers>
#include <numeric>
#include <set>
#include <sstream>

namespace resonant::coupling {

using namespace programmable;
using nlohmann::json;

namespace {

std::string number(double value)
{
    std::ostringstream out;
    out.precision(4);
    out << value;
    return out.str();
}

Vec3 apply(const Mat4& pose, const Vec3& local) { return pose.topLeftCorner<3, 3>() * local + pose.topRightCorner<3, 1>(); }

struct ChannelGeometry {
    double length = 0.0, area = 0.0, radius = 0.0, width = 0.0;
};

Result<ChannelGeometry> channelGeometry(const Component& c, const ConfigurationState& state)
{
    ChannelGeometry g;
    switch (c.shape.kind) {
    case ShapeKind::Cylinder:
    case ShapeKind::Capsule:
        g.length = c.shape.length;
        g.area = std::numbers::pi * c.shape.radius * c.shape.radius;
        g.radius = c.shape.radius;
        break;
    case ShapeKind::Box: {
        const double hy = c.shape.halfExtents.y(), hz = c.shape.halfExtents.z();
        g.length = 2 * c.shape.halfExtents.x();
        g.area = 4 * hy * hz;
        g.radius = 2 * g.area / (4 * (hy + hz));  // 2 S / P
        g.width = 2 * std::max(hy, hz);
        break;
    }
    default: break;
    }
    g.length = parameterValue(c, "length", state, g.length);
    if (c.parameters.count("area")) {
        g.area = parameterValue(c, "area", state);
        g.radius = std::sqrt(g.area / std::numbers::pi);
    }
    if (!(g.length > 0 && g.area > 0))
        return Result<ChannelGeometry>::failure(c.id + ": a channel needs a length and a cross-section (its shape or parameters)");
    return g;
}

manipulators::HelmholtzSpec helmholtzOf(const Component& c, const ConfigurationState& state, const acoustics::DuctMedium& m)
{
    manipulators::HelmholtzSpec h;
    h.neckRadius = parameterValue(c, "neckRadius", state);
    h.neckLength = parameterValue(c, "neckLength", state);
    h.cavityRadius = parameterValue(c, "cavityRadius", state);
    h.cavityLength = parameterValue(c, "cavityLength", state);
    h.flanged = true;  // the mouth in the duct's wall
    h.radiationLoss = false;
    h.density = m.density;
    h.soundSpeed = m.soundSpeed;
    h.viscosity = m.viscosity;
    return h;
}

}  // namespace

Result<WaveModel> waveModel(const Structure& s, const ConfigurationState& state, const WaveSettings& settings)
{
    using R = Result<WaveModel>;
    auto posesResult = worldPoses(s, state);
    if (!posesResult)
        return R::failure(posesResult.message());
    const auto& poses = posesResult.value();
    WaveModel out;
    out.network.medium = settings.medium;

    struct End {
        std::string channel;
        int end;
        Vec3 at, mid;
    };
    std::vector<End> ends;
    std::map<std::string, ChannelGeometry> geometry;
    for (const Component& c : s.components) {
        if (c.kind != ComponentKind::Channel || state.stowed.count(c.id))
            continue;
        auto g = channelGeometry(c, state);
        if (!g)
            return R::failure(g.message());
        geometry[c.id] = g.value();
        const Mat4& pose = poses.at(c.id);
        const Vec3 mid = pose.topRightCorner<3, 1>();
        ends.push_back({c.id, 0, apply(pose, Vec3(-g.value().length / 2, 0, 0)), mid});
        ends.push_back({c.id, 1, apply(pose, Vec3(g.value().length / 2, 0, 0)), mid});
    }
    if (ends.empty())
        return R::failure("the configuration has no channel in service");
    // Junctions: clusters of coincident ends.
    std::vector<int> parent(ends.size());
    std::iota(parent.begin(), parent.end(), 0);
    std::function<int(int)> find = [&](int x) { return parent[x] == x ? x : parent[x] = find(parent[x]); };
    for (std::size_t i = 0; i < ends.size(); ++i)
        for (std::size_t k = i + 1; k < ends.size(); ++k)
            if ((ends[i].at - ends[k].at).norm() <= settings.tolerance)
                parent[find(static_cast<int>(i))] = find(static_cast<int>(k));
    std::map<int, std::vector<int>> clusters;
    for (std::size_t i = 0; i < ends.size(); ++i)
        clusters[find(static_cast<int>(i))].push_back(static_cast<int>(i));
    auto clusterAt = [&](const Vec3& p) -> int {
        for (const auto& [root, members] : clusters)
            if ((ends[static_cast<std::size_t>(members.front())].at - p).norm() <= settings.tolerance)
                return root;
        return -1;
    };
    // Apertures split their junction into two sides.
    std::vector<int> nodeOf(ends.size(), -1);
    int nodes = 0;
    std::set<int> split;
    for (const Component& c : s.components) {
        if (c.kind != ComponentKind::Aperture)
            continue;
        if (state.stowed.count(c.id)) {
            out.notes.push_back(c.id + " is retracted: the channels on its sides are joined directly");
            continue;
        }
        const Mat4& pose = poses.at(c.id);
        const Vec3 at = pose.topRightCorner<3, 1>(), axis = pose.topLeftCorner<3, 3>().col(0);
        const int root = clusterAt(at);
        if (root < 0)
            return R::failure(c.id + ": an aperture must sit at a junction of channel ends");
        if (split.count(root))
            return R::failure(c.id + ": two apertures at one junction");
        std::vector<int> minus, plus;
        for (int e : clusters.at(root))
            ((ends[static_cast<std::size_t>(e)].mid - at).dot(axis) < 0 ? minus : plus).push_back(e);
        if (minus.empty() || plus.empty())
            return R::failure(c.id + ": an aperture needs channels on both its sides");
        const int a = nodes++, b = nodes++;
        for (int e : minus)
            nodeOf[static_cast<std::size_t>(e)] = a;
        for (int e : plus)
            nodeOf[static_cast<std::size_t>(e)] = b;
        split.insert(root);
        const double area = parameterValue(c, "openArea", state);
        out.apertureArea[c.id] = std::max(0.0, area);
        double ductArea = 0.0;
        for (int e : clusters.at(root)) {
            const double ea = geometry.at(ends[static_cast<std::size_t>(e)].channel).area;
            ductArea = ductArea > 0 ? std::min(ductArea, ea) : ea;
        }
        if (area > ductArea * (1 + 1e-9))
            return R::failure(c.id + ": the open area " + std::to_string(area) + " m^2 is larger than the channels' " + std::to_string(ductArea) + " m^2");
        out.network.apertures.push_back({c.id, a, b, std::max(0.0, area), parameterValue(c, "thickness", state), ductArea});
        if (!(area > 0))
            out.notes.push_back(c.id + " is closed: no sound passes it");
    }
    for (const auto& [root, members] : clusters) {
        if (split.count(root))
            continue;
        const int node = nodes++;
        for (int e : members)
            nodeOf[static_cast<std::size_t>(e)] = node;
    }
    out.network.nodes = nodes;
    for (std::size_t i = 0; i < ends.size(); i += 2)
        out.channelNodes[ends[i].channel] = {nodeOf[i], nodeOf[i + 1]};
    // Resonators at junctions.
    std::set<int> resonatorNodes;
    for (const Component& c : s.components) {
        if (c.kind != ComponentKind::Resonator)
            continue;
        if (state.stowed.count(c.id)) {
            out.sealedResonators.push_back(c.id);
            continue;
        }
        const int root = clusterAt(poses.at(c.id).topRightCorner<3, 1>());
        if (root < 0)
            return R::failure(c.id + ": a side resonator must sit at a junction of channel ends (split the channel there)");
        if (split.count(root))
            return R::failure(c.id + ": a resonator at an aperture's junction is ambiguous");
        const int node = nodeOf[static_cast<std::size_t>(clusters.at(root).front())];
        out.network.resonators.push_back({c.id, node, helmholtzOf(c, state, settings.medium)});
        out.activeResonators.push_back(c.id);
        resonatorNodes.insert(node);
    }
    // Ports.
    std::set<int> portNodes;
    for (const WavePort& p : settings.ports) {
        auto it = out.channelNodes.find(p.channel);
        if (it == out.channelNodes.end())
            return R::failure("port " + p.id + ": " + p.channel + " is not a channel in service");
        const int node = it->second[static_cast<std::size_t>(p.end == 0 ? 0 : 1)];
        const double area = geometry.at(p.channel).area;
        portNodes.insert(node);
        if (p.kind == "source")
            out.network.sources.push_back({p.id, node, area, Complex(p.amplitude, 0.0)});
        else if (p.kind == "anechoic")
            out.network.terminations.push_back({p.id, node, acoustics::TerminationKind::Anechoic, area, {}});
        else if (p.kind == "open")
            out.network.terminations.push_back({p.id, node, acoustics::TerminationKind::Open, area, {}});
        else if (p.kind != "rigid")
            return R::failure("port " + p.id + ": the kind is source, anechoic, open or rigid");
    }
    if (out.network.sources.empty())
        return R::failure("the analysis needs a source port");
    for (const auto& [root, members] : clusters)
        if (members.size() == 1) {
            const int node = nodeOf[static_cast<std::size_t>(members.front())];
            if (!portNodes.count(node) && !resonatorNodes.count(node))
                out.notes.push_back("the " + std::string(ends[static_cast<std::size_t>(members.front())].end == 0 ? "-x" : "+x") + " end of "
                                    + ends[static_cast<std::size_t>(members.front())].channel + " is closed (rigid)");
        }
    out.cutoffHz = std::numeric_limits<double>::infinity();
    for (const auto& [id, g] : geometry) {
        acoustics::Duct d{id, out.channelNodes.at(id)[0], out.channelNodes.at(id)[1], g.length, g.area, g.radius, settings.wallLosses, g.width};
        out.ductOf[id] = out.network.ducts.size();
        out.cutoffHz = std::min(out.cutoffHz, acoustics::cutoffFrequency(d, settings.medium));
        out.network.ducts.push_back(d);
    }
    if (Status st = out.network.validate(); !st)
        return R::failure(st.message());
    return out;
}

std::vector<std::pair<std::string, int>> freeChannelEnds(const Structure& s, const ConfigurationState& state, double tolerance)
{
    std::vector<std::pair<std::string, int>> out;
    auto poses = worldPoses(s, state);
    if (!poses)
        return out;
    struct End {
        std::string channel;
        int end;
        Vec3 at;
    };
    std::vector<End> ends;
    for (const Component& c : s.components) {
        if (c.kind != ComponentKind::Channel || state.stowed.count(c.id))
            continue;
        auto g = channelGeometry(c, state);
        if (!g)
            continue;
        const Mat4& pose = poses.value().at(c.id);
        ends.push_back({c.id, 0, apply(pose, Vec3(-g.value().length / 2, 0, 0))});
        ends.push_back({c.id, 1, apply(pose, Vec3(g.value().length / 2, 0, 0))});
    }
    for (const End& e : ends) {
        bool joined = false;
        for (const End& other : ends)
            joined = joined || (&other != &e && (other.at - e.at).norm() <= tolerance);
        for (const Component& c : s.components)
            if ((c.kind == ComponentKind::Resonator || c.kind == ComponentKind::Aperture) && !state.stowed.count(c.id)
                && (poses.value().at(c.id).topRightCorner<3, 1>() - e.at).norm() <= tolerance)
                joined = true;
        if (!joined)
            out.push_back({e.channel, e.end});
    }
    return out;
}

WaveSettings suggestedPorts(const Structure& s, const ConfigurationState& state)
{
    WaveSettings w;
    const auto ends = freeChannelEnds(s, state);
    for (std::size_t i = 0; i < ends.size(); ++i)
        w.ports.push_back({i == 0 ? "source" : ends[i].first, ends[i].first, ends[i].second, i == 0 ? "source" : "anechoic", 1.0});
    return w;
}

json WaveResponse::toJson() const
{
    return {{"fidelity", fidelity},   {"frequenciesHz", frequenciesHz}, {"transmission", transmission}, {"reflection", reflection},
            {"absorption", absorption}, {"residual", residual},       {"cutoffHz", cutoffHz},         {"notes", notes}};
}

Result<WaveResponse> waveResponse(const Structure& s, const ConfigurationState& state, const WaveSettings& settings,
                                  const std::vector<double>& frequencies)
{
    using R = Result<WaveResponse>;
    auto model = waveModel(s, state, settings);
    if (!model)
        return R::failure(model.message());
    WaveResponse out;
    out.cutoffHz = model.value().cutoffHz;
    out.notes = model.value().notes;
    for (const acoustics::Termination& t : model.value().network.terminations)
        out.transmission[t.id] = {};
    bool above = false;
    for (double f : frequencies) {
        auto p = acoustics::solveNetwork(model.value().network, f);
        if (!p)
            return R::failure(p.message());
        const acoustics::NetworkPoint& pt = p.value();
        out.frequenciesHz.push_back(f);
        for (auto& [id, list] : out.transmission)
            list.push_back(pt.transmitted.at(id) / pt.incident);
        out.reflection.push_back(pt.reflected / pt.incident);
        double lost = 0.0;
        for (const auto& [id, w] : pt.absorbed)
            lost += w;
        for (const auto& [id, w] : pt.ductLoss)
            lost += w;
        out.absorption.push_back(lost / pt.incident);
        out.residual.push_back(pt.residual / pt.incident);
        above = above || !pt.warnings.empty();
    }
    if (above)
        out.notes.push_back("frequencies above " + number(out.cutoffHz) + " Hz exceed a channel's first cross mode: the plane-wave model does not hold there");
    return out;
}

json WaveComparison::toJson() const
{
    json r = json::array();
    for (std::size_t i = 0; i < responses.size(); ++i)
        r.push_back({{"configuration", configurations[i]}, {"response", responses[i].toJson()}, {"bandTransmission", bandTransmission[i]},
                     {"bandReflection", bandReflection[i]}, {"dominantPort", dominantPort[i]}});
    return {{"bandLowHz", bandLowHz}, {"bandHighHz", bandHighHz}, {"configurations", r}};
}

Result<WaveComparison> compareWaveResponses(const Structure& s, const std::vector<std::string>& configurations, const WaveSettings& settings,
                                            const std::vector<double>& frequencies, double low, double high)
{
    using R = Result<WaveComparison>;
    WaveComparison out;
    out.bandLowHz = low;
    out.bandHighHz = high;
    for (const std::string& id : configurations) {
        const Configuration* c = s.configuration(id);
        if (!c)
            return R::failure(id + " is not a configuration");
        auto r = waveResponse(s, c->state, settings, frequencies);
        if (!r)
            return R::failure(id + ": " + r.message());
        std::map<std::string, double> band;
        double reflection = 0.0;
        int count = 0;
        for (std::size_t k = 0; k < r.value().frequenciesHz.size(); ++k) {
            const double f = r.value().frequenciesHz[k];
            if (f < low || f > high)
                continue;
            ++count;
            reflection += r.value().reflection[k];
            for (const auto& [port, list] : r.value().transmission)
                band[port] += list[k];
        }
        if (count == 0)
            return R::failure("no frequency in the band");
        std::string dominant;
        double best = 0.5;
        for (auto& [port, value] : band) {
            value /= count;
            if (value > best) {
                best = value;
                dominant = port;
            }
        }
        out.configurations.push_back(id);
        out.responses.push_back(r.take());
        out.bandTransmission.push_back(band);
        out.bandReflection.push_back(reflection / count);
        out.dominantPort.push_back(dominant);
    }
    return out;
}

json CellDispersion::toJson() const
{
    json q = json::array(), g = json::array();
    for (const Complex& x : blochWavenumber)
        q.push_back({x.real(), x.imag()});
    for (const manipulators::DuctGap& gap : gaps)
        g.push_back({{"lowerHz", gap.lowerHz}, {"upperHz", gap.upperHz}});
    return {{"approximation", approximation}, {"resonatorActive", resonatorActive}, {"frequenciesHz", frequenciesHz},
            {"blochWavenumber", q}, {"gaps", g}, {"spacing", spec.spacing}, {"ductRadius", spec.ductRadius}};
}

Result<CellDispersion> cellDispersion(const Structure& s, const ConfigurationState& state, const CellSpec& cell, const WaveSettings& settings,
                                      const std::vector<double>& frequencies, double gapSearchMax)
{
    using R = Result<CellDispersion>;
    const Component* resonator = s.component(cell.resonator);
    const Component* channel = s.component(cell.channel);
    if (!resonator || resonator->kind != ComponentKind::Resonator)
        return R::failure(cell.resonator + " is not a resonator of the structure");
    if (!channel || channel->kind != ComponentKind::Channel)
        return R::failure(cell.channel + " is not a channel of the structure");
    auto g = channelGeometry(*channel, state);
    if (!g)
        return R::failure(g.message());
    CellDispersion out;
    out.spec.ductRadius = std::sqrt(g.value().area / std::numbers::pi);
    out.spec.spacing = cell.spacing;
    out.spec.resonator = helmholtzOf(*resonator, state, settings.medium);
    out.resonatorActive = !state.stowed.count(cell.resonator);
    if (Status st = out.spec.validate(); !st)
        return R::failure(st.message());
    for (double f : frequencies) {
        out.frequenciesHz.push_back(f);
        out.blochWavenumber.push_back(out.resonatorActive ? manipulators::resonatorDuctBloch(out.spec, f)
                                                          : Complex(2 * std::numbers::pi * f / settings.medium.soundSpeed, 0.0));
    }
    if (out.resonatorActive)
        out.gaps = manipulators::resonatorDuctGaps(out.spec, gapSearchMax);
    return out;
}

}  // namespace resonant::coupling
