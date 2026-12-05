#include "coupling/HandBell.h"

#include "coupling/ElectricBellStudies.h"
#include "coupling/SurfaceRadiation.h"
#include "manipulators/Helmholtz.h"
#include "simulation/JobPart.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <numbers>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

json vec(const Vec3& v)
{
    return json::array({v.x(), v.y(), v.z()});
}

Vec3 vecFrom(const json& j, const char* key, const Vec3& fallback)
{
    if (!j.contains(key) || !j[key].is_array() || j[key].size() != 3)
        return fallback;
    return Vec3(j[key][0].get<double>(), j[key][1].get<double>(), j[key][2].get<double>());
}

// The profile's radius at height z (linear between its points), for the strike point.
double radiusAt(const std::vector<std::array<double, 2>>& profile, double z)
{
    for (size_t i = 1; i < profile.size(); ++i) {
        const auto& a = profile[i - 1];
        const auto& b = profile[i];
        if ((z - a[1]) * (z - b[1]) <= 0.0 && b[1] != a[1])
            return a[0] + (b[0] - a[0]) * (z - a[1]) / (b[1] - a[1]);
    }
    return profile.front()[0];
}

// The effective Hertz constant of a ball on a flat bronze wall: F = K d^(3/2).
double hertzConstant(const HandBell& b)
{
    const double e1 = b.clapperModulus, n1 = b.clapperPoisson, e2 = b.material.youngsModulus, n2 = b.material.poissonsRatio;
    const double estar = 1.0 / ((1.0 - n1 * n1) / e1 + (1.0 - n2 * n2) / e2);
    return 4.0 / 3.0 * estar * std::sqrt(b.clapperRadius);
}

}  // namespace

// --- the definition -----------------------------------------------------------------------------

HandBell HandBell::reference()
{
    HandBell b;
    b.id = "hand-bell-reference";
    b.name = "Hand bell (illustrative profile)";
    // The inner surface from the lip up to the crown's opening for the handle, m. An
    // illustrative hand-bell shape, about 100 mm across the lip: no particular bell is copied.
    b.profile = {{0.050, 0.000}, {0.0475, 0.012}, {0.043, 0.030}, {0.038, 0.050}, {0.035, 0.066}, {0.030, 0.080}, {0.020, 0.089}, {0.009, 0.092}};
    b.lipThickness = 0.004;
    b.crownThickness = 0.0025;
    b.material.name = "bell bronze (typical values)";
    b.material.youngsModulus = 100e9;
    b.material.poissonsRatio = 0.34;
    b.material.density = 8600.0;
    b.material.provenance = "typical of 80/20 copper-tin bell metal; illustrative, not a measured alloy";
    b.dampingRatio = 3e-4;
    b.clapperRadius = 0.006;
    b.clapperMass = 7800.0 * 4.0 / 3.0 * kPi * std::pow(0.006, 3);
    b.clapperModulus = 210e9;
    b.clapperPoisson = 0.30;
    b.strikeSpeed = 1.0;
    b.strikeHeight = 0.006;
    return b;
}

Status HandBell::validate() const
{
    if (profile.size() < 3)
        return Status::failure("the bell's profile needs at least three points from the lip to the crown");
    for (size_t i = 0; i < profile.size(); ++i) {
        if (!(profile[i][0] > 0.0))
            return Status::failure("the bell's profile keeps a positive radius (the crown ends at the handle's opening)");
        if (i > 0 && !(profile[i][1] > profile[i - 1][1]))
            return Status::failure("the bell's profile rises from the lip to the crown");
    }
    if (!(lipThickness > 0.0) || !(crownThickness > 0.0))
        return Status::failure("the bell's wall needs a positive thickness at the lip and at the crown");
    if (Status m = material.validate(); !m)
        return Status::failure("the bell's material: " + m.message());
    if (!(dampingRatio >= 0.0) || dampingRatio > 0.2)
        return Status::failure("the bell's damping ratio is between 0 and 0.2");
    if (!(clapperRadius > 0.0) || !(clapperMass > 0.0) || !(clapperModulus > 0.0) || clapperPoisson < 0.0 || clapperPoisson >= 0.5)
        return Status::failure("the clapper needs a positive radius, mass and modulus, and a Poisson ratio in [0, 0.5)");
    if (!(strikeSpeed > 0.0) || strikeSpeed > 20.0)
        return Status::failure("the clapper's speed at contact is between 0 and 20 m/s");
    if (!(strikeHeight >= 0.0) || strikeHeight > profile.back()[1])
        return Status::failure("the strike point lies on the profile, between the lip and the crown");
    if (elementsAlong < 2 || elementsAround < 8 || elementsThrough < 1 || elementsAround % 4 != 0)
        return Status::failure("the bell's mesh needs 2 or more elements along, a multiple of 4 (8 or more) around and 1 or more through");
    if (!(gradingAlong >= 0.5 && gradingAlong <= 1.0))
        return Status::failure("the meridian's grading towards the crown is a ratio of consecutive element lengths between 0.5 and 1");
    if (!(axis.norm() > 0.0))
        return Status::failure("the bell needs an axis");
    return Status::success();
}

json HandBell::toJson() const
{
    json p = json::array();
    for (const auto& x : profile)
        p.push_back({x[0], x[1]});
    return {{"format", "resonant.hand-bell"},
            {"version", 1},
            {"id", id},
            {"name", name},
            {"profile", p},
            {"lipThickness", lipThickness},
            {"crownThickness", crownThickness},
            {"material",
             {{"name", material.name}, {"youngsModulus", material.youngsModulus}, {"poissonsRatio", material.poissonsRatio}, {"density", material.density},
              {"provenance", material.provenance}}},
            {"dampingRatio", dampingRatio},
            {"clapper", {{"radius", clapperRadius}, {"mass", clapperMass}, {"youngsModulus", clapperModulus}, {"poissonsRatio", clapperPoisson}}},
            {"strike", {{"speed", strikeSpeed}, {"height", strikeHeight}}},
            {"position", vec(position)},
            {"axis", vec(axis)},
            {"mesh", {{"along", elementsAlong}, {"around", elementsAround}, {"through", elementsThrough}, {"grading", gradingAlong}}}};
}

Result<HandBell> HandBell::fromJson(const json& j)
{
    using R = Result<HandBell>;
    if (!j.is_object() || j.value("format", std::string()) != "resonant.hand-bell")
        return R::failure("not a hand-bell definition (format resonant.hand-bell)");
    try {
        HandBell b;
        b.id = j.value("id", std::string());
        b.name = j.value("name", std::string());
        const json profile = j.value("profile", json::array());
        for (const json& x : profile)
            b.profile.push_back({x.at(0).get<double>(), x.at(1).get<double>()});
        b.lipThickness = j.value("lipThickness", 0.0);
        b.crownThickness = j.value("crownThickness", 0.0);
        const json m = j.value("material", json::object());
        b.material.name = m.value("name", std::string());
        b.material.youngsModulus = m.value("youngsModulus", 0.0);
        b.material.poissonsRatio = m.value("poissonsRatio", 0.0);
        b.material.density = m.value("density", 0.0);
        b.material.provenance = m.value("provenance", std::string());
        b.dampingRatio = j.value("dampingRatio", 0.0);
        const json c = j.value("clapper", json::object());
        b.clapperRadius = c.value("radius", 0.0);
        b.clapperMass = c.value("mass", 0.0);
        b.clapperModulus = c.value("youngsModulus", 0.0);
        b.clapperPoisson = c.value("poissonsRatio", 0.0);
        const json s = j.value("strike", json::object());
        b.strikeSpeed = s.value("speed", 0.0);
        b.strikeHeight = s.value("height", 0.0);
        b.position = vecFrom(j, "position", Vec3::Zero());
        b.axis = vecFrom(j, "axis", Vec3(0, 0, 1));
        const json mesh = j.value("mesh", json::object());
        b.elementsAlong = mesh.value("along", 20);
        b.elementsAround = mesh.value("around", 48);
        b.elementsThrough = mesh.value("through", 2);
        b.gradingAlong = mesh.value("grading", 0.85);
        if (Status v = b.validate(); !v)
            return R::failure(v.message());
        return b;
    } catch (const json::exception& e) {
        return R::failure(std::string("the hand-bell definition has a value of the wrong type: ") + e.what());
    }
}

// --- the body and its modes ---------------------------------------------------------------------

Result<mechanics::LayeredBody> handBellBody(const HandBell& b)
{
    using R = Result<mechanics::LayeredBody>;
    if (Status v = b.validate(); !v)
        return R::failure(v.message());
    mechanics::LayeredBody body;
    body.name = b.name.empty() ? "hand bell" : b.name;
    body.surface.kind = mechanics::ReferenceSurface::Kind::Revolution;
    body.surface.profile = b.profile;
    body.surface.sweep = 2.0 * kPi;
    body.elementsU = b.elementsAlong;
    body.gradingU = b.gradingAlong;
    body.elementsV = b.elementsAround;
    mechanics::BodyLayer wall;
    wall.name = "wall";
    wall.material.base = b.material;
    wall.thickness.along = mechanics::LayerThickness::Along::U;
    wall.thickness.start = b.lipThickness;
    wall.thickness.end = b.crownThickness;
    wall.elementsThrough = b.elementsThrough;
    body.layers = {wall};
    if (Status v = body.validate(); !v)
        return R::failure(v.message());
    return body;
}

mechanics::LayeredSupports handBellSupports()
{
    mechanics::LayeredSupports s;
    s.clamped = {mechanics::BodyEdge::U1};  // the crown's edge, where the handle holds the bell
    return s;
}

json HandBellModes::toJson() const
{
    json list = json::array();
    for (const auto& m : modes)
        list.push_back({{"frequency", {{"value", m.frequency}, {"unit", "Hz"}}},
                        {"kind", m.kind},
                        {"nodalDiameters", m.nodalDiameters},
                        {"nodalCircles", m.nodalCircles},
                        {"partner", m.partner},
                        {"strikeParticipation", m.lipNormal}});
    return {{"modes", list},
            {"nodes", mesh.structure.nodes.size()},
            {"elements", mesh.elementLayer.size()},
            {"curvedWall", {{"beta", curvedWall.beta}, {"meanBetaSquared", curvedWall.meanBetaSquared}, {"stiffening", curvedWall.stiffening}}},
            {"assumptions", assumptions}};
}

