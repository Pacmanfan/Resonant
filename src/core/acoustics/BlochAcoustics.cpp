#include "acoustics/BlochAcoustics.h"

#include "metastructure/Fidelity.h"

#include <Eigen/Eigenvalues>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace resonant::acoustics {

namespace {
constexpr double kPi = std::numbers::pi;
using metastructure::Lattice;
using metastructure::UnitCell;

// Fourier coefficients c(m) = mean over the cell of v(s) exp(-i 2 pi m.s), s the fractional coordinates,
// for |m_i| <= range, from samples at the midpoints of an n^d grid; one direction at a time.
struct Coefficients {
    int range = 0, dimensions = 1;
    std::vector<Complex> values;  // (2 range + 1)^d
    Complex at(int m1, int m2, int m3) const
    {
        const int w = 2 * range + 1;
        const size_t i = static_cast<size_t>(m1 + range) +
                         static_cast<size_t>(w) * (static_cast<size_t>(dimensions > 1 ? m2 + range : 0) +
                                                   static_cast<size_t>(w) * static_cast<size_t>(dimensions > 2 ? m3 + range : 0));
        return values[i];
    }
};

Coefficients transform(const std::vector<double>& samples, int n, int dimensions, int range)
{
    const int w = 2 * range + 1;
    // Phase factors exp(-i 2 pi m (j + 1/2) / n).
    std::vector<Complex> phase(static_cast<size_t>(w) * static_cast<size_t>(n));
    for (int m = -range; m <= range; ++m)
        for (int j = 0; j < n; ++j)
            phase[static_cast<size_t>(m + range) * static_cast<size_t>(n) + static_cast<size_t>(j)] = std::polar(1.0, -2.0 * kPi * m * (j + 0.5) / n);
    const int n2 = dimensions > 1 ? n : 1, n3 = dimensions > 2 ? n : 1;
    const int w2 = dimensions > 1 ? w : 1, w3 = dimensions > 2 ? w : 1;
    // Along the first translation.
    std::vector<Complex> a(static_cast<size_t>(w) * static_cast<size_t>(n2) * static_cast<size_t>(n3));
    for (int k = 0; k < n3; ++k)
        for (int j = 0; j < n2; ++j) {
            const double* row = &samples[(static_cast<size_t>(k) * static_cast<size_t>(n2) + static_cast<size_t>(j)) * static_cast<size_t>(n)];
            for (int m = 0; m < w; ++m) {
                Complex sum = 0.0;
                const Complex* ph = &phase[static_cast<size_t>(m) * static_cast<size_t>(n)];
                for (int i = 0; i < n; ++i)
                    sum += row[i] * ph[i];
                a[static_cast<size_t>(m) + static_cast<size_t>(w) * (static_cast<size_t>(j) + static_cast<size_t>(n2) * static_cast<size_t>(k))] = sum / static_cast<double>(n);
            }
        }
    // Along the second.
    std::vector<Complex> b(static_cast<size_t>(w) * static_cast<size_t>(w2) * static_cast<size_t>(n3));
    for (int k = 0; k < n3; ++k)
        for (int m2 = 0; m2 < w2; ++m2)
            for (int m1 = 0; m1 < w; ++m1) {
                Complex sum = 0.0;
                if (dimensions > 1) {
                    for (int j = 0; j < n; ++j)
                        sum += a[static_cast<size_t>(m1) + static_cast<size_t>(w) * (static_cast<size_t>(j) + static_cast<size_t>(n2) * static_cast<size_t>(k))] *
                               phase[static_cast<size_t>(m2) * static_cast<size_t>(n) + static_cast<size_t>(j)];
                    sum /= static_cast<double>(n);
                } else {
                    sum = a[static_cast<size_t>(m1)];
                }
                b[static_cast<size_t>(m1) + static_cast<size_t>(w) * (static_cast<size_t>(m2) + static_cast<size_t>(w2) * static_cast<size_t>(k))] = sum;
            }
    // Along the third.
    Coefficients c;
    c.range = range;
    c.dimensions = dimensions;
    c.values.assign(static_cast<size_t>(w) * static_cast<size_t>(w2) * static_cast<size_t>(w3), 0.0);
    for (int m3 = 0; m3 < w3; ++m3)
        for (int m2 = 0; m2 < w2; ++m2)
            for (int m1 = 0; m1 < w; ++m1) {
                Complex sum = 0.0;
                if (dimensions > 2) {
                    for (int k = 0; k < n; ++k)
                        sum += b[static_cast<size_t>(m1) + static_cast<size_t>(w) * (static_cast<size_t>(m2) + static_cast<size_t>(w2) * static_cast<size_t>(k))] *
                               phase[static_cast<size_t>(m3) * static_cast<size_t>(n) + static_cast<size_t>(k)];
                    sum /= static_cast<double>(n);
                } else {
                    sum = b[static_cast<size_t>(m1) + static_cast<size_t>(w) * static_cast<size_t>(m2)];
                }
                c.values[static_cast<size_t>(m1) + static_cast<size_t>(w) * (static_cast<size_t>(m2) + static_cast<size_t>(w2) * static_cast<size_t>(m3))] = sum;
            }
    return c;
}

Eigen::MatrixXcd toeplitz(const Coefficients& c, const std::vector<std::array<int, 3>>& basis)
{
    const Eigen::Index n = static_cast<Eigen::Index>(basis.size());
    Eigen::MatrixXcd m(n, n);
    for (Eigen::Index p = 0; p < n; ++p)
        for (Eigen::Index q = 0; q < n; ++q) {
            const auto& a = basis[static_cast<size_t>(p)];
            const auto& b = basis[static_cast<size_t>(q)];
            m(p, q) = c.at(a[0] - b[0], a[1] - b[1], a[2] - b[2]);
        }
    return m;
}
}  // namespace

