#include "oscillators/NonlinearNetwork.h"

#include "simulation/Job.h"

#include <Eigen/Eigenvalues>

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <memory>
#include <set>

namespace resonant::oscillators {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kBig = 1e30;

enum class Kind { Polynomial, Pendulum, Piecewise, Saturating, QuadraticDrag, AmplitudeDamping, Coulomb, Unknown };

Kind kindOf(std::string_view k)
{
    if (k == "polynomial-stiffness") return Kind::Polynomial;
    if (k == "pendulum") return Kind::Pendulum;
    if (k == "piecewise-stiffness") return Kind::Piecewise;
    if (k == "saturating-spring") return Kind::Saturating;
    if (k == "quadratic-drag") return Kind::QuadraticDrag;
    if (k == "amplitude-dependent-damping") return Kind::AmplitudeDamping;
    if (k == "coulomb-friction") return Kind::Coulomb;
    return Kind::Unknown;
}

double logCosh(double a)
{
    a = std::abs(a);
    return a - std::log(2.0) + std::log1p(std::exp(-2.0 * a));
}

// An element with its parameters resolved: the inner loop reads no map.
struct Law {
    Kind kind = Kind::Unknown;
    int i = 0, j = -1;
    double a = 0.0, b = 0.0, c = 0.0, d = 0.0;
    bool conservative = true;

    double force(double x, double v) const
    {
        switch (kind) {
        case Kind::Polynomial: return x * (d + x * (a + x * (b + c * x * x)));
        case Kind::Pendulum: return a * std::sin(x);
        case Kind::Piecewise: return std::abs(x) > b ? a * (std::abs(x) - b) * (x > 0.0 ? 1.0 : -1.0) : 0.0;
        case Kind::Saturating: return b * std::tanh(a * x / b);
        case Kind::QuadraticDrag: return a * v * std::abs(v);
        case Kind::AmplitudeDamping: return a * x * x * v;
        case Kind::Coulomb: return a * std::tanh(v / b);
        case Kind::Unknown: break;
        }
        return 0.0;
    }
    double stored(double x) const
    {
        switch (kind) {
        case Kind::Polynomial: return x * x * (d / 2.0 + x * (a / 3.0 + x * (b / 4.0 + c * x * x / 6.0)));
        case Kind::Pendulum: return a * (1.0 - std::cos(x));
        case Kind::Piecewise: return std::abs(x) > b ? 0.5 * a * (std::abs(x) - b) * (std::abs(x) - b) : 0.0;
        case Kind::Saturating: return b * b / a * logCosh(a * x / b);
        default: return 0.0;
        }
    }
    double tangent(double x) const
    {
        switch (kind) {
        case Kind::Polynomial: return d + x * (2.0 * a + x * (3.0 * b + 5.0 * c * x * x));
        case Kind::Pendulum: return a * std::cos(x);
        case Kind::Piecewise: return std::abs(x) > b ? a : 0.0;
        case Kind::Saturating: {
            const double ch = std::cosh(a * x / b);
            return a / (ch * ch);
        }
        default: return 0.0;
        }
    }
};

double parameter(const NonlinearElement& e, const NonlinearComponent& c, const char* name)
{
    const auto it = e.parameters.find(name);
    if (it != e.parameters.end())
        return it->second;
    for (const ComponentParameter& p : c.parameters)
        if (p.name == name)
            return p.fallback;
    return 0.0;
}

Law lawOf(const NonlinearElement& e)
{
    Law l;
    l.kind = kindOf(e.kind);
    l.i = e.i;
    l.j = e.j;
    const NonlinearComponent* c = findNonlinearComponent(e.kind);
    if (!c)
        return l;
    l.conservative = c->conservative;
    const auto p = [&](const char* name) { return parameter(e, *c, name); };
    switch (l.kind) {
    case Kind::Polynomial: l.a = p("quadratic"), l.b = p("cubic"), l.c = p("quintic"), l.d = p("linear"); break;
    case Kind::Pendulum: l.a = p("mass") * p("gravity") * p("length"); break;
    case Kind::Piecewise: l.a = p("stiffness"), l.b = p("gap"); break;
    case Kind::Saturating: l.a = p("stiffness"), l.b = p("limit"); break;
    case Kind::QuadraticDrag: l.a = p("coefficient"); break;
    case Kind::AmplitudeDamping: l.a = p("coefficient"); break;
    case Kind::Coulomb: l.a = p("force"), l.b = p("referenceVelocity"); break;
    case Kind::Unknown: break;
    }
    return l;
}

// The assembled equations of motion and their energies.
struct Assembly {
    int n = 0;
    Eigen::MatrixXd M, Minv, K, C;
    std::vector<std::pair<std::string, Eigen::MatrixXd>> mechanisms;
    std::vector<Law> laws;
    std::vector<double> ownStiffness;  // the grounded linear stiffness of each coordinate (row sums of K)

