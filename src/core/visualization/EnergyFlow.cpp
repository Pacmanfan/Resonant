#include "visualization/EnergyFlow.h"

#include "foundation/Dimensions.h"

#include <Eigen/Dense>

#include <array>
#include <cmath>
#include <cstdio>
#include <map>

namespace resonant::visualization {

namespace {

constexpr double kTwoPi = 6.28318530717958647692;

std::string number(double v)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.4g", v);
    return buffer;
}

double toSi(const std::string& unit, const char* want, const std::string& what, std::string& error)
{
    const auto u = parseUnit(unit), w = parseUnit(want);
    if (!u.ok() || !w.ok() || u.value().dimension != w.value().dimension) {
        error = what + " must be in a unit of " + want + " ('" + unit + "')";
        return 0.0;
    }
    return u.value().factor / w.value().factor;
}

bool sameGrid(const FieldDataset& a, const FieldDataset& b)
{
    if (a.geometry == b.geometry)
        return true;
    if (a.geometry->kind != GeometryKind::Grid || b.geometry->kind != GeometryKind::Grid)
        return false;
    const StructuredGrid &x = a.geometry->grid, &y = b.geometry->grid;
    return x.nu == y.nu && x.nv == y.nv && x.nw == y.nw && (x.origin - y.origin).norm() <= 1e-12 * (1 + x.origin.norm()) &&
           (x.axisU - y.axisU).norm() <= 1e-12 * (1 + x.axisU.norm()) && (x.axisV - y.axisV).norm() <= 1e-12 * (1 + x.axisV.norm()) &&
           (x.axisW - y.axisW).norm() <= 1e-12 * (1 + x.axisW.norm());
}

Status harmonic(const FieldDataset& d, const char* what)
{
    if (Status s = d.validate(); !s)
        return s;
    if (d.metadata.time.kind != TimeKind::Harmonic || !d.complex)
        return Status::failure(std::string(what) + " needs harmonic phasors");
    if (d.metadata.time.phaseConvention != "e^{+j omega t}" && d.metadata.time.phaseConvention != "e^{-i omega t}")
        return Status::failure(std::string(what) + ": unknown phase convention '" + d.metadata.time.phaseConvention + "'");
    return Status::success();
}

Metadata derived(const FieldDataset& d, const QuantityInfo& q, const std::string& operation)
{
    Metadata m = d.metadata;
    if (m.derivation.empty())
        m.derivation.push_back("source: " + std::string(toString(d.metadata.provenance)) + " dataset '" + d.name + "'");
    m.derivation.push_back(operation);
    m.provenance = Provenance::Derived;
    m.quantity = q;
    m.uncertainty.clear();
    m.declareUnknown("uncertainty", "not propagated through '" + operation + "'");
    m.time = {TimeKind::Static, 0.0, "", "", "", "time-averaged over a period of the " + number(d.metadata.time.frequencyHz) + " Hz phasors"};
    return m;
}

// The particle-velocity phasors of a pressure field on a grid (m/s), from -grad p = j omega rho v.
Result<std::array<std::vector<std::complex<double>>, 3>> velocityOf(const FieldDataset& p, double rho, double factor, std::vector<std::uint8_t>& valid)
{
    using R = Result<std::array<std::vector<std::complex<double>>, 3>>;
    if (p.geometry->kind != GeometryKind::Grid || p.association != Association::Point || p.layout.rank != 0)
        return R::failure("the particle velocity is formed from a scalar pressure on a grid of samples");
    const StructuredGrid& g = p.geometry->grid;
    const int n[3] = {g.nu, g.nv, g.nw};
    const Vec3 axes[3] = {g.axisU, g.axisV, g.axisW};
    std::vector<int> sampled;
    for (int a = 0; a < 3; ++a)
        if (n[a] > 1)
            sampled.push_back(a);
    Eigen::MatrixXd basis(3, static_cast<Eigen::Index>(sampled.size()));
    for (std::size_t c = 0; c < sampled.size(); ++c)
        basis.col(static_cast<Eigen::Index>(c)) = axes[sampled[c]] / (n[sampled[c]] - 1);
    const Eigen::MatrixXd toWorld = basis * (basis.transpose() * basis).inverse();
    const double omega = kTwoPi * p.metadata.time.frequencyHz;
    // e^{+j omega t}: v = -grad p / (j omega rho); e^{-i omega t}: v = grad p / (i omega rho).
    const std::complex<double> k = p.metadata.time.phaseConvention == "e^{+j omega t}" ? -1.0 / std::complex<double>(0.0, omega * rho)
                                                                                     : 1.0 / std::complex<double>(0.0, omega * rho);
    std::array<std::vector<std::complex<double>>, 3> v;
    for (auto& c : v)
        c.assign(g.pointCount(), 0.0);
    valid.assign(g.pointCount(), 1);
    for (int w = 0; w < g.nw; ++w)
        for (int y = 0; y < g.nv; ++y)
            for (int u = 0; u < g.nu; ++u) {
                const std::size_t t = g.index(u, y, w);
                Eigen::VectorXcd d(static_cast<Eigen::Index>(sampled.size()));
                bool ok = p.valid(t);
                for (std::size_t c = 0; c < sampled.size() && ok; ++c) {
                    int lo[3] = {u, y, w}, hi[3] = {u, y, w};
                    const int a = sampled[c];
                    lo[a] = std::max(0, lo[a] - 1);
                    hi[a] = std::min(n[a] - 1, hi[a] + 1);
                    const std::size_t tl = g.index(lo[0], lo[1], lo[2]), th = g.index(hi[0], hi[1], hi[2]);
                    ok = p.valid(tl) && p.valid(th);
                    d(static_cast<Eigen::Index>(c)) = factor * (p.value(0, th) - p.value(0, tl)) / static_cast<double>(hi[a] - lo[a]);
                }
                if (!ok) {
                    valid[t] = 0;
                    continue;
                }
                const Eigen::Vector3cd grad = toWorld.cast<std::complex<double>>() * d;
                for (int c = 0; c < 3; ++c)
                    v[static_cast<std::size_t>(c)][t] = k * grad(c);
            }
    return v;
}

}  // namespace