Status BlochOptions::validate(int dimensions) const
{
    const int limit = dimensions == 1 ? 400 : dimensions == 2 ? 16 : 5;
    if (harmonics < 1 || harmonics > limit)
        return Status::failure("harmonics: 1 to " + std::to_string(limit) + " for a " + std::to_string(dimensions) + "-dimensional cell");
    // A truncation set per translation may be longer along one of them, as long as the basis stays small.
    const int axisLimit = dimensions == 1 ? 400 : dimensions == 2 ? 60 : 12;
    double basis = 1.0;
    int largest = 0;
    for (int axis = 0; axis < dimensions; ++axis) {
        const int n = harmonicsOn(axis);
        if (n < 1 || n > axisLimit)
            return Status::failure("harmonicsAlong: 1 to " + std::to_string(axisLimit) + " per translation for a " + std::to_string(dimensions) +
                                   "-dimensional cell");
        basis *= 2.0 * n + 1.0;
        largest = std::max(largest, n);
    }
    const double basisLimit = dimensions == 1 ? 801.0 : dimensions == 2 ? 1089.0 : 1331.0;
    if (basis > basisLimit)
        return Status::failure("the truncation gives " + std::to_string(static_cast<long>(basis)) + " plane waves; at most " +
                               std::to_string(static_cast<long>(basisLimit)) + " for a " + std::to_string(dimensions) + "-dimensional cell");
    if (bands < 1 || bands > basis)
        return Status::failure("bands: 1 to the number of plane waves (" + std::to_string(static_cast<long>(basis)) + ")");
    if (samplesPerAxis != 0 && samplesPerAxis < 8 * largest)
        return Status::failure("samplesPerAxis must be at least 8 per harmonic, or the coefficients alias");
    if (samplesPerAxis > 16384)
        return Status::failure("samplesPerAxis: at most 16384");
    return Status::success();
}