Result<HandBellModes> handBellModes(const HandBell& b, int count, JobContext* context)
{
    using R = Result<HandBellModes>;
    if (count < 1 || count > 60)
        return R::failure("between 1 and 60 modes can be computed");
    auto body = handBellBody(b);
    if (!body)
        return R::failure(body.message());
    auto solved = mechanics::solveLayeredModal(body.value(), handBellSupports(), count, context);
    if (!solved)
        return R::failure(solved.message());
    HandBellModes out;
    out.mesh = solved.value().mesh;
    const auto& model = out.mesh.structure;
    // The strike point: the inner face's node nearest the profile at the strike height, at angle 0.
    const double z = b.strikeHeight, r = radiusAt(b.profile, z);
    const Vec3 target(r, 0.0, z);
    const auto& inner = out.mesh.layerFaceNodes.front()[0];
    double best = 1e300;
    for (int node : inner) {
        const double d = (model.nodes[size_t(node)] - target).norm();
        if (d < best) {
            best = d;
            out.strikeNode = node;
        }
    }
    if (out.strikeNode < 0)
        return R::failure("the bell's mesh has no inner face");
    {
        // The wall's normal there: the reference surface's, at the node's (u, v).
        Vec3 p, n, t;
        const auto& uv = out.mesh.nodeParameter[size_t(out.strikeNode)];
        body.value().surface.evaluate(uv[0], uv[1], p, n, t);
        out.strikeNormal = n.normalized();  // outwards: the clapper pushes the wall this way
    }
    // Classify each mode by the lip's normal displacement around the circumference: the dominant
    // circumferential harmonic is n; the sign changes of the normal displacement along the
    // meridian at the angle of the largest motion give m.
    const auto& outer = out.mesh.layerFaceNodes.front()[1];
    for (size_t k = 0; k < solved.value().frequencies.size(); ++k) {
        if (isCancelled(context))
            return R::failure("cancelled");
        HandBellMode m;
        m.frequency = solved.value().frequencies[k];
        m.shape = solved.value().shapes[k];
        // Lip nodes (u = 0) of the outer face, with their angle; the kind from the lip's motion:
        // radial (bending), tangential (torsional) or along the axis (axial).
        std::vector<std::pair<double, double>> lip;  // (angle, displacement in the dominant direction)
        double radialPower = 0.0, tangentialPower = 0.0, axialPower = 0.0;
        for (int node : outer) {
            const auto& uv = out.mesh.nodeParameter[size_t(node)];
            if (uv[0] > 1e-9)
                continue;
            const Vec3 x = model.nodes[size_t(node)];
            const Vec3 radial = Vec3(x.x(), x.y(), 0.0).normalized(), tangential = Vec3(-radial.y(), radial.x(), 0.0);
            const Vec3 d = model.translation(m.shape, size_t(node));
            radialPower += d.dot(radial) * d.dot(radial);
            tangentialPower += d.dot(tangential) * d.dot(tangential);
            axialPower += d.z() * d.z();
        }
        m.kind = radialPower >= tangentialPower && radialPower >= axialPower ? "bending" : tangentialPower >= axialPower ? "torsional" : "axial";
        for (int node : outer) {
            const auto& uv = out.mesh.nodeParameter[size_t(node)];
            if (uv[0] > 1e-9)
                continue;
            const Vec3 x = model.nodes[size_t(node)];
            const Vec3 radial = Vec3(x.x(), x.y(), 0.0).normalized(), tangential = Vec3(-radial.y(), radial.x(), 0.0);
            const Vec3 d = model.translation(m.shape, size_t(node));
            const double w = m.kind == "bending" ? d.dot(radial) : m.kind == "torsional" ? d.dot(tangential) : d.z();
            lip.push_back({std::atan2(x.y(), x.x()), w});
        }
        double bestPower = -1.0;
        for (int n = 0; n <= b.elementsAround / 4; ++n) {
            double c = 0.0, s = 0.0;
            for (const auto& [a, w] : lip) {
                c += w * std::cos(n * a);
                s += w * std::sin(n * a);
            }
            const double power = c * c + s * s;
            if (power > bestPower * (1.0 + 1e-9)) {
                bestPower = power;
                m.nodalDiameters = n;
            }
        }
        // Nodal circles: along the meridian at the angle of the largest lip motion.
        double angle = 0.0, largest = -1.0;
        for (const auto& [a, w] : lip)
            if (std::abs(w) > largest) {
                largest = std::abs(w);
                angle = a;
            }
        std::vector<std::pair<double, double>> meridian;  // (u, normal displacement)
        for (int node : outer) {
            const auto& uv = out.mesh.nodeParameter[size_t(node)];
            const Vec3 x = model.nodes[size_t(node)];
            double d = std::abs(std::atan2(x.y(), x.x()) - angle);
            d = std::min(d, 2.0 * kPi - d);
            if (d > 1e-6)
                continue;
            Vec3 p, nrm, t;
            body.value().surface.evaluate(uv[0], uv[1], p, nrm, t);
            meridian.push_back({uv[0], model.translation(m.shape, size_t(node)).dot(nrm)});
        }
        std::sort(meridian.begin(), meridian.end());
        double scale = 0.0;
        for (const auto& [u, w] : meridian)
            scale = std::max(scale, std::abs(w));
        int changes = 0;
        double previous = 0.0;
        for (const auto& [u, w] : meridian) {
            if (std::abs(w) < 0.05 * scale)
                continue;  // near a node: no sign
            if (previous != 0.0 && (w > 0.0) != (previous > 0.0))
                ++changes;
            previous = w;
        }
        m.nodalCircles = m.kind == "bending" ? changes : 0;
        m.lipNormal = model.translation(m.shape, size_t(out.strikeNode)).dot(out.strikeNormal);
        out.modes.push_back(std::move(m));
    }
    // Degenerate pairs: consecutive modes with the same n > 0 and frequencies within 0.1 %.
    for (size_t k = 1; k < out.modes.size(); ++k) {
        auto& a = out.modes[k - 1];
        auto& c = out.modes[k];
        if (a.partner < 0 && a.nodalDiameters > 0 && a.nodalDiameters == c.nodalDiameters && std::abs(c.frequency - a.frequency) <= 1e-3 * a.frequency) {
            a.partner = int(k);
            c.partner = int(k - 1);
        }
    }
    out.assumptions = solved.value().assumptions;
    // The wall's curvature against its elements (RES-MECH-025): stated always, a warning when the
    // estimated stiffening reaches 1 % (the reference mesh: 0.17 %).
    out.curvedWall = solved.value().curvedWall;
    out.assumptions.push_back(out.curvedWall.statement);
    if (!out.curvedWall.warning.empty())
        out.assumptions.push_back(out.curvedWall.warning);
    out.assumptions.push_back("an illustrative profile and typical bell-metal constants: the frequencies are those of this shape, not of a particular bell");
    return out;
}

// --- the strike ---------------------------------------------------------------------------------

json HandBellStrike::toJson() const
{
    return {{"contactDuration", {{"value", contactDuration}, {"unit", "s"}}},
            {"peakForce", {{"value", peakForce}, {"unit", "N"}}},
            {"energy",
             {{"clapperIn", clapperEnergyIn}, {"clapperOut", clapperEnergyOut}, {"bell", bellEnergy}, {"residual", residual}, {"unit", "J"}}},
            {"clapperVelocityOut", {{"value", clapperVelocityOut}, {"unit", "m/s"}}},
            {"force", {{"time", time}, {"value", force}, {"unit", "N"}}},
            {"assumptions", assumptions}};
}

Result<HandBellStrike> strikeHandBell(const HandBell& b, const HandBellModes& modes, JobContext* context)
{
    using R = Result<HandBellStrike>;
    if (Status v = b.validate(); !v)
        return R::failure(v.message());
    const int n = int(modes.modes.size());
    if (n == 0)
        return R::failure("the strike needs the bell's modes");
    const double K = hertzConstant(b), mc = b.clapperMass, v0 = b.strikeSpeed;
    Eigen::VectorXd omega(n), phi(n), zeta = Eigen::VectorXd::Constant(n, b.dampingRatio);
    for (int k = 0; k < n; ++k) {
        omega[k] = 2.0 * kPi * modes.modes[size_t(k)].frequency;
        phi[k] = modes.modes[size_t(k)].lipNormal;
    }
    // The rigid-wall Hertz contact time, for the step: 2.87 (m^2 / (R E*^2 v0))^(1/5).
    const double estar = 3.0 * K / (4.0 * std::sqrt(b.clapperRadius));
    const double rigid = 2.87 * std::pow(mc * mc / (b.clapperRadius * estar * estar * v0), 0.2);
    const double fastest = omega.maxCoeff() / (2.0 * kPi);
    const double h = std::min(rigid / 400.0, 1.0 / (40.0 * fastest));
    // State: q (n), qdot (n), x (clapper, along the wall's normal), xdot.
    struct State {
        Eigen::VectorXd q, v;
        double x = 0.0, u = 0.0;
    };
    auto force = [&](const State& s) {
        const double d = s.x - phi.dot(s.q);
        return d > 0.0 ? K * std::pow(d, 1.5) : 0.0;
    };
    auto rate = [&](const State& s, State& r) {
        const double f = force(s);
        r.q = s.v;
        r.v = (phi * f - (2.0 * zeta.cwiseProduct(omega)).cwiseProduct(s.v) - omega.cwiseProduct(omega).cwiseProduct(s.q)).eval();
        r.x = s.u;
        r.u = -f / mc;
    };
    State s;
    s.q = Eigen::VectorXd::Zero(n);
    s.v = Eigen::VectorXd::Zero(n);
    s.u = v0;
    HandBellStrike out;
    out.clapperEnergyIn = 0.5 * mc * v0 * v0;
    double damped = 0.0, t = 0.0;
    bool touched = false;
    const int limit = int(std::ceil(20.0 * rigid / h));
    for (int step = 0; step < limit; ++step) {
        if (step % 256 == 0 && isCancelled(context))
            return R::failure("cancelled");
        State k1, k2, k3, k4, tmp;
        rate(s, k1);
        auto axpy = [&](const State& a, const State& d, double c) {
            State o;
            o.q = a.q + c * d.q;
            o.v = a.v + c * d.v;
            o.x = a.x + c * d.x;
            o.u = a.u + c * d.u;
            return o;
        };
        rate(axpy(s, k1, 0.5 * h), k2);
        rate(axpy(s, k2, 0.5 * h), k3);
        rate(axpy(s, k3, h), k4);
        const double p0 = (2.0 * zeta.cwiseProduct(omega)).cwiseProduct(s.v).dot(s.v);
        s.q += h / 6.0 * (k1.q + 2.0 * k2.q + 2.0 * k3.q + k4.q);
        s.v += h / 6.0 * (k1.v + 2.0 * k2.v + 2.0 * k3.v + k4.v);
        s.x += h / 6.0 * (k1.x + 2.0 * k2.x + 2.0 * k3.x + k4.x);
        s.u += h / 6.0 * (k1.u + 2.0 * k2.u + 2.0 * k3.u + k4.u);
        const double p1 = (2.0 * zeta.cwiseProduct(omega)).cwiseProduct(s.v).dot(s.v);
        damped += 0.5 * h * (p0 + p1);
        t += h;
        const double f = force(s);
        if (f > 0.0)
            touched = true;
        out.time.push_back(t);
        out.force.push_back(f);
        out.indentation.push_back(std::max(0.0, s.x - phi.dot(s.q)));
        out.peakForce = std::max(out.peakForce, f);
        if (touched && f == 0.0 && s.u < phi.dot(s.v)) {
            out.contactDuration = t;
            break;
        }
    }
    if (out.contactDuration == 0.0)
        return R::failure("the clapper did not separate from the bell within twenty contact times: the strike is not resolved");
    out.clapperEnergyOut = 0.5 * mc * s.u * s.u;
    out.clapperVelocityOut = s.u;
    out.bellEnergy = 0.5 * (s.v.squaredNorm() + omega.cwiseProduct(omega).cwiseProduct(s.q).dot(s.q));
    out.residual = out.clapperEnergyIn - out.clapperEnergyOut - out.bellEnergy - damped;
    out.displacement = s.q;
    out.velocity = s.v;
    out.assumptions = {"the clapper a ball meeting the inside of the lip along the wall's normal at " + std::to_string(v0) + " m/s",
                       "Hertz contact of a ball on a flat bronze wall (the wall's curvature at the contact is neglected); elastic, no contact loss",
                       "the bell's response through its " + std::to_string(n) + " lowest modes, damped by a stated ratio of " + std::to_string(b.dampingRatio) +
                           " (assumed)",
                       "fourth-order Runge-Kutta at a step of " + std::to_string(h * 1e6) + " us through the contact"};
    return out;
}