Result<FieldDataset> poyntingVector(const FieldDataset& e, const FieldDataset& h)
{
    using R = Result<FieldDataset>;
    if (Status s = harmonic(e, "the Poynting vector"); !s)
        return R::failure(s.message());
    if (Status s = harmonic(h, "the Poynting vector"); !s)
        return R::failure(s.message());
    if (e.layout.rank != 1 || h.layout.rank != 1)
        return R::failure("the Poynting vector is formed of the E and H vector fields");
    if (!sameGrid(e, h) || e.association != h.association || e.tupleCount() != h.tupleCount())
        return R::failure("E and H must be on the same samples");
    if (e.metadata.time.frequencyHz != h.metadata.time.frequencyHz || e.metadata.time.amplitude != h.metadata.time.amplitude ||
        e.metadata.time.phaseConvention != h.metadata.time.phaseConvention)
        return R::failure("E and H must be phasors of one frequency, convention and amplitude meaning");
    std::string error;
    const double fe = toSi(e.metadata.quantity.unit, "V/m", "E", error), fh = toSi(h.metadata.quantity.unit, "A/m", "H", error);
    if (!error.empty())
        return R::failure(error);
    const double half = e.metadata.time.amplitude == "rms" ? 1.0 : 0.5;
    const std::size_t n = e.tupleCount();
    std::array<std::vector<double>, 3> s;
    for (auto& c : s)
        c.assign(n, 0.0);
    std::vector<std::uint8_t> valid(n, 1);
    bool any = false;
    for (std::size_t t = 0; t < n; ++t) {
        if (!e.valid(t) || !h.valid(t)) {
            valid[t] = 0;
            any = true;
            continue;
        }
        const Eigen::Vector3cd ev = fe * e.vector(0, t), hv = fh * h.vector(0, t);
        const Eigen::Vector3d sv = half * ev.cross(Eigen::Vector3cd(hv.conjugate())).real();
        for (int c = 0; c < 3; ++c)
            s[static_cast<std::size_t>(c)][t] = sv(c);
    }
    FieldDataset out;
    out.id = e.id + "/poynting";
    out.name = "time-averaged Poynting vector";
    out.geometry = e.geometry;
    out.association = e.association;
    out.layout = ComponentLayout::vector();
    out.metadata = derived(e, {"poynting_flux", "time-averaged Poynting vector", "W/m^2"},
                           std::string("S = ") + (half == 0.5 ? "1/2 " : "") + "Re(E x H*) from '" + e.name + "' and '" + h.name + "' (" +
                               e.metadata.time.amplitude + " phasors)");
    out.frames.push_back({0.0, {ValueView::own(s[0]), ValueView::own(s[1]), ValueView::own(s[2])}});
    if (any)
        out.mask = Mask{ValueView::own(valid), true, "E or H is masked there"};
    if (Status st = out.validate(); !st)
        return R::failure(st.message());
    return out;
}