Result<BlochCell> BlochCell::create(const UnitCell& cell, const StructureMaterials& materials, const BlochOptions& options)
{
    using R = Result<BlochCell>;
    if (Status s = cell.lattice.validate(); !s.ok())
        return R::failure(s.message());
    const int d = cell.lattice.dimensions;
    if (Status s = options.validate(d); !s.ok())
        return R::failure(s.message());
    for (const metastructure::CellIssue& issue : cell.validate())
        if (issue.severity == "error")
            return R::failure("the unit cell is not valid: " + issue.message);
    if (!cell.resonators.empty())
        return R::failure("the plane-wave Bloch model holds fluids only: the cell's embedded lumped resonators are not represented; "
                          "use the lumped-lattice or resonator-duct analyses for them");
    const StructureMaterial* matrix = materials.find(cell.matrixMaterialId);
    if (!matrix)
        return R::failure("the background material '" + cell.matrixMaterialId + "' was not resolved");
    BlochCell out;
    bool lossy = matrix->attenuation > 0.0;
    std::vector<const StructureMaterial*> regionMaterial;
    for (const metastructure::CellRegion& r : cell.regions) {
        if (r.treatment != "material")
            return R::failure("region '" + r.id + "' is " + r.treatment + ": the plane-wave Bloch model needs finite properties everywhere; "
                              "give the region a material (a heavy, stiff one approaches a rigid body) or use the full-wave solver");
        const StructureMaterial* m = materials.find(r.materialId);
        if (!m)
            return R::failure("the material '" + r.materialId + "' of region '" + r.id + "' was not resolved");
        regionMaterial.push_back(m);
        lossy = lossy || m->attenuation > 0.0;
    }
    for (const metastructure::CellInterface& i : cell.interfaces)
        if (i.condition != "continuous")
            return R::failure("interface '" + i.id + "' is '" + i.condition + "': the plane-wave Bloch model applies continuity at every interface");
    if (lossy)
        out.notes_.push_back("attenuation is ignored: the bands are those of the lossless cell");
    // The default sampling keeps at least 8 samples per harmonic of the longest truncation.
    int longest = 0;
    for (int axis = 0; axis < d; ++axis)
        longest = std::max(longest, options.harmonicsOn(axis));
    const int n = options.samplesPerAxis > 0 ? options.samplesPerAxis : (d == 1 ? 4096 : std::max(d == 2 ? 256 : 48, 8 * longest));
    const int n2 = d > 1 ? n : 1, n3 = d > 2 ? n : 1;
    std::vector<double> density(static_cast<size_t>(n) * static_cast<size_t>(n2) * static_cast<size_t>(n3)), inverseDensity(density.size()),
        compressibility(density.size());
    double lightest = matrix->density;
    size_t at = 0;
    for (int k = 0; k < n3; ++k)
        for (int j = 0; j < n2; ++j)
            for (int i = 0; i < n; ++i, ++at) {
                const Vec3 f((i + 0.5) / n, d > 1 ? (j + 0.5) / n : 0.0, d > 2 ? (k + 0.5) / n : 0.0);
                const metastructure::CellRegion* r = cell.regionAt(cell.lattice.position(f));
                const StructureMaterial* m = r ? regionMaterial[static_cast<size_t>(r - cell.regions.data())] : matrix;
                density[at] = m->density;
                inverseDensity[at] = 1.0 / m->density;
                compressibility[at] = 1.0 / m->bulkModulus();
                lightest = std::min(lightest, m->density);
            }
    out.lattice_ = cell.lattice;
    out.harmonics_ = options.harmonics;
    const int N1 = options.harmonicsOn(0), N2 = d > 1 ? options.harmonicsOn(1) : 0, N3 = d > 2 ? options.harmonicsOn(2) : 0;
    const int N = std::max({N1, N2, N3});
    const auto b = cell.lattice.reciprocal();
    for (int m3 = -N3; m3 <= N3; ++m3)
        for (int m2 = -N2; m2 <= N2; ++m2)
            for (int m1 = -N1; m1 <= N1; ++m1) {
                out.basis_.push_back({m1, m2, m3});
                out.g_.push_back(m1 * b[0] + m2 * b[1] + m3 * b[2]);
            }
    const Coefficients e = transform(compressibility, n, d, 2 * N);
    out.compressibility_ = toeplitz(e, out.basis_);
    out.meanCompressibility_ = e.at(0, 0, 0).real();
    if (d == 1) {
        const Coefficients rho = transform(density, n, d, 2 * N);
        out.inverseDensity_ = toeplitz(rho, out.basis_).inverse();
        out.inverseDensity_ = (0.5 * (out.inverseDensity_ + out.inverseDensity_.adjoint())).eval();
        out.meanInverseDensity_ = transform(inverseDensity, n, d, 0).at(0, 0, 0).real();
    } else {
        const Coefficients s = transform(inverseDensity, n, d, 2 * N);
        out.inverseDensity_ = toeplitz(s, out.basis_);
        out.meanInverseDensity_ = s.at(0, 0, 0).real();
        if (lightest < 0.1 * matrix->density)
            out.notes_.push_back("a region is more than ten times lighter than the background: the plane-wave expansion converges slowly for "
                                 "light inclusions; check the reported convergence");
    }
    return out;
}

