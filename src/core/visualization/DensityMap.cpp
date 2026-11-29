#include "visualization/DensityMap.h"

#include <Eigen/Dense>

#include <cmath>
#include <cstdio>

namespace resonant::visualization {

namespace {

std::string number(double v)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.4g", v);
    return buffer;
}

}  // namespace

Result<FieldDataset> particleDensity(const ParticleDataset& p, std::size_t frame, const StructuredGrid& bins, const DensityOptions& options)
{
    using R = Result<FieldDataset>;
    if (Status s = p.validate(); !s)
        return R::failure(s.message());
    if (frame >= p.frames.size())
        return R::failure("the population has no frame " + std::to_string(frame));
    if (Status s = bins.validate(); !s)
        return R::failure(s.message());
    const int dim = bins.dimension();
    if (dim < 2)
        return R::failure("a density map needs a planar or a three-dimensional grid of cells");
    if (dim == 3 && options.slabThickness != 0.0)
        return R::failure("a slab thickness applies to a planar grid");
    if (!(options.slabThickness >= 0.0))
        return R::failure("the slab thickness cannot be negative");
    const ParticleAttribute* weight = nullptr;
    if (!options.weight.empty()) {
        weight = p.attribute(options.weight);
        if (!weight)
            return R::failure("the population has no attribute '" + options.weight + "'");
        if (weight->layout.rank != 0 || !weight->categories.empty())
            return R::failure("a density sums a real scalar attribute ('" + options.weight + "' is not one)");
    }
    // Sample-unit coordinates along the sampled axes.
    std::array<int, 3> n{bins.nu, bins.nv, bins.nw};
    std::array<Vec3, 3> axes{bins.axisU, bins.axisV, bins.axisW};
    std::vector<int> sampled;
    for (int a = 0; a < 3; ++a)
        if (n[static_cast<std::size_t>(a)] > 1)
            sampled.push_back(a);
    Eigen::MatrixXd m(3, static_cast<Eigen::Index>(sampled.size()));
    for (std::size_t c = 0; c < sampled.size(); ++c) {
        const auto a = static_cast<std::size_t>(sampled[c]);
        m.col(static_cast<Eigen::Index>(c)) = axes[a] / (n[a] - 1);
    }
    const Vec3 c0 = m.col(0), c1 = m.cols() > 1 ? Vec3(m.col(1)) : Vec3::Zero();
    const double cellMeasure = dim == 3 ? std::abs(m.determinant()) : c0.cross(c1).norm();
    const double size = dim == 3 ? cellMeasure : (options.slabThickness > 0.0 ? cellMeasure * options.slabThickness : cellMeasure);
    const Vec3 normal = dim == 2 ? Vec3(c0.cross(c1).normalized()) : Vec3::Zero();
    const auto qr = m.colPivHouseholderQr();

    const std::size_t cu = static_cast<std::size_t>(std::max(bins.nu - 1, 1)), cv = static_cast<std::size_t>(std::max(bins.nv - 1, 1));
    std::vector<double> sums(bins.cellCount(), 0.0);
    std::size_t outside = 0, counted = 0, offSlab = 0;
    const ParticleFrame& f = p.frames[frame];
    for (std::size_t i = 0; i < f.count; ++i) {
        const Vec3 x = p.position(frame, i) - bins.origin;
        if (dim == 2 && options.slabThickness > 0.0 && std::abs(x.dot(normal)) > 0.5 * options.slabThickness) {
            ++offSlab;
            continue;
        }
        const Eigen::VectorXd s = qr.solve(x);
        std::array<std::size_t, 3> cell{0, 0, 0};
        bool inside = true;
        for (std::size_t c = 0; c < sampled.size(); ++c) {
            const int last = n[static_cast<std::size_t>(sampled[c])] - 1;
            const double sc = s(static_cast<Eigen::Index>(c));
            if (!(sc >= 0.0 && sc <= last)) {
                inside = false;
                break;
            }
            cell[static_cast<std::size_t>(sampled[c])] = static_cast<std::size_t>(std::min(static_cast<int>(std::floor(sc)), last - 1));
        }
        if (!inside) {
            ++outside;
            continue;
        }
        const std::size_t index = cell[0] + cu * (cell[1] + cv * cell[2]);
        double w = 1.0;
        if (weight)
            w = weight->frames[weight->constant() ? 0 : frame][0].real(i);
        sums[index] += w;
        ++counted;
    }
    for (double& v : sums)
        v /= size;

    FieldDataset d;
    d.id = p.id + "/density";
    d.geometry = std::make_shared<const Geometry>(Geometry::ofGrid(bins));
    d.association = Association::Cell;
    Metadata& md = d.metadata;
    md = p.metadata;
    md.derivation.push_back("source: " + std::string(toString(p.metadata.provenance)) + " " + (p.simulated ? "simulated" : "tracer") +
                            " population '" + p.name + "'");
    const std::string per = dim == 3 || options.slabThickness > 0.0 ? "/m^3" : "/m^2";
    if (weight) {
        const std::string& u = weight->quantity.unit;
        const bool compound = u.find_first_of(" /*^(") != std::string::npos;
        md.quantity = {weight->quantity.id + "_density", weight->quantity.name + " density", (compound ? "(" + u + ")" : u) + per};
    } else {
        md.quantity = {"particle_number_density", "particle number density", "1" + per};
    }
    if (!unitIsValid(md.quantity.unit))
        return R::failure("the density's unit '" + md.quantity.unit + "' does not parse");
    d.name = md.quantity.name + " (" + p.name + ")";
    md.derivation.push_back("nearest-grid-point binning of " + std::to_string(counted) + " particle(s)" + (weight ? " weighted by " + weight->quantity.name : "") +
                            ", divided by the cell's " + (per == "/m^3" ? "volume" : "area") + " (" + number(size) + " m" + (per == "/m^3" ? "^3" : "^2") +
                            "): a histogram, constant over each cell");
    md.provenance = Provenance::Derived;
    md.interpolation = Interpolation::CellConstant;
    md.spacing = bins.maxSpacing();
    md.resolution = std::to_string(bins.cellCount()) + " cells";
    if (p.metadata.time.kind == TimeKind::Series) {
        TimeInfo t;
        t.kind = TimeKind::Static;
        t.meaning = "the population at t = " + number(f.time) + " s";
        md.time = t;
    }
    md.uncertainty.clear();
    md.declareUnknown("uncertainty", "the counting noise of the histogram is not estimated");
    if (outside > 0)
        md.assumptions.push_back(std::to_string(outside) + " particle(s) outside the grid are not counted");
    if (offSlab > 0)
        md.assumptions.push_back(std::to_string(offSlab) + " particle(s) farther than " + number(0.5 * options.slabThickness) + " m from the plane are not counted");
    if (dim == 2 && options.slabThickness == 0.0)
        md.assumptions.push_back("a column density: every particle projected along the plane's normal");
    d.frames.push_back({0.0, {ValueView::own(std::move(sums))}});
    if (Status s = d.validate(); !s)
        return R::failure(s.message());
    return d;
}

}  // namespace resonant::visualization