    explicit Assembly(const NonlinearNetwork& net)
    {
        n = net.linear.size();
        M = net.linear.M();
        Minv = M.inverse();
        K = net.linear.K();
        C = net.linear.C();
        for (const auto& [name, m] : net.linear.dampingMatrices())
            mechanisms.emplace_back(name, m);
        for (const NonlinearElement& e : net.elements)
            laws.push_back(lawOf(e));
        for (int i = 0; i < n; ++i)
            ownStiffness.push_back(K.row(i).sum());
    }
    static double rel(const Eigen::Ref<const Eigen::VectorXd>& q, const Law& l) { return q(l.i) - (l.j >= 0 ? q(l.j) : 0.0); }
    // The nonlinear forces on the coordinates (to be subtracted), and each element's force.
    void elementForces(const Eigen::VectorXd& x, const Eigen::VectorXd& v, Eigen::VectorXd& onCoordinates, std::vector<double>* each = nullptr) const
    {
        onCoordinates.setZero(n);
        for (size_t e = 0; e < laws.size(); ++e) {
            const Law& l = laws[e];
            const double f = l.force(rel(x, l), rel(v, l));
            onCoordinates(l.i) += f;
            if (l.j >= 0)
                onCoordinates(l.j) -= f;
            if (each)
                (*each)[e] = f;
        }
    }
    double kinetic(const Eigen::VectorXd& v) const { return 0.5 * v.dot(M * v); }
    double potential(const Eigen::VectorXd& x) const
    {
        double u = 0.5 * x.dot(K * x);
        for (const Law& l : laws)
            u += l.stored(rel(x, l));
        return u;
    }
    // The highest natural angular frequency of the network linearized about x.
    double highestOmega(const Eigen::VectorXd& x) const
    {
        Eigen::MatrixXd kt = K;
        for (const Law& l : laws) {
            const double t = l.tangent(rel(x, l));
            kt(l.i, l.i) += t;
            if (l.j >= 0) {
                kt(l.j, l.j) += t;
                kt(l.i, l.j) -= t;
                kt(l.j, l.i) -= t;
            }
        }
        const Eigen::VectorXcd ev = (Minv * kt).eigenvalues();
        double w2 = 0.0;
        for (int i = 0; i < ev.size(); ++i)
            w2 = std::max(w2, std::abs(ev(i)));
        return std::sqrt(w2);
    }
};

Status checkInitial(const std::vector<double>& x0, const std::vector<double>& v0, int n)
{
    if ((!x0.empty() && static_cast<int>(x0.size()) != n) || (!v0.empty() && static_cast<int>(v0.size()) != n))
        return Status::failure("the initial state needs one displacement and one velocity per coordinate");
    for (double v : x0)
        if (!std::isfinite(v))
            return Status::failure("the initial state must be finite");
    for (double v : v0)
        if (!std::isfinite(v))
            return Status::failure("the initial state must be finite");
    return Status::success();
}

}  // namespace

const std::vector<NonlinearComponent>& nonlinearComponents()
{
    static const std::vector<NonlinearComponent> c = {
        {"polynomial-stiffness", "Polynomial stiffness", "f = k1 x + k2 x^2 + k3 x^3 + k5 x^5", "U = k1 x^2 / 2 + k2 x^3 / 3 + k3 x^4 / 4 + k5 x^6 / 6", true,
         {{"linear", "N/m", "k1: a linear term, which may be negative (a snap-through or buckled element: two wells when k3 > 0)", -kBig, kBig, false, 0.0},
          {"quadratic", "N/m^2", "k2: the asymmetric (quadratic) coefficient", -kBig, kBig, false, 0.0},
          {"cubic", "N/m^3", "k3: the cubic (Duffing) coefficient; positive hardens, negative softens", -kBig, kBig, false, 0.0},
          {"quintic", "N/m^5", "k5: the quintic coefficient", -kBig, kBig, false, 0.0}},
         "any displacement when the highest coefficient hardens; with a softening highest coefficient only inside the potential well around the origin",
         "a truncated expansion of a restoring force about the rest position: the coefficients are not valid beyond the displacements they were "
         "fitted or derived for; outside a softening well the motion is unbounded"},
        {"pendulum", "Pendulum (gravity torque)", "f = m g L sin(x), x the angle from the hanging position", "U = m g L (1 - cos x)", true,
         {{"mass", "kg", "m: the point mass", 1e-300, kBig, true, 0.0},
          {"length", "m", "L: the distance from the pivot to the mass", 1e-300, kBig, true, 0.0},
          {"gravity", "m/s^2", "g: the gravitational acceleration", 1e-300, kBig, false, 9.80665}},
         "any angle (rotation over the top included)",
         "a point mass on a rigid massless rod in a uniform field; the coordinate is an angle (rad), its inertia m L^2 belongs to the network; a "
         "distributed (physical) pendulum needs its own inertia and centre-of-mass distance"},
        {"piecewise-stiffness", "Piecewise stiffness with a gap", "f = k (|x| - g) sign(x) for |x| > g, 0 inside the gap", "U = k (|x| - g)^2 / 2 for |x| > g", true,
         {{"stiffness", "N/m", "k: the stiffness engaged beyond the gap", 0.0, kBig, true, 0.0},
          {"gap", "m", "g: the half-width of the dead zone (0: a plain spring)", 0.0, kBig, false, 0.0}},
         "any displacement",
         "an elastic stop: contact is lossless and instantaneous (no impact damping, no restitution coefficient); the force is continuous but its "
         "slope is not, which lowers the integrators' order at the crossings"},
        {"saturating-spring", "Saturating spring", "f = F_s tanh(k x / F_s)", "U = (F_s^2 / k) ln cosh(k x / F_s)", true,
         {{"stiffness", "N/m", "k: the stiffness at small displacement", 1e-300, kBig, true, 0.0},
          {"limit", "N", "F_s: the force the element saturates at", 1e-300, kBig, true, 0.0}},
         "any displacement",
         "a smooth saturation law without hysteresis: loading and unloading follow the same curve (no magnetic or plastic memory)"},
        {"quadratic-drag", "Quadratic (velocity-squared) drag", "f = c2 v |v|", "P = c2 |v|^3", false,
         {{"coefficient", "N s^2/m^2", "c2 = rho C_d A / 2 for a body in a fluid", 0.0, kBig, true, 0.0}},
         "the quadratic-drag regime (high Reynolds number); at low speed drag is linear and belongs to the network's dampers",
         "a constant drag coefficient; no added mass, no history force, no dependence on the oscillation amplitude (Keulegan-Carpenter number)"},
        {"amplitude-dependent-damping", "Amplitude-dependent damping", "f = c3 x^2 v", "P = c3 x^2 v^2", false,
         {{"coefficient", "N s/m^3", "c3: damping growing with the square of the displacement", 0.0, kBig, true, 0.0}},
         "any state",
         "a phenomenological law (the nonlinear term of the van der Pol and Rayleigh families); negative damping is not accepted: a self-excited "
         "oscillator needs a source of energy, which is not modelled"},
        {"coulomb-friction", "Coulomb friction (regularized)", "f = F_f tanh(v / v_ref)", "P = F_f v tanh(v / v_ref)", false,
         {{"force", "N", "F_f: the sliding friction force", 0.0, kBig, true, 0.0},
          {"referenceVelocity", "m/s", "v_ref: the velocity over which the force reverses", 1e-300, kBig, true, 0.0}},
         "sliding at speeds well above v_ref",
         "regularized: there is no true sticking (below v_ref the element acts as a viscous damper F_f / v_ref), no difference between static "
         "and kinetic friction, no dependence on the normal force's variation"},
    };
    return c;
}