// --- the ringing, its sound and the chain ---------------------------------------------------------

namespace {

// The bell's frame in the world: its axis z from the lip's centre towards the crown.
struct BellFrame {
    Vec3 origin = Vec3::Zero();
    Eigen::Matrix3d rotation = Eigen::Matrix3d::Identity();  // columns: the bell's x, y, z in world coordinates
    Vec3 world(const Vec3& local) const { return origin + rotation * local; }
    Vec3 worldVector(const Vec3& local) const { return rotation * local; }
    Vec3 local(const Vec3& world) const { return rotation.transpose() * (world - origin); }
};

// The wall's mid-surface in the (r, z) half-plane, densely sampled, with its half thickness.
struct Meridian {
    std::vector<double> r, z, half;
};

Meridian meridianOf(const mechanics::LayeredBody& body, const HandBell& b, double minimumHalf)
{
    Meridian m;
    const int n = 400;
    for (int i = 0; i <= n; ++i) {
        const double u = double(i) / n;
        Vec3 p, nrm, t;
        body.surface.evaluate(u, 0.0, p, nrm, t);
        const double thickness = b.lipThickness + (b.crownThickness - b.lipThickness) * u;
        const Vec3 mid = p + 0.5 * thickness * nrm;
        m.r.push_back(std::hypot(mid.x(), mid.y()));
        m.z.push_back(mid.z());
        m.half.push_back(std::max(0.5 * thickness, minimumHalf));
    }
    return m;
}

bool insideWall(const Meridian& m, double r, double z)
{
    double best = 1e300;
    size_t at = 0;
    for (size_t i = 0; i + 1 < m.r.size(); ++i) {
        // The distance to the segment i .. i + 1.
        const double ar = m.r[i], az = m.z[i], br = m.r[i + 1], bz = m.z[i + 1];
        const double dr = br - ar, dz = bz - az, len2 = dr * dr + dz * dz;
        const double t = len2 > 0.0 ? std::clamp(((r - ar) * dr + (z - az) * dz) / len2, 0.0, 1.0) : 0.0;
        const double d = std::hypot(r - (ar + t * dr), z - (az + t * dz));
        if (d < best) {
            best = d;
            at = i;
        }
    }
    return best <= m.half[at];
}

double serendipityCentre(const std::vector<double>& corner, const std::vector<double>& mid)
{
    double c = 0.0, e = 0.0;
    for (double x : corner)
        c += x;
    for (double x : mid)
        e += x;
    return -0.25 * c + 0.5 * e;
}

// The wetted faces of the wall as patches (bell frame): every element's inner face (the fluid
// inside the bell) and outer face, with the modal shape's normal displacement at their centres.
struct Patches {
    std::vector<Vec3> points, normals;
    std::vector<double> areas;
    std::vector<std::vector<double>> normalShape;  // per mode: the shape's displacement along each patch's normal
};

Patches patchesOf(const HandBell& b, const mechanics::LayeredBody& body, const HandBellModes& modes, const std::vector<int>& kept)
{
    Patches out;
    const auto& mesh = modes.mesh;
    const auto& model = mesh.structure;
    const double dv = 1.0 / b.elementsAround;
    const std::vector<int>& innerNodes = mesh.layerFaceNodes.front()[0];
    const std::vector<int>& outerNodes = mesh.layerFaceNodes.front()[1];
    std::vector<char> isInner(model.nodes.size(), 0), isOuter(model.nodes.size(), 0);
    for (int n : innerNodes)
        isInner[size_t(n)] = 1;
    for (int n : outerNodes)
        isOuter[size_t(n)] = 1;
    out.normalShape.assign(kept.size(), {});
    for (size_t e = 0; e < model.elements.size(); ++e) {
        const auto& cell = mesh.elementCell[e];
        const auto& centre = mesh.elementParameter[e];
        const double du = body.uAt(cell[0] + 1.0) - body.uAt(cell[0]);  // graded meridian: each element's own length in u
        for (int side = 0; side < 2; ++side) {
            if ((side == 0 && cell[2] != 0) || (side == 1 && cell[2] != b.elementsThrough - 1))
                continue;
            const std::vector<char>& on = side == 0 ? isInner : isOuter;
            std::vector<size_t> corner, mid;
            for (int node : model.elements[e].nodes) {
                if (!on[size_t(node)])
                    continue;
                const auto& uv = mesh.nodeParameter[size_t(node)];
                double dV = std::abs(uv[1] - centre[1]);
                dV = std::min(dV, 1.0 - dV);
                const bool atU = std::abs(std::abs(uv[0] - centre[0]) - 0.5 * du) < 1e-6 * du;
                const bool atV = std::abs(dV - 0.5 * dv) < 1e-6 * dv;
                if (atU && atV)
                    corner.push_back(size_t(node));
                else
                    mid.push_back(size_t(node));
            }
            if (corner.size() != 4 || mid.size() != 4)
                continue;
            Vec3 point = Vec3::Zero();
            for (size_t c : corner)
                point -= 0.25 * model.nodes[c];
            for (size_t c : mid)
                point += 0.5 * model.nodes[c];
            // The normal and the area from the reference surface (inner) or its offset (outer).
            auto surfaceAt = [&](double u, double v) {
                Vec3 p, nrm, t;
                body.surface.evaluate(u, v, p, nrm, t);
                if (side == 1)
                    p += (b.lipThickness + (b.crownThickness - b.lipThickness) * u) * nrm;
                return std::make_pair(p, nrm);
            };
            const double h = 1e-4;
            const double uc = std::clamp(centre[0], h, 1.0 - h);
            const Vec3 pu = (surfaceAt(uc + h, centre[1]).first - surfaceAt(uc - h, centre[1]).first) / (2 * h);
            const Vec3 pv = (surfaceAt(uc, centre[1] + h).first - surfaceAt(uc, centre[1] - h).first) / (2 * h);
            const Vec3 nrm = surfaceAt(uc, centre[1]).second.normalized();
            const Vec3 normal = side == 0 ? Vec3(-nrm) : nrm;  // into the fluid
            out.points.push_back(point);
            out.normals.push_back(normal);
            out.areas.push_back(pu.cross(pv).norm() * du * dv);
            for (size_t k = 0; k < kept.size(); ++k) {
                const Eigen::VectorXd& shape = modes.modes[size_t(kept[k])].shape;
                std::vector<double> wc, wm;
                for (size_t c : corner)
                    wc.push_back(model.translation(shape, c).dot(normal));
                for (size_t c : mid)
                    wm.push_back(model.translation(shape, c).dot(normal));
                out.normalShape[k].push_back(serendipityCentre(wc, wm));
            }
        }
    }
    return out;
}

// A damped free oscillation from (q0, v0): q(t) = Re(A e^{s t}).
std::complex<double> amplitudeOf(double q0, double v0, double omega, double zeta, std::complex<double>& s)
{
    const double wd = omega * std::sqrt(1.0 - zeta * zeta);
    s = std::complex<double>(-zeta * omega, wd);
    return std::complex<double>(q0, -(v0 + zeta * omega * q0) / wd);
}

// The resonator and the cantilever behind it, the lumped constants of solveCavityChain.
struct CavityBeam {
    manipulators::HelmholtzResult analysis;
    double M = 0.0, C = 0.0, Rrad = 0.0, Rvisc = 0.0;  // the neck's inertance, the cavity's compliance, the resistances (SI acoustic)
    double m = 0.0, k = 0.0, c = 0.0, a = 0.0;          // the cantilever's reduced-order mass, stiffness, damping; its displaced volume per tip deflection (m^2)
    bool voltage = false;                               // false: a short circuit (no electrical state)
    double theta = 0.0, E = 0.0, Au = 0.0, Ao = 0.0;    // N/V; F; the useful and the other conductance, S
    double capacitance = 0.0, couplingSquared = 0.0;
    std::vector<std::string> assumptions;
};

Result<CavityBeam> cavityBeamOf(const ElectricBellSystem& system, const manipulators::HelmholtzSpec& spec)
{
    using R = Result<CavityBeam>;
    if (Status v = system.validate(); !v)
        return R::failure(v.message());
    if (Status v = spec.validate(); !v)
        return R::failure("the Helmholtz resonator: " + v.message());
    auto a = manipulators::analyzeHelmholtz(spec);
    if (!a)
        return R::failure("the Helmholtz resonator: " + a.message());
    if (system.resonator.rootStiffness > 0.0)
        return R::failure("the cantilever behind the resonator is reduced-order and rigidly clamped: a support of finite stiffness is not solved with the cavity");
    auto d = describeBell(system);
    if (!d)
        return R::failure(d.message());
    const conversion::LoadCircuit circuit = bellCircuit(system);
    if (!circuit.linear())
        return R::failure("the cantilever behind the resonator needs a linear load: the rectifier with its storage is not solved with the cavity");
    const auto& model = d.value().model;
    auto ts = conversion::piezoelectricTransduction(Eigen::VectorXd::Constant(1, model.mass), Eigen::VectorXd::Constant(1, model.stiffness),
                                                    Eigen::VectorXd::Constant(1, model.damping), Eigen::VectorXd::Constant(1, model.theta), model.capacitance,
                                                    circuit);
    if (!ts)
        return R::failure(ts.message());
    CavityBeam b;
    b.analysis = a.value();
    b.M = a.value().inertance;
    b.C = a.value().compliance;
    b.Rrad = a.value().radiationResistance;
    b.Rvisc = a.value().viscousResistance;
    b.m = model.mass;
    b.k = model.stiffness;
    b.c = model.damping;
    // The face's displaced volume per unit tip deflection: the static shape's mean over the face.
    b.a = 0.375 * system.resonator.length * system.resonator.width;
    b.voltage = ts.value().states() == 1;
    if (b.voltage) {
        b.theta = ts.value().coupling(0, 0);
        b.E = ts.value().storage(0, 0);
        b.Au = ts.value().usefulLoss(0, 0);
        b.Ao = ts.value().otherLoss(0, 0);
    }
    b.capacitance = model.capacitance;
    b.couplingSquared = model.theta * model.theta / (model.stiffness * model.capacitance);
    b.assumptions = model.assumptions;
    return b;
}

// The coupled system's undamped frequencies' largest, Hz (the electrical state open: the stiffest).
double cavityFastest(const CavityBeam& b)
{
    Eigen::Matrix2d K, Mm;
    K << 1.0 / b.C, b.a / b.C, b.a / b.C, b.k + b.a * b.a / b.C + (b.voltage ? b.theta * b.theta / b.E : 0.0);
    Mm << b.M, 0.0, 0.0, b.m;
    Eigen::GeneralizedSelfAdjointEigenSolver<Eigen::Matrix2d> es(K, Mm);
    return std::sqrt(std::max(es.eigenvalues().maxCoeff(), 0.0)) / (2.0 * kPi);
}

HandBellCavityHarmonic cavityHarmonicOf(const CavityBeam& b, double frequency)
{
    using C = std::complex<double>;
    const double w = 2.0 * kPi * frequency;
    const C j(0.0, 1.0);
    // Unknowns X, q (and V), for a unit blocked pressure at the mouth.
    Eigen::Matrix3cd A = Eigen::Matrix3cd::Zero();
    Eigen::Vector3cd rhs(1.0, 0.0, 0.0);
    A(0, 0) = -w * w * b.M + j * w * (b.Rrad + b.Rvisc) + 1.0 / b.C;
    A(0, 1) = b.a / b.C;
    A(1, 0) = b.a / b.C;
    A(1, 1) = -w * w * b.m + j * w * b.c + b.k + b.a * b.a / b.C;
    if (b.voltage) {
        A(1, 2) = b.theta;
        A(2, 1) = -j * w * b.theta;
        A(2, 2) = j * w * b.E + b.Au + b.Ao;
    } else {
        A(2, 2) = 1.0;
    }
    const Eigen::Vector3cd x = A.partialPivLu().solve(rhs);
    HandBellCavityHarmonic h;
    h.frequency = frequency;
    h.loadPower = 0.5 * b.Au * std::norm(x[2]);
    h.cavityGain = std::abs((x[0] + b.a * x[1]) / b.C);
    h.tipPerPascal = std::abs(x[1]);
    return h;
}

}  // namespace

