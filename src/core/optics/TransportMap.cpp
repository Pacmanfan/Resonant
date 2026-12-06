#include "optics/TransportMap.h"

#include "optics/NeumannPoisson.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <string>

namespace resonant::optics {

using nlohmann::json;
using V2 = Eigen::Vector2d;

namespace {

// out[q] = max_k (xq[q] * y[k] - f[k]) for ascending y and ascending queries xq: the lower convex
// hull of (y, f), walked once.
void legendre(const double* y, const double* f, int n, const double* xq, int m, double* out, std::vector<int>& hull)
{
    hull.clear();
    for (int k = 0; k < n; ++k) {
        while (hull.size() >= 2) {
            const int a = hull[hull.size() - 2], b = hull.back();
            if ((f[b] - f[a]) * (y[k] - y[a]) >= (f[k] - f[a]) * (y[b] - y[a]))
                hull.pop_back();
            else
                break;
        }
        hull.push_back(k);
    }
    std::size_t h = 0;
    for (int q = 0; q < m; ++q) {
        const double x = xq[q];
        while (h + 1 < hull.size() && x * y[hull[h + 1]] - f[hull[h + 1]] >= x * y[hull[h]] - f[hull[h]])
            ++h;
        out[q] = x * y[hull[h]] - f[hull[h]];
    }
}

struct Grid {
    int nx, ny;
    std::vector<double> xs, ys;
    Grid(int cellsX, int cellsY) : nx(cellsX), ny(cellsY), xs(std::size_t(cellsX)), ys(std::size_t(cellsY))
    {
        for (int i = 0; i < nx; ++i)
            xs[i] = (i + 0.5) / nx;
        for (int j = 0; j < ny; ++j)
            ys[j] = (j + 0.5) / ny;
    }

    // The c-transform phi^c(x) = min_y |x - y|^2 / 2 - phi(y) over the cell centres:
    // |x|^2 / 2 - g*(x) with g(y) = |y|^2 / 2 - phi(y), g* separable into two passes of 1-D transforms.
    std::vector<double> cTransform(const std::vector<double>& phi) const
    {
        std::vector<double> G(phi.size()), res(phi.size()), col(ny), colOut(ny), row(nx), rowOut(nx);
        std::vector<int> hull;
        for (int i = 0; i < nx; ++i) {
            for (int j = 0; j < ny; ++j)
                col[j] = 0.5 * (xs[i] * xs[i] + ys[j] * ys[j]) - phi[std::size_t(j) * nx + i];
            legendre(ys.data(), col.data(), ny, ys.data(), ny, colOut.data(), hull);
            for (int j = 0; j < ny; ++j)
                G[std::size_t(j) * nx + i] = colOut[j];
        }
        for (int j = 0; j < ny; ++j) {
            for (int i = 0; i < nx; ++i)
                row[i] = -G[std::size_t(j) * nx + i];
            legendre(xs.data(), row.data(), nx, xs.data(), nx, rowOut.data(), hull);
            for (int i = 0; i < nx; ++i)
                res[std::size_t(j) * nx + i] = 0.5 * (xs[i] * xs[i] + ys[j] * ys[j]) - rowOut[i];
        }
        return res;
    }