const NonlinearComponent* findNonlinearComponent(std::string_view kind)
{
    for (const auto& c : nonlinearComponents())
        if (c.kind == kind)
            return &c;
    return nullptr;
}

Status NonlinearElement::validate() const
{
    const NonlinearComponent* c = findNonlinearComponent(kind);
    const std::string who = "the element '" + name + "'";
    if (!c) {
        std::string known;
        for (const auto& k : nonlinearComponents())
            known += (known.empty() ? "" : ", ") + k.kind;
        return Status::failure(who + " has the unknown kind '" + kind + "' (known: " + known + ")");
    }
    for (const auto& [key, value] : parameters) {
        const auto it = std::find_if(c->parameters.begin(), c->parameters.end(), [&](const ComponentParameter& p) { return p.name == key; });
        if (it == c->parameters.end())
            return Status::failure(who + " (" + kind + ") has no parameter '" + key + "'");
        if (!std::isfinite(value) || value < it->lower || value > it->upper)
            return Status::failure(who + ": the parameter '" + key + "' (" + it->unit + ") is outside its range");
    }
    for (const ComponentParameter& p : c->parameters)
        if (p.required && !parameters.count(p.name))
            return Status::failure(who + " (" + kind + ") needs the parameter '" + p.name + "' (" + p.unit + ")");
    if (kind == "polynomial-stiffness") {
        bool any = false;
        for (const auto& [key, value] : parameters)
            any = any || value != 0.0;
        if (!any)
            return Status::failure(who + ": a polynomial stiffness needs at least one coefficient that is not zero");
    }
    return Status::success();
}

double NonlinearElement::force(double x, double v) const { return lawOf(*this).force(x, v); }
double NonlinearElement::stored(double x) const { return lawOf(*this).stored(x); }
double NonlinearElement::tangent(double x) const { return lawOf(*this).tangent(x); }
double NonlinearElement::dissipation(double x, double v) const
{
    const Law l = lawOf(*this);
    return l.conservative ? 0.0 : l.force(x, v) * v;
}
bool NonlinearElement::conservative() const
{
    const NonlinearComponent* c = findNonlinearComponent(kind);
    return c && c->conservative;
}

Status NonlinearNetwork::validate() const
{
    if (Status s = linear.validate(); !s)
        return s;
    const int n = linear.size();
    std::set<std::string> names;
    for (const NonlinearElement& e : elements) {
        if (e.name.empty())
            return Status::failure("every nonlinear element needs a name");
        if (!names.insert(e.name).second)
            return Status::failure("the element name '" + e.name + "' is used twice");
        if (e.i < 0 || e.i >= n || e.j >= n || e.j == e.i || e.j < -1)
            return Status::failure("the element '" + e.name + "' names a coordinate that does not exist");
        if (Status s = e.validate(); !s)
            return s;
    }
    return Status::success();
}

