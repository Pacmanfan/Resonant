#include "oscillators/EnergyTransfer.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace resonant::oscillators {

bool connected(const NonlinearNetwork& net, int a, int b)
{
    const int n = net.linear.size();
    if (a < 0 || b < 0 || a >= n || b >= n)
        return false;
    if (a == b)
        return true;
    // Union-find over every two-coordinate connection.
    std::vector<int> parent(static_cast<size_t>(n));
    std::iota(parent.begin(), parent.end(), 0);
    const auto find = [&](int i) {
        while (parent[static_cast<size_t>(i)] != i)
            i = parent[static_cast<size_t>(i)] = parent[static_cast<size_t>(parent[static_cast<size_t>(i)])];
        return i;
    };
    const auto join = [&](int i, int j) {
        if (i >= 0 && j >= 0)
            parent[static_cast<size_t>(find(i))] = find(j);
    };
    for (const Spring& s : net.linear.springs)
        if (s.k != 0.0)
            join(s.i, s.j);
    for (const Damper& d : net.linear.dampers)
        if (d.c != 0.0)
            join(d.i, d.j);
    for (const NonlinearElement& e : net.elements)
        join(e.i, e.j);
    const auto matrix = [&](const Eigen::MatrixXd& m) {
        for (int i = 0; i < m.rows(); ++i)
            for (int j = i + 1; j < m.cols(); ++j)
                if (m(i, j) != 0.0)
                    join(i, j);
    };
    matrix(net.linear.massMatrix);
    matrix(net.linear.stiffnessMatrix);
    for (const auto& [name, c] : net.linear.dampingByMechanism)
        matrix(c);
    return find(a) == find(b);
}

Result<EnergyTransfer> energyTransfer(const NonlinearRecord& r, int from, int to)
{
    using R = Result<EnergyTransfer>;
    const int n = static_cast<int>(r.energy.size());
    if (from < 0 || to < 0 || from >= n || to >= n || from == to)
        return R::failure("an energy transfer is between two different coordinates of the record");
    const size_t samples = r.time.size();
    if (samples < 8)
        return R::failure("the record is too short for an energy-transfer analysis");
    EnergyTransfer t;
    t.from = from;
    t.to = to;
    const auto& ef = r.energy[static_cast<size_t>(from)];
    const auto& et = r.energy[static_cast<size_t>(to)];
    const double stored0 = r.kinetic.front() + r.potential.front();
    // The reference: what was put into the network (initially, and by the drive since).
    double reference = stored0;
    for (double s : r.supplied)
        reference = std::max(reference, stored0 + s);
    if (!(reference > 0.0))
        return R::failure("the network holds no energy: nothing to transfer");
    t.initialEnergy = reference;
    for (size_t i = 0; i < samples; ++i) {
        t.maximumTransferFraction = std::max(t.maximumTransferFraction, et[i] / reference);
        t.maximumCouplingFraction = std::max(t.maximumCouplingFraction, std::abs(r.couplingEnergy[i]) / reference);
    }
    t.localized = t.maximumTransferFraction < 0.5;
    // The exchange is slow against the oscillation: the maxima of E_to that count are the
    // maxima of its envelope. A maximum counts when it is the largest value within a quarter
    // of the spacing of the dominant envelope period, found from the envelope's mean crossings.
    const double mean = std::accumulate(et.begin(), et.end(), 0.0) / static_cast<double>(samples);
    std::vector<size_t> rising;
    for (size_t i = 1; i < samples; ++i)
        if (et[i - 1] < mean && et[i] >= mean)
            rising.push_back(i);
    // Between successive rising crossings of the mean lies one envelope maximum, when the
    // crossings are well separated (crossings a few samples apart are the carrier's ripple:
    // merge those closer than a tenth of the largest gap).
    std::vector<size_t> starts;
    size_t largestGap = 0;
    for (size_t k = 1; k < rising.size(); ++k)
        largestGap = std::max(largestGap, rising[k] - rising[k - 1]);
    for (size_t k = 0; k < rising.size(); ++k)
        if (starts.empty() || rising[k] - starts.back() > std::max<size_t>(2, largestGap / 2))
            starts.push_back(rising[k]);
    std::vector<size_t> maxima;
    for (size_t k = 0; k < starts.size(); ++k) {
        const size_t end = k + 1 < starts.size() ? starts[k + 1] : samples;
        maxima.push_back(static_cast<size_t>(std::max_element(et.begin() + static_cast<long>(starts[k]), et.begin() + static_cast<long>(end)) - et.begin()));
    }
    if (maxima.empty())
        maxima.push_back(static_cast<size_t>(std::max_element(et.begin(), et.end()) - et.begin()));
    t.transferTime = r.time[maxima.front()];
    t.remainingFraction = ef[maxima.front()] / reference;
    if (maxima.size() >= 2 && maxima.back() + 1 < samples)
        t.exchangePeriod = (r.time[maxima.back()] - r.time[maxima.front()]) / static_cast<double>(maxima.size() - 1);
    return t;
}

Result<Network> linearized(const NonlinearNetwork& net, const std::vector<double>& about)
{
    using R = Result<Network>;
    if (Status s = net.validate(); !s)
        return R::failure(s.message());
    const int n = net.linear.size();
    if (!about.empty() && static_cast<int>(about.size()) != n)
        return R::failure("the state to linearize about needs one displacement per coordinate");
    Network out;
    out.names = net.linear.names;
    out.masses = net.linear.masses;
    out.unitsNote = net.linear.unitsNote;
    out.massMatrix = net.linear.M();
    out.stiffnessMatrix = net.linear.K();
    out.dampingByMechanism = net.linear.dampingMatrices();
    const auto add = [](Eigen::MatrixXd& m, int i, int j, double v) {
        m(i, i) += v;
        if (j >= 0) {
            m(j, j) += v;
            m(i, j) -= v;
            m(j, i) -= v;
        }
    };
    for (const NonlinearElement& e : net.elements) {
        const double x = about.empty() ? 0.0 : about[static_cast<size_t>(e.i)] - (e.j >= 0 ? about[static_cast<size_t>(e.j)] : 0.0);
        if (e.conservative()) {
            add(out.stiffnessMatrix, e.i, e.j, e.tangent(x));
        } else {
            // d force / d velocity at rest, by a central difference far below any reference velocity.
            const double h = 1e-9;
            const double c = (e.force(x, h) - e.force(x, -h)) / (2.0 * h);
            if (c > 0.0) {
                auto [it, inserted] = out.dampingByMechanism.try_emplace(e.name, Eigen::MatrixXd::Zero(n, n));
                add(it->second, e.i, e.j, c);
            }
        }
    }
    return out;
}

}  // namespace resonant::oscillators
