#include "acoustics/GradedIndexDesign.h"

#include <cmath>
#include <numbers>

namespace resonant::acoustics {

namespace {
constexpr double kPi = std::numbers::pi;

Status checkLattice(double a, int rows, int columns, double maxRadius, double minRadius)
{
    if (!(a > 0.0) || rows < 3 || columns < 1)
        return Status::failure("a rod lens needs a positive lattice constant, at least three rows and one column");
    if (!(minRadius > 0.0) || !(maxRadius > minRadius))
        return Status::failure("the rod radii need 0 < minRadius < maxRadius");
    if (!(maxRadius < 0.5 * a))
        return Status::failure("the largest rod must be smaller than half the lattice constant, or neighbouring rods touch");
    return Status::success();
}

double radiusFor(double index, double a)
{
    return a * std::sqrt(rigidRodFillForIndex(index) / kPi);
}
}  // namespace

double rigidRodIndex(double f)
{
    const double f4 = f * f * f * f;
    const double inverseDensity = 1.0 - 2.0 * f / (1.0 + f - 0.305827 * f4 - 0.013362 * f4 * f4);  // rho0 / rho_eff
    return std::sqrt((1.0 - f) / inverseDensity);
}

double rigidRodFillForIndex(double n)
{
    // The index grows with the fill fraction: bisection between no rods and touching rods.
    double lo = 0.0, hi = 0.25 * kPi * (1.0 - 1e-9);
    if (n <= 1.0)
        return 0.0;
    if (n >= rigidRodIndex(hi))
        return hi;
    for (int it = 0; it < 80; ++it) {
        const double mid = 0.5 * (lo + hi);
        (rigidRodIndex(mid) < n ? lo : hi) = mid;
    }
    return 0.5 * (lo + hi);
}

double sechGradient(double n0, double nEdge, double halfHeight)
{
    return std::acosh(n0 / nEdge) / halfHeight;
}

double sechBackFocalDistance(double n0, double alpha, double d)
{
    if (!(alpha > 0.0))
        return std::numeric_limits<double>::infinity();
    return 1.0 / (n0 * alpha * std::tan(alpha * d));
}

metastructure::Assembly RodLensDesign::assembly(const std::string& background, const std::string& rod, bool rigidRods) const
{
    using namespace metastructure;
    Assembly s;
    s.id = "rod-lens";
    s.name = kind;
    s.cell = circularInclusionCell(Lattice::square(latticeConstant), radii.empty() ? 0.25 * latticeConstant : radii[radii.size() / 2], background, rod);
    if (rigidRods) {
        s.cell.regions[0].treatment = "rigid";
        s.cell.regions[0].materialId.clear();
    }
    s.counts = {columns, rows, 1};
    Grading g;
    g.parameter = "region/inclusion/radius";
    g.axis = 1;
    g.profile = GradingProfile::Table;
    g.table = radii;
    s.gradings.push_back(g);
    return s;
}

nlohmann::json RodLensDesign::toJson() const
{
    return {{"kind", kind}, {"latticeConstant", latticeConstant}, {"rows", rows}, {"columns", columns}, {"rowHeights", rowHeights},
            {"indices", indices}, {"radii", radii}, {"centreIndex", centreIndex}, {"edgeIndex", edgeIndex}, {"alpha", alpha},
            {"thickness", thickness}, {"designFocalDistance", designFocalDistance}, {"longWaveLimitHz", longWaveLimitHz}, {"notes", notes}};
}

Result<RodLensDesign> designSechRodLens(double a, int rows, int columns, double maxRadius, double minRadius, double soundSpeed)
{
    using R = Result<RodLensDesign>;
    if (Status s = checkLattice(a, rows, columns, maxRadius, minRadius); !s.ok())
        return R::failure(s.message());
    RodLensDesign d;
    d.kind = "graded-index (sech)";
    d.latticeConstant = a;
    d.rows = rows;
    d.columns = columns;
    d.thickness = columns * a;
    d.centreIndex = rigidRodIndex(kPi * maxRadius * maxRadius / (a * a));
    d.edgeIndex = rigidRodIndex(kPi * minRadius * minRadius / (a * a));
    const double edge = 0.5 * (rows - 1) * a;  // height of the outermost row's centre
    d.alpha = sechGradient(d.centreIndex, d.edgeIndex, edge);
    for (int j = 0; j < rows; ++j) {
        const double y = (j - 0.5 * (rows - 1)) * a;
        const double n = d.centreIndex / std::cosh(d.alpha * y);
        d.rowHeights.push_back(y);
        d.indices.push_back(n);
        d.radii.push_back(radiusFor(n, a));
    }
    d.designFocalDistance = sechBackFocalDistance(d.centreIndex, d.alpha, d.thickness);
    d.longWaveLimitHz = soundSpeed / (4.0 * a);
    d.notes = {"index of a row from long waves across rigid rods (Rayleigh's form for a square array): valid below about " + std::to_string(d.longWaveLimitHz) +
                   " Hz, where the wavelength is four lattice constants",
               "focal distance from paraxial rays, 1 / (n0 alpha tan(alpha d)): a lens a few wavelengths wide focuses closer",
               d.alpha * d.thickness >= 0.5 * kPi ? "alpha d exceeds pi / 2: by the ray relation the focus lies inside the lens"
                                                  : "by the ray relation the focus lies behind the lens"};
    return d;
}

Result<RodLensDesign> designFlatRodLens(double a, int rows, int columns, double maxRadius, double minRadius, double focalDistance, double soundSpeed)
{
    using R = Result<RodLensDesign>;
    if (Status s = checkLattice(a, rows, columns, maxRadius, minRadius); !s.ok())
        return R::failure(s.message());
    if (!(focalDistance > 0.0))
        return R::failure("the focal distance must be positive");
    RodLensDesign d;
    d.kind = "phase-gradient (flat lens)";
    d.latticeConstant = a;
    d.rows = rows;
    d.columns = columns;
    d.thickness = columns * a;
    d.centreIndex = rigidRodIndex(kPi * maxRadius * maxRadius / (a * a));
    d.edgeIndex = rigidRodIndex(kPi * minRadius * minRadius / (a * a));
    const double edge = 0.5 * (rows - 1) * a;
    const double needed = (std::hypot(focalDistance, edge) - focalDistance) / d.thickness;
    if (needed > d.centreIndex - d.edgeIndex)
        return R::failure("a focus at " + std::to_string(focalDistance) + " m needs an index range of " + std::to_string(needed) +
                          " across the lens; the rods give " + std::to_string(d.centreIndex - d.edgeIndex) +
                          ": lengthen the focal distance, thicken the lens (more columns) or narrow it");
    for (int j = 0; j < rows; ++j) {
        const double y = (j - 0.5 * (rows - 1)) * a;
        const double n = d.centreIndex - (std::hypot(focalDistance, y) - focalDistance) / d.thickness;
        d.rowHeights.push_back(y);
        d.indices.push_back(n);
        d.radii.push_back(radiusFor(n, a));
    }
    d.designFocalDistance = focalDistance;
    d.longWaveLimitHz = soundSpeed / (4.0 * a);
    d.notes = {"index of a row from long waves across rigid rods (Rayleigh's form for a square array): valid below about " + std::to_string(d.longWaveLimitHz) + " Hz",
               "phase relation n(y) = n0 - (sqrt(F^2 + y^2) - F) / t of a thin lens: rays inside a thick lens bend, and a lens a few "
               "wavelengths wide focuses closer than F"};
    return d;
}

}  // namespace resonant::acoustics