Result<NonlinearRecord> integrate(const NonlinearNetwork& net, const NonlinearOptions& o, JobContext* context)
{
    using R = Result<NonlinearRecord>;
    if (Status s = net.validate(); !s)
        return R::failure(s.message());
    const Assembly a(net);
    const int n = a.n;
    if (!(o.duration > 0.0) || !std::isfinite(o.duration) || o.samples < 1)
        return R::failure("a transient needs a positive duration and at least one sample");
    if (Status s = checkInitial(o.x0, o.v0, n); !s)
        return R::failure(s.message());
    const int nm = static_cast<int>(a.mechanisms.size()), ne = static_cast<int>(a.laws.size());
    // The state: x, v, the supplied work, the dissipation of each linear mechanism, the work of each element.
    const int iw = 2 * n, im = iw + 1, ie = im + nm, size = ie + ne;
    dynamics::Vector y(static_cast<size_t>(size), 0.0);
    for (int i = 0; i < n; ++i) {
        y[static_cast<size_t>(i)] = o.x0.empty() ? 0.0 : o.x0[static_cast<size_t>(i)];
        y[static_cast<size_t>(n + i)] = o.v0.empty() ? 0.0 : o.v0[static_cast<size_t>(i)];
    }
    Eigen::VectorXd x(n), v(n), f(n), fn(n), acc(n);
    std::vector<double> each(static_cast<size_t>(ne));
    std::string forceError;
    const auto load = [&](double t) {
        f.setZero();
        if (!o.force)
            return;
        const std::vector<double> ft = o.force(t);
        if (static_cast<int>(ft.size()) != n) {
            forceError = "the force function must return one value per coordinate";
            return;
        }
        for (int i = 0; i < n; ++i)
            f(i) = ft[static_cast<size_t>(i)];
    };
    const dynamics::Rhs rhs = [&](double t, const dynamics::Vector& s, dynamics::Vector& ds) {
        ds.resize(static_cast<size_t>(size));
        x = Eigen::Map<const Eigen::VectorXd>(s.data(), n);
        v = Eigen::Map<const Eigen::VectorXd>(s.data() + n, n);
        load(t);
        a.elementForces(x, v, fn, &each);
        acc = a.Minv * (f - a.C * v - a.K * x - fn);
        for (int i = 0; i < n; ++i) {
            ds[static_cast<size_t>(i)] = v(i);
            ds[static_cast<size_t>(n + i)] = acc(i);
        }
        ds[static_cast<size_t>(iw)] = f.dot(v);
        for (int m = 0; m < nm; ++m)
            ds[static_cast<size_t>(im + m)] = v.dot(a.mechanisms[static_cast<size_t>(m)].second * v);
        for (int e = 0; e < ne; ++e)
            ds[static_cast<size_t>(ie + e)] = each[static_cast<size_t>(e)] * Assembly::rel(v, a.laws[static_cast<size_t>(e)]);
    };

    dynamics::IntegrationOptions solver = o.solver;
    NonlinearRecord out;
    if (solver.method == dynamics::Method::RungeKutta4 && !(solver.step > 0.0)) {
        x = Eigen::Map<const Eigen::VectorXd>(y.data(), n);
        const double w = a.highestOmega(x);
        solver.step = w > 0.0 ? 2.0 * kPi / w / 200.0 : o.duration / (200.0 * o.samples);
    }
    if (Status s = solver.validate(); !s)
        return R::failure(s.message());
    dynamics::Integrator integrator(solver);

    out.displacement.assign(static_cast<size_t>(n), {});
    out.velocity.assign(static_cast<size_t>(n), {});
    out.energy.assign(static_cast<size_t>(n), {});
    for (size_t e = 0; e < net.elements.size(); ++e) {
        NonlinearElementHistory h;
        h.name = net.elements[e].name;
        h.kind = net.elements[e].kind;
        h.i = net.elements[e].i;
        h.j = net.elements[e].j;
        h.conservative = a.laws[e].conservative;
        out.elements.push_back(std::move(h));
    }
    double stored0 = 0.0, scale = 0.0;
    std::vector<double> u0(static_cast<size_t>(ne), 0.0);
    const auto record = [&](double t) {
        x = Eigen::Map<const Eigen::VectorXd>(y.data(), n);
        v = Eigen::Map<const Eigen::VectorXd>(y.data() + n, n);
        const double kinetic = a.kinetic(v), potential = a.potential(x);
        out.time.push_back(t);
        out.kinetic.push_back(kinetic);
        out.potential.push_back(potential);
        double own = 0.0;
        std::vector<double> energy(static_cast<size_t>(n));
        for (int i = 0; i < n; ++i) {
            out.displacement[static_cast<size_t>(i)].push_back(x(i));
            out.velocity[static_cast<size_t>(i)].push_back(v(i));
            energy[static_cast<size_t>(i)] = 0.5 * a.M(i, i) * v(i) * v(i) + 0.5 * a.ownStiffness[static_cast<size_t>(i)] * x(i) * x(i);
        }
        double dissipated = 0.0;
        for (int m = 0; m < nm; ++m)
            dissipated += y[static_cast<size_t>(im + m)];
        for (int e = 0; e < ne; ++e) {
            const Law& l = a.laws[static_cast<size_t>(e)];
            const double xe = Assembly::rel(x, l), ue = l.stored(xe), work = y[static_cast<size_t>(ie + e)];
            auto& h = out.elements[static_cast<size_t>(e)];
            h.work.push_back(work);
            h.stored.push_back(ue);
            h.force.push_back(l.force(xe, Assembly::rel(v, l)));
            if (l.conservative) {
                if (l.j < 0)
                    energy[static_cast<size_t>(l.i)] += ue;
                if (out.time.size() == 1)
                    u0[static_cast<size_t>(e)] = ue;
                out.elementResidual = std::max(out.elementResidual, std::abs(work - (ue - u0[static_cast<size_t>(e)])));
            } else {
                dissipated += work;
            }
        }
        for (int i = 0; i < n; ++i) {
            out.energy[static_cast<size_t>(i)].push_back(energy[static_cast<size_t>(i)]);
            own += energy[static_cast<size_t>(i)];
        }
        // With a full mass matrix the off-diagonal kinetic energy is shared as well: it is in the coupling term.
        out.couplingEnergy.push_back(kinetic + potential - own);
        const double supplied = y[static_cast<size_t>(iw)];
        out.supplied.push_back(supplied);
        out.dissipated.push_back(dissipated);
        if (out.time.size() == 1)
            stored0 = kinetic + potential;
        scale = std::max({scale, kinetic + std::abs(potential), std::abs(supplied), dissipated});
        out.residualAbsolute = std::max(out.residualAbsolute, std::abs(supplied - (kinetic + potential - stored0) - dissipated));
    };

    double t = 0.0;
    record(t);
    for (int s = 1; s <= o.samples; ++s) {
        if (context && context->cancelRequested())
            return R::failure("cancelled");
        const double tEnd = o.duration * static_cast<double>(s) / static_cast<double>(o.samples);
        const Status st = integrator.advance(rhs, t, y, tEnd);
        if (!forceError.empty())
            return R::failure(forceError);
        if (!st)
            return R::failure(st.message());
        if (o.escapeDisplacement > 0.0)
            for (int i = 0; i < n; ++i)
                if (std::abs(y[static_cast<size_t>(i)]) > o.escapeDisplacement)
                    return R::failure("the coordinate '" + (net.linear.names.empty() ? std::to_string(i) : net.linear.names[static_cast<size_t>(i)]) +
                                      "' left its potential well at t = " + std::to_string(t) + " s (|x| above " + std::to_string(o.escapeDisplacement) +
                                      "): the motion is unbounded in this model");
        record(t);
        if (context && s % 16 == 0)
            context->reportProgress(static_cast<double>(s) / static_cast<double>(o.samples));
    }
    for (int m = 0; m < nm; ++m)
        out.dissipatedByMechanism[a.mechanisms[static_cast<size_t>(m)].first] += y[static_cast<size_t>(im + m)];
    for (int e = 0; e < ne; ++e)
        if (!a.laws[static_cast<size_t>(e)].conservative)
            out.dissipatedByMechanism[net.elements[static_cast<size_t>(e)].name] += y[static_cast<size_t>(ie + e)];
    out.residual = scale > 0.0 ? out.residualAbsolute / scale : 0.0;
    out.elementResidual = scale > 0.0 ? out.elementResidual / scale : 0.0;
    // The step taken: each sample interval is divided into equal steps no longer than the configured one.
    out.step = solver.method == dynamics::Method::RungeKutta4 ? integrator.diagnostics().largestStep : 0.0;
    out.diagnostics = integrator.diagnostics();
    return out;
}