void BlochCell::assemble(const Vec3& k, Eigen::MatrixXcd& a) const
{
    const Eigen::Index n = static_cast<Eigen::Index>(basis_.size());
    a.resize(n, n);
    std::vector<Vec3> kg(basis_.size());
    for (size_t p = 0; p < basis_.size(); ++p)
        kg[p] = k + g_[p];
    for (Eigen::Index p = 0; p < n; ++p)
        for (Eigen::Index q = 0; q < n; ++q)
            a(p, q) = inverseDensity_(p, q) * kg[static_cast<size_t>(p)].dot(kg[static_cast<size_t>(q)]);
}

std::vector<double> BlochCell::frequencies(const Vec3& k, int bands) const
{
    Eigen::MatrixXcd a;
    assemble(k, a);
    Eigen::GeneralizedSelfAdjointEigenSolver<Eigen::MatrixXcd> solver(a, compressibility_, Eigen::EigenvaluesOnly | Eigen::Ax_lBx);
    // At k = 0 the acoustic branch is exactly zero (a uniform pressure); numerically it comes out as rounding
    // of the largest eigenvalue, so it is set, not computed. Away from k = 0 nothing is clamped: a long wave
    // in a cell of strong contrast has a small but real frequency.
    const bool centre = k.norm() < 1e-12 * g_.back().norm();
    std::vector<double> f;
    for (int n = 0; n < bands && n < solver.eigenvalues().size(); ++n)
        f.push_back(centre && n == 0 ? 0.0 : std::sqrt(std::max(0.0, solver.eigenvalues()[n])) / (2.0 * kPi));
    return f;
}

std::vector<double> BlochCell::modes(const Vec3& k, int bands, Eigen::MatrixXcd& amplitudes) const
{
    Eigen::MatrixXcd a;
    assemble(k, a);
    Eigen::GeneralizedSelfAdjointEigenSolver<Eigen::MatrixXcd> solver(a, compressibility_, Eigen::ComputeEigenvectors | Eigen::Ax_lBx);
    const Eigen::Index count = std::min<Eigen::Index>(bands, solver.eigenvalues().size());
    const bool centre = k.norm() < 1e-12 * g_.back().norm();
    std::vector<double> f;
    for (Eigen::Index n = 0; n < count; ++n)
        f.push_back(centre && n == 0 ? 0.0 : std::sqrt(std::max(0.0, solver.eigenvalues()[n])) / (2.0 * kPi));
    // The solver normalizes x^H B x = 1: the mean of |p|^2 / K over the cell is one.
    amplitudes = solver.eigenvectors().leftCols(count);
    return f;
}

Complex BlochCell::pressureAt(const Vec3& k, const Eigen::VectorXcd& amplitudes, const Vec3& point) const
{
    Complex p = 0.0;
    for (size_t n = 0; n < basis_.size(); ++n)
        p += amplitudes[static_cast<Eigen::Index>(n)] * std::polar(1.0, (k + g_[n]).dot(point));
    return p;
}