Result<HandBellCavityHarmonic> cavityChainHarmonic(const ElectricBellSystem& system, const manipulators::HelmholtzSpec& spec, double frequency)
{
    using R = Result<HandBellCavityHarmonic>;
    if (!(frequency > 0.0))
        return R::failure("the steady response needs a positive frequency");
    auto b = cavityBeamOf(system, spec);
    if (!b)
        return R::failure(b.message());
    return cavityHarmonicOf(b.value(), frequency);
}

Result<HandBellCavityChain> solveCavityChain(const ElectricBellSystem& system, const manipulators::HelmholtzSpec& spec, const BellPressureInput& mouth,
                                             double tunedTo, int samples, double stepsPerPeriod, JobContext* context)
{
    using R = Result<HandBellCavityChain>;
    if (Status v = mouth.validate(); !v)
        return R::failure("the mouth's pressure: " + v.message());
    if (mouth.time.size() < 2)
        return R::failure("the mouth's pressure needs at least two samples");
    if (samples < 2)
        return R::failure("at least two samples are kept");
    if (!(stepsPerPeriod >= 20.0))
        return R::failure("at least 20 steps per period of the fastest coupled mode");
    auto built = cavityBeamOf(system, spec);
    if (!built)
        return R::failure(built.message());
    const CavityBeam& b = built.value();
    double hmax = 1.0 / (stepsPerPeriod * cavityFastest(b));
    if (b.voltage && b.Au + b.Ao > 0.0)
        hmax = std::min(hmax, 0.5 * b.E / (b.Au + b.Ao));

    // y: X, U, q, w, V, then the energies carried along: the mouth's work, the re-radiated, the
    // neck's viscous loss, the work on the face, the cantilever's damping, the transferred, the
    // useful, the other electrical loss.
    enum { X, U, Q, W, V, Wm, Er, Ev, Wj, Ec, Et, Eu, Eo, N };
    using State = std::array<double, N>;
    const double Rtot = b.Rrad + b.Rvisc, Atot = b.Au + b.Ao;
    auto rate = [&](const State& y, double pm) {
        State d{};
        const double pc = (y[X] + b.a * y[Q]) / b.C;
        d[X] = y[U];
        d[U] = (pm - Rtot * y[U] - pc) / b.M;
        d[Q] = y[W];
        d[W] = (-b.a * pc - b.c * y[W] - b.k * y[Q] - b.theta * y[V]) / b.m;
        d[V] = b.voltage ? (b.theta * y[W] - Atot * y[V]) / b.E : 0.0;
        d[Wm] = pm * y[U];
        d[Er] = b.Rrad * y[U] * y[U];
        d[Ev] = b.Rvisc * y[U] * y[U];
        d[Wj] = -b.a * pc * y[W];
        d[Ec] = b.c * y[W] * y[W];
        d[Et] = b.theta * y[V] * y[W];
        d[Eu] = b.Au * y[V] * y[V];
        d[Eo] = b.Ao * y[V] * y[V];
        return d;
    };
    auto cavityOf = [&](const State& y) { return (y[X] + b.a * y[Q]) / b.C; };
    auto storedH = [&](const State& y) { return 0.5 * b.M * y[U] * y[U] + 0.5 * b.C * cavityOf(y) * cavityOf(y); };
    auto storedB = [&](const State& y) { return 0.5 * b.m * y[W] * y[W] + 0.5 * b.k * y[Q] * y[Q]; };
    auto storedE = [&](const State& y) { return 0.5 * b.E * y[V] * y[V]; };
    auto residualOf = [&](const State& y) {
        return y[Wm] - y[Er] - y[Ev] - y[Ec] - y[Eu] - y[Eo] - storedH(y) - storedB(y) - storedE(y);
    };

    HandBellCavityChain out;
    HandBellHelmholtz& h = out.helmholtz;
    BellTransientResult& c = out.chain;
    const size_t n = mouth.time.size();
    const size_t stride = std::max<size_t>(1, n / size_t(samples));
    h.mouthPressure = mouth.pressure;
    h.cavityPressure.assign(n, 0.0);
    State y{};
    double maxResidual = 0.0, peakStored = 0.0, smallest = 1e300;
    auto keep = [&](double t, double power) {
        BellTransientSample s;
        s.time = t;
        s.pressure = cavityOf(y);
        s.force = -b.a * cavityOf(y);
        s.tipDisplacement = y[Q];
        s.tipVelocity = y[W];
        s.voltage = y[V];
        s.inputPower = power;
        s.loadPower = b.Au * y[V] * y[V];
        s.work = y[Wm];
        s.radiated = y[Er];
        s.structuralLoss = y[Ec];
        s.transferred = y[Et];
        s.useful = y[Eu];
        s.circuitLoss = y[Eo];
        s.kinetic = 0.5 * b.m * y[W] * y[W];
        s.elastic = 0.5 * b.k * y[Q] * y[Q];
        s.electricalStored = storedE(y);
        s.residual = residualOf(y);  // the whole chain's, the neck's viscous loss included
        c.peakLoadPower = std::max(c.peakLoadPower, s.loadPower);
        c.samples.push_back(s);
    };
    keep(mouth.time.front(), 0.0);
    for (size_t i = 0; i + 1 < n; ++i) {
        if (i % 1024 == 0 && isCancelled(context))
            return R::failure("cancelled");
        const double span = mouth.time[i + 1] - mouth.time[i];
        const int steps = std::max(1, int(std::ceil(span / std::min(hmax, 0.5 * span))));
        const double dt = span / steps;
        smallest = std::min(smallest, dt);
        const double p0 = mouth.pressure[i], p1 = mouth.pressure[i + 1];
        for (int k = 0; k < steps; ++k) {
            const double f0 = double(k) / steps, fh = (k + 0.5) / steps, f1 = double(k + 1) / steps;
            const double pa = p0 + f0 * (p1 - p0), pb = p0 + fh * (p1 - p0), pe = p0 + f1 * (p1 - p0);
            State k1 = rate(y, pa), t2, t3, t4;
            for (int q = 0; q < N; ++q)
                t2[q] = y[q] + 0.5 * dt * k1[q];
            State k2 = rate(t2, pb);
            for (int q = 0; q < N; ++q)
                t3[q] = y[q] + 0.5 * dt * k2[q];
            State k3 = rate(t3, pb);
            for (int q = 0; q < N; ++q)
                t4[q] = y[q] + dt * k3[q];
            State k4 = rate(t4, pe);
            for (int q = 0; q < N; ++q)
                y[q] += dt / 6.0 * (k1[q] + 2.0 * k2[q] + 2.0 * k3[q] + k4[q]);
            maxResidual = std::max(maxResidual, std::abs(residualOf(y)));
            peakStored = std::max(peakStored, storedH(y) + storedB(y) + storedE(y));
        }
        h.cavityPressure[i + 1] = cavityOf(y);
        if ((i + 1) % stride == 0 || i + 2 == n)
            keep(mouth.time[i + 1], p1 * y[U]);
    }

    // The resonator.
    h.spec = spec;
    h.analysis = b.analysis;
    h.tunedTo = tunedTo;
    if (tunedTo > 0.0) {
        h.gainAtPartial = manipulators::helmholtzPressureGain(spec, tunedTo);
        h.coupledGain = cavityHarmonicOf(b, tunedTo).cavityGain;
    }
    h.mouthWork = y[Wm];
    h.reradiated = y[Er];
    h.viscousLoss = y[Ev];
    h.stored = storedH(y);
    h.workOnBeam = y[Wj];
    h.residual = y[Wm] - y[Er] - y[Ev] - h.stored - y[Wj];
    h.complianceRatio = b.a * b.a / b.k / b.C;
    h.assumptions = {"the lumped Helmholtz resonator (manipulators/Helmholtz): neck and cavity small against the wavelength (neck ka " +
                         std::to_string(b.analysis.neckKa) + ", cavity kL " + std::to_string(b.analysis.cavityKSize) + ")",
                     "its mouth flush in the wall where the cantilever's face was, driven by the bell's blocked pressure there; its re-radiation and the "
                     "neck's viscous loss evaluated at its own resonance (narrow band)",
                     "the cantilever in the cavity's back wall, two-way: its swept volume (" + std::to_string(b.a) +
                         " m^3 per m of tip deflection) loads the cavity, and the cavity's pressure, uniform in the small cavity, drives it",
                     "the cantilever's static volume compliance is " + std::to_string(100.0 * h.complianceRatio) +
                         " % of the cavity's; near their common resonance the two exchange energy strongly",
                     "the resonator's re-radiation does not change the bell's sound at its mouth (the bell is far)"};
    for (const auto& w : b.analysis.warnings)
        h.assumptions.push_back("warning: " + w);

    // The chain, J over the run.
    c.fidelity = BellFidelity::ReducedOrder;
    c.modes = 1;
    c.step = smallest;
    c.duration = mouth.time.back() - mouth.time.front();
    c.arrival = mouth.time.back();
    for (size_t i = 0; i < n; ++i)
        if (mouth.pressure[i] != 0.0) {
            c.arrival = mouth.time[i];
            break;
        }
    c.work = y[Wm];
    c.radiated = y[Er];
    c.structuralLoss = y[Ec];
    c.useful = y[Eu];
    c.circuitLoss = y[Eo];
    c.storedMechanical = storedB(y);
    c.storedElectrical = storedE(y);
    c.averageLoadPower = c.duration > 0.0 ? c.useful / c.duration : 0.0;
    c.maxResidual = maxResidual;
    c.relativeResidual = maxResidual / std::max({std::abs(y[Wm]), peakStored, 1e-300});
    c.transferResidual = 0.0;
    BellTransientOptions defaults;
    c.balanced = c.relativeResidual <= defaults.energyTolerance;
    c.capacitance = b.capacitance;
    const conversion::LoadCircuit circuit = bellCircuit(system);
    c.loadCapacitance = circuit.loadCapacitance();
    c.circuit = system.circuit.kind;
    const std::string interval = "from t = " + std::to_string(mouth.time.front()) + " to t = " + std::to_string(mouth.time.back()) + " s, starting at rest";
    auto ratio = [&](const char* id, const char* name, const std::string& denominator, double d, const std::string& boundary) {
        BellRatio r;
        r.id = id;
        r.name = name;
        r.numerator = "the energy delivered to the load resistor";
        r.denominator = denominator;
        r.interval = interval;
        r.boundary = boundary;
        r.value = d > 0.0 ? c.useful / d : 0.0;
        c.ratios.push_back(r);
    };
    ratio("conversion-efficiency", "Conversion efficiency", "the work the bell's blocked sound pressure does at the resonator's mouth", y[Wm],
          "the Helmholtz resonator with the cantilever, its transducer and circuit");
    ratio("transduction-efficiency", "Transduction efficiency", "the work of the cavity's pressure on the cantilever's face", y[Wj],
          "the cantilever with its transducer and circuit");
    c.assumptions = b.assumptions;
    for (const auto& a : h.assumptions)
        c.assumptions.push_back(a);
    c.assumptions.push_back("the cantilever reduced-order (its static shape), the load linear (" + system.circuit.kind + ")");
    c.assumptions.push_back("the cantilever's face is driven by the Helmholtz resonator's cavity pressure, the two solved together (two-way)");
    c.assumptions.push_back("fourth-order Runge-Kutta from rest, " + std::to_string(c.step) + " s steps or finer, the energies carried along by the same rule");
    c.outsideBoundary = {"the bell and its sound: the blocked pressure at the mouth is computed by the full-wave solver per mode (" +
                             (mouth.origin.empty() ? std::string("an external source") : mouth.origin) + "), its energy accounted there",
                         "the sound passing the resonator's mouth by"};

    using conversion::ConversionStage;
    using conversion::EnergyForm;
    const std::string model = "coupling/HandBell (lumped Helmholtz resonator and reduced-order cantilever, two-way, transient)";
    ConversionStage resonance;
    resonance.id = "helmholtz-resonator";
    resonance.name = "Helmholtz resonator";
    resonance.mechanism = "acoustic-resonance";
    resonance.model = model;
    resonance.inputForm = EnergyForm::Acoustic;
    resonance.outputForm = EnergyForm::Mechanical;
    resonance.input = y[Wm];
    resonance.otherOutputs = {{"sound re-radiated from the mouth", EnergyForm::Acoustic, y[Er]}};
    resonance.dissipated = y[Ev];
    resonance.storedChange = storedH(y);
    // What it passes on, from its own balance: the join with the work on the face checks it.
    resonance.output = y[Wm] - y[Er] - y[Ev] - storedH(y);
    resonance.coupling = {{"complianceRatio", h.complianceRatio}, {"quality", b.analysis.quality}};
    resonance.assumptions = h.assumptions;
    ConversionStage beam;
    beam.id = "resonator";
    beam.name = "Mechanical resonator";
    beam.mechanism = "structural-resonance";
    beam.model = model;
    beam.inputForm = EnergyForm::Mechanical;
    beam.outputForm = EnergyForm::Mechanical;
    beam.input = y[Wj];  // the cavity's pressure's work on the face
    beam.dissipated = y[Ec];
    beam.storedChange = storedB(y);
    beam.output = y[Wj] - y[Ec] - storedB(y);  // from its own balance: the join with the transferred checks it
    ConversionStage transducer;
    transducer.id = "transducer-and-circuit";
    transducer.name = "Piezoelectric transducer and circuit";
    transducer.mechanism = "piezoelectric";
    transducer.model = model;
    transducer.inputForm = EnergyForm::Mechanical;
    transducer.outputForm = EnergyForm::Electrical;
    transducer.input = y[Et];
    transducer.output = y[Eu];
    transducer.dissipated = y[Eo];
    transducer.storedChange = storedE(y);
    transducer.coupling = {{"theta", b.theta}, {"couplingSquared", b.couplingSquared}, {"capacitance", b.capacitance}};
    transducer.boundaryConditions = {system.circuit.kind};
    c.chain.id = system.id.empty() ? "electric-bell" : system.id;
    c.chain.title = (system.name.empty() ? "Electric bell" : system.name) + " behind a Helmholtz resonator (transient)";
    c.chain.rate = false;
    c.chain.stages = {resonance, beam, transducer};
    accounting::Tolerances tolerances = defaults.solve.tolerances;
    tolerances.relative = std::max(tolerances.relative, defaults.energyTolerance);
    tolerances.absolute = std::max(tolerances.absolute, 1e-12 * std::abs(y[Wm]));
    c.report = conversion::evaluateChain(c.chain, tolerances);
    c.verified = c.balanced && c.report.status == accounting::CheckStatus::Verified;
    if (!c.verified)
        c.warnings.push_back("the energy accounting is not verified: the balance, a stage or a join exceeds its tolerance");
    return out;
}

