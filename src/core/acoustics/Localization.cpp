#include "acoustics/Localization.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <numbers>

namespace resonant::acoustics {

namespace {
constexpr double kPi = std::numbers::pi;

Result<metastructure::UnitCell> tile(const metastructure::UnitCell& host, int n, bool removeCentre)
{
    using R = Result<metastructure::UnitCell>;
    using metastructure::LatticeKind;
    if (host.lattice.dimensions != 2 || host.lattice.kind != LatticeKind::Square)
        return R::failure("a point-defect supercell needs a square lattice");
    if (host.orientation != 0.0)
        return R::failure("a point-defect supercell needs the host's content unturned (orientation 0)");
    if (!host.resonators.empty())
        return R::failure("the host's embedded resonators are not represented by the plane-wave Bloch model");
    if (n < 3 || n > 9 || n % 2 == 0)
        return R::failure("the supercell is n x n cells with n odd, 3 to 9: the defect sits in its centre");
    for (const metastructure::CellRegion& r : host.regions)
        if (r.shape.kind == metastructure::ShapeKind::Slab)
            return R::failure("region '" + r.id + "' is a slab: a layered host has no point to remove");
    if (removeCentre && host.regions.empty())
        return R::failure("the host cell has no region to remove");
    const double a = host.lattice.vectors[0].norm();
    metastructure::UnitCell out = host;
    out.id = host.id.empty() ? "point-defect" : host.id + "-point-defect";
    out.name = (host.name.empty() ? std::string("crystal") : host.name) + (removeCentre ? " with a point defect (" : " (") + std::to_string(n) + " x " +
               std::to_string(n) + " cells)";
    out.lattice = metastructure::Lattice::square(n * a);
    out.regions.clear();
    out.interfaces.clear();
    const int centre = n / 2;
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            if (removeCentre && i == centre && j == centre)
                continue;
            for (metastructure::CellRegion r : host.regions) {
                r.id += "@" + std::to_string(i) + "," + std::to_string(j);
                r.shape.centre += Vec3(i * a, j * a, 0.0);
                out.regions.push_back(r);
            }
        }
    return out;
}
}  // namespace

nlohmann::json LocalizationMeasures::toJson() const
{
    return {{"peak", peak},
            {"peakPosition", {peakPosition.x(), peakPosition.y()}},
            {"participation", participation},
            {"fraction", fraction},
            {"regionCells", regionCells},
            {"regionArea", regionArea},
            {"equivalentRadius", equivalentRadius},
            {"regionShare", regionShare},
            {"centroid", {centroid.x(), centroid.y()}},
            {"mapArea", mapArea},
            {"definitions",
             {"participation ratio PR = (sum w)^2 / (N sum w^2) over the map's N cells",
              "localization region: the cells connected to the peak cell (sharing a side) where w >= fraction * peak",
              "equivalent radius: sqrt(region area / pi); region share: sum of w in the region / sum of w over the map"}}};
}

Result<LocalizationMeasures> localization(const ScalarMap& map, double fraction)
{
    using R = Result<LocalizationMeasures>;
    if (Status s = map.validate(); !s.ok())
        return R::failure(s.message());
    if (!(fraction > 0.0 && fraction < 1.0))
        return R::failure("the region's level must lie strictly between 0 and 1 of the peak");
    LocalizationMeasures out;
    out.fraction = fraction;
    double sum = 0.0, squares = 0.0;
    size_t peak = 0;
    for (size_t c = 0; c < map.values.size(); ++c) {
        const double w = map.values[c];
        if (w < 0.0 || !std::isfinite(w))
            return R::failure("the map holds a negative or non-finite value: localization needs a density");
        sum += w;
        squares += w * w;
        if (w > map.values[peak])
            peak = c;
    }
    if (!(sum > 0.0))
        return R::failure("the map holds no positive value");
    const double cellArea = map.dx * map.dx;
    out.mapArea = static_cast<double>(map.values.size()) * cellArea;
    out.participation = sum * sum / (static_cast<double>(map.values.size()) * squares);
    out.peak = map.values[peak];
    const int pi = static_cast<int>(peak % static_cast<size_t>(map.nx)), pj = static_cast<int>(peak / static_cast<size_t>(map.nx));
    out.peakPosition = map.centre(pi, pj);
    // The region connected to the peak: a flood fill over cells that share a side.
    std::vector<char> seen(map.values.size(), 0);
    std::deque<std::pair<int, int>> open{{pi, pj}};
    seen[peak] = 1;
    double inside = 0.0;
    Vec3 weighted = Vec3::Zero();
    const double level = fraction * out.peak;
    while (!open.empty()) {
        const auto [i, j] = open.front();
        open.pop_front();
        const double w = map.at(i, j);
        ++out.regionCells;
        inside += w;
        weighted += w * map.centre(i, j);
        for (const auto& [di, dj] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
            const int ni = i + di, nj = j + dj;
            if (ni < 0 || nj < 0 || ni >= map.nx || nj >= map.ny)
                continue;
            const size_t c = static_cast<size_t>(ni) + static_cast<size_t>(map.nx) * static_cast<size_t>(nj);
            if (!seen[c] && map.values[c] >= level) {
                seen[c] = 1;
                open.emplace_back(ni, nj);
            }
        }
    }
    out.regionArea = static_cast<double>(out.regionCells) * cellArea;
    out.equivalentRadius = std::sqrt(out.regionArea / kPi);
    out.regionShare = inside / sum;
    out.centroid = weighted / inside;
    return out;
}