Result<SteadyState> steadyState(const NonlinearNetwork& net, const HarmonicDrive& drive, const SteadyOptions& o, JobContext* context)
{
    using R = Result<SteadyState>;
    if (Status s = net.validate(); !s)
        return R::failure(s.message());
    const Assembly a(net);
    const int n = a.n;
    if (drive.coordinate < 0 || drive.coordinate >= n || !(drive.omega > 0.0) || !std::isfinite(drive.omega + drive.amplitude))
        return R::failure("a harmonic drive needs a coordinate of the network and a positive angular frequency");
    if (o.stepsPerPeriod < 16 || o.maximumPeriods < 1 || o.window < 2 || !(o.tolerance > 0.0))
        return R::failure("the steady state needs at least 16 steps per period, a window of at least two periods and a positive tolerance");
    if (Status s = checkInitial(o.x0, o.v0, n); !s)
        return R::failure(s.message());
    const int observe = o.observe < 0 ? drive.coordinate : o.observe;
    if (observe >= n)
        return R::failure("the observed coordinate does not exist");

    // The state: x, v, the supplied work, the dissipated energy.
    const int iw = 2 * n, id = iw + 1, size = id + 1;
    dynamics::Vector y(static_cast<size_t>(size), 0.0);
    for (int i = 0; i < n; ++i) {
        y[static_cast<size_t>(i)] = o.x0.empty() ? 0.0 : o.x0[static_cast<size_t>(i)];
        y[static_cast<size_t>(n + i)] = o.v0.empty() ? 0.0 : o.v0[static_cast<size_t>(i)];
    }
    Eigen::VectorXd x(n), v(n), fn(n), acc(n), rhsForce(n);
    std::vector<double> each(a.laws.size());
    const dynamics::Rhs rhs = [&](double t, const dynamics::Vector& s, dynamics::Vector& ds) {
        ds.resize(static_cast<size_t>(size));
        x = Eigen::Map<const Eigen::VectorXd>(s.data(), n);
        v = Eigen::Map<const Eigen::VectorXd>(s.data() + n, n);
        const double force = drive.amplitude * std::cos(drive.omega * t);
        a.elementForces(x, v, fn, &each);
        rhsForce = -a.C * v - a.K * x - fn;
        rhsForce(drive.coordinate) += force;
        acc = a.Minv * rhsForce;
        double dissipated = v.dot(a.C * v);
        for (size_t e = 0; e < a.laws.size(); ++e)
            if (!a.laws[e].conservative)
                dissipated += each[e] * Assembly::rel(v, a.laws[e]);
        for (int i = 0; i < n; ++i) {
            ds[static_cast<size_t>(i)] = v(i);
            ds[static_cast<size_t>(n + i)] = acc(i);
        }
        ds[static_cast<size_t>(iw)] = force * v(drive.coordinate);
        ds[static_cast<size_t>(id)] = dissipated;
    };
    const double period = 2.0 * kPi / drive.omega, h = period / o.stepsPerPeriod;
    dynamics::IntegrationOptions solver;
    solver.method = dynamics::Method::RungeKutta4;
    solver.step = h;
    solver.maximumSteps = static_cast<long>(o.maximumPeriods) * o.stepsPerPeriod + 1;
    dynamics::Integrator integrator(solver);

    SteadyState out;
    out.amplitude.assign(static_cast<size_t>(n), 0.0);
    out.phase.assign(static_cast<size_t>(n), 0.0);
    out.peak.assign(static_cast<size_t>(n), 0.0);
    std::deque<double> amplitudes, phases;
    std::vector<double> ca(static_cast<size_t>(n)), sa(static_cast<size_t>(n));
    for (int p = 0; p < o.maximumPeriods; ++p) {
        if (context && context->cancelRequested())
            return R::failure("cancelled");
        std::fill(ca.begin(), ca.end(), 0.0);
        std::fill(sa.begin(), sa.end(), 0.0);
        std::fill(out.peak.begin(), out.peak.end(), 0.0);
        double mean = 0.0, meanSquare = 0.0;
        const double w0 = y[static_cast<size_t>(iw)], d0 = y[static_cast<size_t>(id)];
        const double tp = static_cast<double>(p) * period;
        for (int k = 0; k < o.stepsPerPeriod; ++k) {
            // The projection uses the samples at the start of each step (a periodic rectangle rule).
            const double phase = 2.0 * kPi * static_cast<double>(k) / o.stepsPerPeriod;
            for (int i = 0; i < n; ++i) {
                const double xi = y[static_cast<size_t>(i)];
                ca[static_cast<size_t>(i)] += xi * std::cos(phase);
                sa[static_cast<size_t>(i)] += xi * std::sin(phase);
                out.peak[static_cast<size_t>(i)] = std::max(out.peak[static_cast<size_t>(i)], std::abs(xi));
            }
            mean += y[static_cast<size_t>(observe)];
            meanSquare += y[static_cast<size_t>(observe)] * y[static_cast<size_t>(observe)];
            double t = tp + static_cast<double>(k) * h;
            if (Status s = integrator.advance(rhs, t, y, tp + static_cast<double>(k + 1) * h); !s)
                return R::failure(s.message());
            if (o.escapeDisplacement > 0.0)
                for (int i = 0; i < n; ++i)
                    if (std::abs(y[static_cast<size_t>(i)]) > o.escapeDisplacement)
                        return R::failure("the coordinate '" + (net.linear.names.empty() ? std::to_string(i) : net.linear.names[static_cast<size_t>(i)]) +
                                          "' left its potential well in period " + std::to_string(p + 1) + ": the motion is unbounded in this model");
        }
        for (int i = 0; i < n; ++i) {
            const double c = 2.0 * ca[static_cast<size_t>(i)] / o.stepsPerPeriod, s = 2.0 * sa[static_cast<size_t>(i)] / o.stepsPerPeriod;
            out.amplitude[static_cast<size_t>(i)] = std::hypot(c, s);
            out.phase[static_cast<size_t>(i)] = std::atan2(s, c);
        }
        mean /= o.stepsPerPeriod;
        meanSquare /= o.stepsPerPeriod;
        const double first = 0.5 * out.amplitude[static_cast<size_t>(observe)] * out.amplitude[static_cast<size_t>(observe)];
        out.distortion = meanSquare > 0.0 ? std::max(0.0, 1.0 - first / meanSquare) : 0.0;
        out.suppliedPower = (y[static_cast<size_t>(iw)] - w0) / period;
        out.dissipatedPower = (y[static_cast<size_t>(id)] - d0) / period;
        out.periods = p + 1;
        amplitudes.push_back(out.amplitude[static_cast<size_t>(observe)]);
        phases.push_back(out.phase[static_cast<size_t>(observe)]);
        if (static_cast<int>(amplitudes.size()) > o.window) {
            amplitudes.pop_front();
            phases.pop_front();
        }
        if (static_cast<int>(amplitudes.size()) == o.window) {
            const auto [lo, hi] = std::minmax_element(amplitudes.begin(), amplitudes.end());
            out.spread = *hi > 0.0 ? (*hi - *lo) / *hi : 0.0;
            // The phase spread on the circle, relative to the newest.
            double phaseSpread = 0.0;
            for (double ph : phases)
                phaseSpread = std::max(phaseSpread, std::abs(std::remainder(ph - phases.back(), 2.0 * kPi)));
            if (out.spread <= o.tolerance && (phaseSpread <= 10.0 * o.tolerance || *hi <= 0.0)) {
                out.converged = true;
                break;
            }
        }
        if (context && p % 32 == 0)
            context->reportProgress(static_cast<double>(p) / o.maximumPeriods);
    }
    out.x.assign(y.begin(), y.begin() + n);
    out.v.assign(y.begin() + n, y.begin() + 2 * n);
    out.diagnostics = integrator.diagnostics();
    if (!out.converged)
        out.diagnostics.warnings.push_back("the response did not settle within " + std::to_string(o.maximumPeriods) +
                                           " periods (relative amplitude spread " + std::to_string(out.spread) +
                                           "): a slow transient, or a response that is not periodic with the drive");
    return out;
}