Result<manipulators::HelmholtzSpec> tunedCavityForLoad(const ElectricBellSystem& system, double frequency)
{
    using R = Result<manipulators::HelmholtzSpec>;
    auto base = tunedHelmholtz(frequency, system.medium.density, system.medium.soundSpeed);
    if (!base)
        return R::failure(base.message());
    manipulators::HelmholtzSpec s = base.value();
    auto power = [&](double length) {
        manipulators::HelmholtzSpec t = s;
        t.cavityLength = length;
        auto b = cavityBeamOf(system, t);
        return b ? cavityHarmonicOf(b.value(), frequency).loadPower : -1.0;
    };
    if (auto b = cavityBeamOf(system, s); !b)
        return R::failure(b.message());
    // A logarithmic scan, then golden-section refinement around the best.
    const double lo = 0.002, hi = 0.5;
    const int scan = 400;
    int best = 0;
    double bestPower = -1.0;
    for (int i = 0; i <= scan; ++i) {
        const double p = power(lo * std::pow(hi / lo, double(i) / scan));
        if (p > bestPower)
            bestPower = p, best = i;
    }
    double a = std::log(lo * std::pow(hi / lo, double(std::max(0, best - 1)) / scan));
    double d = std::log(lo * std::pow(hi / lo, double(std::min(scan, best + 1)) / scan));
    const double g = 0.5 * (std::sqrt(5.0) - 1.0);
    for (int i = 0; i < 80; ++i) {
        const double x1 = d - g * (d - a), x2 = a + g * (d - a);
        if (power(std::exp(x1)) > power(std::exp(x2)))
            d = x2;
        else
            a = x1;
    }
    s.cavityLength = std::exp(0.5 * (a + d));
    return s;
}

