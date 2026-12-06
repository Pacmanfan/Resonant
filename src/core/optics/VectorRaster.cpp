#include "optics/VectorRaster.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace resonant::optics {

using V2 = Eigen::Vector2d;

void fillPolygons(Raster& r, const std::vector<Polyline>& rings, double value, bool evenOdd)
{
    constexpr int S = 4;  // subsamples per cell side
    double y0 = std::numeric_limits<double>::infinity(), y1 = -y0, x0 = y0, x1 = -y0;
    for (const Polyline& ring : rings)
        for (const V2& p : ring) {
            x0 = std::min(x0, p.x());
            x1 = std::max(x1, p.x());
            y0 = std::min(y0, p.y());
            y1 = std::max(y1, p.y());
        }
    if (!(x1 > x0) || !(y1 > y0))
        return;
    const int j0 = std::max(0, int(std::floor(y0))), j1 = std::min(r.ny - 1, int(std::ceil(y1)));
    const int i0 = std::max(0, int(std::floor(x0))), i1 = std::min(r.nx - 1, int(std::ceil(x1)));
    std::vector<double> coverage(std::size_t(std::max(0, i1 - i0 + 1)));
    std::vector<std::pair<double, int>> crossings;
    for (int j = j0; j <= j1; ++j) {
        std::fill(coverage.begin(), coverage.end(), 0.0);
        for (int sj = 0; sj < S; ++sj) {
            const double y = j + (sj + 0.5) / S;
            crossings.clear();
            for (const Polyline& ring : rings) {
                const std::size_t n = ring.size();
                for (std::size_t k = 0; k < n; ++k) {
                    const V2& a = ring[k];
                    const V2& b = ring[(k + 1) % n];
                    if ((a.y() <= y) == (b.y() <= y))
                        continue;
                    const double x = a.x() + (y - a.y()) * (b.x() - a.x()) / (b.y() - a.y());
                    crossings.push_back({x, b.y() > a.y() ? 1 : -1});
                }
            }
            std::sort(crossings.begin(), crossings.end());
            // Spans inside the shape along this subsample row.
            int winding = 0;
            for (std::size_t c = 0; c + 1 < crossings.size(); ++c) {
                winding += evenOdd ? 1 : crossings[c].second;
                const bool inside = evenOdd ? (winding % 2) != 0 : winding != 0;
                if (!inside)
                    continue;
                // Subsample columns si with xa <= i0 + (si + 0.5) / S < xb.
                const int total = S * (i1 - i0 + 1);
                const int from = std::max(0, int(std::ceil((crossings[c].first - i0) * S - 0.5)));
                const int to = std::min(total, int(std::ceil((crossings[c + 1].first - i0) * S - 0.5)));
                for (int si = from; si < to; ++si)
                    coverage[std::size_t(si / S)] += 1.0 / (S * S);
            }
        }
        for (int i = i0; i <= i1; ++i) {
            const double c = std::min(1.0, coverage[std::size_t(i - i0)]);
            r.at(i, j) += (value - r.at(i, j)) * c;
        }
    }
}

void strokePolylines(Raster& r, const std::vector<Polyline>& lines, double width, double value)
{
    // The largest coverage of each cell by any segment, then one paint (segments overlap at joins).
    Raster cover(r.nx, r.ny, 0.0);
    const double half = 0.5 * width;
    auto segment = [&](const V2& a, const V2& b) {
        const int i0 = std::max(0, int(std::floor(std::min(a.x(), b.x()) - half - 1)));
        const int i1 = std::min(r.nx - 1, int(std::ceil(std::max(a.x(), b.x()) + half + 1)));
        const int j0 = std::max(0, int(std::floor(std::min(a.y(), b.y()) - half - 1)));
        const int j1 = std::min(r.ny - 1, int(std::ceil(std::max(a.y(), b.y()) + half + 1)));
        const V2 d = b - a;
        const double len2 = d.squaredNorm();
        for (int j = j0; j <= j1; ++j)
            for (int i = i0; i <= i1; ++i) {
                const V2 p(i + 0.5, j + 0.5);
                const double t = len2 > 0 ? std::clamp((p - a).dot(d) / len2, 0.0, 1.0) : 0.0;
                const double dist = (p - (a + t * d)).norm();
                // A cell's coverage by a straight edge at signed distance (half - dist) from its centre.
                const double c = std::clamp(0.5 + (half - dist), 0.0, 1.0);
                cover.at(i, j) = std::max(cover.at(i, j), c);
            }
    };
    for (const Polyline& line : lines) {
        if (line.size() == 1)
            segment(line[0], line[0]);
        for (std::size_t k = 0; k + 1 < line.size(); ++k)
            segment(line[k], line[k + 1]);
    }
    for (std::size_t k = 0; k < r.v.size(); ++k)
        r.v[k] += (value - r.v[k]) * cover.v[k];
}