Result<dynamics::StateModel> stateModel(const NonlinearNetwork& net)
{
    using R = Result<dynamics::StateModel>;
    if (Status s = net.validate(); !s)
        return R::failure(s.message());
    const auto a = std::make_shared<Assembly>(net);
    const int n = a->n;
    using dynamics::Role;
    dynamics::StateModel m;
    m.id = "oscillators.nonlinear-network";
    m.title = "Nonlinear lumped network";
    const auto name = [&](int i) { return net.linear.names.size() == static_cast<size_t>(n) ? net.linear.names[static_cast<size_t>(i)] : "q" + std::to_string(i + 1); };
    const std::string xu = net.coordinateUnit, vu = net.coordinateUnit + "/s", au = net.coordinateUnit + "/s^2";
    for (int i = 0; i < n; ++i)
        m.states.push_back({name(i) + ".displacement", xu, "the displacement of " + name(i), Role::State, 0.0});
    for (int i = 0; i < n; ++i)
        m.states.push_back({name(i) + ".velocity", vu, "the velocity of " + name(i), Role::State, 0.0});
    for (int i = 0; i < n; ++i)
        m.inputs.push_back({name(i) + ".force", net.forceUnit, "the external force on " + name(i), Role::Excitation, 0.0});
    for (int i = 0; i < n; ++i)
        m.outputs.push_back({name(i) + ".position", xu, "the displacement of " + name(i) + ", as a sensor would observe it", Role::Measured, 0.0});
    for (int i = 0; i < n; ++i)
        m.outputs.push_back({name(i) + ".speed", vu, "the velocity of " + name(i), Role::Measured, 0.0});
    for (int i = 0; i < n; ++i)
        m.outputs.push_back({name(i) + ".acceleration", au, "the acceleration of " + name(i), Role::Measured, 0.0});
    m.outputs.push_back({"stored-energy", "J", "kinetic and potential energy of the whole network", Role::Derived, 0.0});
    m.outputs.push_back({"dissipated-power", "W", "the power the dampers and dissipative elements take now", Role::Derived, 0.0});
    if (net.linear.massMatrix.size() == 0)
        for (int i = 0; i < n; ++i)
            m.parameters.push_back({name(i) + ".mass", net.coordinateUnit == "rad" ? "kg m^2" : "kg", "the inertia of " + name(i), Role::Parameter,
                                    net.linear.masses[static_cast<size_t>(i)]});
    for (size_t s = 0; s < net.linear.springs.size(); ++s)
        m.parameters.push_back({"spring" + std::to_string(s + 1) + ".stiffness", net.forceUnit + "/" + net.coordinateUnit,
                                "the stiffness of the spring '" + net.linear.springs[s].name + "'", Role::Parameter, net.linear.springs[s].k});
    for (size_t d = 0; d < net.linear.dampers.size(); ++d)
        m.parameters.push_back({"damper" + std::to_string(d + 1) + ".coefficient", net.forceUnit + " s/" + net.coordinateUnit,
                                "the coefficient of the " + net.linear.dampers[d].mechanism + " damper", Role::Parameter, net.linear.dampers[d].c});
    for (const NonlinearElement& e : net.elements) {
        const NonlinearComponent* c = findNonlinearComponent(e.kind);
        for (const ComponentParameter& p : c->parameters)
            m.parameters.push_back({e.name + "." + p.name, p.unit, p.meaning, Role::Parameter, parameter(e, *c, p.name.c_str())});
    }
    m.assumptions = {"lumped coordinates", "the nonlinear elements follow the laws of the component catalog"};
    m.validity = "the validity of the linear network and of each element's law";
    m.derivative = [a, n](double, const dynamics::Vector& s, const dynamics::Vector& u, dynamics::Vector& ds) {
        ds.resize(static_cast<size_t>(2 * n));
        const Eigen::VectorXd x = Eigen::Map<const Eigen::VectorXd>(s.data(), n), v = Eigen::Map<const Eigen::VectorXd>(s.data() + n, n);
        Eigen::VectorXd f = Eigen::VectorXd::Zero(n), fn(n);
        for (int i = 0; i < n && i < static_cast<int>(u.size()); ++i)
            f(i) = u[static_cast<size_t>(i)];
        a->elementForces(x, v, fn);
        const Eigen::VectorXd acc = a->Minv * (f - a->C * v - a->K * x - fn);
        for (int i = 0; i < n; ++i) {
            ds[static_cast<size_t>(i)] = v(i);
            ds[static_cast<size_t>(n + i)] = acc(i);
        }
    };
    m.output = [a, n](double, const dynamics::Vector& s, const dynamics::Vector& u, dynamics::Vector& y) {
        y.resize(static_cast<size_t>(3 * n + 2));
        const Eigen::VectorXd x = Eigen::Map<const Eigen::VectorXd>(s.data(), n), v = Eigen::Map<const Eigen::VectorXd>(s.data() + n, n);
        Eigen::VectorXd f = Eigen::VectorXd::Zero(n), fn(n);
        for (int i = 0; i < n && i < static_cast<int>(u.size()); ++i)
            f(i) = u[static_cast<size_t>(i)];
        a->elementForces(x, v, fn);
        const Eigen::VectorXd acc = a->Minv * (f - a->C * v - a->K * x - fn);
        for (int i = 0; i < n; ++i) {
            y[static_cast<size_t>(i)] = x(i);
            y[static_cast<size_t>(n + i)] = v(i);
            y[static_cast<size_t>(2 * n + i)] = acc(i);
        }
        y[static_cast<size_t>(3 * n)] = a->kinetic(v) + a->potential(x);
        double dissipated = v.dot(a->C * v);
        for (const Law& l : a->laws)
            if (!l.conservative)
                dissipated += l.force(Assembly::rel(x, l), Assembly::rel(v, l)) * Assembly::rel(v, l);
        y[static_cast<size_t>(3 * n + 1)] = dissipated;
    };
    if (Status s = m.validate(); !s)
        return R::failure(s.message());
    return m;
}