Result<FieldDataset> acousticIntensity(const FieldDataset& p, double rho)
{
    using R = Result<FieldDataset>;
    if (Status s = harmonic(p, "the acoustic intensity"); !s)
        return R::failure(s.message());
    if (!(rho > 0.0))
        return R::failure("the intensity needs the fluid's density (kg/m^3, > 0)");
    std::string error;
    const double factor = toSi(p.metadata.quantity.unit, "Pa", "the pressure", error);
    if (!error.empty())
        return R::failure(error);
    std::vector<std::uint8_t> valid;
    auto v = velocityOf(p, rho, factor, valid);
    if (!v)
        return R::failure(v.message());
    const double half = p.metadata.time.amplitude == "rms" ? 1.0 : 0.5;
    std::array<std::vector<double>, 3> intensity;
    for (int c = 0; c < 3; ++c) {
        intensity[static_cast<std::size_t>(c)].assign(p.tupleCount(), 0.0);
        for (std::size_t t = 0; t < p.tupleCount(); ++t)
            intensity[static_cast<std::size_t>(c)][t] = half * (factor * p.value(0, t) * std::conj(v.value()[static_cast<std::size_t>(c)][t])).real();
    }
    bool any = false;
    for (std::uint8_t ok : valid)
        any = any || !ok;
    FieldDataset out;
    out.id = p.id + "/intensity";
    out.name = "time-averaged acoustic intensity";
    out.geometry = p.geometry;
    out.layout = ComponentLayout::vector();
    out.metadata = derived(p, {"acoustic_intensity", "time-averaged acoustic intensity", "W/m^2"},
                           std::string("I = ") + (half == 0.5 ? "1/2 " : "") + "Re(p v*), v = -grad p / (j omega rho) by central differences, rho = " +
                               number(rho) + " kg/m^3 (linear inviscid fluid at rest: the momentum equation, an assumption of this derivation)");
    out.frames.push_back({0.0, {ValueView::own(intensity[0]), ValueView::own(intensity[1]), ValueView::own(intensity[2])}});
    if (any)
        out.mask = Mask{ValueView::own(valid), true, "the pressure gradient uses a masked sample"};
    if (Status st = out.validate(); !st)
        return R::failure(st.message());
    return out;
}

Result<FieldDataset> acousticEnergyDensity(const FieldDataset& p, double rho, double c)
{
    using R = Result<FieldDataset>;
    if (Status s = harmonic(p, "the acoustic energy density"); !s)
        return R::failure(s.message());
    if (!(rho > 0.0) || !(c > 0.0))
        return R::failure("the energy density needs the fluid's density and sound speed (> 0)");
    std::string error;
    const double factor = toSi(p.metadata.quantity.unit, "Pa", "the pressure", error);
    if (!error.empty())
        return R::failure(error);
    std::vector<std::uint8_t> valid;
    auto v = velocityOf(p, rho, factor, valid);
    if (!v)
        return R::failure(v.message());
    const double quarter = p.metadata.time.amplitude == "rms" ? 0.5 : 0.25;
    std::vector<double> w(p.tupleCount(), 0.0);
    bool any = false;
    for (std::size_t t = 0; t < w.size(); ++t) {
        any = any || !valid[t];
        double kinetic = 0.0;
        for (int k = 0; k < 3; ++k)
            kinetic += std::norm(v.value()[static_cast<std::size_t>(k)][t]);
        w[t] = quarter * (std::norm(factor * p.value(0, t)) / (rho * c * c) + rho * kinetic);
    }
    FieldDataset out;
    out.id = p.id + "/energy_density";
    out.name = "time-averaged acoustic energy density";
    out.geometry = p.geometry;
    out.metadata = derived(p, {"energy_density", "time-averaged acoustic energy density", "J/m^3"},
                           std::string("w = ") + (quarter == 0.25 ? "1/4" : "1/2") + " (|p|^2 / (rho c^2) + rho |v|^2), rho = " + number(rho) + " kg/m^3, c = " +
                               number(c) + " m/s, v from the momentum equation");
    out.frames.push_back({0.0, {ValueView::own(w)}});
    if (any)
        out.mask = Mask{ValueView::own(valid), true, "the pressure gradient uses a masked sample"};
    if (Status st = out.validate(); !st)
        return R::failure(st.message());
    return out;
}

}  // namespace resonant::visualization

