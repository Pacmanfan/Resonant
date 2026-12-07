#include "optics/Tracer.h"

#include "compute/ThreadPool.h"
#include "optics/Interface.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <limits>

namespace resonant::optics {

using nlohmann::json;

namespace {
constexpr double kInf = std::numeric_limits<double>::infinity();
constexpr std::uint64_t kMaxBlocks = 64;  // fixed by the ray count, never by the thread count
constexpr std::uint64_t kWave = 16;       // blocks traced at once (bounds the memory)

// One block's sums, indexed by target, medium and boundary (no string lookups while tracing).
struct Block {
    std::vector<IrradianceMap> maps;
    double incident = 0, escapedForward = 0, escapedBackward = 0, truncated = 0, lost = 0;
    std::vector<double> onTarget, inMedium, atSurface;
    std::vector<InterfaceFlow> flows;
    std::vector<PathSegment> paths;
    std::vector<FluenceGrid> volumes;
    std::vector<double> probePower;
    std::vector<std::uint64_t> probeBranches;
    std::vector<char> probeSeen;  // per branch, while it is followed
    std::uint64_t events = 0, branches = 0;
    int deepest = 0;
    bool cancelled = false;

    void reset(const CompiledScene& scene, const std::vector<IrradianceMap>& shapes)
    {
        maps = shapes;
        volumes.resize(scene.volumes.size());
        for (std::size_t k = 0; k < scene.volumes.size(); ++k)
            volumes[k].reset(scene.volumes[k]);
        probePower.assign(scene.probes.size(), 0.0);
        probeBranches.assign(scene.probes.size(), 0);
        probeSeen.assign(scene.probes.size(), 0);
        for (IrradianceMap& m : maps)
            m.reset(m.nx, m.ny);
        incident = escapedForward = escapedBackward = truncated = lost = 0;
        onTarget.assign(scene.targets.size(), 0.0);
        inMedium.assign(scene.media.size(), 0.0);
        atSurface.assign(scene.boundaries.size(), 0.0);
        flows.assign(scene.boundaries.size(), InterfaceFlow());
        paths.clear();
        events = branches = 0;
        deepest = 0;
        cancelled = false;
    }

    void add(const Block& o)
    {
        for (std::size_t k = 0; k < maps.size(); ++k)
            maps[k].add(o.maps[k]);
        incident += o.incident;
        escapedForward += o.escapedForward;
        escapedBackward += o.escapedBackward;
        truncated += o.truncated;
        lost += o.lost;
        for (std::size_t k = 0; k < onTarget.size(); ++k)
            onTarget[k] += o.onTarget[k];
        for (std::size_t k = 0; k < inMedium.size(); ++k)
            inMedium[k] += o.inMedium[k];
        for (std::size_t k = 0; k < atSurface.size(); ++k)
            atSurface[k] += o.atSurface[k];
        for (std::size_t k = 0; k < flows.size(); ++k) {
            flows[k].incident += o.flows[k].incident;
            flows[k].reflected += o.flows[k].reflected;
            flows[k].transmitted += o.flows[k].transmitted;
            flows[k].absorbed += o.flows[k].absorbed;
            flows[k].events += o.flows[k].events;
            flows[k].totalInternalReflections += o.flows[k].totalInternalReflections;
        }
        paths.insert(paths.end(), o.paths.begin(), o.paths.end());
        for (std::size_t k = 0; k < volumes.size(); ++k)
            volumes[k].add(o.volumes[k]);
        for (std::size_t k = 0; k < probePower.size(); ++k) {
            probePower[k] += o.probePower[k];
            probeBranches[k] += o.probeBranches[k];
        }
        events += o.events;
        branches += o.branches;
        deepest = std::max(deepest, o.deepest);
        cancelled = cancelled || o.cancelled;
    }
};

void deposit(IrradianceMap& map, const OpticalTarget& target, const SurfaceHit& hit, double power, double wavelength, bool bilinear)
{
    auto add = [&](std::size_t cell, double p) {
        map.power[cell] += p;
        map.powerSquared[cell] += p * p;
        map.hits[cell] += 1;
        for (std::size_t b = 0; b < map.bands.size(); ++b)
            if (wavelength >= map.bands[b].first && wavelength < map.bands[b].second)
                map.bandPower[b][cell] += p;
    };
    if (target.surface.shape() == SurfaceShape::Mesh) {
        if (hit.triangle >= 0 && std::size_t(hit.triangle) < map.cells())
            add(std::size_t(hit.triangle), power);
        return;
    }
    const double fx = std::clamp((hit.x + 0.5 * map.width) / map.width, 0.0, 1.0) * map.nx;
    const double fy = std::clamp((hit.y + 0.5 * map.height) / map.height, 0.0, 1.0) * map.ny;
    if (!bilinear) {
        add(map.index(std::min(int(fx), map.nx - 1), std::min(int(fy), map.ny - 1)), power);
        return;
    }
    // Cloud in cell: the hit's power shared by the four nearest cell centres.
    const double gx = fx - 0.5, gy = fy - 0.5;
    const int i0 = int(std::floor(gx)), j0 = int(std::floor(gy));
    const double ax = gx - i0, ay = gy - j0;
    for (int b = 0; b < 2; ++b)
        for (int a = 0; a < 2; ++a) {
            const double w = (a ? ax : 1 - ax) * (b ? ay : 1 - ay);
            if (w <= 0)
                continue;
            const int i = std::clamp(i0 + a, 0, map.nx - 1), j = std::clamp(j0 + b, 0, map.ny - 1);
            add(map.index(i, j), w * power);
        }
}

struct Tracing {
    const CompiledScene& scene;
    double eps = 1e-9;
    std::uint64_t recordBelow = 0;
    int maxDepth = 32;
    double minRelative = 1e-4;
    bool bilinear = false;

