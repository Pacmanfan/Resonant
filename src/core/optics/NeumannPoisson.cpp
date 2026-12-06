#include "optics/NeumannPoisson.h"

#include <cmath>

namespace resonant::optics {

namespace {
constexpr double kPi = 3.14159265358979323846;

Eigen::MatrixXd dct2(int n)
{
    Eigen::MatrixXd c(n, n);
    for (int k = 0; k < n; ++k) {
        const double s = k == 0 ? std::sqrt(1.0 / n) : std::sqrt(2.0 / n);
        for (int i = 0; i < n; ++i)
            c(k, i) = s * std::cos(kPi * k * (i + 0.5) / n);
    }
    return c;
}

using RowMajor = Eigen::Matrix<double, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor>;
}  // namespace

NeumannPoisson::NeumannPoisson(int nx, int ny, double hx, double hy)
    : nx_(nx), ny_(ny), hx_(hx), hy_(hy), cx_(dct2(nx)), cy_(dct2(ny)), mu_(ny, nx)
{
    for (int l = 0; l < ny; ++l)
        for (int k = 0; k < nx; ++k) {
            const double sx = std::sin(kPi * k / (2.0 * nx)), sy = std::sin(kPi * l / (2.0 * ny));
            mu_(l, k) = 4 * sx * sx / (hx * hx) + 4 * sy * sy / (hy * hy);
        }
}

std::vector<double> NeumannPoisson::solve(const std::vector<double>& f, double lambda) const
{
    RowMajor F = Eigen::Map<const RowMajor>(f.data(), ny_, nx_);
    F.array() -= F.mean();
    // To the cosine basis: F_hat = Cy F Cx^T.
    Eigen::MatrixXd hat = cy_ * F * cx_.transpose();
    for (int l = 0; l < ny_; ++l)
        for (int k = 0; k < nx_; ++k) {
            const double m = mu_(l, k);
            hat(l, k) = (k == 0 && l == 0) ? 0.0 : -hat(l, k) / (m + lambda * m * m);
        }
    RowMajor U = cy_.transpose() * hat * cx_;
    return std::vector<double>(U.data(), U.data() + U.size());
}

std::vector<double> NeumannPoisson::apply(const std::vector<double>& u) const
{
    std::vector<double> out(u.size(), 0.0);
    for (int j = 0; j < ny_; ++j)
        for (int i = 0; i < nx_; ++i) {
            const double c = u[std::size_t(j) * nx_ + i];
            double s = 0;
            if (i > 0)
                s += (u[std::size_t(j) * nx_ + i - 1] - c) / (hx_ * hx_);
            if (i + 1 < nx_)
                s += (u[std::size_t(j) * nx_ + i + 1] - c) / (hx_ * hx_);
            if (j > 0)
                s += (u[std::size_t(j - 1) * nx_ + i] - c) / (hy_ * hy_);
            if (j + 1 < ny_)
                s += (u[std::size_t(j + 1) * nx_ + i] - c) / (hy_ * hy_);
            out[std::size_t(j) * nx_ + i] = s;
        }
    return out;
}

}  // namespace resonant::optics