Result<metastructure::BandStructure> acousticBandStructure(const UnitCell& cell, const StructureMaterials& materials,
                                                           const metastructure::ReciprocalPath& requested, const BlochOptions& options)
{
    using R = Result<metastructure::BandStructure>;
    auto prepared = BlochCell::create(cell, materials, options);
    if (!prepared)
        return R::failure(prepared.message());
    const BlochCell& bloch = prepared.value();
    metastructure::BandStructure out;
    out.lattice = cell.lattice;
    out.path = requested.nodes.empty() ? metastructure::highSymmetryPath(cell.lattice, requested.pointsPerSegment) : requested;
    if (Status s = out.path.validate(cell.lattice); !s.ok())
        return R::failure(s.message());
    const std::vector<Vec3> k = out.path.wavevectors(cell.lattice);
    out.frequencies.assign(static_cast<size_t>(options.bands), std::vector<double>(k.size(), 0.0));
    for (size_t p = 0; p < k.size(); ++p) {
        const std::vector<double> f = bloch.frequencies(k[p], options.bands);
        for (size_t b = 0; b < f.size(); ++b)
            out.frequencies[b][p] = f[b];
    }
    const int d = cell.lattice.dimensions;
    std::string truncation = std::to_string(options.harmonics) + " harmonics per translation";
    if (options.harmonicsOn(0) != options.harmonics || (d > 1 && options.harmonicsOn(1) != options.harmonics) ||
        (d > 2 && options.harmonicsOn(2) != options.harmonics)) {
        truncation = "harmonics " + std::to_string(options.harmonicsOn(0));
        for (int axis = 1; axis < d; ++axis)
            truncation += " x " + std::to_string(options.harmonicsOn(axis));
        truncation += " along the translations";
    }
    out.method = std::string(kBlochModelId) + ": " + std::to_string(bloch.basisSize()) + " plane waves (" + truncation + "), " +
                 (d == 1 ? "inverse rule for the density" : "Galerkin (upper bounds)");
    out.fidelity = std::string(metastructure::toString(metastructure::Fidelity::Modal));
    out.assumptions = {"the cell repeated without end (Bloch-Floquet); a finite structure approaches this away from its ends",
                       "div((1/rho) grad p) + (w^2/K) p = 0: fluids, no flow, no loss, properties independent of frequency",
                       "solids as fluids with their density and longitudinal speed: no shear waves",
                       d == 1 ? "waves along the layers' normal"
                              : "waves in the plane of the lattice; the cell does not vary along the third direction"};
    if (d == 3)
        out.assumptions.back() = "waves in three dimensions";
    out.warnings = bloch.notes();
    if (options.convergence && options.harmonics >= 3) {
        BlochOptions coarse = options;
        coarse.harmonics = std::max(2, static_cast<int>(std::lround(0.7 * options.harmonics)));
        if (coarse.harmonics == options.harmonics)
            --coarse.harmonics;
        int coarseBasis = 1;
        for (int axis = 0; axis < 3; ++axis) {
            if (options.harmonicsAlong[static_cast<size_t>(axis)] > 0)
                coarse.harmonicsAlong[static_cast<size_t>(axis)] =
                    std::max(2, static_cast<int>(std::lround(0.7 * options.harmonicsAlong[static_cast<size_t>(axis)])));
            if (axis < d)
                coarseBasis *= 2 * coarse.harmonicsOn(axis) + 1;
        }
        coarse.bands = std::min(options.bands, coarseBasis);
        auto coarseCell = BlochCell::create(cell, materials, coarse);
        if (coarseCell) {
            double worst = 0.0, largest = 0.0;
            for (const std::vector<double>& band : out.frequencies)
                for (double f : band)
                    largest = std::max(largest, f);
            for (size_t node : out.path.nodeIndices()) {
                const std::vector<double> f = coarseCell.value().frequencies(k[node], coarse.bands);
                for (size_t b = 0; b < f.size(); ++b) {
                    const double fine = out.frequencies[b][node];
                    if (fine > 0.0 && largest > 0.0)  // the acoustic branch at k = 0 is zero: no relative change
                        worst = std::max(worst, std::abs(f[b] - fine) / fine);
                }
            }
            out.convergence = worst;
            out.convergenceBasis = "largest relative change of a band at the path's nodes between " + std::to_string(coarse.harmonics) + " and " +
                                   std::to_string(options.harmonics) + " harmonics per translation" +
                                   (options.harmonicsAlong == std::array<int, 3>{0, 0, 0} ? "" : " (each translation's own truncation scaled alike)");
            if (worst > 0.02)
                out.warnings.push_back("the bands changed by " + std::to_string(100.0 * worst) + " % between the two truncations: raise the harmonics");
        }
    }
    return out;
}

Result<double> longWaveSpeed(const UnitCell& cell, const StructureMaterials& materials, const Vec3& direction, const BlochOptions& options)
{
    using R = Result<double>;
    auto prepared = BlochCell::create(cell, materials, options);
    if (!prepared)
        return R::failure(prepared.message());
    if (!(direction.norm() > 0.0))
        return R::failure("the direction of the long wave is not a vector");
    const auto b = cell.lattice.reciprocal();
    const double q = 1e-3 * b[0].norm();
    const Vec3 k = q * direction.normalized();
    const std::vector<double> f = prepared.value().frequencies(k, 1);
    return 2.0 * kPi * f[0] / q;
}

}  // namespace resonant::acoustics
