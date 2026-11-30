#include "acoustics/Waveguides.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <set>

namespace resonant::acoustics {

namespace {
constexpr double kPi = std::numbers::pi;

std::vector<int> channelRows(const GuideOptions& options)
{
    return options.channel.empty() ? std::vector<int>{options.rows / 2} : options.channel;
}
}  // namespace

namespace {
Result<metastructure::UnitCell> stackRows(const metastructure::UnitCell& host, int rows, const std::vector<int>& channel, bool allowNone)
{
    using R = Result<metastructure::UnitCell>;
    using metastructure::LatticeKind;
    if (host.lattice.dimensions != 2 || (host.lattice.kind != LatticeKind::Square && host.lattice.kind != LatticeKind::Rectangular))
        return R::failure("a line-defect supercell needs a square or rectangular lattice: its rows must stack along y");
    if (host.orientation != 0.0)
        return R::failure("a line-defect supercell needs the host's content unturned (orientation 0)");
    if (!host.resonators.empty())
        return R::failure("the host's embedded resonators are not represented by the plane-wave Bloch model");
    if (rows < 3 || rows > 11)
        return R::failure("the supercell holds 3 to 11 rows");
    std::set<int> removed;
    for (int row : channel) {
        if (row < 0 || row >= rows)
            return R::failure("channel row " + std::to_string(row) + " lies outside the supercell's " + std::to_string(rows) + " rows");
        removed.insert(row);
    }
    if ((removed.empty() && !allowNone) || static_cast<int>(removed.size()) >= rows)
        return R::failure("the channel needs at least one row and must leave at least one row of the crystal");
    for (const metastructure::CellRegion& r : host.regions)
        if (r.shape.kind == metastructure::ShapeKind::Slab)
            return R::failure("region '" + r.id + "' is a slab: a layered host does not confine waves to a row");
    const double a = host.lattice.vectors[0].norm(), b = host.lattice.vectors[1].norm();
    metastructure::UnitCell out = host;
    out.id = host.id.empty() ? "line-defect" : host.id + "-line-defect";
    out.name = (host.name.empty() ? std::string("crystal") : host.name) + " with a line defect (" + std::to_string(removed.size()) + " of " +
               std::to_string(rows) + " rows emptied)";
    out.lattice = metastructure::Lattice::rectangular(a, rows * b);
    out.regions.clear();
    out.interfaces.clear();
    for (int row = 0; row < rows; ++row) {
        if (removed.count(row))
            continue;
        for (metastructure::CellRegion r : host.regions) {
            r.id += "@" + std::to_string(row);
            r.shape.centre += Vec3(0.0, row * b, 0.0);
            out.regions.push_back(r);
        }
    }
    return out;
}
}  // namespace

Result<metastructure::UnitCell> lineDefectSupercell(const metastructure::UnitCell& host, int rows, const std::vector<int>& channel)
{
    return stackRows(host, rows, channel, false);
}

nlohmann::json GuidedMode::toJson() const
{
    return {{"band", band},
            {"wavevector", wavevector},
            {"frequencyHz", frequency},
            {"groupVelocity", groupVelocity},
            {"lowestHz", lowestHz},
            {"highestHz", highestHz},
            {"channelShare", channelShare},
            {"channelArea", channelArea},
            {"claddingDecay", claddingDecay},
            {"evaluatedAt", evaluatedAt},
            {"parity", parity},
            {"splittingHz", splitting}};
}

nlohmann::json GuideAnalysis::toJson() const
{
    nlohmann::json m = nlohmann::json::array();
    for (const GuidedMode& g : modes)
        m.push_back(g.toJson());
    return {{"hostGap", hostGap.toJson()}, {"gapLowerHz", gapLowerHz}, {"gapUpperHz", gapUpperHz}, {"rows", rows}, {"channel", channel},
            {"modes", m},                  {"convergence", convergence}, {"method", method},
            {"assumptions", assumptions},  {"notes", notes},         {"supercell", supercell.toJson()}};
}

Result<GuideAnalysis> guidedModes(const metastructure::UnitCell& host, const StructureMaterials& materials, const GuideOptions& options)
{
    using R = Result<GuideAnalysis>;
    if (options.points < 3 || options.points > 64)
        return R::failure("points: 3 to 64 wavevectors along the channel");
    if (options.harmonics < 2 || options.harmonics > 8)
        return R::failure("harmonics: 2 to 8 along the channel");
    const std::vector<int> channel = channelRows(options);
    auto built = lineDefectSupercell(host, options.rows, channel);
    if (!built)
        return R::failure(built.message());
    GuideAnalysis out;
    out.supercell = built.value();
    out.rows = options.rows;
    out.channel = channel;

    // The host's complete gap: no state anywhere on its high-symmetry path.
    BlochOptions hostOptions;
    hostOptions.harmonics = options.harmonics;
    hostOptions.bands = 6;
    hostOptions.convergence = false;
    auto hostBands = acousticBandStructure(host, materials, metastructure::highSymmetryPath(host.lattice, 12), hostOptions);
    if (!hostBands)
        return R::failure("the host crystal: " + hostBands.message());
    const std::vector<metastructure::BandGap> gaps = metastructure::findBandGaps(hostBands.value());
    if (gaps.empty())
        return R::failure("the host crystal has no complete gap on its high-symmetry path (lowest six bands): a channel through it does not "
                          "guide, since a wave in it can leave into the crystal at every frequency");
    out.hostGap = gaps.front();

    const auto bandOptions = [&](int harmonics) {
        BlochOptions o;
        o.harmonics = harmonics;
        o.harmonicsAlong = {harmonics, harmonics * options.rows, 0};
        // Every host band folds into `rows` supercell bands: enough bands to pass the gap.
        o.bands = options.rows * (out.hostGap.lowerBand + 2) + 2;
        o.convergence = false;
        return o;
    };
    const BlochOptions fine = bandOptions(options.harmonics);
    auto prepared = BlochCell::create(out.supercell, materials, fine);
    if (!prepared)
        return R::failure("the supercell: " + prepared.message());
    const BlochCell& cell = prepared.value();
    const double a = out.supercell.lattice.vectors[0].norm(), width = out.supercell.lattice.vectors[1].norm();
    const double edgeY = kPi / width;
    std::vector<double> kx;
    for (int n = 0; n < options.points; ++n)
        kx.push_back((kPi / a) * static_cast<double>(n) / (options.points - 1));
    std::vector<std::vector<double>> atZero, atEdge;
    for (double k : kx) {
        atZero.push_back(cell.frequencies(Vec3(k, 0.0, 0.0), fine.bands));
        atEdge.push_back(cell.frequencies(Vec3(k, edgeY, 0.0), fine.bands));
    }
    // The gap as the supercell's own truncation sees it: the crystal's supercell without the channel (the
    // host's bands folded) at the same wavevectors, narrowed to where it has no state. Its bands below the
    // gap are `rows` times those of the host.
    auto filledCell = stackRows(host, options.rows, {}, true);
    if (!filledCell)
        return R::failure(filledCell.message());
    auto filled = BlochCell::create(filledCell.value(), materials, fine);
    if (!filled)
        return R::failure("the crystal's supercell: " + filled.message());
    const size_t below = static_cast<size_t>(options.rows * (out.hostGap.lowerBand + 1));
    double lower = out.hostGap.lowerEdge, upper = out.hostGap.upperEdge;
    for (double k : kx)
        for (const Vec3& q : {Vec3(k, 0.0, 0.0), Vec3(k, edgeY, 0.0)}) {
            const std::vector<double> f = filled.value().frequencies(q, fine.bands);
            if (f.size() > below) {
                lower = std::max(lower, f[below - 1]);
                upper = std::min(upper, f[below]);
            }
        }
    if (!(upper > lower))
        return R::failure("the crystal's supercell closes the host's gap at this truncation: raise the harmonics");
    out.gapLowerHz = lower;
    out.gapUpperHz = upper;
    const double margin = 1e-3 * (upper - lower);
    const auto inGap = [&](double f) { return f > lower + margin && f < upper - margin; };
    // The channel's strip across the supercell.
    const double b = width / options.rows;
    const auto inChannel = [&](double y) {
        const int row = std::clamp(static_cast<int>(std::floor(y / b)), 0, options.rows - 1);
        return std::find(channel.begin(), channel.end(), row) != channel.end();
    };
    double centreLine = 0.0;
    for (int row : channel)
        centreLine += (row + 0.5) * b;
    centreLine /= static_cast<double>(channel.size());

    for (int band = 0; band < fine.bands; ++band) {
        GuidedMode mode;
        mode.band = band;
        std::vector<size_t> points;
        for (size_t n = 0; n < kx.size(); ++n)
            if (band < static_cast<int>(atZero[n].size()) && inGap(atZero[n][static_cast<size_t>(band)]))
                points.push_back(n);
        if (points.empty())
            continue;
        for (size_t n : points) {
            const double f = atZero[n][static_cast<size_t>(band)];
            mode.wavevector.push_back(kx[n]);
            mode.frequency.push_back(f);
            // Group velocity: centred differences on the sampled wavevectors (one-sided at the ends).
            const size_t lo = n > 0 ? n - 1 : n, hi = n + 1 < kx.size() ? n + 1 : n;
            mode.groupVelocity.push_back(2.0 * kPi * (atZero[hi][static_cast<size_t>(band)] - atZero[lo][static_cast<size_t>(band)]) / (kx[hi] - kx[lo]));
            // The same band at the supercell's edge across: the nearest state inside the gap.
            double best = -1.0;
            for (double g : atEdge[n])
                if (inGap(g) && (best < 0.0 || std::abs(g - f) < std::abs(best - f)))
                    best = g;
            mode.splitting.push_back(best < 0.0 ? -1.0 : std::abs(best - f));
        }
        mode.lowestHz = *std::min_element(mode.frequency.begin(), mode.frequency.end());
        mode.highestHz = *std::max_element(mode.frequency.begin(), mode.frequency.end());
        // Where the mode sits: |p|^2 on a grid of the supercell, at its point nearest the middle of the gap
        // (where the cladding confines it most; near the gap's edges it reaches far into the cladding).
        size_t middle = points.front();
        for (size_t n : points)
            if (std::abs(atZero[n][static_cast<size_t>(band)] - 0.5 * (lower + upper)) <
                std::abs(atZero[middle][static_cast<size_t>(band)] - 0.5 * (lower + upper)))
                middle = n;
        mode.evaluatedAt = kx[middle];
        // The row farthest from the channel (half way to the next guide).
        int farthest = 0;
        double distance = -1.0;
        for (int row = 0; row < options.rows; ++row) {
            double nearest = std::numeric_limits<double>::infinity();
            for (int c : channel) {
                const int d = std::abs(row - c);
                nearest = std::min(nearest, static_cast<double>(std::min(d, options.rows - d)));
            }
            if (nearest > distance) {
                distance = nearest;
                farthest = row;
            }
        }
        double farSum = 0.0, farCount = 0.0;
        Eigen::MatrixXcd amplitudes;
        cell.modes(Vec3(kx[middle], 0.0, 0.0), fine.bands, amplitudes);
        const Eigen::VectorXcd p = amplitudes.col(band);
        const int nxs = 24, nys = 24 * options.rows;
        double total = 0.0, inside = 0.0, area = 0.0;
        Complex overlap(0.0, 0.0);
        for (int j = 0; j < nys; ++j)
            for (int i = 0; i < nxs; ++i) {
                const Vec3 x((i + 0.5) * a / nxs, (j + 0.5) * width / nys, 0.0);
                const Complex v = cell.pressureAt(Vec3(kx[middle], 0.0, 0.0), p, x);
                const Complex mirror = cell.pressureAt(Vec3(kx[middle], 0.0, 0.0), p, Vec3(x.x(), 2.0 * centreLine - x.y(), 0.0));
                total += std::norm(v);
                overlap += v * std::conj(mirror);
                if (inChannel(x.y())) {
                    inside += std::norm(v);
                    area += 1.0;
                }
                if (std::clamp(static_cast<int>(std::floor(x.y() / b)), 0, options.rows - 1) == farthest) {
                    farSum += std::norm(v);
                    farCount += 1.0;
                }
            }
        mode.channelShare = total > 0.0 ? inside / total : 0.0;
        mode.channelArea = area / (static_cast<double>(nxs) * nys);
        mode.claddingDecay = inside > 0.0 ? (farSum / farCount) / (inside / area) : 0.0;
        mode.parity = total > 0.0 ? overlap.real() / total : 0.0;
        out.modes.push_back(std::move(mode));
    }

    if (options.convergence && !out.modes.empty()) {
        const BlochOptions coarse = bandOptions(std::max(2, options.harmonics - 1));
        auto coarseCell = BlochCell::create(out.supercell, materials, coarse);
        if (coarseCell) {
            double worst = 0.0;
            for (const GuidedMode& m : out.modes)
                for (size_t n = 0; n < m.wavevector.size(); ++n) {
                    const std::vector<double> f = coarseCell.value().frequencies(Vec3(m.wavevector[n], 0.0, 0.0), coarse.bands);
                    // The coarse state nearest to the fine one: the band order can differ between truncations.
                    double nearest = std::numeric_limits<double>::infinity();
                    for (double g : f)
                        nearest = std::min(nearest, std::abs(g - m.frequency[n]));
                    worst = std::max(worst, nearest / m.frequency[n]);
                }
            out.convergence = worst;
        }
    }
    out.method = std::string(kBlochModelId) + " on the supercell: " + std::to_string(cell.basisSize()) + " plane waves (" +
                 std::to_string(options.harmonics) + " harmonics along the channel, " + std::to_string(options.harmonics * options.rows) +
                 " across the supercell)";
    out.assumptions = {"the supercell repeats without end: guides " + std::to_string(options.rows) + " rows apart, an infinite cladding",
                       "the host's gap is the complete gap on its high-symmetry path (the usual check; the zone's interior is not searched)",
                       "fluids, no loss, no shear waves (the plane-wave Bloch model)"};
    out.notes = {"not modelled: leakage through a finite cladding (the full-wave experiment computes a finite crystal) and propagation loss",
                 "the splitting across the supercell's k_y is the coupling of adjacent guides: four times the coupling coefficient in the "
                 "tight-binding picture"};
    if (out.modes.empty())
        out.notes.push_back("no state of the supercell lies inside the host's gap: this channel guides nothing between " + std::to_string(lower) +
                            " and " + std::to_string(upper) + " Hz");
    for (const std::string& n : cell.notes())
        out.notes.push_back(n);
    return out;
}

}  // namespace resonant::acoustics