Result<dynamics::Rhs> drivenField(const NonlinearNetwork& net, const HarmonicDrive& drive)
{
    using R = Result<dynamics::Rhs>;
    if (Status s = net.validate(); !s)
        return R::failure(s.message());
    if (drive.coordinate < 0 || drive.coordinate >= net.linear.size())
        return R::failure("the driven coordinate does not exist");
    struct Work {
        explicit Work(const NonlinearNetwork& n) : a(n), x(a.n), v(a.n), fn(a.n), rhs(a.n), acc(a.n) {}
        Assembly a;
        Eigen::VectorXd x, v, fn, rhs, acc;
    };
    const auto w = std::make_shared<Work>(net);
    const int n = w->a.n, coordinate = drive.coordinate;
    const double force = drive.amplitude, omega = drive.omega;
    return dynamics::Rhs([w, n, coordinate, force, omega](double t, const dynamics::Vector& s, dynamics::Vector& ds) {
        ds.resize(static_cast<size_t>(2 * n));
        w->x = Eigen::Map<const Eigen::VectorXd>(s.data(), n);
        w->v = Eigen::Map<const Eigen::VectorXd>(s.data() + n, n);
        w->a.elementForces(w->x, w->v, w->fn);
        w->rhs.noalias() = -(w->a.C * w->v);
        w->rhs.noalias() -= w->a.K * w->x;
        w->rhs -= w->fn;
        w->rhs(coordinate) += force * std::cos(omega * t);
        w->acc.noalias() = w->a.Minv * w->rhs;
        for (int i = 0; i < n; ++i) {
            ds[static_cast<size_t>(i)] = w->v(i);
            ds[static_cast<size_t>(n + i)] = w->acc(i);
        }
    });
}