Result<metastructure::UnitCell> pointDefectSupercell(const metastructure::UnitCell& host, int n)
{
    return tile(host, n, true);
}

nlohmann::json DefectState::toJson() const
{
    return {{"band", band},
            {"frequencyHz", frequencyHz},
            {"spreadHz", spreadHz},
            {"defectCellShare", defectCellShare},
            {"cellArea", cellArea},
            {"edgeRatio", edgeRatio},
            {"measures", measures.toJson()}};
}

nlohmann::json DefectAnalysis::toJson() const
{
    nlohmann::json s = nlohmann::json::array();
    for (const DefectState& d : states)
        s.push_back(d.toJson());
    return {{"hostGap", hostGap.toJson()}, {"gapLowerHz", gapLowerHz}, {"gapUpperHz", gapUpperHz}, {"cells", cells},
            {"states", s},                 {"convergence", convergence}, {"method", method},          {"assumptions", assumptions},
            {"notes", notes},              {"supercell", supercell.toJson()}};
}

Result<DefectAnalysis> defectStates(const metastructure::UnitCell& host, const StructureMaterials& materials, const DefectOptions& options)
{
    using R = Result<DefectAnalysis>;
    if (options.harmonics < 2 || options.harmonics > 6)
        return R::failure("harmonics: 2 to 6 per host cell");
    if (options.gridPerCell < 4 || options.gridPerCell > 32)
        return R::failure("gridPerCell: 4 to 32");
    auto built = tile(host, options.cells, true);
    if (!built)
        return R::failure(built.message());
    auto filledCell = tile(host, options.cells, false);
    if (!filledCell)
        return R::failure(filledCell.message());
    DefectAnalysis out;
    out.supercell = built.value();
    out.cells = options.cells;
    const int n = options.cells;

    BlochOptions hostOptions;
    hostOptions.harmonics = options.harmonics;
    hostOptions.bands = 6;
    hostOptions.convergence = false;
    auto hostBands = acousticBandStructure(host, materials, metastructure::highSymmetryPath(host.lattice, 12), hostOptions);
    if (!hostBands)
        return R::failure("the host crystal: " + hostBands.message());
    const std::vector<metastructure::BandGap> gaps = metastructure::findBandGaps(hostBands.value());
    if (gaps.empty())
        return R::failure("the host crystal has no complete gap on its high-symmetry path (lowest six bands): a defect in it does not "
                          "localize a state, since the crystal carries every frequency away");
    out.hostGap = gaps.front();

    const auto bandOptions = [&](int harmonics) {
        BlochOptions o;
        o.harmonics = harmonics;
        o.harmonicsAlong = {harmonics * n, harmonics * n, 0};
        o.bands = n * n * (out.hostGap.lowerBand + 1) + 4;
        o.convergence = false;
        return o;
    };
    const BlochOptions fine = bandOptions(options.harmonics);
    auto prepared = BlochCell::create(out.supercell, materials, fine);
    if (!prepared)
        return R::failure("the supercell: " + prepared.message());
    auto filled = BlochCell::create(filledCell.value(), materials, fine);
    if (!filled)
        return R::failure("the crystal's supercell: " + filled.message());
    const BlochCell& cell = prepared.value();
    const auto b = out.supercell.lattice.reciprocal();
    const std::vector<Vec3> wavevectors{Vec3::Zero(), 0.5 * b[0], 0.5 * (b[0] + b[1])};  // G, X, M of the supercell
    // The gap at this truncation: the host's, narrowed to where the crystal's own supercell has no state.
    const size_t below = static_cast<size_t>(n * n * (out.hostGap.lowerBand + 1));
    double lower = out.hostGap.lowerEdge, upper = out.hostGap.upperEdge;
    for (const Vec3& k : wavevectors) {
        const std::vector<double> f = filled.value().frequencies(k, fine.bands);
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

    Eigen::MatrixXcd amplitudes;
    const std::vector<double> centre = cell.modes(Vec3::Zero(), fine.bands, amplitudes);
    std::vector<std::vector<double>> others;
    for (size_t w = 1; w < wavevectors.size(); ++w)
        others.push_back(cell.frequencies(wavevectors[w], fine.bands));
    const double a = host.lattice.vectors[0].norm();
    const int g = options.gridPerCell, nx = g * n, ny = g * n;
    for (size_t band = 0; band < centre.size(); ++band) {
        if (!inGap(centre[band]))
            continue;
        DefectState s;
        s.band = static_cast<int>(band);
        s.frequencyHz = centre[band];
        // The same state at X and M: the nearest state inside the gap.
        double lo = centre[band], hi = centre[band];
        for (const std::vector<double>& f : others) {
            double best = -1.0;
            for (double v : f)
                if (inGap(v) && (best < 0.0 || std::abs(v - centre[band]) < std::abs(best - centre[band])))
                    best = v;
            if (best > 0.0) {
                lo = std::min(lo, best);
                hi = std::max(hi, best);
            }
        }
        s.spreadHz = hi - lo;
        ScalarMap map;
        map.nx = nx;
        map.ny = ny;
        map.dx = a / g;
        map.quantity = "|p|^2 of the mode";
        map.unit = "relative";
        map.values.assign(static_cast<size_t>(nx) * static_cast<size_t>(ny), 0.0);
        const Eigen::VectorXcd p = amplitudes.col(static_cast<Eigen::Index>(band));
        double total = 0.0, defect = 0.0, edge = 0.0;
        size_t edgeSamples = 0, defectSamples = 0;
        for (int j = 0; j < ny; ++j)
            for (int i = 0; i < nx; ++i) {
                const Vec3 x((i + 0.5) * a / g, (j + 0.5) * a / g, 0.0);
                const double w = std::norm(cell.pressureAt(Vec3::Zero(), p, x));
                map.values[static_cast<size_t>(i) + static_cast<size_t>(nx) * static_cast<size_t>(j)] = w;
                total += w;
                const int ci = i / g, cj = j / g;
                if (ci == n / 2 && cj == n / 2) {
                    defect += w;
                    ++defectSamples;
                }
                if (ci == 0 || cj == 0 || ci == n - 1 || cj == n - 1) {
                    edge += w;
                    ++edgeSamples;
                }
            }
        s.defectCellShare = total > 0.0 ? defect / total : 0.0;
        s.cellArea = 1.0 / (n * n);
        s.edgeRatio = defect > 0.0 ? (edge / static_cast<double>(edgeSamples)) / (defect / static_cast<double>(defectSamples)) : 0.0;
        auto m = localization(map);
        if (m)
            s.measures = m.value();
        out.states.push_back(s);
    }
    if (options.convergence && !out.states.empty() && options.harmonics > 2) {
        const BlochOptions coarse = bandOptions(options.harmonics - 1);
        auto coarseCell = BlochCell::create(out.supercell, materials, coarse);
        if (coarseCell) {
            const std::vector<double> f = coarseCell.value().frequencies(Vec3::Zero(), coarse.bands);
            double worst = 0.0;
            for (const DefectState& s : out.states) {
                double nearest = std::numeric_limits<double>::infinity();
                for (double v : f)
                    nearest = std::min(nearest, std::abs(v - s.frequencyHz));
                worst = std::max(worst, nearest / s.frequencyHz);
            }
            out.convergence = worst;
        }
    }
    out.method = std::string(kBlochModelId) + " on the " + std::to_string(n) + " x " + std::to_string(n) + " supercell: " +
                 std::to_string(cell.basisSize()) + " plane waves (" + std::to_string(options.harmonics) + " harmonics per host cell)";
    out.assumptions = {"the supercell repeats without end: defects " + std::to_string(n) + " cells apart in both directions",
                       "the host's gap is the complete gap on its high-symmetry path, narrowed by the crystal's own supercell",
                       "fluids, no loss, no shear waves (the plane-wave Bloch model)"};
    out.notes = {"the spread over the supercell's G, X and M is the coupling of neighbouring defects: a state of an isolated defect has none",
                 "a defect in a finite crystal leaks through its outer cells: its quality factor is that of the full-wave ring-down "
                 "(fdtd/CavityExperiment.h), not of this model"};
    if (out.states.empty())
        out.notes.push_back("no state of the supercell lies inside the host's gap: this defect localizes nothing between " + std::to_string(lower) +
                            " and " + std::to_string(upper) + " Hz");
    for (const std::string& note : cell.notes())
        out.notes.push_back(note);
    return out;
}

}  // namespace resonant::acoustics