namespace resonant::visualization {

namespace {

double scalarOf(const nlohmann::json& v)
{
    if (v.is_number())
        return v.get<double>();
    if (v.is_array() && !v.empty() && v[0].is_number())
        return v[0].get<double>();
    return 0.0;
}

}  // namespace

Result<EnergyPathway> energyPathway(const nlohmann::json& report, const std::string& family)
{
    using R = Result<EnergyPathway>;
    if (!report.is_object() || !report.contains("flows") || !report.contains("breakdown"))
        return R::failure("not an accounting report (it has no flows and no breakdown)");
    EnergyPathway p;
    const nlohmann::json breakdown = report.at("breakdown");
    bool found = false;
    for (const nlohmann::json& b : breakdown)
        if (b.value("family", std::string()) == family) {
            found = true;
            p.unit = b.value("unit", std::string());
            p.input = scalarOf(b.value("input", nlohmann::json()));
            p.output = scalarOf(b.value("output", nlohmann::json()));
            p.dissipated = scalarOf(b.value("dissipated", nlohmann::json()));
            p.stored = scalarOf(b.value("stored", nlohmann::json()));
            p.residual = scalarOf(b.value("residual", nlohmann::json()));
            p.status = b.value("status", std::string("unknown"));
        }
    if (!found)
        return R::failure("the report accounts no " + family + ": nothing to draw");
    const nlohmann::json flows = report.at("flows");
    const nlohmann::json nodes = flows.value("nodes", nlohmann::json::array());
    const nlohmann::json edges = flows.value("edges", nlohmann::json::array());
    std::map<std::string, std::size_t> index;
    for (const nlohmann::json& n : nodes) {
        FlowStage s;
        s.id = n.value("id", std::string());
        s.name = n.value("name", s.id);
        s.domain = n.value("domain", std::string());
        s.member = n.value("member", true);
        if (family == "energy")
            s.stored = n.value("storedChange", 0.0);
        index[s.id] = p.stages.size();
        p.stages.push_back(std::move(s));
    }
    double largest = 0.0;
    for (const nlohmann::json& e : edges) {
        if (e.value("family", std::string()) != family)
            continue;
        FlowBand b;
        b.from = e.value("from", std::string());
        b.to = e.value("to", std::string());
        b.role = e.value("role", std::string());
        b.amount = e.value("magnitude", scalarOf(e.value("amount", nlohmann::json())));
        if (!index.count(b.from) || !index.count(b.to))
            continue;
        largest = std::max(largest, std::abs(b.amount));
        p.stages[index[b.to]].received += b.amount;
        if (b.role == "dissipated")
            p.stages[index[b.from]].dissipated += b.amount;
        else
            p.stages[index[b.from]].passed += b.amount;
        p.bands.push_back(std::move(b));
    }
    for (FlowBand& b : p.bands)
        b.width = largest > 0.0 ? std::abs(b.amount) / largest : 0.0;
    // Columns: the longest chain of transfers from a stage that receives nothing (sources first).
    for (std::size_t round = 0; round < p.stages.size(); ++round) {
        bool changed = false;
        for (const FlowBand& b : p.bands) {
            FlowStage& to = p.stages[index[b.to]];
            const int want = p.stages[index[b.from]].column + 1;
            if (to.column < want && want < static_cast<int>(p.stages.size())) {
                to.column = want;
                changed = true;
            }
        }
        if (!changed)
            break;
    }
    p.notes.push_back("band widths proportional to the calculated amounts (" + p.unit + "); nothing is drawn that the report does not contain");
    p.notes.push_back("balance: input " + number(p.input) + ", output " + number(p.output) + ", dissipated " + number(p.dissipated) + ", stored " +
                      number(p.stored) + ", unaccounted residual " + number(p.residual) + " " + p.unit + " (" + p.status + ")");
    return p;
}

}  // namespace resonant::visualization