    // x - grad(potential)(x) at the cell centres. Central differences; at an edge the missing
    // neighbour is the cell itself (zero normal derivative: the edge maps onto the edge).
    std::vector<V2> mapOf(const std::vector<double>& pot) const
    {
        std::vector<V2> T(pot.size());
        for (int j = 0; j < ny; ++j)
            for (int i = 0; i < nx; ++i) {
                const std::size_t k = std::size_t(j) * nx + i;
                const double px = pot[std::size_t(j) * nx + std::min(i + 1, nx - 1)] - pot[std::size_t(j) * nx + std::max(i - 1, 0)];
                const double py = pot[std::size_t(std::min(j + 1, ny - 1)) * nx + i] - pot[std::size_t(std::max(j - 1, 0)) * nx + i];
                T[k] = V2(xs[i] - 0.5 * nx * px, ys[j] - 0.5 * ny * py);
            }
        return T;
    }
};

// The map at fractional cell-centre indices (X, Y): bilinear inside, linear beyond the outer centres.
V2 mapAt(const std::vector<V2>& T, int nx, int ny, double X, double Y)
{
    const int i0 = std::clamp(int(std::floor(X)), 0, nx - 2), j0 = std::clamp(int(std::floor(Y)), 0, ny - 2);
    const double fx = X - i0, fy = Y - j0;
    const V2 &a = T[std::size_t(j0) * nx + i0], &b = T[std::size_t(j0) * nx + i0 + 1], &c = T[std::size_t(j0 + 1) * nx + i0],
             &d = T[std::size_t(j0 + 1) * nx + i0 + 1];
    return (1 - fy) * ((1 - fx) * a + fx * b) + fy * ((1 - fx) * c + fx * d);
}

double meanProduct(const std::vector<double>& a, const std::vector<double>& b)
{
    double s = 0;
    for (std::size_t k = 0; k < a.size(); ++k)
        s += a[k] * b[k];
    return s / double(a.size());
}

Result<std::vector<double>> normalized(const std::vector<double>& v, const std::string& what)
{
    using R = Result<std::vector<double>>;
    double total = 0;
    for (double x : v) {
        if (!(x >= 0) || !std::isfinite(x))
            return R::failure(what + " must be finite and not negative");
        total += x;
    }
    if (!(total > 0))
        return R::failure(what + " has no power");
    std::vector<double> out(v.size());
    for (std::size_t k = 0; k < v.size(); ++k)
        out[k] = v[k] * double(v.size()) / total;
    return out;
}
}  // namespace

std::vector<double> pushForward(const std::vector<double>& density, const std::vector<V2>& T, int nx, int ny, int minSamples)
{
    std::vector<double> out(density.size(), 0.0);
    auto deposit = [&](const V2& p, double m) {
        const double X = std::clamp(p.x() * nx - 0.5, 0.0, nx - 1.0), Y = std::clamp(p.y() * ny - 0.5, 0.0, ny - 1.0);
        const int i0 = std::min(int(X), nx - 2), j0 = std::min(int(Y), ny - 2);
        const double fx = X - i0, fy = Y - j0;
        const std::size_t k = std::size_t(j0) * nx + i0;
        out[k] += m * (1 - fx) * (1 - fy);
        out[k + 1] += m * fx * (1 - fy);
        out[k + nx] += m * (1 - fx) * fy;
        out[k + nx + 1] += m * fx * fy;
    };
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i) {
            const std::size_t k = std::size_t(j) * nx + i;
            const double m = density[k];
            if (!(m > 0))
                continue;
            // How many target cells the cell's image spans along each grid direction: as many samples.
            auto span = [&](std::size_t nb) {
                const V2 d = T[nb] - T[k];
                return std::max(std::abs(d.x()) * nx, std::abs(d.y()) * ny);
            };
            const double ex = std::max(i + 1 < nx ? span(k + 1) : 0.0, i > 0 ? span(k - 1) : 0.0);
            const double ey = std::max(j + 1 < ny ? span(k + nx) : 0.0, j > 0 ? span(k - nx) : 0.0);
            const int lo = std::clamp(minSamples, 1, 32);
            const int sx = std::clamp(int(std::ceil(ex)), lo, 32), sy = std::clamp(int(std::ceil(ey)), lo, 32);
            const double w = m / (double(sx) * sy);
            for (int b = 0; b < sy; ++b)
                for (int a = 0; a < sx; ++a)
                    deposit(mapAt(T, nx, ny, i - 0.5 + (a + 0.5) / sx, j - 0.5 + (b + 0.5) / sy), w);
        }
    return out;
}

json TransportSettings::toJson() const
{
    return {{"maxIterations", maxIterations}, {"tolerance", tolerance}, {"dualTolerance", dualTolerance}, {"stallIterations", stallIterations},
            {"samples", samples}};
}

TransportSettings TransportSettings::fromJson(const json& j)
{
    TransportSettings s;
    if (!j.is_object())
        return s;
    s.maxIterations = std::clamp(j.value("maxIterations", s.maxIterations), 1, 100000);
    s.tolerance = std::max(1e-6, j.value("tolerance", s.tolerance));
    s.dualTolerance = std::max(0.0, j.value("dualTolerance", s.dualTolerance));
    s.stallIterations = std::clamp(j.value("stallIterations", s.stallIterations), 2, 100000);
    s.samples = std::clamp(j.value("samples", s.samples), 1, 8);
    return s;
}

V2 TransportMap::at(double s, double t) const
{
    const V2 p = mapAt(map, nx, ny, s * nx - 0.5, t * ny - 0.5);
    return V2(std::clamp(p.x(), 0.0, 1.0), std::clamp(p.y(), 0.0, 1.0));
}

std::vector<V2> TransportMap::resample(int mx, int my) const
{
    std::vector<V2> out(std::size_t(mx) * my);
    for (int j = 0; j < my; ++j)
        for (int i = 0; i < mx; ++i)
            out[std::size_t(j) * mx + i] = at(double(i) / (mx - 1), double(j) / (my - 1));
    return out;
}

json TransportMap::summary() const
{
    json h = json::array();
    for (const auto& it : history)
        h.push_back({it.iteration, it.l1Error, it.dualValue, it.sigma});
    return {{"method", "L2 optimal transport, back-and-forth method (Jacobs and Leger 2020)"},
            {"cells", {nx, ny}},
            {"iterations", history.size()},
            {"converged", converged},
            {"l1Error", l1Error},
            {"seconds", seconds},
            {"history", {{"columns", {"iteration", "l1Error", "dualValue", "sigma"}}, {"rows", h}}}};
}

