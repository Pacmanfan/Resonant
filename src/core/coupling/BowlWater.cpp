#include "coupling/BowlWater.h"

#include "simulation/JobPart.h"

#include <Eigen/Sparse>
#include <Eigen/SparseCholesky>

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>

namespace resonant::coupling {

using json = nlohmann::json;
using Complex = std::complex<double>;

namespace {

constexpr double kPi = 3.14159265358979323846;

json quantity(double value, const char* unit) { return {{"value", value}, {"unit", unit}}; }

double depthFactor(double k, double depth) { return depth > 0.0 ? std::tanh(k * depth) : 1.0; }

// French's added-mass relation as Terwagne and Bush (2011, eq. 4) quote it, with their alpha ~ 1.25.
constexpr double kFrenchAlpha = 1.25;
// Terwagne and Bush (2011): the measured onset of edge-induced Faraday waves in water-filled bowls,
// Gamma_F = 3.5e-4 f^(5/3) (their figure 9; f in Hz, inferred: it gives Gamma_F = 2.2 at 188 Hz, inside
// the onset range 1.8 to 2.8 of their figure 7).
constexpr double kFaradayFitPrefactor = 3.5e-4;

}  // namespace

// --- the water ----------------------------------------------------------------------------------

Status WaterProperties::validate() const
{
    if (!(density > 0.0) || !(surfaceTension >= 0.0) || !(kinematicViscosity > 0.0) || !(gravity > 0.0))
        return Status::failure("the liquid needs a positive density, viscosity and gravity and a surface tension that is not negative");
    if (surface != "clean" && surface != "inextensible")
        return Status::failure("the liquid's surface is 'clean' or 'inextensible' (a fully contaminated surface)");
    return Status::success();
}

double surfaceWaveFrequency(const WaterProperties& w, double k, double depth)
{
    return std::sqrt((w.gravity * k + w.surfaceTension * k * k * k / w.density) * depthFactor(k, depth));
}

double surfaceWaveNumber(const WaterProperties& w, double omega, double depth)
{
    // omega(k) increases with k: bisection on log k, then Newton.
    double lo = std::log(1e-9), hi = std::log(1e9);
    for (int i = 0; i < 200; ++i) {
        const double mid = 0.5 * (lo + hi);
        (surfaceWaveFrequency(w, std::exp(mid), depth) < omega ? lo : hi) = mid;
    }
    double k = std::exp(0.5 * (lo + hi));
    for (int i = 0; i < 20; ++i) {
        const double h = 1e-7 * k;
        const double f = surfaceWaveFrequency(w, k, depth) - omega;
        const double d = (surfaceWaveFrequency(w, k + h, depth) - surfaceWaveFrequency(w, k - h, depth)) / (2 * h);
        if (!(d > 0.0))
            break;
        const double step = f / d;
        k -= step;
        if (std::abs(step) < 1e-15 * k)
            break;
    }
    return k;
}

double surfaceWaveGroupVelocity(const WaterProperties& w, double k, double depth)
{
    const double h = 1e-6 * k;
    return (surfaceWaveFrequency(w, k + h, depth) - surfaceWaveFrequency(w, k - h, depth)) / (2 * h);
}

Result<ViscousSurfaceWave> viscousSurfaceWave(const WaterProperties& w, double k, const std::string& surface)
{
    using R = Result<ViscousSurfaceWave>;
    if (!(k > 0.0))
        return R::failure("a surface wave needs a positive wavenumber");
    if (surface != "clean" && surface != "inextensible")
        return R::failure("the surface is 'clean' or 'inextensible'");
    const double nu = w.kinematicViscosity, w0 = surfaceWaveFrequency(w, k);
    const auto m = [&](Complex s) { return std::sqrt(Complex(k * k) + s / nu); };
    const auto f = [&](Complex s) {
        if (surface == "clean") {
            const Complex a = s + 2.0 * nu * k * k;
            return a * a + w0 * w0 - 4.0 * nu * nu * k * k * k * m(s);
        }
        return s * s + w0 * w0 * (1.0 - k / m(s));
    };
    Complex s = surface == "clean" ? Complex(-2.0 * nu * k * k, w0)
                                   : Complex(0.0, w0) - Complex(1.0, 1.0) * (k * std::sqrt(nu * w0) / (2.0 * std::sqrt(2.0)));
    bool converged = false;
    for (int i = 0; i < 100; ++i) {
        const Complex h = 1e-7 * std::abs(s);
        const Complex d = (f(s + h) - f(s - h)) / (2.0 * h);
        if (std::abs(d) == 0.0)
            break;
        const Complex step = f(s) / d;
        s -= step;
        if (std::abs(step) < 1e-14 * std::abs(s)) {
            converged = true;
            break;
        }
    }
    if (!converged || !(s.imag() > 0.0) || !(s.real() < 0.0) || !(-s.real() < s.imag()))
        return R::failure("no damped oscillating surface wave at this wavenumber: it is overdamped (its damping not below its frequency), or "
                          "the root was not found");
    ViscousSurfaceWave out;
    out.s = s;
    out.damping = -s.real();
    out.frequency = s.imag();
    return out;
}

double pistonWaveFactor(double k, double depth)
{
    if (!(depth > 0.0))
        return 2.0;
    const double x = 2.0 * k * depth;
    if (x > 40.0)
        return 2.0;
    return 2.0 * (std::cosh(x) - 1.0) / (std::sinh(x) + x);
}

Complex besselJ(int n, Complex z)
{
    if (n < 0)
        return (n % 2 == 0 ? 1.0 : -1.0) * besselJ(-n, z);
    const double az = std::abs(z);
    if (az < 1e-300)
        return n == 0 ? 1.0 : 0.0;
    if (az <= 25.0) {
        // Miller: J_{k-1} = (2k / z) J_k - J_{k+1} downwards from far above, normalized by
        // J_0 + 2 (J_2 + J_4 + ...) = 1, which holds for complex z.
        const int top = 2 * ((n + 2 * static_cast<int>(az) + 40) / 2);
        Complex jp1 = 0.0, j = 1e-30, sum = 0.0, at = 0.0;
        for (int k = top; k >= 1; --k) {
            if (k == n)
                at = j;
            if (k % 2 == 0)
                sum += 2.0 * j;
            const Complex jm1 = (2.0 * k / z) * j - jp1;
            jp1 = j;
            j = jm1;
            if (std::abs(j) > 1e200) {
                j *= 1e-200;
                jp1 *= 1e-200;
                sum *= 1e-200;
                at *= 1e-200;
            }
        }
        if (n == 0)
            at = j;
        sum += j;
        return at / sum;
    }
    // Hankel's expansions: H^(1,2)_n(z) ~ sqrt(2 / (pi z)) e^{+-i chi} sum_k (+-i)^k a_k / z^k.
    const Complex chi = z - (0.5 * n + 0.25) * kPi;
    const Complex front = std::sqrt(2.0 / (kPi * z));
    Complex p1 = 0.0, p2 = 0.0, term = 1.0;
    const double mu = 4.0 * n * n;
    double previous = 1e300;
    for (int k = 0; k < 40; ++k) {
        if (k > 0) {
            const double odd = 2.0 * k - 1.0;
            term *= (mu - odd * odd) / (8.0 * k) / z;
        }
        const double size = std::abs(term);
        if (size > previous)
            break;  // the asymptotic series has turned
        Complex ik = 1.0;
        for (int i = 0; i < k % 4; ++i)
            ik *= Complex(0.0, 1.0);
        p1 += ik * term;
        p2 += std::conj(ik) * term;
        previous = size;
        if (size < 1e-17)
            break;
    }
    const Complex i(0.0, 1.0);
    return 0.5 * front * (std::exp(i * chi) * p1 + std::exp(-i * chi) * p2);
}

// --- the potential flow --------------------------------------------------------------------------

Result<PotentialFlow> solveWaterPotential(const WaterSection& sec, double density, int along, int radial)
{
    using R = Result<PotentialFlow>;
    const auto& wall = sec.wall;
    if (wall.size() < 2 || sec.normal.size() != wall.size())
        return R::failure("the water's section needs two or more wall points, each with its normal motion");
    if (sec.harmonic < 1)
        return R::failure("the water's potential flow is computed for a harmonic n >= 1 around the axis");
    if (along < 4 || radial < 2 || !(density > 0.0))
        return R::failure("the water's mesh needs 4 or more elements along the wall, 2 or more across, and a positive density");
    if (std::abs(wall.front()[0]) > 1e-12)
        return R::failure("the water's wall starts on the axis (r = 0)");
    const double h = wall.back()[1];
    for (const auto& p : wall)
        if (p[1] > h + 1e-12 || p[0] < 0.0)
            return R::failure("the water's wall ends at the waterline, its highest point, and keeps r >= 0");
    // Seen from the free surface's centre the wall turns steadily from the axis to the waterline.
    double previous = -1.0;
    std::vector<double> cum(wall.size(), 0.0);
    for (size_t i = 0; i < wall.size(); ++i) {
        if (i > 0) {
            cum[i] = cum[i - 1] + std::hypot(wall[i][0] - wall[i - 1][0], wall[i][1] - wall[i - 1][1]);
            if (!(cum[i] > cum[i - 1]))
                return R::failure("two consecutive points of the water's wall coincide");
        }
        const double angle = std::atan2(wall[i][0], h - wall[i][1]);
        if (i > 0 && !(angle > previous))
            return R::failure("the water's section must be seen whole from the centre of its surface (a bowl that does not overhang)");
        previous = angle;
    }
    const double length = cum.back();
    const auto atArc = [&](double s, double& r, double& z, double& w) {
        size_t seg = 0;
        while (seg + 2 < wall.size() && cum[seg + 1] < s)
            ++seg;
        const double t = std::clamp((s - cum[seg]) / (cum[seg + 1] - cum[seg]), 0.0, 1.0);
        r = wall[seg][0] + t * (wall[seg + 1][0] - wall[seg][0]);
        z = wall[seg][1] + t * (wall[seg + 1][1] - wall[seg][1]);
        w = sec.normal[seg] + t * (sec.normal[seg + 1] - sec.normal[seg]);
    };
    // Nodes: 0 the centre of the free surface; (i, j), i = 1..radial out from it, j = 0..along along the wall.
    const auto id = [&](int i, int j) { return i == 0 ? 0 : 1 + (i - 1) * (along + 1) + j; };
    const int count = 1 + radial * (along + 1);
    std::vector<std::array<double, 2>> x(static_cast<size_t>(count));
    std::vector<double> wallR(static_cast<size_t>(along + 1)), wallZ(static_cast<size_t>(along + 1)), wallW(static_cast<size_t>(along + 1));
    x[0] = {0.0, h};
    for (int j = 0; j <= along; ++j)
        atArc(length * j / along, wallR[size_t(j)], wallZ[size_t(j)], wallW[size_t(j)]);
    for (int i = 1; i <= radial; ++i)
        for (int j = 0; j <= along; ++j) {
            const double f = double(i) / radial;
            x[size_t(id(i, j))] = {f * wallR[size_t(j)], h + f * (wallZ[size_t(j)] - h)};
        }
    // Fixed: the centre, the free surface (j = along) and the axis (j = 0, r = 0, where cos n theta has no value).
    std::vector<int> index(static_cast<size_t>(count), -1);
    int free = 0;
    for (int i = 1; i <= radial; ++i)
        for (int j = 1; j < along; ++j)
            index[size_t(id(i, j))] = free++;
    const double n2 = double(sec.harmonic) * sec.harmonic;
    std::vector<Eigen::Triplet<double>> triplets;
    Eigen::VectorXd load = Eigen::VectorXd::Zero(free);
    const double g[3] = {-std::sqrt(0.6), 0.0, std::sqrt(0.6)}, gw[3] = {5.0 / 9.0, 8.0 / 9.0, 5.0 / 9.0};
    for (int i = 0; i < radial; ++i)
        for (int j = 0; j < along; ++j) {
            const int nodes[4] = {id(i, j), id(i + 1, j), id(i + 1, j + 1), id(i, j + 1)};
            double ke[4][4] = {};
            for (int a = 0; a < 3; ++a)
                for (int b = 0; b < 3; ++b) {
                    const double xi = g[a], eta = g[b];
                    const double N[4] = {0.25 * (1 - xi) * (1 - eta), 0.25 * (1 + xi) * (1 - eta), 0.25 * (1 + xi) * (1 + eta),
                                         0.25 * (1 - xi) * (1 + eta)};
                    const double dxi[4] = {-0.25 * (1 - eta), 0.25 * (1 - eta), 0.25 * (1 + eta), -0.25 * (1 + eta)};
                    const double deta[4] = {-0.25 * (1 - xi), -0.25 * (1 + xi), 0.25 * (1 + xi), 0.25 * (1 - xi)};
                    double J[2][2] = {}, r = 0.0;
                    for (int q = 0; q < 4; ++q) {
                        const auto& p = x[size_t(nodes[q])];
                        J[0][0] += dxi[q] * p[0];
                        J[0][1] += dxi[q] * p[1];
                        J[1][0] += deta[q] * p[0];
                        J[1][1] += deta[q] * p[1];
                        r += N[q] * p[0];
                    }
                    const double det = J[0][0] * J[1][1] - J[0][1] * J[1][0];
                    if (std::abs(det) < 1e-300 || !(r > 0.0))
                        continue;
                    double dr[4], dz[4];
                    for (int q = 0; q < 4; ++q) {
                        dr[q] = (J[1][1] * dxi[q] - J[0][1] * deta[q]) / det;
                        dz[q] = (-J[1][0] * dxi[q] + J[0][0] * deta[q]) / det;
                    }
                    const double weight = kPi * r * std::abs(det) * gw[a] * gw[b];
                    for (int p = 0; p < 4; ++p)
                        for (int q = 0; q < 4; ++q)
                            ke[p][q] += weight * (dr[p] * dr[q] + dz[p] * dz[q] + n2 * N[p] * N[q] / (r * r));
                }
            for (int p = 0; p < 4; ++p) {
                const int ip = index[size_t(nodes[p])];
                if (ip < 0)
                    continue;
                for (int q = 0; q < 4; ++q) {
                    const int iq = index[size_t(nodes[q])];
                    if (iq >= 0 && ke[p][q] != 0.0)
                        triplets.emplace_back(ip, iq, ke[p][q]);
                }
            }
        }
    // The wall's normal motion: pi * the integral of w N r dl along the outer edge (i = radial).
    for (int j = 0; j < along; ++j) {
        const int a = id(radial, j), b = id(radial, j + 1);
        const double dl = std::hypot(x[size_t(b)][0] - x[size_t(a)][0], x[size_t(b)][1] - x[size_t(a)][1]);
        for (int q = 0; q < 3; ++q) {
            const double t = 0.5 * (1.0 + g[q]);
            const double r = x[size_t(a)][0] + t * (x[size_t(b)][0] - x[size_t(a)][0]);
            const double w = wallW[size_t(j)] + t * (wallW[size_t(j + 1)] - wallW[size_t(j)]);
            const double c = kPi * w * r * dl * 0.5 * gw[q];
            if (index[size_t(a)] >= 0)
                load(index[size_t(a)]) += c * (1.0 - t);
            if (index[size_t(b)] >= 0)
                load(index[size_t(b)]) += c * t;
        }
    }
    Eigen::SparseMatrix<double> K(free, free);
    K.setFromTriplets(triplets.begin(), triplets.end());
    Eigen::SimplicialLDLT<Eigen::SparseMatrix<double>> solver(K);
    if (solver.info() != Eigen::Success)
        return R::failure("the water's potential flow could not be factorized");
    const Eigen::VectorXd phi = solver.solve(load);
    PotentialFlow out;
    out.addedMass = density * load.dot(phi);
    out.nodes = count;
    for (int j = 0; j <= along; ++j) {
        const int k = index[size_t(id(radial, j))];
        out.arc.push_back(length * j / along);
        out.point.push_back(x[size_t(id(radial, j))]);
        out.potential.push_back(k >= 0 ? phi(k) : 0.0);
    }
    for (int j = 0; j <= along; ++j) {
        const int a = std::max(0, j - 1), b = std::min(along, j + 1);
        out.tangentialDerivative.push_back((out.potential[size_t(b)] - out.potential[size_t(a)]) / (out.arc[size_t(b)] - out.arc[size_t(a)]));
    }
    return out;
}

// --- the water in the bowl ----------------------------------------------------------------------

Status BowlWaterSettings::validate() const
{
    if (!(fillDepth > 0.0))
        return Status::failure("the water needs a positive fill depth");
    if (Status s = water.validate(); !s)
        return s;
    if (harmonic < 2)
        return Status::failure("the driven singing mode is an (n, 0) mode with n >= 2");
    if (!(rimAmplitude >= 0.0))
        return Status::failure("the rim's amplitude is not negative");
    if (!(steepnessLimit > 0.0) || steepnessLimit > 1.0)
        return Status::failure("the waves' steepness limit k A is between 0 and 1");
    if (potentialAlong < 8 || potentialRadial < 4)
        return Status::failure("the water's mesh needs 8 or more elements along the wall and 4 or more across");
    return Status::success();
}

namespace {

// The cos n (theta - theta0) amplitudes of one ring of the inner face's nodes.
struct Ring {
    double u = 0.0, r = 0.0, z = 0.0;
    double normal = 0.0, radial = 0.0, meridional = 0.0, circumferential = 0.0;
};

std::vector<Ring> ringsOf(const mechanics::LayeredBody& body, const mechanics::LayeredMesh& mesh, const Eigen::VectorXd& shape, int n)
{
    const auto& model = mesh.structure;
    std::map<long long, std::vector<int>> rows;
    for (int node : mesh.layerFaceNodes.front()[0])
        rows[std::llround(mesh.nodeParameter[size_t(node)][0] * 1e9)].push_back(node);
    // The mode's orientation from the rim.
    double c = 0.0, s = 0.0;
    for (int node : rows.rbegin()->second) {
        const auto& uv = mesh.nodeParameter[size_t(node)];
        Vec3 p, nrm, t;
        body.surface.evaluate(uv[0], uv[1], p, nrm, t);
        const Vec3 x = model.nodes[size_t(node)];
        const double theta = std::atan2(x.y(), x.x());
        const double w = model.translation(shape, size_t(node)).dot(nrm);
        c += w * std::cos(n * theta);
        s += w * std::sin(n * theta);
    }
    const double theta0 = std::atan2(s, c) / n;
    std::vector<Ring> out;
    for (const auto& [key, nodes] : rows) {
        Ring ring;
        ring.u = double(key) * 1e-9;
        Vec3 p, nrm, t;
        body.surface.evaluate(ring.u, 0.0, p, nrm, t);
        ring.r = std::hypot(p.x(), p.y());
        ring.z = p.z();
        if (ring.r < 1e-12 || nodes.size() < 4) {
            out.push_back(ring);  // the pole: no cos n theta motion for n >= 2
            continue;
        }
        const double scale = 2.0 / double(nodes.size());
        for (int node : nodes) {
            const auto& uv = mesh.nodeParameter[size_t(node)];
            body.surface.evaluate(uv[0], uv[1], p, nrm, t);
            const Vec3 x = model.nodes[size_t(node)];
            const double theta = std::atan2(x.y(), x.x());
            const Vec3 radial(std::cos(theta), std::sin(theta), 0.0), around(-std::sin(theta), std::cos(theta), 0.0);
            const Vec3 d = model.translation(shape, size_t(node));
            const double cn = std::cos(n * (theta - theta0)), sn = std::sin(n * (theta - theta0));
            ring.normal += scale * d.dot(nrm) * cn;
            ring.radial += scale * d.dot(radial) * cn;
            ring.meridional += scale * d.dot(t.normalized()) * cn;
            ring.circumferential += scale * d.dot(around) * sn;
        }
        out.push_back(ring);
    }
    return out;
}

Ring ringAt(const std::vector<Ring>& rings, double u)
{
    size_t k = 0;
    while (k + 2 < rings.size() && rings[k + 1].u < u)
        ++k;
    const Ring& a = rings[k];
    const Ring& b = rings[k + 1];
    const double t = std::clamp((u - a.u) / (b.u - a.u), 0.0, 1.0);
    Ring out;
    out.u = u;
    out.r = a.r + t * (b.r - a.r);
    out.z = a.z + t * (b.z - a.z);
    out.normal = a.normal + t * (b.normal - a.normal);
    out.radial = a.radial + t * (b.radial - a.radial);
    out.meridional = a.meridional + t * (b.meridional - a.meridional);
    out.circumferential = a.circumferential + t * (b.circumferential - a.circumferential);
    return out;
}

struct WetMode {
    WetSingingMode summary;
    std::vector<Ring> rings;
    PotentialFlow flow;
    std::vector<double> flowU;  // the u of each wall node of the flow
    double dryOmega = 0.0;
};

Result<WetMode> wetMode(const SingingBowl& bowl, const mechanics::LayeredBody& body, const SingingBowlModes& dry, const RevolvedMode& mode,
                        const BowlWaterSettings& s, double uWater)
{
    using R = Result<WetMode>;
    WetMode out;
    out.summary.n = mode.nodalDiameters;
    out.summary.dryFrequency = mode.frequency;
    out.dryOmega = 2.0 * kPi * mode.frequency;
    out.rings = ringsOf(body, dry.mesh, mode.shape, mode.nodalDiameters);
    WaterSection section;
    section.harmonic = mode.nodalDiameters;
    std::vector<double> sectionU;
    for (const Ring& ring : out.rings) {
        if (ring.u >= uWater - 1e-9)
            break;
        section.wall.push_back({ring.r, ring.z});
        section.normal.push_back(ring.normal);
        sectionU.push_back(ring.u);
    }
    const Ring top = ringAt(out.rings, uWater);
    section.wall.push_back({top.r, s.fillDepth + section.wall.front()[1]});
    section.normal.push_back(top.normal);
    sectionU.push_back(uWater);
    auto flow = solveWaterPotential(section, s.water.density, s.potentialAlong, s.potentialRadial);
    if (!flow)
        return R::failure(flow.message());
    out.flow = flow.take();
    // The u of each wall node of the flow, through the section's arc length.
    std::vector<double> cum(section.wall.size(), 0.0);
    for (size_t i = 1; i < section.wall.size(); ++i)
        cum[i] = cum[i - 1] + std::hypot(section.wall[i][0] - section.wall[i - 1][0], section.wall[i][1] - section.wall[i - 1][1]);
    for (double a : out.flow.arc) {
        size_t k = 0;
        while (k + 2 < cum.size() && cum[k + 1] < a)
            ++k;
        const double t = std::clamp((a - cum[k]) / (cum[k + 1] - cum[k]), 0.0, 1.0);
        out.flowU.push_back(sectionU[k] + t * (sectionU[k + 1] - sectionU[k]));
    }
    out.summary.addedMass = out.flow.addedMass;  // the dry mode is mass-normalized: its modal mass is 1
    out.summary.wetFrequency = mode.frequency / std::sqrt(1.0 + out.flow.addedMass);
    const auto meridian = bowl.meridian();
    const double rim = meridian.back()[0], height = meridian.back()[1] - meridian.front()[1];
    out.summary.frenchRatio = kFrenchAlpha / 5.0 * s.water.density * rim / (bowl.material.density * bowl.rimThickness) *
                              std::pow(s.fillDepth / height, 4);
    return out;
}

}  // namespace

json BowlWater::toJson() const
{
    json modeList = json::array();
    for (const auto& m : modes)
        modeList.push_back({{"n", m.n},
                            {"dryFrequency", quantity(m.dryFrequency, "Hz")},
                            {"wetFrequency", quantity(m.wetFrequency, "Hz")},
                            {"addedMass", m.addedMass},
                            {"frenchRatio", m.frenchRatio}});
    json re = json::array(), im = json::array();
    for (const auto& e : elevation) {
        re.push_back(e.real());
        im.push_back(e.imag());
    }
    return {{"format", "resonant.bowl-water"},
            {"version", 1},
            {"fidelity", "Level 2: reduced-order linear model of the water (not a fluid-dynamics solution)"},
            {"label", "simulated"},
            {"water",
             {{"fillDepth", quantity(fillDepth, "m")},
              {"waterlineRadius", quantity(waterlineRadius, "m")},
              {"waterlineSlope", quantity(waterlineSlope, "deg")},
              {"volume", quantity(volume, "m^3")},
              {"mass", quantity(mass, "kg")}}},
            {"modes", modeList},
            {"driven", {{"n", driven.n}, {"wetFrequency", quantity(driven.wetFrequency, "Hz")}, {"waterlineRatio", waterlineRatio}}},
            {"directWaves",
             {{"frequency", quantity(frequency, "Hz")},
              {"wavenumber", quantity(wavenumber, "1/m")},
              {"wavelength", quantity(wavelength, "m")},
              {"groupVelocity", quantity(groupVelocity, "m/s")},
              {"damping", quantity(damping, "1/s")},
              {"decayLength", quantity(decayLength, "m")},
              {"depthNumber", depthNumber},
              {"pistonFactor", pistonFactor},
              {"elevationPerWaterlineAmplitude", {{"radius", radius}, {"real", re}, {"imaginary", im}, {"unit", "m/m"}}},
              {"steepnessPerWaterlineAmplitude", quantity(steepnessPerAmplitude, "1/m")}}},
            {"lossFactors", {{"wall", wallLossFactor}, {"water", waterLossFactor}}},
            {"faraday",
             {{"frequency", quantity(faradayFrequency, "Hz")},
              {"wavenumber", quantity(faradayWavenumber, "1/m")},
              {"wavelength", quantity(faradayWavelength, "m")},
              {"damping", quantity(faradayDamping, "1/s")},
              {"inverseBond", inverseBond},
              {"threshold", faradayThreshold},
              {"thresholdClean", faradayThresholdClean},
              {"thresholdInextensible", faradayThresholdInextensible},
              {"measuredFitTerwagneBush2011Water", faradayMeasuredFit}}},
            {"onset",
             {{"faradayRimAmplitude", quantity(faradayOnsetRim, "m")},
              {"steepnessRimAmplitude", quantity(steepnessOnsetRim, "m")},
              {"first", firstOnset},
              {"statement", "the model predicts nonlinear behaviour above this drive"}}},
            {"drive",
             {{"rimAmplitude", quantity(rimAmplitude, "m")},
              {"waterlineAmplitude", quantity(waterlineAmplitude, "m")},
              {"gamma", gamma},
              {"steepness", steepness},
              {"regime", regime}}},
            {"ledger",
             {{"input", quantity(powerInput, "W")},
              {"wall", quantity(powerWall, "W")},
              {"waves", quantity(powerWaves, "W")},
              {"boundaryLayer", quantity(powerBoundaryLayer, "W")}}},
            {"droplets", "not calculated (deferred: Level 3 needs a nonlinear free-surface solver)"},
            {"assumptions", assumptions}};
}

Result<BowlWater> bowlWater(const SingingBowl& bowl, const BowlWaterSettings& s, JobContext* context)
{
    auto dry = singingBowlModes(bowl, 24, context);
    if (!dry)
        return Result<BowlWater>::failure(dry.message());
    return bowlWater(bowl, dry.value(), s, context);
}

Result<BowlWater> bowlWater(const SingingBowl& bowl, const SingingBowlModes& dry, const BowlWaterSettings& s, JobContext* context)
{
    using R = Result<BowlWater>;
    if (Status v = bowl.validate(); !v)
        return R::failure(v.message());
    if (Status v = s.validate(); !v)
        return R::failure(v.message());
    if (isCancelled(context))
        return R::failure("cancelled");
    const auto meridian = bowl.meridian();
    for (size_t i = 1; i < meridian.size(); ++i)
        if (!(meridian[i][0] > meridian[i - 1][0]) || meridian[i][1] < meridian[i - 1][1])
            return R::failure("the water model needs a bowl whose meridian rises steadily outwards (r increasing, z not decreasing)");
    const double bottom = meridian.front()[1], height = meridian.back()[1] - bottom;
    if (!(s.fillDepth < 0.95 * height))
        return R::failure("the water's fill depth is below 95 % of the bowl's height");
    RevolvedWall wall;
    wall.meridian = meridian;
    wall.startThickness = bowl.bottomThickness;
    wall.endThickness = bowl.rimThickness;
    wall.material = bowl.material;
    wall.elementsAlong = bowl.elementsAlong;
    wall.elementsAround = bowl.elementsAround;
    wall.elementsThrough = bowl.elementsThrough;
    auto body = revolvedWallBody(wall);
    if (!body)
        return R::failure(body.message());
    // The waterline: z(u) = bottom + fill on the inner surface.
    const auto zAt = [&](double u) {
        Vec3 p, nrm, t;
        body.value().surface.evaluate(u, 0.0, p, nrm, t);
        return p.z();
    };
    double lo = 0.0, hi = 1.0;
    for (int i = 0; i < 100; ++i) {
        const double mid = 0.5 * (lo + hi);
        (zAt(mid) < bottom + s.fillDepth ? lo : hi) = mid;
    }
    const double uWater = 0.5 * (lo + hi);
    // The singing modes n = 2, 3, 4 among the dry ones.
    const auto singing = dry.singing();
    BowlWater out;
    std::optional<WetMode> driven;
    for (const RevolvedMode* m : singing) {
        if (m->nodalDiameters > 4 && m->nodalDiameters != s.harmonic)
            continue;
        auto wet = wetMode(bowl, body.value(), dry, *m, s, uWater);
        if (!wet)
            return R::failure(wet.message());
        out.modes.push_back(wet.value().summary);
        if (m->nodalDiameters == s.harmonic)
            driven = wet.take();
        if (isCancelled(context))
            return R::failure("cancelled");
    }
    if (!driven)
        return R::failure("the bowl's (" + std::to_string(s.harmonic) + ", 0) mode is not among its computed modes");
    out.driven = driven->summary;
    const WaterProperties& w = s.water;
    // The water's geometry.
    out.fillDepth = s.fillDepth;
    const Ring top = ringAt(driven->rings, uWater);
    out.waterlineRadius = top.r;
    {
        Vec3 p, nrm, t;
        body.value().surface.evaluate(uWater, 0.0, p, nrm, t);
        out.waterlineSlope = std::atan2(std::hypot(t.x(), t.y()), t.z()) * 180.0 / kPi;
    }
    for (size_t i = 1; i < driven->flow.point.size(); ++i) {
        const auto& a = driven->flow.point[i - 1];
        const auto& b = driven->flow.point[i];
        const double h = bottom + s.fillDepth;
        out.volume += 2.0 * kPi * 0.5 * (a[0] * (h - a[1]) + b[0] * (h - b[1])) * (b[0] - a[0]);
    }
    out.mass = w.density * out.volume;
    const Ring rim = driven->rings.back();
    out.waterlineRatio = std::abs(top.radial / rim.radial);
    if (std::abs(top.radial) > 0.0)
        for (const Ring& ring : driven->rings)
            out.wall.push_back({ring.r, ring.z, ring.radial / top.radial, ring.normal / top.radial});
    // The direct waves at the wet singing frequency, per unit waterline amplitude.
    const double omega = 2.0 * kPi * out.driven.wetFrequency;
    out.frequency = out.driven.wetFrequency;
    out.wavenumber = surfaceWaveNumber(w, omega, s.fillDepth);
    out.wavelength = 2.0 * kPi / out.wavenumber;
    out.groupVelocity = surfaceWaveGroupVelocity(w, out.wavenumber, s.fillDepth);
    auto viscous = viscousSurfaceWave(w, out.wavenumber, w.surface);
    if (!viscous)
        return R::failure("the direct waves: " + viscous.message());
    out.damping = viscous.value().damping;
    out.decayLength = out.groupVelocity / out.damping;
    out.depthNumber = out.wavenumber * s.fillDepth;
    out.pistonFactor = pistonWaveFactor(out.wavenumber, s.fillDepth);
    const int n = s.harmonic;
    const Complex kc(out.wavenumber, 1.0 / out.decayLength);
    const Complex jWall = 0.5 * (besselJ(n - 1, kc * out.waterlineRadius) - besselJ(n + 1, kc * out.waterlineRadius));
    const int samples = std::clamp(static_cast<int>(std::ceil(16.0 * out.waterlineRadius / out.wavelength)), 200, 4000);
    double integral = 0.0, previous = 0.0;
    for (int i = 0; i <= samples; ++i) {
        const double r = out.waterlineRadius * i / samples;
        const Complex eta = out.pistonFactor * (out.wavenumber / kc) * besselJ(n, kc * r) / jWall;
        out.radius.push_back(r);
        out.elevation.push_back(eta);
        out.steepnessPerAmplitude = std::max(out.steepnessPerAmplitude, out.wavenumber * std::abs(eta));
        const double f = std::norm(eta) * r;
        if (i > 0)
            integral += 0.5 * (f + previous) * (out.waterlineRadius / samples);
        previous = f;
    }
    const double energyFactor = 0.5 * w.density * omega * omega / (out.wavenumber * depthFactor(out.wavenumber, s.fillDepth));
    out.wavePowerPerAmplitude2 = 2.0 * out.damping * energyFactor * kPi * integral;
    out.wallFluxPerAmplitude2 = out.groupVelocity * energyFactor * out.pistonFactor * out.pistonFactor * kPi * out.waterlineRadius;
    // The viscous boundary layer on the wetted wall: (rho / 2) |u_slip|^2 sqrt(nu omega / 2) per unit area.
    {
        double sum = 0.0;
        const auto& f = driven->flow;
        std::vector<double> g(f.arc.size(), 0.0);
        for (size_t j = 0; j < f.arc.size(); ++j) {
            const double r = f.point[j][0];
            if (r < 1e-12)
                continue;
            const Ring ring = ringAt(driven->rings, driven->flowU[j]);
            const double along = f.tangentialDerivative[j] - ring.meridional;
            const double around = n * f.potential[j] / r + ring.circumferential;
            g[j] = kPi * (along * along + around * around) * r;
        }
        for (size_t j = 1; j < f.arc.size(); ++j)
            sum += 0.5 * (g[j] + g[j - 1]) * (f.arc[j] - f.arc[j - 1]);
        // Per unit modal coordinate; per unit waterline amplitude through the ratio at the waterline.
        const double perQ2 = 0.5 * w.density * std::sqrt(0.5 * w.kinematicViscosity * omega) * omega * omega * sum;
        out.boundaryLayerPerAmplitude2 = perQ2 / (top.radial * top.radial);
    }
    // The singing mode's loss factors: the wall's, and the water's (waves and boundary layer) on the
    // dry modal stiffness omega_dry^2 (the mode is mass-normalized).
    out.wallLossFactor = bowl.lossFactor;
    const double waterPerQ2 = (out.wavePowerPerAmplitude2 + out.boundaryLayerPerAmplitude2) * top.radial * top.radial;
    out.waterLossFactor = 2.0 * waterPerQ2 / (omega * driven->dryOmega * driven->dryOmega);
    // The parametric waves at half the singing frequency.
    const double omegaF = 0.5 * omega;
    out.faradayFrequency = 0.5 * out.frequency;
    out.faradayWavenumber = surfaceWaveNumber(w, omegaF, s.fillDepth);
    out.faradayWavelength = 2.0 * kPi / out.faradayWavenumber;
    out.inverseBond = w.surfaceTension * out.faradayWavenumber * out.faradayWavenumber / (w.density * w.gravity);
    const auto threshold = [&](const std::string& surface, double& beta) -> Status {
        auto v = viscousSurfaceWave(w, out.faradayWavenumber, surface);
        if (!v)
            return Status::failure("the Faraday waves: " + v.message());
        beta = v.value().damping;
        return Status::success();
    };
    double betaClean = 0.0, betaFilm = 0.0;
    if (Status st = threshold("clean", betaClean); !st)
        return R::failure(st.message());
    if (Status st = threshold("inextensible", betaFilm); !st)
        return R::failure(st.message());
    out.faradayThresholdClean = 4.0 * betaClean * (1.0 + out.inverseBond) / omegaF;
    out.faradayThresholdInextensible = 4.0 * betaFilm * (1.0 + out.inverseBond) / omegaF;
    out.faradayDamping = w.surface == "clean" ? betaClean : betaFilm;
    out.faradayThreshold = w.surface == "clean" ? out.faradayThresholdClean : out.faradayThresholdInextensible;
    out.faradayMeasuredFit = kFaradayFitPrefactor * std::pow(out.frequency, 5.0 / 3.0);
    // The onsets as rim amplitudes.
    out.faradayOnsetRim = out.faradayThreshold * w.gravity / (omega * omega) / out.waterlineRatio;
    out.steepnessOnsetRim = s.steepnessLimit / out.steepnessPerAmplitude / out.waterlineRatio;
    out.firstOnset = out.faradayOnsetRim <= out.steepnessOnsetRim ? "faraday" : "steepness";
    // At the drive.
    if (s.rimAmplitude > 0.0) {
        out.rimAmplitude = s.rimAmplitude;
        out.waterlineAmplitude = s.rimAmplitude * out.waterlineRatio;
        out.gamma = out.waterlineAmplitude * omega * omega / w.gravity;
        out.steepness = out.waterlineAmplitude * out.steepnessPerAmplitude;
        const double q = s.rimAmplitude / std::abs(rim.radial);
        out.powerWall = 0.5 * bowl.lossFactor * driven->dryOmega * driven->dryOmega * omega * q * q;
        out.powerWaves = out.wavePowerPerAmplitude2 * out.waterlineAmplitude * out.waterlineAmplitude;
        out.powerBoundaryLayer = out.boundaryLayerPerAmplitude2 * out.waterlineAmplitude * out.waterlineAmplitude;
        out.powerInput = out.powerWall + out.powerWaves + out.powerBoundaryLayer;
        const bool faraday = out.gamma >= out.faradayThreshold, steep = out.steepness >= s.steepnessLimit;
        if (!faraday && !steep)
            out.regime = "linear: the direct waves at the singing frequency carry the energy the water takes; the drive is below both onsets";
        else
            out.regime = std::string("the model predicts nonlinear behaviour above this drive: ") +
                         (faraday ? "parametric (Faraday) waves at half the singing frequency grow" : "") + (faraday && steep ? "; " : "") +
                         (steep ? "the direct waves exceed the steepness limit" : "") +
                         "; their amplitude, breaking and droplets are not calculated";
    }
    out.assumptions = {
        "Level 2 reduced-order model of the water, linear, not a fluid-dynamics solution: labelled 'simulated'",
        "added mass: the potential flow in the bowl's own section below the waterline, driven by the computed wall motion of each singing "
        "mode, the free surface at zero potential (the singing frequency is far above the sloshing frequencies); one mode at a time, the mode "
        "shape unchanged by the water",
        "direct waves: the wall at the waterline as a vertical piston (Havelock), uniform over the waves' depth; an idealized cylindrical "
        "container of the waterline's radius; the contact line free; the damping by Gaster's relation (spatial = temporal / group velocity)",
        "damping: the exact linear viscous dispersion relation of a deep free surface (Lamb), surface '" + w.surface +
            "'; the wall's Stokes boundary layer on the wetted wall (the wall sliding past the potential flow)",
        "Faraday onset: Benjamin and Ursell's Mathieu equation with the waves' viscous damping, forced at the waterline with Gamma = X "
        "omega^2 / g (Terwagne and Bush 2011); the thresholds for a clean and an inextensible surface bound the onset",
        "one-way: the water's added mass lowers the frequency, its losses are reported; the waves' pressure on the wall and the modes' "
        "coupling through the water are not modelled",
        "droplet ejection, wave breaking and surface fracture: not calculated (Level 3, deferred)",
    };
    if (out.depthNumber < 3.0)
        out.assumptions.push_back("warning: k h = " + std::to_string(out.depthNumber) + ": the waves are not in deep water");
    return out;
}

}  // namespace resonant::coupling
