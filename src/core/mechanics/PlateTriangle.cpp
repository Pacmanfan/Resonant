#include "mechanics/PlateTriangle.h"

#include <cmath>

namespace resonant::mechanics {
namespace {

// Gauss-Legendre on [0, 1], four points (exact to degree 7).
constexpr double kGl4x[4] = {0.0694318442029737, 0.3300094782075719, 0.6699905217924281, 0.9305681557970263};
constexpr double kGl4w[4] = {0.1739274225687269, 0.3260725774312731, 0.3260725774312731, 0.1739274225687269};

// Quadratic shape functions of the six-node triangle (corners 0, 1, 2; midsides
// 3: 0-1, 4: 1-2, 5: 2-0) and their x and y derivatives at barycentric L.
void quadraticDerivatives(const PlaneTriangle& p, const std::array<double, 3>& L, Eigen::Matrix<double, 1, 6>& dx,
                          Eigen::Matrix<double, 1, 6>& dy)
{
    const double twoA = 2.0 * triangleSignedArea(p);
    std::array<double, 3> b{}, c{};
    for (int k = 0; k < 3; ++k) {
        const Eigen::Vector2d& pj = p[static_cast<size_t>((k + 1) % 3)];
        const Eigen::Vector2d& pk = p[static_cast<size_t>((k + 2) % 3)];
        b[static_cast<size_t>(k)] = (pj.y() - pk.y()) / twoA;  // dL_k / dx
        c[static_cast<size_t>(k)] = (pk.x() - pj.x()) / twoA;  // dL_k / dy
    }
    // dN_a / dL_k
    Eigen::Matrix<double, 6, 3> dl = Eigen::Matrix<double, 6, 3>::Zero();
    for (int i = 0; i < 3; ++i)
        dl(i, i) = 4.0 * L[static_cast<size_t>(i)] - 1.0;
    dl(3, 0) = 4.0 * L[1];
    dl(3, 1) = 4.0 * L[0];
    dl(4, 1) = 4.0 * L[2];
    dl(4, 2) = 4.0 * L[1];
    dl(5, 2) = 4.0 * L[0];
    dl(5, 0) = 4.0 * L[2];
    for (int a = 0; a < 6; ++a) {
        dx(a) = dl(a, 0) * b[0] + dl(a, 1) * b[1] + dl(a, 2) * b[2];
        dy(a) = dl(a, 0) * c[0] + dl(a, 1) * c[1] + dl(a, 2) * c[2];
    }
}

// The 12 x 9 map from the element dofs to the slopes at the six nodes:
// rows 0-5 dw/dx, rows 6-11 dw/dy.
Eigen::Matrix<double, 12, 9> slopeConstraints(const PlaneTriangle& p)
{
    Eigen::Matrix<double, 12, 9> t = Eigen::Matrix<double, 12, 9>::Zero();
    // Corner slopes: dw/dx = -theta2, dw/dy = theta1.
    for (int i = 0; i < 3; ++i) {
        t(i, 3 * i + 2) = -1.0;
        t(6 + i, 3 * i + 1) = 1.0;
    }
    const int edges[3][2] = {{0, 1}, {1, 2}, {2, 0}};
    for (int m = 0; m < 3; ++m) {
        const int i = edges[m][0], j = edges[m][1];
        const Eigen::Vector2d d = p[static_cast<size_t>(j)] - p[static_cast<size_t>(i)];
        const double l = d.norm();
        const Eigen::Vector2d tg = d / l, n(tg.y(), -tg.x());
        // A slope component along a unit vector u at corner k, as a row on the dofs.
        auto along = [](const Eigen::Vector2d& u, int k) {
            Eigen::Matrix<double, 1, 9> r = Eigen::Matrix<double, 1, 9>::Zero();
            r(3 * k + 2) = -u.x();
            r(3 * k + 1) = u.y();
            return r;
        };
        Eigen::Matrix<double, 1, 9> st = -0.25 * (along(tg, i) + along(tg, j));
        st(3 * i) += -1.5 / l;
        st(3 * j) += 1.5 / l;
        const Eigen::Matrix<double, 1, 9> sn = 0.5 * (along(n, i) + along(n, j));
        t.row(3 + m) = tg.x() * st + n.x() * sn;
        t.row(9 + m) = tg.y() * st + n.y() * sn;
    }
    return t;
}

Eigen::Matrix<double, 10, 1> monomials(double x, double y)
{
    Eigen::Matrix<double, 10, 1> v;
    v << 1, x, y, x * x, x * y, y * y, x * x * x, x * x * y, x * y * y, y * y * y;
    return v;
}
Eigen::Matrix<double, 10, 1> monomialsX(double x, double y)
{
    Eigen::Matrix<double, 10, 1> v;
    v << 0, 1, 0, 2 * x, y, 0, 3 * x * x, 2 * x * y, y * y, 0;
    return v;
}
Eigen::Matrix<double, 10, 1> monomialsY(double x, double y)
{
    Eigen::Matrix<double, 10, 1> v;
    v << 0, 0, 1, 0, x, 2 * y, 0, x * x, 2 * x * y, 3 * y * y;
    return v;
}

}  // namespace

double triangleSignedArea(const PlaneTriangle& p)
{
    return 0.5 * ((p[1].x() - p[0].x()) * (p[2].y() - p[0].y()) - (p[2].x() - p[0].x()) * (p[1].y() - p[0].y()));
}

Eigen::Matrix<double, 3, 9> plateTriangleCurvature(const PlaneTriangle& p, double l1, double l2)
{
    const std::array<double, 3> L{1.0 - l1 - l2, l1, l2};
    Eigen::Matrix<double, 1, 6> dx, dy;
    quadraticDerivatives(p, L, dx, dy);
    Eigen::Matrix<double, 3, 12> g = Eigen::Matrix<double, 3, 12>::Zero();
    g.block<1, 6>(0, 0) = dx;  // d(dw/dx)/dx
    g.block<1, 6>(1, 6) = dy;  // d(dw/dy)/dy
    g.block<1, 6>(2, 0) = dy;  // d(dw/dx)/dy + d(dw/dy)/dx
    g.block<1, 6>(2, 6) = dx;
    return g * slopeConstraints(p);
}

PlateTriangleInterpolation plateTriangleInterpolation(const PlaneTriangle& p)
{
    PlateTriangleInterpolation in;
    in.centroid = (p[0] + p[1] + p[2]) / 3.0;
    in.scale = std::sqrt(2.0 * std::abs(triangleSignedArea(p)));
    Eigen::Matrix<double, 10, 10> c = Eigen::Matrix<double, 10, 10>::Zero();
    Eigen::Matrix<double, 10, 1> centroidRow = monomials(0, 0);
    for (int i = 0; i < 3; ++i) {
        const Eigen::Vector2d q = (p[static_cast<size_t>(i)] - in.centroid) / in.scale;
        c.row(3 * i) = monomials(q.x(), q.y()).transpose();
        c.row(3 * i + 1) = monomialsY(q.x(), q.y()).transpose() / in.scale;   // theta1 = dw/dy
        c.row(3 * i + 2) = -monomialsX(q.x(), q.y()).transpose() / in.scale;  // theta2 = -dw/dx
        // Reduced cubic: w(c) - mean(w_i) - 1/6 sum grad w_i . (c - x_i) = 0 (in local units).
        centroidRow -= monomials(q.x(), q.y()) / 3.0;
        centroidRow -= (monomialsX(q.x(), q.y()) * (-q.x()) + monomialsY(q.x(), q.y()) * (-q.y())) / 6.0;
    }
    c.row(9) = centroidRow.transpose();
    const Eigen::Matrix<double, 10, 10> inverse = c.fullPivLu().inverse();
    in.coefficients = inverse.leftCols<9>();
    return in;
}

Eigen::Matrix<double, 1, 9> PlateTriangleInterpolation::at(const Eigen::Vector2d& point) const
{
    const Eigen::Vector2d q = (point - centroid) / scale;
    return monomials(q.x(), q.y()).transpose() * coefficients;
}

void plateTriangleMatrices(const ElasticMaterial& material, double thickness, const PlaneTriangle& p, Eigen::MatrixXd& stiffness,
                           Eigen::MatrixXd& mass)
{
    const double area = triangleSignedArea(p);
    const double D = material.plateBendingStiffness(thickness), nu = material.poissonsRatio;
    Eigen::Matrix3d d;
    d << 1, nu, 0, nu, 1, 0, 0, 0, (1 - nu) / 2;
    d *= D;
    stiffness = Eigen::MatrixXd::Zero(9, 9);
    // Three-point rule at the edge midpoints' barycentric mirror (2/3, 1/6, 1/6): exact for quadratics.
    const double pts[3][2] = {{1.0 / 6.0, 1.0 / 6.0}, {2.0 / 3.0, 1.0 / 6.0}, {1.0 / 6.0, 2.0 / 3.0}};
    for (const auto& q : pts) {
        const Eigen::Matrix<double, 3, 9> b = plateTriangleCurvature(p, q[0], q[1]);
        stiffness += (area / 3.0) * b.transpose() * d * b;
    }
    mass = Eigen::MatrixXd::Zero(9, 9);
    const PlateTriangleInterpolation in = plateTriangleInterpolation(p);
    const double rhoH = material.density * thickness;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) {
            // Collapsed square: xi = u, eta = v (1 - u); Jacobian (1 - u); reference area 1/2 -> 2 A.
            const double u = kGl4x[i], v = kGl4x[j];
            const double l1 = u, l2 = v * (1.0 - u);
            const double w = kGl4w[i] * kGl4w[j] * (1.0 - u) * 2.0 * area;
            const Eigen::Vector2d point = (1.0 - l1 - l2) * p[0] + l1 * p[1] + l2 * p[2];
            const Eigen::Matrix<double, 1, 9> n = in.at(point);
            mass += w * rhoH * n.transpose() * n;
        }
}

}  // namespace resonant::mechanics