    void segment(Block& acc, const Ray& r, const Vec3& to, char end) const
    {
        if (r.index < recordBelow && r.source == 0)
            acc.paths.push_back({r.origin, to, r.power, r.wavelength, r.index, r.depth, end});
    }

    // The ray's segment over `length` (infinite: escaping) through the volumes and past the probes,
    // with its power at the segment's start (RES-COPT-026).
    void volumeSegment(Block& acc, const Ray& r, double length) const
    {
        if (scene.volumes.empty() && scene.probes.empty())
            return;
        const OpticalMedium& m = scene.media[std::size_t(r.medium)];
        const double alpha = m.absorptionCoefficient(r.wavelength);
        const double n = m.index(r.wavelength).real();
        for (FluenceGrid& g : acc.volumes)
            accumulateSegment(g, r.origin, r.direction, length, r.power, n, alpha);
        for (std::size_t p = 0; p < scene.probes.size(); ++p) {
            if (acc.probeSeen[p])
                continue;
            const double s = probeApproach(scene.probes[p], r.origin, r.direction, length);
            if (s < 0)
                continue;
            acc.probeSeen[p] = 1;
            acc.probePower[p] += alpha > 0 ? r.power * std::exp(-alpha * s) : r.power;
            ++acc.probeBranches[p];
        }
    }

    // Attenuates the ray over a length in its medium; the absorbed power goes to the ledger.
    void absorb(Block& acc, Ray& r, double length) const
    {
        const OpticalMedium& m = scene.media[std::size_t(r.medium)];
        const double alpha = m.absorptionCoefficient(r.wavelength);
        r.opticalPath += m.index(r.wavelength).real() * length;
        if (alpha <= 0 || !std::isfinite(length))
            return;
        const double kept = r.power * std::exp(-alpha * length);
        acc.inMedium[std::size_t(r.medium)] += r.power - kept;
        r.power = kept;
    }

    // Whether a branch is worth following; if not, its power is truncated.
    bool keep(Block& acc, const Ray& r) const
    {
        if (r.power > minRelative * r.initialPower && r.power > 0)
            return true;
        acc.truncated += r.power;
        return false;
    }

    void run(Block& acc, Ray start, std::vector<Ray>& stack) const
    {
        stack.clear();
        acc.incident += start.power;
        stack.push_back(start);
        while (!stack.empty()) {
            Ray r = stack.back();
            stack.pop_back();
            ++acc.branches;
            follow(acc, r, stack);
        }
    }