Result<ElectricBellSystem> tunedToPartial(const ElectricBellSystem& system, double frequency)
{
    using R = Result<ElectricBellSystem>;
    if (!(frequency > 0.0))
        return R::failure("the cantilever needs a positive frequency to be tuned to");
    ElectricBellSystem tuned = system;
    tuned.source.frequency = frequency;  // the face's narrow-band radiation resistance there
    for (int iteration = 0; iteration < 6; ++iteration) {
        auto f = bellPowerResonance(tuned);
        if (!f)
            return R::failure(f.message());
        const double ratio = f.value() / frequency;
        if (std::abs(ratio - 1.0) < 1e-4)
            break;
        tuned.resonator.length *= std::sqrt(ratio);
    }
    return tuned;
}

int handBellPrime(const HandBellModes& modes, double minimumFrequency)
{
    for (size_t i = 0; i < modes.modes.size(); ++i)
        if (modes.modes[i].nodalDiameters == 2 && modes.modes[i].nodalCircles == 0 && modes.modes[i].frequency >= minimumFrequency)
            return int(i);
    return -1;
}

Result<manipulators::HelmholtzSpec> tunedHelmholtz(double frequency, double density, double soundSpeed)
{
    using R = Result<manipulators::HelmholtzSpec>;
    if (!(frequency > 0.0))
        return R::failure("the resonator needs a positive frequency to be tuned to");
    manipulators::HelmholtzSpec s;
    s.neckRadius = 0.005;
    s.neckLength = 0.010;
    s.cavityRadius = 0.015;
    s.density = density;
    s.soundSpeed = soundSpeed;
    s.flanged = true;
    // The cavity's length for the frequency: f0 falls as the cavity grows.
    double lo = 0.002, hi = 1.0;
    auto f0 = [&](double length) {
        manipulators::HelmholtzSpec t = s;
        t.cavityLength = length;
        auto a = manipulators::analyzeHelmholtz(t);
        return a ? a.value().frequencyHz : 0.0;
    };
    if (!(f0(lo) > frequency && f0(hi) < frequency))
        return R::failure("no cavity length between 2 mm and 1 m tunes the default resonator to " + std::to_string(frequency) + " Hz");
    for (int i = 0; i < 80; ++i) {
        const double mid = 0.5 * (lo + hi);
        (f0(mid) > frequency ? lo : hi) = mid;
    }
    s.cavityLength = 0.5 * (lo + hi);
    return s;
}

json HandBellHelmholtz::toJson(bool withSeries) const
{
    json j = {{"neck", {{"radius", spec.neckRadius}, {"length", spec.neckLength}, {"unit", "m"}}},
              {"cavity", {{"radius", spec.cavityRadius}, {"length", spec.cavityLength}, {"volume", analysis.volume}, {"unit", "m"}}},
              {"resonance", {{"value", analysis.frequencyHz}, {"unit", "Hz"}}},
              {"quality", analysis.quality},
              {"tunedTo", {{"value", tunedTo}, {"unit", "Hz"}}},
              {"gainAtPartial", gainAtPartial},
              {"gainAtResonance", analysis.pressureGainAtResonance},
              {"energy",
               {{"mouthWork", mouthWork}, {"reradiated", reradiated}, {"viscousLoss", viscousLoss}, {"stored", stored}, {"workOnBeam", workOnBeam},
                {"residual", residual}, {"unit", "J"}}},
              {"coupledGain", coupledGain},
              {"complianceRatio", complianceRatio},
              {"assumptions", assumptions}};
    if (withSeries)
        j["series"] = {{"mouth", mouthPressure}, {"cavity", cavityPressure}, {"unit", "Pa"}};
    return j;
}

Eigen::VectorXd HandBellRinging::displacementAt(double t) const
{
    Eigen::VectorXd u = Eigen::VectorXd::Zero(modes.mesh.structure.nodes.size() * 3);
    if (modes.modes.empty() || t < strike.contactDuration)
        return u;
    const double tau = t - strike.contactDuration;
    for (size_t k = 0; k < modes.modes.size() && Eigen::Index(k) < strike.displacement.size(); ++k) {
        const double omega = 2.0 * std::numbers::pi * modes.modes[k].frequency;
        std::complex<double> s;
        const std::complex<double> a = amplitudeOf(strike.displacement[Eigen::Index(k)], strike.velocity[Eigen::Index(k)], omega, bell.dampingRatio, s);
        u += std::real(a * std::exp(s * tau)) * modes.modes[k].shape;
    }
    return u;
}

std::vector<float> HandBellRinging::fieldAt(double t) const
{
    std::vector<float> out;
    if (partials.empty() || partials.front().fieldTransfer.empty())
        return out;
    out.assign(partials.front().fieldTransfer.size(), 0.0f);
    for (const auto& p : partials) {
        const double omega = 2.0 * std::numbers::pi * p.frequency;
        const std::complex<double> s(-p.dampingRatio * omega, omega * std::sqrt(1.0 - p.dampingRatio * p.dampingRatio));
        for (size_t i = 0; i < out.size(); ++i) {
            const double delay = i < fieldDelay.size() ? fieldDelay[i] : 0.0;
            const double tau = t - strike.contactDuration - delay;
            if (tau < 0.0)
                continue;  // the sound has not reached this point yet
            // The transfer holds the travel's phase; the envelope starts at the arrival.
            out[i] += float(std::real(p.fieldTransfer[i] * s * p.amplitude * std::exp(s * tau) * std::exp(std::complex<double>(0.0, omega * delay))));
        }
    }
    return out;
}

json HandBellRinging::toJson(bool withSeries) const
{
    json partialsJson = json::array();
    for (const auto& p : partials)
        partialsJson.push_back({{"mode", p.mode},
                                {"frequency", {{"value", p.frequency}, {"unit", "Hz"}}},
                                {"nodalDiameters", modes.modes[size_t(p.mode)].nodalDiameters},
                                {"nodalCircles", modes.modes[size_t(p.mode)].nodalCircles},
                                {"amplitude", std::abs(p.amplitude)},
                                {"faceTransfer", {{"amplitude", std::abs(p.faceTransfer)}, {"phase", std::arg(p.faceTransfer)}, {"unit", "Pa s/m"}}},
                                {"listenerTransfer", {{"amplitude", std::abs(p.listenerTransfer)}, {"phase", std::arg(p.listenerTransfer)}, {"unit", "Pa s/m"}}},
                                {"radiatedPower", {{"value", p.radiatedPower}, {"unit", "W s^2/m^2"}}},
                                {"surfacePower", {{"value", p.surfacePower}, {"unit", "W s^2/m^2"}}},
                                {"uncertainty", {{"face", p.faceUncertainty}, {"listener", p.listenerUncertainty}, {"power", p.powerUncertainty}}},
                                {"radiationDampingRatio", p.radiationDampingRatio}});
    json j = {{"bell", bell.toJson()},
              {"modes", modes.toJson()},
              {"strike", strike.toJson()},
              {"partials", partialsJson},
              {"ledger",
               {{"strike", strikeEnergy}, {"bell", bellEnergy}, {"radiated", radiatedEnergy}, {"damped", dampedEnergy},
                {"helmholtzMouthWork", helmholtz ? helmholtz->mouthWork : 0.0}, {"helmholtzLoss", helmholtz ? helmholtz->reradiated + helmholtz->viscousLoss : 0.0},
                {"faceWork", faceWork}, {"load", loadEnergy}, {"unit", "J"}}},
              {"uncertainty",
               {{"face", faceUncertainty}, {"listener", listenerUncertainty}, {"power", powerUncertainty},
                {"meaning", "the relative change of the radiated numbers between two resolutions of the full-wave grid: the RMS change of the face's and the listener's pressure, the change of the radiated energy"},
                {"cellSize", cellSize}, {"cellsAcrossRadius", cellsAcrossRadius}}},
              {"chained", chained},
              {"fidelity", fidelity},
              {"assumptions", assumptions}};
    if (chained)
        j["chain"] = chain.toJson(false);
    if (helmholtz)
        j["helmholtz"] = helmholtz->toJson(withSeries);
    if (withSeries)
        j["series"] = {{"time", time}, {"face", facePressure}, {"listener", listenerPressure}, {"unit", "Pa"}};
    return j;
}

int handBellRingingModeCount(const HandBellRingingOptions& options)
{
    return std::max(24, options.modes + 8);
}

namespace {

Status ringingInputs(const HandBell& bell, const ElectricBellSystem& system, const HandBellRingingOptions& options)
{
    if (Status v = bell.validate(); !v)
        return v;
    if (Status v = system.validate(); !v)
        return v;
    if (!(options.duration > 0.0) || options.duration > 30.0 || !(options.sampleRate >= 1000.0) || options.modes < 1 || options.modes > 24)
        return Status::failure("the ringing needs a duration up to 30 s, a sample rate of 1 kHz or more and 1 to 24 kept modes");
    return Status::success();
}

}  // namespace

Result<HandBellRinging> ringHandBell(const HandBell& bell, const ElectricBellSystem& system, const HandBellRingingOptions& options, JobContext* context)
{
    using R = Result<HandBellRinging>;
    if (Status v = ringingInputs(bell, system, options); !v)
        return R::failure(v.message());
    JobPart modesPart(context, 0.0, 0.25, "the bell's modes");
    modesPart.reportProgress(0.0, "the eigensolve (sparse factorization, then Lanczos)");
    auto modes = handBellModes(bell, handBellRingingModeCount(options), modesPart.context());
    if (!modes)
        return R::failure(modes.message());
    JobPart rest(context, 0.25, 1.0);
    return ringHandBell(bell, modes.take(), system, options, rest.context());
}

