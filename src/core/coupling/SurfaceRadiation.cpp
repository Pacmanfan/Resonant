#include "coupling/SurfaceRadiation.h"

#include "fdtd/FdtdGrid.h"
#include "simulation/JobPart.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <numbers>
#include <unordered_map>

namespace resonant::coupling {
namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kCourantFraction = 0.95;  // of the stability limit, at most (as fdtd::FdtdSettings)
constexpr double kRampCycles = 4.0;        // switch-on ramp of the tone
constexpr int kWindowPeriods = 2;          // each analysis window, whole periods
constexpr double kMaxCells = 2e8;          // grid size refused above this (with the absorbing layers)
constexpr double kSteadyLimit = 0.01;      // change between the two windows that is reported

template <typename... Args>
std::string format(const char* pattern, Args... args)
{
    char buffer[512];
    std::snprintf(buffer, sizeof buffer, pattern, args...);
    return buffer;
}

// The uniform grid of the region (without the absorbing layers) in world coordinates.
struct Layout {
    Vec3 origin = Vec3::Zero();  // corner of cell (0, 0, 0)
    double dx = 0.0;
    std::array<int, 3> n{0, 0, 0};

    Vec3 centre(int i, int j, int k) const { return origin + dx * Vec3(i + 0.5, j + 0.5, k + 0.5); }
    bool cellOf(const Vec3& x, std::array<int, 3>& c) const
    {
        for (int a = 0; a < 3; ++a) {
            const double u = std::floor((x[a] - origin[a]) / dx);
            if (!(u >= 0.0 && u < n[static_cast<size_t>(a)]))
                return false;
            c[static_cast<size_t>(a)] = static_cast<int>(u);
        }
        return true;
    }
    size_t index(int i, int j, int k) const
    {
        return static_cast<size_t>(i) + static_cast<size_t>(n[0]) * (static_cast<size_t>(j) + static_cast<size_t>(n[1]) * static_cast<size_t>(k));
    }
    size_t index(const std::array<int, 3>& c) const { return index(c[0], c[1], c[2]); }
};

Status validate(const VibratingSurface& s, const SurfaceRadiationOptions& o)
{
    if (s.points.empty())
        return Status::failure("the vibrating surface has no patch");
    if (s.normals.size() != s.points.size() || s.areas.size() != s.points.size() || s.normalVelocity.size() != s.points.size())
        return Status::failure("the vibrating surface needs one normal, one area and one normal velocity per point");
    for (size_t m = 0; m < s.points.size(); ++m) {
        if (!s.points[m].allFinite() || !s.normals[m].allFinite() || !std::isfinite(s.areas[m]) || !std::isfinite(s.normalVelocity[m].real()) ||
            !std::isfinite(s.normalVelocity[m].imag()))
            return Status::failure("patch " + std::to_string(m) + " has a value that is not finite");
        if (!(s.normals[m].norm() > 1e-12))
            return Status::failure("patch " + std::to_string(m) + " has no normal");
        if (s.areas[m] < 0.0)
            return Status::failure("patch " + std::to_string(m) + " has a negative area");
    }
    if (!(std::isfinite(o.frequencyHz) && o.frequencyHz > 0.0))
        return Status::failure("the frequency must be positive");
    if (!(std::isfinite(o.density) && o.density > 0.0) || !(std::isfinite(o.soundSpeed) && o.soundSpeed > 0.0))
        return Status::failure("the air needs a positive density and speed of sound");
    if (!(std::isfinite(o.cellsPerWavelength) && o.cellsPerWavelength >= 4.0 && o.cellsPerWavelength <= 200.0))
        return Status::failure("cellsPerWavelength must be between 4 and 200");
    if (!(std::isfinite(o.margin) && o.margin >= 0.0))
        return Status::failure("the margin must not be negative");
    if (o.settlePeriods < 0)
        return Status::failure("settlePeriods must not be negative");
    for (const Vec3& p : o.probes)
        if (!p.allFinite())
            return Status::failure("a probe position is not finite");
    for (const auto& [lo, hi] : o.extraBox)
        if (!lo.allFinite() || !hi.allFinite())
            return Status::failure("an extra box is not finite");
    if (o.rigidPlane && (!o.rigidPlane->first.allFinite() || !o.rigidPlane->second.allFinite() || !(o.rigidPlane->second.norm() > 1e-12)))
        return Status::failure("the rigid plane needs a finite point and a normal");
    if (o.compute.backend != compute::ComputeBackend::Cpu)
        return Status::failure("surface radiation runs on the CPU backend only: choose the CPU (the CUDA backend is not substituted)");
    if (const Status status = o.compute.validate(); !status)
        return status;
    return Status::success();
}

}  // namespace

