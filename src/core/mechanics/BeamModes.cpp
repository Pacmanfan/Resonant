#include "mechanics/BeamModes.h"

#include <Eigen/Dense>

#include <cmath>
#include <numbers>
#include <string>

namespace resonant::mechanics {

namespace {

constexpr double kPi = std::numbers::pi;

// Gauss-Legendre nodes on 0..1 and weights summing to 1.
void gauss01(int n, std::vector<double>& nodes, std::vector<double>& weights)
{
    nodes.assign(size_t(n), 0.0);
    weights.assign(size_t(n), 0.0);
    for (int i = 0; i < n; ++i) {
        double x = std::cos(kPi * (i + 0.75) / (n + 0.5));
        double dp = 1.0;
        for (int it = 0; it < 100; ++it) {
            double p0 = 1.0, p1 = x;
            for (int k = 2; k <= n; ++k) {
                const double p2 = ((2.0 * k - 1.0) * x * p1 - (k - 1.0) * p0) / k;
                p0 = p1;
                p1 = p2;
            }
            dp = n * (x * p1 - p0) / (x * x - 1.0);
            const double dx = p1 / dp;
            x -= dx;
            if (std::abs(dx) < 1e-15)
                break;
        }
        nodes[size_t(i)] = 0.5 * (1.0 - x);
        weights[size_t(i)] = 1.0 / ((1.0 - x * x) * dp * dp);
    }
}

// The shifted Legendre polynomial P_i(2 s - 1) and its first two derivatives in s.
void legendre(int i, double s, double& p, double& dp, double& ddp)
{
    const double x = 2.0 * s - 1.0;
    // Values and x-derivatives by the three-term recurrences.
    double a = 1.0, b = x, da = 0.0, db = 1.0, dda = 0.0, ddb = 0.0;
    if (i == 0) {
        p = 1.0;
        dp = ddp = 0.0;
        return;
    }
    for (int k = 2; k <= i; ++k) {
        const double c = ((2.0 * k - 1.0) * x * b - (k - 1.0) * a) / k;
        const double dc = ((2.0 * k - 1.0) * (b + x * db) - (k - 1.0) * da) / k;
        const double ddc = ((2.0 * k - 1.0) * (2.0 * db + x * ddb) - (k - 1.0) * dda) / k;
        a = b;
        b = c;
        da = db;
        db = dc;
        dda = ddb;
        ddb = ddc;
    }
    p = b;
    dp = 2.0 * db;    // d/ds = 2 d/dx
    ddp = 4.0 * ddb;
}

// psi_i(s) = s^p P_i(2 s - 1) and its derivatives.
void basisFunction(int i, int power, double s, double& f, double& df, double& ddf)
{
    double p, dp, ddp;
    legendre(i, s, p, dp, ddp);
    const double sp = std::pow(s, power);
    const double dsp = power * std::pow(s, power - 1);
    const double ddsp = power >= 2 ? power * (power - 1) * std::pow(s, power - 2) : 0.0;
    f = sp * p;
    df = dsp * p + sp * dp;
    ddf = ddsp * p + 2.0 * dsp * dp + sp * ddp;
}

void evaluate(const BeamMode& m, double s, double& f, double& df, double& ddf)
{
    f = df = ddf = 0.0;
    for (size_t i = 0; i < m.coefficients.size(); ++i) {
        double a, b, c;
        basisFunction(int(i), m.power, s, a, b, c);
        f += m.coefficients[i] * a;
        df += m.coefficients[i] * b;
        ddf += m.coefficients[i] * c;
    }
}

}  // namespace

double BeamMode::value(double s) const
{
    double f, df, ddf;
    evaluate(*this, s, f, df, ddf);
    return f;
}

double BeamMode::slope(double s) const
{
    double f, df, ddf;
    evaluate(*this, s, f, df, ddf);
    return df;
}

double BeamMode::curvature(double s) const
{
    double f, df, ddf;
    evaluate(*this, s, f, df, ddf);
    return ddf;
}

Result<BeamModes> beamModes(const BeamModalSpec& spec)
{
    using R = Result<BeamModes>;
    if (!(spec.length > 0.0) || !(spec.bendingStiffness > 0.0) || !(spec.massPerLength > 0.0))
        return R::failure("the beam needs a positive length, bending stiffness and mass per length");
    if (!std::isfinite(spec.length) || !std::isfinite(spec.bendingStiffness) || !std::isfinite(spec.massPerLength))
        return R::failure("the beam's length, stiffness and mass must be finite");
    if (!(spec.tipMass >= 0.0) || !std::isfinite(spec.tipMass))
        return R::failure("a negative tip mass");
    if (!(spec.rootStiffness >= 0.0) || !std::isfinite(spec.rootStiffness))
        return R::failure("the root's rotational stiffness is zero (rigidly clamped) or positive");
    if (spec.modes < 1 || spec.modes > 12)
        return R::failure("between 1 and 12 bending modes can be computed");
    const int n = spec.basis > 0 ? spec.basis : spec.modes + 8;
    if (n < spec.modes + 2 || n > 24)
        return R::failure("the polynomial basis needs at least two terms more than the modes asked for, and at most 24");
    const bool clamped = spec.rootStiffness == 0.0;
    const int power = clamped ? 2 : 1;
    const double L = spec.length, ei = spec.bendingStiffness, mu = spec.massPerLength;

    std::vector<double> xs, ws;
    gauss01(n + power + 2, xs, ws);
    Eigen::MatrixXd K = Eigen::MatrixXd::Zero(n, n), M = Eigen::MatrixXd::Zero(n, n);
    std::vector<double> f(static_cast<size_t>(n)), df(static_cast<size_t>(n)), ddf(static_cast<size_t>(n));
    for (size_t q = 0; q < xs.size(); ++q) {
        for (int i = 0; i < n; ++i)
            basisFunction(i, power, xs[q], f[size_t(i)], df[size_t(i)], ddf[size_t(i)]);
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) {
                // w(x) = psi(x / L): w'' = psi'' / L^2, dx = L ds.
                K(i, j) += ws[q] * ei / (L * L * L) * ddf[size_t(i)] * ddf[size_t(j)];
                M(i, j) += ws[q] * mu * L * f[size_t(i)] * f[size_t(j)];
            }
    }
    for (int i = 0; i < n; ++i)
        basisFunction(i, power, 1.0, f[size_t(i)], df[size_t(i)], ddf[size_t(i)]);
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            M(i, j) += spec.tipMass * f[size_t(i)] * f[size_t(j)];
    if (!clamped) {
        std::vector<double> d0(static_cast<size_t>(n));
        double a, c;
        for (int i = 0; i < n; ++i)
            basisFunction(i, power, 0.0, a, d0[size_t(i)], c);
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                K(i, j) += spec.rootStiffness / (L * L) * d0[size_t(i)] * d0[size_t(j)];  // w'(0) = psi'(0) / L
    }
    Eigen::GeneralizedSelfAdjointEigenSolver<Eigen::MatrixXd> solver(K, M);
    if (solver.info() != Eigen::Success)
        return R::failure("the beam's eigenproblem could not be solved");
    BeamModes out;
    out.basis = n;
    out.clamped = clamped;
    for (int m = 0; m < spec.modes; ++m) {
        const double lambda = solver.eigenvalues()[m];
        if (!(lambda > 0.0))
            return R::failure("the beam has a mode without stiffness: its root is not held");
        Eigen::VectorXd a = solver.eigenvectors().col(m);
        double tip = 0.0;
        for (int i = 0; i < n; ++i)
            tip += a[i] * f[size_t(i)];
        if (!(std::abs(tip) > 1e-12 * a.norm()))
            return R::failure("a mode has no tip deflection to be scaled by");
        a /= tip;
        BeamMode mode;
        mode.power = power;
        mode.coefficients.assign(a.data(), a.data() + n);
        mode.modalMass = a.dot(M * a);
        mode.stiffness = a.dot(K * a);
        mode.frequency = std::sqrt(lambda) / (2.0 * kPi);
        for (size_t q = 0; q < xs.size(); ++q)
            mode.shapeIntegral += ws[q] * mode.value(xs[q]);
        mode.rootSlope = mode.slope(0.0);
        out.modes.push_back(std::move(mode));
    }
    out.assumptions = {"Euler-Bernoulli bending: thin, no shear deformation, no rotary inertia",
                       "a uniform section along the length; small deflections",
                       clamped ? "the root is rigidly clamped" : "the root is held by a rotational spring of the stated stiffness and cannot translate",
                       "Rayleigh-Ritz with " + std::to_string(n) + " polynomial terms: the frequencies are upper bounds that converge from above"};
    if (spec.tipMass > 0.0)
        out.assumptions.push_back("the tip mass is a point mass without rotary inertia");
    return out;
}

}  // namespace resonant::mechanics