Result<HandBellRinging> ringHandBell(const HandBell& bell, HandBellModes modes, const ElectricBellSystem& system, const HandBellRingingOptions& options,
                                     JobContext* context)
{
    using R = Result<HandBellRinging>;
    // A part that failed because the job asked to stop says only that.
    const auto failed = [context](const std::string& message) { return R::failure(isCancelled(context) ? std::string("cancelled") : message); };
    if (Status v = ringingInputs(bell, system, options); !v)
        return R::failure(v.message());
    const int needed = handBellRingingModeCount(options);
    const size_t elements = size_t(bell.elementsAlong) * size_t(bell.elementsAround) * size_t(bell.elementsThrough);
    if (int(modes.modes.size()) != needed || modes.mesh.structure.elements.size() != elements)
        return R::failure("the given modes are not the lowest " + std::to_string(needed) + " of this bell's mesh");
    HandBellRinging out;
    out.bell = bell;
    auto body = handBellBody(bell);
    if (!body)
        return R::failure(body.message());
    out.modes = std::move(modes);
    if (context)
        context->reportProgress(0.0, "the clapper's strike");
    auto strike = strikeHandBell(bell, out.modes, context);
    if (!strike)
        return failed(strike.message());
    out.strike = strike.take();
    // The bell where the system's source is, its mouth towards the resonator's face.
    if (!(options.height > 0.0) || options.offset < 0.0 || options.cellSize < 0.0)
        return R::failure("the bell hangs above the wall (a positive height) at a side offset of zero or more, with a cell size of zero or more");
    // The bell's frame: z up its axis (away from the wall), x towards the face (the strike's side).
    const Vec3 wallNormal = system.resonator.normal.normalized();
    Vec3 side = system.resonator.axis - system.resonator.axis.dot(wallNormal) * wallNormal;
    side = side.norm() > 0.0 ? Vec3(side.normalized()) : wallNormal.unitOrthogonal();
    const Vec3 lipCentre = system.resonator.faceCentre() + options.height * wallNormal - options.offset * side;
    BellFrame frame;
    frame.origin = lipCentre;
    frame.rotation.col(2) = wallNormal;
    frame.rotation.col(0) = side;
    frame.rotation.col(1) = wallNormal.cross(side);
    out.origin = frame.origin;
    out.rotation = frame.rotation;
    out.fieldFrame = options.field;
    // The kept partials: the lowest bending modes the strike excites (a mode whose node line the
    // clapper meets gets almost nothing and is passed over).
    std::vector<double> energy(out.modes.modes.size(), 0.0);
    double most = 0.0;
    for (size_t k = 0; k < out.modes.modes.size(); ++k) {
        const double w = 2.0 * kPi * out.modes.modes[k].frequency;
        const double q = out.strike.displacement[Eigen::Index(k)], v = out.strike.velocity[Eigen::Index(k)];
        energy[k] = 0.5 * (v * v + w * w * q * q);
        most = std::max(most, energy[k]);
    }
    std::vector<int> kept;
    for (size_t k = 0; k < out.modes.modes.size() && int(kept.size()) < options.modes; ++k)
        if (out.modes.modes[k].kind == "bending" && energy[k] > 1e-4 * most && out.modes.modes[k].frequency >= options.minimumFrequency)
            kept.push_back(int(k));
    if (kept.empty())
        return R::failure("the strike excites no bending mode of the bell");
    // The wetted surface, the body for the grid, the probes.
    const Patches patches = patchesOf(bell, body.value(), out.modes, kept);
    const double c = system.medium.soundSpeed, rho = system.medium.density;
    const double dxTarget = options.cellSize > 0.0 ? options.cellSize : std::min(0.006, 0.5 * bell.lipThickness + 0.004);
    out.cellSize = dxTarget;
    out.cellsAcrossRadius = bell.profile.front()[0] / dxTarget;
    if (out.cellsAcrossRadius < 6.0)
        out.assumptions.push_back("warning: the grid has " + std::to_string(out.cellsAcrossRadius) +
                                  " cells across the bell's radius, fewer than the six its multipole modes need; the radiated numbers are coarser than their stated uncertainty");
    if (options.resolutionCheck != 0.0 && !(options.resolutionCheck > 1.0))
        return R::failure("the resolution check's grid is coarser than the main one by a factor above one (or 0: none)");
    const Meridian meridian = meridianOf(body.value(), bell, 0.75 * dxTarget);
    const double crownZ = bell.profile.back()[1], crownR = bell.profile.back()[0];
    auto inside = [&](const Vec3& x) {
        const Vec3 l = frame.local(x);
        const double r = std::hypot(l.x(), l.y());
        if (r <= crownR + bell.crownThickness && l.z() >= crownZ - 0.5 * dxTarget && l.z() <= crownZ + 0.05)
            return true;  // the handle, rigid, closing the crown
        return insideWall(meridian, r, l.z());
    };
    const Vec3 facePoint = system.resonator.faceCentre() + 0.5 * dxTarget * system.resonator.normal.normalized();
    std::vector<Vec3> probes = {facePoint, options.listener};
    std::vector<Vec3> fieldPoints;
    if (options.field)
        for (int w = 0; w < options.field->nw; ++w)
            for (int v = 0; v < options.field->nv; ++v)
                for (int u = 0; u < options.field->nu; ++u)
                    fieldPoints.push_back(options.field->point(u, v, w));
    probes.insert(probes.end(), fieldPoints.begin(), fieldPoints.end());
    VibratingSurface surface;
    for (size_t i = 0; i < patches.points.size(); ++i) {
        surface.points.push_back(frame.world(patches.points[i]));
        surface.normals.push_back(frame.worldVector(patches.normals[i]));
        surface.areas.push_back(patches.areas[i]);
    }
    const Vec3 bellCentre = frame.world(Vec3(0, 0, 0.5 * crownZ));
    for (const Vec3& x : fieldPoints)
        out.fieldDelay.push_back((x - bellCentre).norm() / c);
    // Progress: the partials' full-wave runs are almost all of the time (the finer grid about three quarters of each).
    const double partialsFrom = 0.02, partialsTo = 0.9, share = (partialsTo - partialsFrom) / double(kept.size());
    for (size_t k = 0; k < kept.size(); ++k) {
        const HandBellMode& mode = out.modes.modes[size_t(kept[k])];
        const std::string which = "the sound of partial " + std::to_string(k + 1) + " of " + std::to_string(kept.size()) + " (" +
                                  std::to_string(int(std::lround(mode.frequency))) + " Hz, full-wave)";
        const double from = partialsFrom + share * double(k);
        JobPart finePart(context, from, from + 0.75 * share, which);
        JobPart coarsePart(context, from + 0.75 * share, from + share, which + ", on the coarser grid");
        SurfaceRadiationOptions ro;
        ro.frequencyHz = mode.frequency;
        ro.density = rho;
        ro.soundSpeed = c;
        ro.cellsPerWavelength = std::clamp(c / (mode.frequency * dxTarget), 4.0, 200.0);
        ro.margin = 0.03;
        ro.probes = probes;
        ro.rigidPlane = std::make_pair(system.resonator.position, Vec3(system.resonator.normal.normalized()));
        ro.compute.threads = options.threads;
        ro.extraBox = {{facePoint - Vec3::Constant(0.02), facePoint + Vec3::Constant(0.02)}, {options.listener - Vec3::Constant(0.02), options.listener + Vec3::Constant(0.02)}};
        surface.normalVelocity.assign(surface.points.size(), {0.0, 0.0});
        for (size_t i = 0; i < surface.points.size(); ++i)
            surface.normalVelocity[i] = patches.normalShape[k][i];  // per unit modal velocity, in phase
        auto run = radiateSurface(surface, inside, ro, finePart.context());
        if (!run)
            return failed("the sound of mode " + std::to_string(kept[k]) + " (" + std::to_string(mode.frequency) + " Hz): " + run.message());
        // The same on a coarser grid: the change is the stated uncertainty.
        std::optional<SurfaceRadiationResult> coarse;
        if (options.resolutionCheck > 1.0) {
            SurfaceRadiationOptions rc = ro;
            rc.cellsPerWavelength = std::clamp(ro.cellsPerWavelength / options.resolutionCheck, 4.0, 200.0);
            rc.probes = {facePoint, options.listener};  // the field grid's points only on the main grid
            const double coarseHalf = 0.75 * dxTarget * options.resolutionCheck;
            const Meridian coarseMeridian = meridianOf(body.value(), bell, coarseHalf);
            auto coarseInside = [&](const Vec3& x) {
                const Vec3 l = frame.local(x);
                const double r = std::hypot(l.x(), l.y());
                if (r <= crownR + bell.crownThickness && l.z() >= crownZ - 0.5 * dxTarget * options.resolutionCheck && l.z() <= crownZ + 0.05)
                    return true;
                return insideWall(coarseMeridian, r, l.z());
            };
            auto again = radiateSurface(surface, coarseInside, rc, coarsePart.context());
            if (!again)
                return failed("the sound of mode " + std::to_string(kept[k]) + " on the coarser grid: " + again.message());
            coarse = again.take();
        }
        HandBellPartial p;
        p.mode = kept[k];
        p.frequency = mode.frequency;
        p.dampingRatio = bell.dampingRatio;
        const double omega = 2.0 * kPi * mode.frequency;
        std::complex<double> s;
        p.amplitude = amplitudeOf(out.strike.displacement[Eigen::Index(kept[k])], out.strike.velocity[Eigen::Index(kept[k])], omega, bell.dampingRatio, s);
        p.faceTransfer = run.value().probePressure[0];
        p.listenerTransfer = run.value().probePressure[1];
        p.fieldTransfer.assign(run.value().probePressure.begin() + 2, run.value().probePressure.end());
        p.radiatedPower = run.value().radiatedPower;
        p.surfacePower = run.value().surfacePower;
        if (coarse) {
            auto change = [](std::complex<double> a, std::complex<double> b) { return std::abs(a) > 0.0 ? std::abs(a - b) / std::abs(a) : 0.0; };
            p.faceUncertainty = change(p.faceTransfer, coarse->probePressure[0]);
            p.listenerUncertainty = change(p.listenerTransfer, coarse->probePressure[1]);
            p.powerUncertainty = p.radiatedPower > 0.0 ? std::abs(p.radiatedPower - coarse->radiatedPower) / p.radiatedPower : 0.0;
            p.coarseFaceTransfer = coarse->probePressure[0];
            p.coarseListenerTransfer = coarse->probePressure[1];
            p.coarseRadiatedPower = coarse->radiatedPower;
        }
        p.radiationDampingRatio = p.radiatedPower / omega;  // dE/dt = -P: 2 zeta_rad omega (V^2 / 2) = P_unit V^2
        if (p.radiationDampingRatio > bell.dampingRatio)
            out.assumptions.push_back("warning: mode " + std::to_string(p.mode) + " radiates more than the stated damping allows (radiation damping ratio " +
                                      std::to_string(p.radiationDampingRatio) + "): its decay is the stated one, which is then too slow");
        for (const auto& w : run.value().warnings)
            out.assumptions.push_back("warning, the sound of mode " + std::to_string(p.mode) + ": " + w);
        if (k == 0)
            out.fidelity.push_back("radiation: " + run.value().fidelity);
        out.partials.push_back(std::move(p));
    }
    // The pressures in time: the partials' sum, each from the end of the contact and the travel time
    // (and the same from the coarser grid's transfers, for the uncertainty).
    const int samples = int(std::ceil(options.duration * options.sampleRate)) + 1;
    out.time.resize(size_t(samples));
    out.facePressure.assign(size_t(samples), 0.0);
    out.listenerPressure.assign(size_t(samples), 0.0);
    std::vector<double> coarseFace(size_t(samples), 0.0), coarseListener(size_t(samples), 0.0);
    const double delayFace = (facePoint - bellCentre).norm() / c, delayListener = (options.listener - bellCentre).norm() / c;
    if (context)
        context->reportProgress(partialsTo, "the sound in time: the partials' sum at the face and the listener");
    for (int i = 0; i < samples; ++i) {
        if (i % 4096 == 0 && isCancelled(context))
            return R::failure("cancelled");
        const double t = double(i) / options.sampleRate;
        out.time[size_t(i)] = t;
        for (const auto& p : out.partials) {
            const double omega = 2.0 * kPi * p.frequency;
            const std::complex<double> s(-p.dampingRatio * omega, omega * std::sqrt(1.0 - p.dampingRatio * p.dampingRatio));
            auto at = [&](double delay, const std::complex<double>& h) {
                const double tau = t - out.strike.contactDuration - delay;
                return tau < 0.0 ? 0.0 : std::real(h * s * p.amplitude * std::exp(s * tau) * std::exp(std::complex<double>(0.0, omega * delay)));
            };
            out.facePressure[size_t(i)] += at(delayFace, p.faceTransfer);
            out.listenerPressure[size_t(i)] += at(delayListener, p.listenerTransfer);
            coarseFace[size_t(i)] += at(delayFace, p.coarseFaceTransfer);
            coarseListener[size_t(i)] += at(delayListener, p.coarseListenerTransfer);
        }
    }
    if (options.resolutionCheck > 1.0) {
        auto change = [](const std::vector<double>& fine, const std::vector<double>& coarse) {
            double d = 0.0, n = 0.0;
            for (size_t i = 0; i < fine.size(); ++i) {
                d += (fine[i] - coarse[i]) * (fine[i] - coarse[i]);
                n += fine[i] * fine[i];
            }
            return n > 0.0 ? std::sqrt(d / n) : 0.0;
        };
        out.faceUncertainty = change(out.facePressure, coarseFace);
        out.listenerUncertainty = change(out.listenerPressure, coarseListener);
    }
    // The ledger of the bell over the duration.
    out.strikeEnergy = out.strike.clapperEnergyIn;
    out.bellEnergy = out.strike.bellEnergy;
    double remaining = 0.0, radiated = 0.0, lost = 0.0;
    for (size_t k = 0; k < out.modes.modes.size(); ++k) {
        const double w = 2.0 * kPi * out.modes.modes[k].frequency;
        const double q = out.strike.displacement[Eigen::Index(k)], v = out.strike.velocity[Eigen::Index(k)];
        const double e0 = 0.5 * (v * v + w * w * q * q), decay = std::exp(-2.0 * bell.dampingRatio * w * options.duration);
        remaining += e0 * decay;
        lost += e0 * (1.0 - decay);
    }
    double coarseRadiated = 0.0;
    for (const auto& p : out.partials) {
        const double w = 2.0 * kPi * p.frequency, envelope2 = std::norm(std::complex<double>(-p.dampingRatio * w, w) * p.amplitude);
        const double weight = envelope2 * (1.0 - std::exp(-2.0 * p.dampingRatio * w * options.duration)) / (2.0 * p.dampingRatio * w);
        radiated += p.radiatedPower * weight;
        coarseRadiated += p.coarseRadiatedPower * weight;
    }
    if (options.resolutionCheck > 1.0 && radiated > 0.0)
        out.powerUncertainty = std::abs(radiated - coarseRadiated) / radiated;
    out.radiatedEnergy = std::min(radiated, lost);
    out.dampedEnergy = lost - out.radiatedEnergy;
    // The chain: the face's pressure into the resonator, transducer and load, the cantilever tuned to the strongest partial.
    if (options.chain && !out.partials.empty()) {
        if (context)
            context->reportProgress(0.92, "the chain driven by the bell's sound");
        if (isCancelled(context))
            return R::failure("cancelled");
        // Tuned to the prime: the lowest kept mode with two nodal diameters and no nodal circle
        // (the bell's characteristic pitch); without one, the partial loudest on the face.
        const HandBellPartial* strongest = nullptr;
        for (const auto& p : out.partials)
            if (out.modes.modes[size_t(p.mode)].nodalDiameters == 2 && out.modes.modes[size_t(p.mode)].nodalCircles == 0) {
                strongest = &p;
                break;
            }
        if (!strongest) {
            strongest = &out.partials.front();
            for (const auto& p : out.partials)
                if (std::abs(p.faceTransfer * p.amplitude * p.frequency) > std::abs(strongest->faceTransfer * strongest->amplitude * strongest->frequency))
                    strongest = &p;
        }
        auto retuned = tunedToPartial(system, strongest->frequency);
        if (!retuned)
            return R::failure("tuning the resonator to the bell: " + retuned.message());
        const ElectricBellSystem tuned = retuned.take();
        BellPressureInput input;
        input.time = out.time;
        input.pressure = out.facePressure;
        input.origin = "the struck hand bell's sound on the face, computed by the full-wave solver per mode";
        if (options.helmholtz) {
            // The resonator between: its mouth where the face was (the blocked pressure there), the
            // cantilever in its cavity's back wall, the two solved together.
            auto spec = options.helmholtzSpec ? Result<manipulators::HelmholtzSpec>(*options.helmholtzSpec) : tunedCavityForLoad(tuned, strongest->frequency);
            if (!spec)
                return R::failure("the Helmholtz resonator: " + spec.message());
            input.origin = "the struck hand bell's sound at the Helmholtz resonator's mouth, computed by the full-wave solver per mode";
            auto coupled = solveCavityChain(tuned, spec.value(), input, strongest->frequency, 4000, 100.0, context);
            if (!coupled)
                return failed("the Helmholtz resonator and the cantilever: " + coupled.message());
            HandBellCavityChain cc = coupled.take();
            out.chain = std::move(cc.chain);
            out.helmholtz = std::move(cc.helmholtz);
            out.faceWork = out.helmholtz->workOnBeam;
        } else {
            BellTransientOptions to;
            to.duration = options.duration;
            to.stepsPerPeriod = 100.0;
            to.samples = 4000;
            if (isCancelled(context))
                return R::failure("cancelled");
            auto chained = solveBellTransient(tuned, to, input);
            if (!chained)
                return R::failure("the chain driven by the bell: " + chained.message());
            out.chain = chained.take();
            out.faceWork = out.chain.work;
        }
        out.chained = true;
        out.chainSystem = tuned;
        out.loadEnergy = out.chain.useful;
        out.assumptions.push_back("the resonator retuned to the bell's partial at " + std::to_string(strongest->frequency) + " Hz (the prime when kept): length " +
                                  std::to_string(tuned.resonator.length * 1e3) + " mm instead of " + std::to_string(system.resonator.length * 1e3) + " mm");
        out.fidelity.push_back("chain: " + std::string(fidelityStatement(out.chain.fidelity)));
    }
    out.fidelity.insert(out.fidelity.begin(), "bell: spatially resolved shell modes (20-node elements), modal strike and ringing");
    out.assumptions.push_back("the bell's sound is the sum of its " + std::to_string(out.partials.size()) +
                              " most strongly struck bending modes, each radiating at its own frequency (lightly damped, separated modes); the others ring silently in this sum");
    out.assumptions.push_back("the air does not act back on the bell, and the resonator's absorption is not taken from the bell's sound (one-way)");
    out.assumptions.push_back("each partial's onset at the travel time from the bell's centre");
    if (options.resolutionCheck > 1.0)
        out.assumptions.push_back("the radiated numbers' uncertainty: their change from a grid " + std::to_string(options.resolutionCheck) +
                                  " times coarser - face " + std::to_string(100.0 * out.faceUncertainty) + " %, listener " +
                                  std::to_string(100.0 * out.listenerUncertainty) + " %, power " + std::to_string(100.0 * out.powerUncertainty) + " %");
    out.assumptions.push_back("the bell hangs mouth down, its lip " + std::to_string(options.height) + " m above the wall and its axis " + std::to_string(options.offset) +
                              " m beside the resonator's face, struck on the side towards it");
    for (const auto& a : out.strike.assumptions)
        out.assumptions.push_back(a);
    (void)remaining;
    return out;
}