Result<SurfaceRadiationResult> radiateSurface(const VibratingSurface& surface, const std::function<bool(const Vec3&)>& insideBody,
                                              const SurfaceRadiationOptions& options, JobContext* context)
{
    using Fail = Result<SurfaceRadiationResult>;
    const auto cancelled = [context] { return isCancelled(context); };
    if (const Status status = validate(surface, options); !status)
        return Fail::failure(status.message());
    if (context)
        context->reportProgress(0.0, "the body and its sources on the grid");

    const double f = options.frequencyHz, c = options.soundSpeed, rho = options.density;
    const double omega = 2.0 * kPi * f, k = omega / c, wavelength = c / f;
    const double dx = wavelength / options.cellsPerWavelength;
    const double margin = options.margin > 0.0 ? options.margin : wavelength;
    const size_t patches = surface.points.size();

    SurfaceRadiationResult out;

    // --- the domain ---------------------------------------------------------------------------
    Vec3 bodyLo = surface.points[0], bodyHi = surface.points[0];
    for (const Vec3& p : surface.points) {
        bodyLo = bodyLo.cwiseMin(p);
        bodyHi = bodyHi.cwiseMax(p);
    }
    Vec3 lo = bodyLo - Vec3::Constant(margin), hi = bodyHi + Vec3::Constant(margin);
    for (const auto& [a, b] : options.extraBox) {
        lo = lo.cwiseMin(a.cwiseMin(b));
        hi = hi.cwiseMax(a.cwiseMax(b));
    }
    const double probePad = 2.5 * dx;  // the cubic interpolation stencil inside the domain
    for (const Vec3& p : options.probes) {
        lo = lo.cwiseMin(p - Vec3::Constant(probePad));
        hi = hi.cwiseMax(p + Vec3::Constant(probePad));
    }

    // The rigid plane: along a grid axis it is the grid's face (exact); otherwise staircased.
    int planeAxis = -1;      // axis of an axis-aligned plane
    double planeSign = 0.0;  // +1: the fluid on the side of increasing coordinate
    Vec3 planePoint = Vec3::Zero(), planeNormal = Vec3::UnitZ();
    bool planeStaircase = false;
    if (options.rigidPlane) {
        planePoint = options.rigidPlane->first;
        planeNormal = options.rigidPlane->second.normalized();
        for (int a = 0; a < 3; ++a)
            if (std::abs(planeNormal[a]) > 1.0 - 1e-9) {
                planeAxis = a;
                planeSign = planeNormal[a] > 0.0 ? 1.0 : -1.0;
            }
        planeStaircase = planeAxis < 0;
        for (size_t m = 0; m < patches; ++m)
            if ((surface.points[m] - planePoint).dot(planeNormal) < -0.5 * dx)
                return Fail::failure("patch " + std::to_string(m) + " lies behind the rigid plane");
    }

    Layout grid;
    grid.dx = dx;
    for (int a = 0; a < 3; ++a) {
        double from = lo[a], to = hi[a];
        if (a == planeAxis) {
            const double wall = planePoint[a];
            if (planeSign > 0.0) {
                from = wall;
                to = std::max(to, wall + 3.0 * dx);
            } else {
                to = wall;
                from = std::min(from, wall - 3.0 * dx);
            }
        }
        const int cells = std::max(3, static_cast<int>(std::ceil((to - from) / dx - 1e-9)));
        grid.n[static_cast<size_t>(a)] = cells;
        if (a == planeAxis)
            grid.origin[a] = planeSign > 0.0 ? from : to - cells * dx;
        else
            grid.origin[a] = 0.5 * (from + to) - 0.5 * cells * dx;
    }

    fdtd::GridSpec spec;
    spec.nx = grid.n[0];
    spec.ny = grid.n[1];
    spec.nz = grid.n[2];
    spec.dx = dx;
    spec.pmlCells = options.pmlCells;
    spec.compute = options.compute;
    spec.boundary.fill(fdtd::BoundaryKind::Absorbing);
    if (planeAxis >= 0)
        spec.boundary[static_cast<size_t>(2 * planeAxis + (planeSign > 0.0 ? 0 : 1))] = fdtd::BoundaryKind::Rigid;
    {
        const std::array<int, 3> total = spec.totalCells();
        const double count = static_cast<double>(total[0]) * total[1] * total[2];
        if (count > kMaxCells)
            return Fail::failure(format("the grid would need %.3g cells (%.3g GB) at %.3g cells per wavelength: reduce the margin, the extra boxes "
                                        "or the resolution, or move the probes closer",
                                        count, static_cast<double>(spec.stateBytes()) / 1e9, options.cellsPerWavelength));
    }
    spec.materials = {fdtd::CellMaterial{"air", rho, c, 0.0, false, false}, fdtd::CellMaterial{"rigid body", rho, c, 0.0, true, false}};
    spec.cellMaterial.assign(spec.interiorCells(), 0);
    for (int kk = 0; kk < grid.n[2]; ++kk) {
        if (cancelled())
            return Fail::failure("cancelled");
        for (int j = 0; j < grid.n[1]; ++j)
            for (int i = 0; i < grid.n[0]; ++i) {
                const Vec3 x = grid.centre(i, j, kk);
                const bool solid = (insideBody && insideBody(x)) || (planeStaircase && (x - planePoint).dot(planeNormal) < 0.0);
                if (solid) {
                    spec.cellMaterial[grid.index(i, j, kk)] = 1;
                    ++out.rigidCells;
                }
            }
    }
    const auto fluid = [&](const std::array<int, 3>& cell) { return spec.cellMaterial[grid.index(cell)] == 0; };

    // A whole number of steps per period, within the stability limit.
    const double period = 1.0 / f;
    const int perPeriod = static_cast<int>(std::ceil(period / (kCourantFraction * fdtd::stabilityLimit(dx, c, 3)) - 1e-9));
    spec.dt = period / perPeriod;
    const double theta = omega * spec.dt;

    // --- the sources ------------------------------------------------------------------------------
    // A patch's volume velocity v_n A is shared among the staircase's faces by its projected areas
    // (the share n_a^2 through the faces normal to axis a, on the side n_a points to) and pushed into
    // the air cell on the far side of each such face. A source in the air cell next to a rigid face
    // is, in the scheme, exactly that face moving (its pressure update is the same), so the moving
    // surface is the staircase itself. Where no rigid face lies within two cells along an axis, that
    // share goes to the first air cell along the normal instead.
    std::unordered_map<size_t, int> sourceSlot;  // cell -> source
    std::vector<std::array<int, 3>> sourceCell;
    std::vector<std::complex<double>> sourceQ;
    std::vector<Vec3> sourceNormal;
    std::vector<bool> sourceMixed;
    int dropped = 0, unbacked = 0;
    const auto behindWall = [&](const Vec3& x) { return planeAxis >= 0 && (x - planePoint).dot(planeNormal) < 0.0; };
    const auto inGrid = [&](const std::array<int, 3>& cell) {
        for (size_t a = 0; a < 3; ++a)
            if (cell[a] < 0 || cell[a] >= grid.n[a])
                return false;
        return true;
    };
    const auto solidAt = [&](const std::array<int, 3>& cell) {  // a rigid cell, or beyond a rigid face of the grid
        for (size_t a = 0; a < 3; ++a) {
            if (cell[a] < 0)
                return spec.boundary[2 * a] == fdtd::BoundaryKind::Rigid;
            if (cell[a] >= grid.n[a])
                return spec.boundary[2 * a + 1] == fdtd::BoundaryKind::Rigid;
        }
        return !fluid(cell);
    };
    const auto addSource = [&](const std::array<int, 3>& cell, std::complex<double> q, const Vec3& n) {
        auto [it, inserted] = sourceSlot.try_emplace(grid.index(cell), static_cast<int>(sourceCell.size()));
        if (inserted) {
            sourceCell.push_back(cell);
            sourceQ.push_back({0.0, 0.0});
            sourceNormal.push_back(n);
            sourceMixed.push_back(false);
        }
        const size_t s = static_cast<size_t>(it->second);
        sourceQ[s] += q;
        if (n.dot(sourceNormal[s]) < -0.7)  // more than 135 degrees apart: the two faces of a sheet
            sourceMixed[s] = true;
    };
    for (size_t m = 0; m < patches; ++m) {
        const Vec3 n = surface.normals[m].normalized();
        const Vec3& p = surface.points[m];
        const std::complex<double> q = surface.normalVelocity[m] * surface.areas[m];
        const Vec3 u = (p - grid.origin) / dx;
        const std::array<int, 3> base{static_cast<int>(std::floor(u[0])), static_cast<int>(std::floor(u[1])), static_cast<int>(std::floor(u[2]))};
        double placed = 0.0;  // share of q on staircase faces
        for (int a = 0; a < 3; ++a) {
            const double share = n[a] * n[a];
            if (share < 1e-9)
                continue;
            const int sign = n[a] > 0.0 ? 1 : -1;
            for (const int t : {0, sign, -sign, 2 * sign, -2 * sign}) {
                std::array<int, 3> air = base, wall = base;
                air[static_cast<size_t>(a)] += t;
                wall[static_cast<size_t>(a)] += t - sign;
                if (inGrid(air) && fluid(air) && solidAt(wall)) {
                    addSource(air, q * share, n);
                    placed += share;
                    break;
                }
            }
        }
        if (placed > 1.0 - 1e-9)
            continue;
        // The rest: the first air cell along the normal.
        std::array<int, 3> cell{};
        bool found = false;
        for (int step = 0; step <= 8 && !found; ++step)
            found = grid.cellOf(p + 0.25 * step * dx * n, cell) && fluid(cell);
        if (!found) {
            if (placed == 0.0)
                ++dropped;
            continue;
        }
        if (placed == 0.0) {
            bool backed = false;
            for (int step = 0; step <= 6 && !backed; ++step) {
                const Vec3 x = p - 0.25 * step * dx * n;
                std::array<int, 3> behind{};
                backed = behindWall(x) || (grid.cellOf(x, behind) && !fluid(behind));
            }
            if (!backed)
                ++unbacked;
        }
        addSource(cell, q * (1.0 - placed), n);
    }
    if (sourceCell.empty())
        return Fail::failure("no patch has an air cell next to it: the surface lies inside the body or outside the grid");
    out.sourceCells = static_cast<int>(sourceCell.size());

    if (cancelled())
        return Fail::failure("cancelled");
    auto created = fdtd::FdtdSolver::create(spec);
    if (!created)
        return Fail::failure(created.message());
    fdtd::FdtdSolver& solver = *created.value();
    // The trapezoidal integral of the tone gives the volume velocity at the half steps times
    // (theta/2) cot(theta/2); the strength is divided by it, so the grid receives v_n A.
    const double trapezoid = 0.5 * theta / std::tan(0.5 * theta);
    for (size_t s = 0; s < sourceCell.size(); ++s) {
        const std::complex<double> q = sourceQ[s];
        if (std::abs(q) == 0.0)
            continue;
        fdtd::GridSource g;
        g.i = sourceCell[s][0];
        g.j = sourceCell[s][1];
        g.k = sourceCell[s][2];
        g.strength = omega * std::abs(q) / trapezoid;  // dQ/dt = j w Q
        g.waveform.kind = fdtd::WaveformKind::Continuous;
        g.waveform.frequencyHz = f;
        g.waveform.phase = std::arg(q) + 0.5 * kPi;
        g.waveform.rampCycles = kRampCycles;
        solver.addSource(g);
    }

    // --- what is analysed: the source cells, the probes' stencils, the box faces -------------------
    std::vector<int> slotOf(spec.interiorCells(), -1);
    std::vector<std::array<int, 3>> slotCell;
    const auto slot = [&](const std::array<int, 3>& cell) {
        int& s = slotOf[grid.index(cell)];
        if (s < 0) {
            s = static_cast<int>(slotCell.size());
            slotCell.push_back(cell);
        }
        return s;
    };
    std::vector<int> sourceSample(sourceCell.size());
    for (size_t s = 0; s < sourceCell.size(); ++s)
        sourceSample[s] = slot(sourceCell[s]);

    // Probes: tricubic Lagrange interpolation of the cell-centre amplitudes (error of order
    // (k dx)^4), the field continued evenly through a rigid face of the grid (the scheme's own
    // mirror); trilinear over the air cells where the cubic stencil meets the body or the
    // absorbing layers.
    struct Stencil {
        std::vector<std::pair<int, double>> taps;  // slot, weight
        bool cubic = false;
    };
    std::vector<Stencil> probeStencil(options.probes.size());
    int probesInSolid = 0, probesOutside = 0, probesLinear = 0;
    const auto mirrored = [&](int a, int index) {  // the cell index, reflected through a rigid face; -1 outside
        const int n = grid.n[static_cast<size_t>(a)];
        if (index < 0 && spec.boundary[static_cast<size_t>(2 * a)] == fdtd::BoundaryKind::Rigid)
            index = -1 - index;
        if (index >= n && spec.boundary[static_cast<size_t>(2 * a + 1)] == fdtd::BoundaryKind::Rigid)
            index = 2 * n - 1 - index;
        return index >= 0 && index < n ? index : -1;
    };
    for (size_t q = 0; q < options.probes.size(); ++q) {
        Stencil& stencil = probeStencil[q];
        if (behindWall(options.probes[q])) {
            ++probesOutside;  // not mirrored into the air: there is no air there
            continue;
        }
        const Vec3 u = (options.probes[q] - grid.origin) / dx - Vec3::Constant(0.5);
        const std::array<int, 3> base{static_cast<int>(std::floor(u[0])), static_cast<int>(std::floor(u[1])), static_cast<int>(std::floor(u[2]))};
        const Vec3 t(u[0] - base[0], u[1] - base[1], u[2] - base[2]);
        // Cubic: nodes base - 1 .. base + 2 along each axis.
        std::array<std::array<double, 4>, 3> lagrange{};
        for (int a = 0; a < 3; ++a) {
            const double x = t[a];
            lagrange[static_cast<size_t>(a)] = {-x * (x - 1.0) * (x - 2.0) / 6.0, (x + 1.0) * (x - 1.0) * (x - 2.0) / 2.0,
                                                -(x + 1.0) * x * (x - 2.0) / 2.0, (x + 1.0) * x * (x - 1.0) / 6.0};
        }
        bool cubic = true;
        std::vector<std::pair<std::array<int, 3>, double>> taps;
        for (int c3 = 0; c3 < 64 && cubic; ++c3) {
            const std::array<int, 3> offset{c3 % 4, (c3 / 4) % 4, c3 / 16};
            std::array<int, 3> cell{};
            double w = 1.0;
            for (int a = 0; a < 3; ++a) {
                cell[static_cast<size_t>(a)] = mirrored(a, base[static_cast<size_t>(a)] - 1 + offset[static_cast<size_t>(a)]);
                w *= lagrange[static_cast<size_t>(a)][static_cast<size_t>(offset[static_cast<size_t>(a)])];
                cubic = cubic && cell[static_cast<size_t>(a)] >= 0;
            }
            cubic = cubic && fluid(cell);
            taps.push_back({cell, w});
        }
        if (cubic) {
            for (const auto& [cell, w] : taps)
                stencil.taps.push_back({slot(cell), w});
            stencil.cubic = true;
            continue;
        }
        double total = 0.0;
        for (int corner = 0; corner < 8; ++corner) {
            std::array<int, 3> cell{};
            double w = 1.0;
            bool inside = true;
            for (int a = 0; a < 3; ++a) {
                const int up = (corner >> a) & 1;
                cell[static_cast<size_t>(a)] = mirrored(a, base[static_cast<size_t>(a)] + up);
                w *= up ? t[a] : 1.0 - t[a];
                inside = inside && cell[static_cast<size_t>(a)] >= 0;
            }
            // Next to a rigid cell the pressure is continued from the air side.
            if (!inside || !fluid(cell) || w <= 0.0)
                continue;
            stencil.taps.push_back({slot(cell), w});
            total += w;
        }
        if (total <= 0.0) {
            stencil.taps.clear();
            if (planeStaircase && (options.probes[q] - planePoint).dot(planeNormal) < 0.0)
                ++probesOutside;
            else
                ++probesInSolid;
            continue;
        }
        ++probesLinear;
        for (auto& tap : stencil.taps)
            tap.second /= total;
    }

    // The closed box of cell faces around the body and its sources: two cells clear of them, one
    // cell inside the absorbing layers, or on a rigid face of the grid (no flux through it).
    std::array<int, 3> boxLo{}, boxHi{};  // faces: box cells are [boxLo, boxHi)
    bool boxOk = true;
    {
        std::array<int, 3> cellLo = sourceCell[0], cellHi = sourceCell[0];
        const auto include = [&](const std::array<int, 3>& cell) {
            for (size_t a = 0; a < 3; ++a) {
                cellLo[a] = std::min(cellLo[a], cell[a]);
                cellHi[a] = std::max(cellHi[a], cell[a]);
            }
        };
        for (const auto& cell : sourceCell)
            include(cell);
        for (const Vec3& p : surface.points) {
            std::array<int, 3> cell{};
            const Vec3 u = (p - grid.origin) / dx;
            for (size_t a = 0; a < 3; ++a)
                cell[a] = std::clamp(static_cast<int>(std::floor(u[static_cast<int>(a)])), 0, grid.n[a] - 1);
            include(cell);
        }
        for (size_t a = 0; a < 3; ++a) {
            const bool rigidLo = spec.boundary[2 * a] == fdtd::BoundaryKind::Rigid, rigidHi = spec.boundary[2 * a + 1] == fdtd::BoundaryKind::Rigid;
            boxLo[a] = std::max(cellLo[a] - 2, rigidLo ? 0 : 1);
            boxHi[a] = std::min(cellHi[a] + 3, rigidHi ? grid.n[a] : grid.n[a] - 1);
            boxOk = boxOk && boxLo[a] <= cellLo[a] && boxHi[a] >= cellHi[a] + 1;
        }
    }
    struct BoxFace {
        int lower, upper;  // slots of the cells below and above the face along `axis`
        double outward;    // +1 when the outward normal is along +axis
    };
    std::vector<BoxFace> boxFaces;
    if (boxOk) {
        for (int a = 0; a < 3; ++a) {
            const int b = (a + 1) % 3, cAxis = (a + 2) % 3;
            for (int side = 0; side < 2; ++side) {
                const int face = side == 0 ? boxLo[static_cast<size_t>(a)] : boxHi[static_cast<size_t>(a)];
                if (face == 0 || face == grid.n[static_cast<size_t>(a)])
                    continue;  // the rigid face of the grid
                for (int u = boxLo[static_cast<size_t>(b)]; u < boxHi[static_cast<size_t>(b)]; ++u)
                    for (int v = boxLo[static_cast<size_t>(cAxis)]; v < boxHi[static_cast<size_t>(cAxis)]; ++v) {
                        std::array<int, 3> below{}, above{};
                        below[static_cast<size_t>(a)] = face - 1;
                        above[static_cast<size_t>(a)] = face;
                        below[static_cast<size_t>(b)] = above[static_cast<size_t>(b)] = u;
                        below[static_cast<size_t>(cAxis)] = above[static_cast<size_t>(cAxis)] = v;
                        if (!fluid(below) || !fluid(above))
                            continue;  // a rigid cell: no motion through the face
                        boxFaces.push_back({slot(below), slot(above), side == 0 ? -1.0 : 1.0});
                    }
            }
        }
    }

    // --- run: settle, then two analysis windows of whole periods -------------------------------
    const double diagonal = dx * std::sqrt(static_cast<double>(grid.n[0]) * grid.n[0] + static_cast<double>(grid.n[1]) * grid.n[1] +
                                           static_cast<double>(grid.n[2]) * grid.n[2]);
    const int settle = options.settlePeriods > 0 ? std::max(options.settlePeriods, static_cast<int>(kRampCycles) + 1)
                                                 : static_cast<int>(kRampCycles) + static_cast<int>(std::ceil(2.0 * diagonal / wavelength)) + 2;
    const long windowSteps = static_cast<long>(kWindowPeriods) * perPeriod;
    const long settleSteps = static_cast<long>(settle) * perPeriod;
    const long total = settleSteps + 2 * windowSteps;
    std::vector<std::complex<double>> kernel(static_cast<size_t>(perPeriod));
    for (int n = 0; n < perPeriod; ++n)
        kernel[static_cast<size_t>(n)] = std::polar(2.0 / static_cast<double>(windowSteps), -2.0 * kPi * n / perPeriod);
    std::vector<std::complex<double>> windowA(slotCell.size()), windowB(slotCell.size());
    const long reportEvery = std::max<long>(1, total / 20);
    for (long n = 1; n <= total; ++n) {
        if (cancelled())
            return Fail::failure("cancelled");
        if (context && n % reportEvery == 0)
            context->reportProgress(static_cast<double>(n) / static_cast<double>(total), "time stepping");
        solver.step();  // pressure now at time n dt
        if (n <= settleSteps)
            continue;
        auto& acc = n <= settleSteps + windowSteps ? windowA : windowB;
        const std::complex<double> w = kernel[static_cast<size_t>(n % perPeriod)];
        for (size_t s = 0; s < slotCell.size(); ++s)
            acc[s] += solver.pressure(slotCell[s][0], slotCell[s][1], slotCell[s][2]) * w;
    }
    if (!solver.finite())
        return Fail::failure("the calculation did not stay finite");

    // --- results -----------------------------------------------------------------------------
    // Face velocity from the scheme's momentum equation, v(n + 1/2) - v(n - 1/2) = -(dt / rho dx) (p_up - p_down)(n):
    // V 2j sin(theta / 2) = -(dt / rho dx) (P_up - P_down).
    const double faceFactor = spec.dt / (2.0 * rho * dx * std::sin(0.5 * theta));
    const auto boxPower = [&](const std::vector<std::complex<double>>& p) {
        double power = 0.0;
        for (const BoxFace& face : boxFaces) {
            const std::complex<double> lower = p[static_cast<size_t>(face.lower)], upper = p[static_cast<size_t>(face.upper)];
            const std::complex<double> velocity = std::complex<double>(0.0, faceFactor) * (upper - lower);  // along +axis
            power += 0.5 * std::real(0.5 * (lower + upper) * std::conj(face.outward * velocity));
        }
        return power * dx * dx;
    };
    const auto patchPower = [&](const std::vector<std::complex<double>>& p) {
        double power = 0.0;
        for (size_t s = 0; s < sourceCell.size(); ++s)
            power += 0.5 * std::real(p[static_cast<size_t>(sourceSample[s])] * std::conj(sourceQ[s]));
        return power;
    };
    const auto probes = [&](const std::vector<std::complex<double>>& p) {
        std::vector<std::complex<double>> values(options.probes.size());
        for (size_t q = 0; q < options.probes.size(); ++q)
            for (const auto& [s, w] : probeStencil[q].taps)
                values[q] += w * p[static_cast<size_t>(s)];
        return values;
    };
    out.probePressure = probes(windowB);
    out.surfacePower = patchPower(windowB);
    out.radiatedPower = boxOk ? boxPower(windowB) : std::numeric_limits<double>::quiet_NaN();
    {
        const std::vector<std::complex<double>> before = probes(windowA);
        double largest = 0.0, change = 0.0;
        for (size_t q = 0; q < before.size(); ++q) {
            largest = std::max(largest, std::abs(out.probePressure[q]));
            change = std::max(change, std::abs(out.probePressure[q] - before[q]));
        }
        out.steadiness = largest > 0.0 ? change / largest : 0.0;
        const double previous = patchPower(windowA);
        if (std::abs(out.surfacePower) > 0.0)
            out.steadiness = std::max(out.steadiness, std::abs(out.surfacePower - previous) / std::abs(out.surfacePower));
    }
    out.dx = dx;
    out.dt = spec.dt;
    out.steps = static_cast<int>(total);
    out.cells = grid.n;
    out.origin = grid.origin;

    const double courant = c * spec.dt / dx;
    const double dispersion = 1.0 - fdtd::axialPhaseVelocityRatio(options.cellsPerWavelength, courant);
    out.fidelity = format("acoustic FDTD (second-order staggered grid, %s) in the steady state at %.3g cells per wavelength (dx = %.3g mm, "
                          "phase-velocity error %.2g %% along an axis); the body in steps of one cell (an error of the first order in dx "
                          "over its radius of curvature); the surface's volume velocity driven through the staircase's faces",
                          "fdtd::FdtdSolver", options.cellsPerWavelength, dx * 1e3, 100.0 * dispersion);
    out.assumptions = {
        format("linear acoustics in air at rest without losses: density %.4g kg/m^3, speed of sound %.5g m/s, %.6g Hz (ka of a body of the "
               "surface's size: %.3g)",
               rho, c, f, 0.5 * k * (bodyHi - bodyLo).norm()),
        "the body is rigid apart from the prescribed normal velocity; the air does not act back on the structure (one-way)",
        format("the body is the set of cells whose centres insideBody marks (%d cells of %.3g mm): its surface in steps of one cell", out.rigidCells,
               dx * 1e3),
        "each patch's volume velocity v_n A is shared among the staircase faces next to it by its projected areas (n_a^2 through the faces "
        "normal to axis a) and injected into the air cell across each: in the scheme that is the face moving",
        format("open space: perfectly matched absorbing layers of %d cells on the open faces of a %d x %d x %d grid", options.pmlCells, grid.n[0],
               grid.n[1], grid.n[2]),
        format("steady state: complex amplitudes from a lock-in over the last %d whole periods (%d steps per period) after %d periods, "
               "the four-period switch-on ramp included",
               kWindowPeriods, perPeriod, settle),
        format("the tone's strength is divided by the trapezoidal integration's factor (theta/2) cot(theta/2) = %.6f (theta = w dt = %.4f), so "
               "the volume velocity the grid receives at the half steps is v_n A exactly",
               trapezoid, theta),
        format("the switch-on ramp leaves a constant volume flow of Re(v_n A) / (4 N^2 - 1) = 1/%.0f of each source's amplitude (N = %.0f ramp "
               "periods); the lock-in over whole periods of a whole number of steps rejects it, and every harmonic, exactly",
               4.0 * kRampCycles * kRampCycles - 1.0, kRampCycles),
    };
    if (options.rigidPlane)
        out.assumptions.push_back(planeAxis >= 0 ? "a perfectly rigid plane wall, the grid's own face (exact)"
                                                 : "a perfectly rigid plane wall, not along a grid axis: staircased in steps of one cell");

    if (options.cellsPerWavelength < 10.0)
        out.warnings.push_back(format("%.3g cells per wavelength is coarse: the phase-velocity error is %.2g %%; 10 or more are recommended",
                                      options.cellsPerWavelength, 100.0 * dispersion));
    if (dropped > 0)
        out.warnings.push_back(format("%d of %zu patches have no air cell within two cells along their normal and radiate nothing", dropped, patches));
    if (unbacked > 0)
        out.warnings.push_back(format("%d of %zu patches have no rigid cell within 1.5 cells behind them: the body is thinner than a cell there or "
                                      "insideBody does not match the surface, so the patch's volume velocity is not held by a wall",
                                      unbacked, patches));
    const int mixed = static_cast<int>(std::count(sourceMixed.begin(), sourceMixed.end(), true));
    if (mixed > 0)
        out.warnings.push_back(format("%d cells receive patches of opposite orientation: the two faces of the body are within one cell of each other "
                                      "there and their sources partly cancel; make the body at least one cell (%.3g mm) thick",
                                      mixed, dx * 1e3));
    if (!surface.points.empty() && insideBody && out.rigidCells == 0)
        out.warnings.push_back(format("the body occupies no cell at %.3g mm: nothing blocks the air between its faces", dx * 1e3));
    if (probesInSolid > 0)
        out.warnings.push_back(format("%d probes lie inside the body (no air cell around them): their pressure is zero", probesInSolid));
    if (probesLinear > 0)
        out.warnings.push_back(format("%d probes are within two cells of the body or of the absorbing layers: interpolated linearly between the "
                                      "air cells around them (amplitude error up to 1 - cos(k dx / 2) = %.2g %%)",
                                      probesLinear, 100.0 * (1.0 - std::cos(0.5 * k * dx))));
    if (probesOutside > 0)
        out.warnings.push_back(format("%d probes lie behind the rigid plane: their pressure is zero", probesOutside));
    if (!boxOk)
        out.warnings.push_back("no closed box of faces fits between the sources and the absorbing layers: radiatedPower is not available (NaN); "
                               "increase the margin");
    if (out.steadiness > kSteadyLimit)
        out.warnings.push_back(format("not steady: the result changed by %.2g %% between the last two analysis windows; increase settlePeriods",
                                      100.0 * out.steadiness));
    return out;
}

}  // namespace resonant::coupling