Result<TransportMap> computeTransportMap(const std::vector<double>& target, int nx, int ny, const std::vector<double>& source,
                                         const TransportSettings& settings, const std::function<bool()>& cancelled)
{
    using R = Result<TransportMap>;
    const auto start = std::chrono::steady_clock::now();
    const std::size_t N = std::size_t(std::max(nx, 0)) * std::size_t(std::max(ny, 0));
    if (nx < 2 || ny < 2 || target.size() != N)
        return R::failure("the transport map needs at least 2 x 2 target cells, nx * ny values");
    if (!source.empty() && source.size() != N)
        return R::failure("the source irradiance needs nx * ny values");
    auto nuR = normalized(target, "the target");
    if (!nuR)
        return R::failure(nuR.message());
    auto muR = source.empty() ? Result<std::vector<double>>(std::vector<double>(N, 1.0)) : normalized(source, "the source irradiance");
    if (!muR)
        return R::failure(muR.message());
    const std::vector<double>& nu = nuR.value();
    const std::vector<double>& mu = muR.value();

    const Grid grid(nx, ny);
    const NeumannPoisson poisson(nx, ny, 1.0 / nx, 1.0 / ny);
    auto invNegLap = [&](const std::vector<double>& f) {
        std::vector<double> u = poisson.solve(f);
        for (double& v : u)
            v = -v;
        return u;
    };
    const double maxDensity = std::max(*std::max_element(nu.begin(), nu.end()), *std::max_element(mu.begin(), mu.end()));
    double sigma = 4.0 / maxDensity;
    auto adapt = [&](double gain, double gradSq) {
        // Against the rise a linear model predicts: grow the step while it is met, shrink it when not.
        if (gain > 0.75 * sigma * gradSq)
            sigma *= 1.25;
        else if (gain < 0.25 * sigma * gradSq)
            sigma *= 0.8;
    };

    TransportMap m;
    m.nx = nx;
    m.ny = ny;
    std::vector<double> phi(N, 0.0), psi(N, 0.0);  // phi on the target side, psi = phi^c on the source side
    double value = 0, bestError = std::numeric_limits<double>::infinity(), stallRef = bestError;
    int stallSince = 0;
    std::vector<double> bestPsi = psi, bestPush;
    std::vector<double> grad(N);
    for (int it = 0; it < settings.maxIterations; ++it) {
        if (cancelled && cancelled())
            return R::failure("cancelled");
        // phi step: the gradient nu - T#mu with T = x - grad(psi).
        std::vector<double> rho = pushForward(mu, grid.mapOf(psi), nx, ny, settings.samples);
        double l1 = 0;
        for (std::size_t k = 0; k < N; ++k) {
            grad[k] = nu[k] - rho[k];
            l1 += std::abs(grad[k]);
        }
        l1 /= double(N);
        m.history.push_back({it, l1, value, sigma});
        if (l1 < bestError) {
            bestError = l1;
            bestPsi = psi;
            bestPush = rho;
        }
        if (l1 <= settings.tolerance) {
            m.converged = true;
            break;
        }
        if (it >= 10) {
            const double before = m.history[std::size_t(it - 10)].dualValue;
            if (std::abs(value - before) <= settings.dualTolerance * std::max(std::abs(value), 1e-300)) {
                m.converged = true;
                break;
            }
        }
        if (l1 < 0.99 * stallRef) {
            stallRef = l1;
            stallSince = it;
        } else if (it - stallSince >= settings.stallIterations)
            break;
        std::vector<double> u = invNegLap(grad);
        double gradSq = meanProduct(grad, u);
        for (std::size_t k = 0; k < N; ++k)
            phi[k] += sigma * u[k];
        psi = grid.cTransform(phi);
        double next = meanProduct(phi, nu) + meanProduct(psi, mu);
        adapt(next - value, gradSq);
        value = next;

        // psi step: the gradient mu - S#nu with S = y - grad(phi), phi = psi^c.
        phi = grid.cTransform(psi);
        rho = pushForward(nu, grid.mapOf(phi), nx, ny, settings.samples);
        for (std::size_t k = 0; k < N; ++k)
            grad[k] = mu[k] - rho[k];
        u = invNegLap(grad);
        gradSq = meanProduct(grad, u);
        for (std::size_t k = 0; k < N; ++k)
            psi[k] += sigma * u[k];
        phi = grid.cTransform(psi);
        next = meanProduct(phi, nu) + meanProduct(psi, mu);
        adapt(next - value, gradSq);
        value = next;
        psi = grid.cTransform(phi);
    }
    m.potential = bestPsi;
    m.map = grid.mapOf(bestPsi);
    m.pushforward = bestPush.empty() ? pushForward(mu, m.map, nx, ny, settings.samples) : bestPush;
    m.l1Error = bestError;
    m.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return m;
}

}  // namespace resonant::optics