Status writeHandBellSound(const HandBellRinging& ringing, const std::string& path, std::string* description)
{
    if (ringing.listenerPressure.size() < 2 || ringing.time.size() != ringing.listenerPressure.size())
        return Status::failure("the ringing has no sound at the listener");
    const double rate = 1.0 / (ringing.time[1] - ringing.time[0]);
    double peak = 0.0;
    for (double p : ringing.listenerPressure)
        peak = std::max(peak, std::abs(p));
    if (!(peak > 0.0))
        return Status::failure("the listener's pressure is zero: nothing to hear");
    std::ofstream f(path, std::ios::binary);
    if (!f)
        return Status::failure("cannot write '" + path + "'");
    const std::uint32_t samples = std::uint32_t(ringing.listenerPressure.size()), rateHz = std::uint32_t(std::lround(rate));
    auto u32 = [&](std::uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
    auto u16 = [&](std::uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); };
    f.write("RIFF", 4);
    u32(36 + 2 * samples);
    f.write("WAVEfmt ", 8);
    u32(16);
    u16(1);  // PCM
    u16(1);  // mono
    u32(rateHz);
    u32(rateHz * 2);
    u16(2);
    u16(16);
    f.write("data", 4);
    u32(2 * samples);
    for (double p : ringing.listenerPressure) {
        const auto v = std::int16_t(std::lround(std::clamp(p / peak, -1.0, 1.0) * 32000.0));
        f.write(reinterpret_cast<const char*>(&v), 2);
    }
    if (!f)
        return Status::failure("writing '" + path + "' failed");
    if (description)
        *description = "computed: the struck hand bell's sound pressure at the listener, " + std::to_string(rateHz) + " Hz, 16-bit, normalized: full scale is " +
                       std::to_string(peak) + " Pa (the largest pressure in the recording)";
    return Status::success();
}

}  // namespace resonant::coupling