Raster blurred(const Raster& r, double sigma)
{
    if (!(sigma > 0) || r.nx == 0 || r.ny == 0)
        return r;
    const int radius = std::max(1, int(std::ceil(3 * sigma)));
    std::vector<double> k(std::size_t(2 * radius + 1));
    double sum = 0;
    for (int q = -radius; q <= radius; ++q)
        sum += k[std::size_t(q + radius)] = std::exp(-0.5 * q * q / (sigma * sigma));
    for (double& w : k)
        w /= sum;
    Raster tmp(r.nx, r.ny), out(r.nx, r.ny);
    for (int j = 0; j < r.ny; ++j)
        for (int i = 0; i < r.nx; ++i) {
            double a = 0;
            for (int q = -radius; q <= radius; ++q)
                a += k[std::size_t(q + radius)] * r.at(std::clamp(i + q, 0, r.nx - 1), j);
            tmp.at(i, j) = a;
        }
    for (int j = 0; j < r.ny; ++j)
        for (int i = 0; i < r.nx; ++i) {
            double a = 0;
            for (int q = -radius; q <= radius; ++q)
                a += k[std::size_t(q + radius)] * tmp.at(i, std::clamp(j + q, 0, r.ny - 1));
            out.at(i, j) = a;
        }
    return out;
}

Raster resampled(const Raster& r, int nx, int ny)
{
    Raster out(nx, ny, 0.0);
    if (r.nx == 0 || r.ny == 0)
        return out;
    // Each output cell averages the input cells it overlaps, weighted by the overlap.
    const double sx = double(r.nx) / nx, sy = double(r.ny) / ny;
    for (int j = 0; j < ny; ++j) {
        const double y0 = j * sy, y1 = (j + 1) * sy;
        for (int i = 0; i < nx; ++i) {
            const double x0 = i * sx, x1 = (i + 1) * sx;
            double acc = 0, area = 0;
            for (int b = int(std::floor(y0)); b < std::min(r.ny, int(std::ceil(y1))); ++b) {
                const double wy = std::min(y1, b + 1.0) - std::max(y0, double(b));
                for (int a = int(std::floor(x0)); a < std::min(r.nx, int(std::ceil(x1))); ++a) {
                    const double w = wy * (std::min(x1, a + 1.0) - std::max(x0, double(a)));
                    acc += w * r.at(a, b);
                    area += w;
                }
            }
            out.at(i, j) = area > 0 ? acc / area : 0.0;
        }
    }
    return out;
}

double sampleBilinear(const Raster& r, double x, double y)
{
    const double X = x - 0.5, Y = y - 0.5;
    const int i0 = int(std::floor(X)), j0 = int(std::floor(Y));
    const double fx = X - i0, fy = Y - j0;
    auto v = [&](int i, int j) { return (i < 0 || j < 0 || i >= r.nx || j >= r.ny) ? 0.0 : r.at(i, j); };
    if (x < 0 || y < 0 || x > r.nx || y > r.ny)
        return 0.0;
    auto c = [&](int i, int j) { return v(std::clamp(i, 0, r.nx - 1), std::clamp(j, 0, r.ny - 1)); };
    return (1 - fy) * ((1 - fx) * c(i0, j0) + fx * c(i0 + 1, j0)) + fy * ((1 - fx) * c(i0, j0 + 1) + fx * c(i0 + 1, j0 + 1));
}

}  // namespace resonant::optics