    void follow(Block& acc, Ray& r, std::vector<Ray>& stack) const
    {
        std::fill(acc.probeSeen.begin(), acc.probeSeen.end(), 0);
        for (int guard = 0; guard < 4 * maxDepth + 16; ++guard) {
            double tBest = kInf;
            int boundary = -1, target = -1;
            SurfaceHit hit, targetHit;
            for (std::size_t i = 0; i < scene.boundaries.size(); ++i)
                if (auto h = scene.boundaries[i].surface.intersect(r.origin, r.direction, 1e-12, tBest)) {
                    tBest = h->t;
                    boundary = int(i);
                    hit = *h;
                }
            for (std::size_t k = 0; k < scene.targets.size(); ++k)
                if (auto h = scene.targets[k].surface.intersect(r.origin, r.direction, 1e-12, tBest)) {
                    tBest = h->t;
                    target = int(k);
                    targetHit = *h;
                }
            if (target >= 0) {
                volumeSegment(acc, r, tBest);
                absorb(acc, r, tBest);
                segment(acc, r, targetHit.point, 't');
                const OpticalTarget& t = scene.targets[std::size_t(target)];
                deposit(acc.maps[std::size_t(target)], t, targetHit, r.power, r.wavelength, bilinear);
                if (t.absorbs) {
                    acc.onTarget[std::size_t(target)] += r.power;
                    return;
                }
                r.origin = targetHit.point + eps * r.direction;  // a detector lets the light pass
                continue;
            }
            if (boundary < 0) {
                if (r.medium == 0)
                    volumeSegment(acc, r, kInf);
                segment(acc, r, r.origin + scene.extent * r.direction, 'e');
                if (r.medium != 0)
                    acc.lost += r.power;  // left an element through an open side
                else if (r.direction.dot(r.initialDirection) >= 0)
                    acc.escapedForward += r.power;
                else
                    acc.escapedBackward += r.power;
                return;
            }
            volumeSegment(acc, r, tBest);
            absorb(acc, r, tBest);
            segment(acc, r, hit.point, 'b');
            const OpticalBoundary& b = scene.boundaries[std::size_t(boundary)];
            InterfaceFlow& flow = acc.flows[std::size_t(boundary)];
            const bool fromFront = r.direction.dot(hit.normal) < 0;
            const int in = fromFront ? b.front : b.back, out = fromFront ? b.back : b.front;
            if (in != r.medium) {  // inconsistent geometry: the ray is not where the boundary says
                acc.lost += r.power;
                return;
            }
            if (!keep(acc, r))
                return;
            if (r.depth >= maxDepth) {
                acc.truncated += r.power;
                return;
            }
            flow.incident += r.power;
            ++flow.events;
            ++acc.events;
            ++r.depth;
            acc.deepest = std::max(acc.deepest, r.depth);
            const Vec3 n = fromFront ? hit.normal : Vec3(-hit.normal);  // faces the incident ray
            const double ci = std::min(1.0, -r.direction.dot(n));
            const double n1 = scene.media[std::size_t(in)].index(r.wavelength).real();
            auto absorbAll = [&]() {
                acc.atSurface[std::size_t(boundary)] += r.power;
                flow.absorbed += r.power;
            };
            if (b.kind == "absorber" || (b.kind == "mirror" && !fromFront && !b.twoSided)) {
                absorbAll();
                return;
            }
            const OpticalMedium& far = scene.media[std::size_t(b.kind == "mirror" ? b.coating : out)];
            const std::complex<double> n2 = far.index(r.wavelength);
            Ray reflected = r;
            reflected.direction = reflect(r.direction, n);
            reflected.origin = hit.point + eps * n;
            if (b.kind == "mirror" || far.opaque(r.wavelength)) {
                const double R = fresnel(ci, n1, n2).reflectance;
                const double absorbed = r.power * (1 - R);
                acc.atSurface[std::size_t(boundary)] += absorbed;
                flow.absorbed += absorbed;
                reflected.power = r.power * R;
                flow.reflected += reflected.power;
                r = reflected;
                if (!keep(acc, r))
                    return;
                continue;
            }
            const auto t = refract(r.direction, n, n1, n2.real());
            if (!t) {
                ++flow.totalInternalReflections;
                flow.reflected += r.power;
                r = reflected;
                continue;
            }
            const double R = fresnel(ci, n1, std::complex<double>(n2.real(), 0.0)).reflectance;
            reflected.power = r.power * R;
            flow.reflected += reflected.power;
            Ray transmitted = r;
            transmitted.direction = *t;
            transmitted.origin = hit.point - eps * n;
            transmitted.power = r.power - reflected.power;
            transmitted.medium = out;
            flow.transmitted += transmitted.power;
            if (keep(acc, reflected))
                stack.push_back(reflected);
            r = transmitted;
            if (!keep(acc, r))
                return;
        }
        acc.truncated += r.power;  // a cycle the guard stopped (e.g. a ray trapped between detectors)
    }
};

// Rays per source, in proportion to their powers (largest remainders; at least one each).
std::vector<std::uint64_t> raysPerSource(const std::vector<OpticalSource>& sources, std::uint64_t total)
{
    std::vector<std::uint64_t> n(sources.size(), 0);
    double sum = 0;
    for (const OpticalSource& s : sources)
        sum += s.power;
    total = std::max<std::uint64_t>(total, sources.size());
    std::uint64_t given = 0;
    std::vector<std::pair<double, std::size_t>> rest;
    for (std::size_t i = 0; i < sources.size(); ++i) {
        const double exact = double(total) * sources[i].power / sum;
        n[i] = std::max<std::uint64_t>(1, std::uint64_t(std::floor(exact)));
        given += n[i];
        rest.push_back({exact - std::floor(exact), i});
    }
    std::stable_sort(rest.begin(), rest.end(), [](auto a, auto b) { return a.first > b.first; });
    for (std::size_t k = 0; given < total && k < rest.size(); ++k, ++given)
        ++n[rest[k].second];
    return n;
}
}  // namespace

std::string geometricOpticsStatement()
{
    return "Geometric optics of incoherent light: rays with Fresnel reflection and refraction (unpolarized), total internal "
           "reflection, absorption in media (Beer-Lambert) and at metal surfaces. Not modelled: diffraction, interference, "
           "polarization transport, scattering, fluorescence and coherence.";
}

const IrradianceMap* TraceResult::map(const std::string& target) const
{
    for (const IrradianceMap& m : maps)
        if (m.target == target)
            return &m;
    return nullptr;
}

json TraceResult::summary(const CompiledScene& scene) const
{
    json targets = json::array(), media = json::array(), sources = json::array();
    for (const IrradianceMap& m : maps)
        targets.push_back(m.summary());
    for (const OpticalMedium& m : scene.media)
        media.push_back(m.describe(meanWavelength > 0 ? meanWavelength : 550e-9));
    for (std::size_t i = 0; i < scene.sources.size(); ++i)
        sources.push_back({{"id", scene.sources[i].id}, {"model", i < sourceModels.size() ? sourceModels[i] : std::string()}});
    json out = {{"statement", geometricOpticsStatement()},
            {"fidelity", toString(settings.fidelity)},
            {"rays", rays},
            {"seed", settings.seed},
            {"settings", settings.toJson()},
            {"threads", threads},
            {"blocks", blocks},
            {"seconds", seconds},
            {"cancelled", cancelled},
            {"events", events},
            {"branches", branches},
            {"deepest", deepest},
            {"sources", sources},
            {"media", media},
            {"targets", targets},
            {"ledger", ledger.toJson()},
            {"determinism", "bit-identical for any number of threads with the same seed, rays and scene"}};
    if (!volumes.empty()) {
        json v = json::array();
        for (const FluenceGrid& g : volumes)
            v.push_back(g.summary());
        out["volumes"] = v;
    }
    if (!probes.empty()) {
        json p = json::array();
        for (const ProbeResult& r : probes)
            p.push_back(r.toJson());
        out["probes"] = p;
    }
    return out;
}

const FluenceGrid* TraceResult::volume(const std::string& id) const
{
    for (const FluenceGrid& g : volumes)
        if (g.volume == id)
            return &g;
    return nullptr;
}

const ProbeResult* TraceResult::probe(const std::string& id) const
{
    for (const ProbeResult& p : probes)
        if (p.id == id)
            return &p;
    return nullptr;
}

TraceResult trace(const CompiledScene& scene, const TraceControl& control)
{
    const auto started = std::chrono::steady_clock::now();
    TraceResult result;
    result.settings = scene.settings;
    const std::uint64_t total = std::max<std::uint64_t>(scene.settings.effectiveRays(), scene.sources.size());
    result.rays = total;

    // The targets' grids.
    std::vector<IrradianceMap> shapes;
    for (const OpticalTarget& t : scene.targets) {
        IrradianceMap m;
        m.target = t.id;
        m.bands = t.bands;
        if (t.surface.shape() == SurfaceShape::Mesh) {
            m.layout = "triangles";
            m.nx = int(t.surface.triangleCount());
            m.ny = 1;
        } else {
            m.nx = t.nx;
            m.ny = t.ny;
            m.width = t.surface.width();
            m.height = t.surface.height();
        }
        m.reset(m.nx, m.ny);
        shapes.push_back(m);
    }

    // Rays per source and where each source's indices start.
    const std::vector<std::uint64_t> perSource = raysPerSource(scene.sources, total);
    std::vector<std::uint64_t> start(perSource.size() + 1, 0);
    for (std::size_t s = 0; s < perSource.size(); ++s)
        start[s + 1] = start[s] + perSource[s];
    const std::uint64_t count = start.back();
    result.rays = count;
    double lambdaSum = 0;
    for (const OpticalSource& s : scene.sources) {
        result.sourceModels.push_back(s.model());
        lambdaSum += s.spectrum.meanWavelength();
    }
    result.meanWavelength = lambdaSum / double(scene.sources.size());

    Tracing tracing{scene};
    tracing.eps = 1e-10 * std::max(scene.extent, 1.0) + 1e-12;
    tracing.recordBelow = scene.settings.effectivePaths();
    tracing.maxDepth = scene.settings.maxDepth;
    tracing.minRelative = scene.settings.minRelativePower;
    tracing.bilinear = scene.settings.bilinearDeposit;

    const std::uint64_t blocks = std::clamp<std::uint64_t>(count / 2048, 1, kMaxBlocks);
    result.blocks = int(blocks);
    compute::ThreadPool pool(compute::resolveThreads(scene.settings.threads));
    result.threads = pool.threads();
    Block sum;
    sum.reset(scene, shapes);
    std::vector<Block> wave(std::min(blocks, kWave));
    std::atomic<bool> stop{false};
    for (std::uint64_t first = 0; first < blocks && !stop; first += kWave) {
        const std::uint64_t inWave = std::min(kWave, blocks - first);
        pool.run(inWave, [&](std::size_t begin, std::size_t end) {
            std::vector<Ray> stack;
            for (std::size_t w = begin; w < end; ++w) {
                Block& acc = wave[w];
                acc.reset(scene, shapes);
                const std::uint64_t b = first + w;
                const std::uint64_t lo = count * b / blocks, hi = count * (b + 1) / blocks;
                std::size_t s = 0;
                for (std::uint64_t g = lo; g < hi; ++g) {
                    if (((g - lo) & 1023) == 0 && control.cancelled && (stop || control.cancelled())) {
                        stop = true;
                        acc.cancelled = true;
                        break;
                    }
                    while (g >= start[s + 1])
                        ++s;
                    Ray ray = scene.sources[s].emit(g - start[s], perSource[s], scene.settings.seed);
                    ray.source = int(s);
                    ray.index = g - start[s];
                    ray.medium = 0;
                    tracing.run(acc, ray, stack);
                }
            }
        });
        for (std::uint64_t w = 0; w < inWave; ++w)
            sum.add(wave[w]);
        if (control.progress)
            control.progress(double(first + inWave) / double(blocks));
    }

    // Assemble the result.
    result.maps = std::move(sum.maps);
    for (std::size_t k = 0; k < result.maps.size(); ++k)
        result.maps[k].cellArea = scene.targets[k].cellAreas();
    EnergyLedger& l = result.ledger;
    l.incident = sum.incident;
    for (std::size_t k = 0; k < scene.targets.size(); ++k)
        if (scene.targets[k].absorbs)
            l.onTarget[scene.targets[k].id] += sum.onTarget[k];
    for (std::size_t k = 0; k < scene.media.size(); ++k)
        if (sum.inMedium[k] > 0)
            l.absorbedInMedium[scene.mediumIds[k]] += sum.inMedium[k];
    for (std::size_t k = 0; k < scene.boundaries.size(); ++k) {
        if (sum.atSurface[k] > 0)
            l.absorbedAtSurface[scene.boundaries[k].id] += sum.atSurface[k];
        if (sum.flows[k].events > 0)
            l.interfaces[scene.boundaries[k].id] = sum.flows[k];
    }
    l.escapedForward = sum.escapedForward;
    l.escapedBackward = sum.escapedBackward;
    l.truncated = sum.truncated;
    l.lost = sum.lost;
    result.paths = std::move(sum.paths);
    result.volumes = std::move(sum.volumes);
    for (std::size_t k = 0; k < scene.probes.size(); ++k) {
        const OpticalProbe& p = scene.probes[k];
        result.probes.push_back({p.id, p.position, p.radius, sum.probePower[k], sum.probeBranches[k]});
    }
    result.events = sum.events;
    result.branches = sum.branches;
    result.deepest = sum.deepest;
    result.cancelled = sum.cancelled || stop;
    result.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    return result;
}

}  // namespace resonant::optics