NonlinearNetwork duffingNetwork(const DuffingOscillator& d)
{
    NonlinearNetwork net;
    net.linear.names = {"x"};
    net.linear.masses = {d.mass};
    net.linear.springs = {{"linear stiffness", 0, -1, d.stiffness}};
    if (d.damping > 0.0)
        net.linear.dampers = {{"viscous", 0, -1, d.damping}};
    if (d.cubic != 0.0)
        net.elements = {{"polynomial-stiffness", "cubic stiffness", 0, -1, {{"cubic", d.cubic}}}};
    return net;
}

double duffingEscapeDisplacement(const DuffingOscillator& d)
{
    return d.cubic < 0.0 ? std::sqrt(d.stiffness / -d.cubic) : 0.0;
}

NonlinearNetwork pendulumNetwork(const Pendulum& p)
{
    NonlinearNetwork net;
    net.coordinateUnit = "rad";
    net.forceUnit = "N m";
    net.linear.names = {"theta"};
    net.linear.masses = {p.mass * p.length * p.length};
    net.linear.unitsNote = "rotational: angle (rad), torque (N m), inertia (kg m^2)";
    if (p.damping > 0.0)
        net.linear.dampers = {{"pivot", 0, -1, p.damping}};
    net.elements = {{"pendulum", "gravity", 0, -1, {{"mass", p.mass}, {"length", p.length}, {"gravity", p.gravity}}}};
    return net;
}

}  // namespace resonant::oscillators
