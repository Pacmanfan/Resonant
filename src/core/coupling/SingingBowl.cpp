#include "coupling/SingingBowl.h"

#include "mechanics/HarmonicPower.h"
#include "simulation/JobPart.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace resonant::coupling {

using json = nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;

json quantity(double value, const char* unit) { return {{"value", value}, {"unit", unit}}; }

double numberOf(const json& j, const char* key, double fallback = 0.0)
{
    if (!j.contains(key))
        return fallback;
    const json& v = j.at(key);
    return v.is_object() ? v.value("value", fallback) : v.get<double>();
}

bool cancelled(JobContext* context) { return isCancelled(context); }

// The angle of a node about the axis, in [0, 2 pi).
double angleOf(const Vec3& x)
{
    double a = std::atan2(x.y(), x.x());
    return a < 0.0 ? a + 2.0 * kPi : a;
}

}  // namespace

// --- the bowl ---------------------------------------------------------------------------------

Status SingingBowl::validate() const
{
    if (profile.empty()) {
        if (!(rimRadius > 0.0) || !(height > 0.0))
            return Status::failure("the bowl needs a positive rim radius and height");
        if (!(baseRadius >= 0.0) || !(baseRadius < rimRadius))
            return Status::failure("the bowl's flat base lies inside the rim: 0 <= base radius < rim radius");
    } else {
        if (profile.size() < 3)
            return Status::failure("the bowl's meridian needs at least three points from the bottom's centre to the rim");
        if (std::abs(profile.front()[0]) > 1e-12)
            return Status::failure("the bowl's meridian starts on the axis (r = 0): the bottom is closed");
        for (size_t i = 0; i < profile.size(); ++i) {
            if (!(profile[i][0] >= 0.0) || !std::isfinite(profile[i][1]))
                return Status::failure("the bowl's meridian keeps r >= 0");
            if (i > 0 && !(std::hypot(profile[i][0] - profile[i - 1][0], profile[i][1] - profile[i - 1][1]) > 0.0))
                return Status::failure("two consecutive points of the bowl's meridian coincide");
            if (i > 0 && !(profile[i][0] > 0.0))
                return Status::failure("the bowl's meridian leaves the axis after its first point");
        }
    }
    if (!(bottomThickness > 0.0) || !(rimThickness > 0.0))
        return Status::failure("the bowl's wall needs a positive thickness at the bottom and at the rim");
    const double rim = meridian().back()[0];
    if (std::max(bottomThickness, rimThickness) > 0.25 * rim)
        return Status::failure("the bowl's wall is too thick for its rim: the thickness is at most a quarter of the rim radius");
    if (Status s = material.validate(); !s)
        return Status::failure("the bowl's material: " + s.message());
    if (!(lossFactor >= 0.0) || lossFactor > 0.1)
        return Status::failure("the bowl's loss factor is between 0 and 0.1");
    if (support != "free" && support != "cushion")
        return Status::failure("the bowl's support is 'free' or 'cushion'");
    if (support == "cushion") {
        if (!(cushionStiffness > 0.0) || !(cushionRadius > 0.0) || !(cushionLateralRatio >= 0.0) || cushionLateralRatio > 1.0)
            return Status::failure("a cushion needs a positive stiffness and radius and a lateral ratio between 0 and 1");
        if (cushionRadius > rim)
            return Status::failure("the cushion lies under the bowl: its radius is at most the rim's");
    }
    if (elementsAlong < 4 || elementsAround < 16 || elementsAround % 8 != 0 || elementsThrough < 2)
        return Status::failure("the bowl's mesh needs 4 or more elements along the meridian, a multiple of 8 (16 or more) around and 2 or more "
                               "through the wall (one element through a thin wall locks)");
    return Status::success();
}

double SingingBowl::elementAspect() const
{
    const auto m = meridian();
    std::vector<double> cum(m.size(), 0.0);
    for (size_t i = 1; i < m.size(); ++i)
        cum[i] = cum[i - 1] + std::hypot(m[i][0] - m[i - 1][0], m[i][1] - m[i - 1][1]);
    const double total = cum.back();
    if (!(total > 0.0) || elementsAlong < 1 || elementsAround < 1)
        return 0.0;
    double worst = 0.0;
    for (size_t i = 0; i < m.size(); ++i) {
        const double s = cum[i] / total;
        const double t = bottomThickness + s * (rimThickness - bottomThickness);
        // The outer face lies a thickness out from the inner surface (at most t further from the axis).
        const double around = 2.0 * kPi * (m[i][0] + t) / elementsAround, along = total / elementsAlong;
        if (t > 0.0)
            worst = std::max(worst, std::max(around, along) / t);
    }
    return worst;
}

std::vector<std::array<double, 2>> SingingBowl::meridian() const
{
    if (!profile.empty())
        return profile;
    // A fine polyline: the flat base, then the quarter ellipse (r = b + a sin t, z = H (1 - cos t)) whose
    // tangent is horizontal where it meets the base and vertical at the rim.
    std::vector<std::array<double, 2>> fine;
    const double b = baseRadius, a = rimRadius - baseRadius, h = height;
    const int baseSteps = b > 0.0 ? 200 : 0, arcSteps = 2000;
    for (int i = 0; i < baseSteps; ++i)
        fine.push_back({b * i / baseSteps, 0.0});
    for (int i = 0; i <= arcSteps; ++i) {
        const double t = 0.5 * kPi * i / arcSteps;
        fine.push_back({b + a * std::sin(t), h * (1.0 - std::cos(t))});
    }
    // Resampled at 41 points evenly spaced along it.
    std::vector<double> cum(fine.size(), 0.0);
    for (size_t i = 1; i < fine.size(); ++i)
        cum[i] = cum[i - 1] + std::hypot(fine[i][0] - fine[i - 1][0], fine[i][1] - fine[i - 1][1]);
    const int count = 41;
    std::vector<std::array<double, 2>> out;
    size_t seg = 0;
    for (int k = 0; k < count; ++k) {
        const double at = cum.back() * k / (count - 1);
        while (seg + 2 < fine.size() && cum[seg + 1] < at)
            ++seg;
        const double span = cum[seg + 1] - cum[seg], t = span > 0.0 ? std::clamp((at - cum[seg]) / span, 0.0, 1.0) : 0.0;
        out.push_back({fine[seg][0] + t * (fine[seg + 1][0] - fine[seg][0]), fine[seg][1] + t * (fine[seg + 1][1] - fine[seg][1])});
    }
    out.front() = {0.0, 0.0};
    out.back() = {rimRadius, height};
    return out;
}

json SingingBowl::toJson() const
{
    json p = json::array();
    for (const auto& x : profile)
        p.push_back({x[0], x[1]});
    return {{"format", "resonant.singing-bowl"},
            {"version", 1},
            {"id", id},
            {"name", name},
            {"rimRadius", quantity(rimRadius, "m")},
            {"height", quantity(height, "m")},
            {"baseRadius", quantity(baseRadius, "m")},
            {"profile", p},
            {"bottomThickness", quantity(bottomThickness, "m")},
            {"rimThickness", quantity(rimThickness, "m")},
            {"material",
             {{"name", material.name},
              {"youngsModulus", quantity(material.youngsModulus, "Pa")},
              {"poissonsRatio", material.poissonsRatio},
              {"density", quantity(material.density, "kg/m^3")},
              {"provenance", material.provenance}}},
            {"lossFactor", lossFactor},
            {"support",
             {{"kind", support},
              {"stiffness", quantity(cushionStiffness, "N/m")},
              {"radius", quantity(cushionRadius, "m")},
              {"lateralRatio", cushionLateralRatio}}},
            {"mesh", {{"along", elementsAlong}, {"around", elementsAround}, {"through", elementsThrough}}}};
}

Result<SingingBowl> SingingBowl::fromJson(const json& j)
{
    using R = Result<SingingBowl>;
    try {
        if (j.value("format", std::string()) != "resonant.singing-bowl")
            return R::failure("not a singing bowl (format resonant.singing-bowl)");
        if (j.value("version", 0) != 1)
            return R::failure("a singing bowl of version " + std::to_string(j.value("version", 0)) + " is not supported (1 is)");
        SingingBowl b;
        b.id = j.value("id", std::string());
        b.name = j.value("name", std::string());
        b.rimRadius = numberOf(j, "rimRadius");
        b.height = numberOf(j, "height");
        b.baseRadius = numberOf(j, "baseRadius");
        for (const json& p : j.value("profile", json::array()))
            b.profile.push_back({p.at(0).get<double>(), p.at(1).get<double>()});
        b.bottomThickness = numberOf(j, "bottomThickness");
        b.rimThickness = numberOf(j, "rimThickness");
        const json m = j.value("material", json::object());
        b.material.name = m.value("name", std::string());
        b.material.youngsModulus = numberOf(m, "youngsModulus");
        b.material.poissonsRatio = numberOf(m, "poissonsRatio");
        b.material.density = numberOf(m, "density");
        b.material.provenance = m.value("provenance", std::string());
        b.lossFactor = j.value("lossFactor", 0.0);
        const json s = j.value("support", json::object());
        b.support = s.value("kind", std::string("free"));
        b.cushionStiffness = numberOf(s, "stiffness");
        b.cushionRadius = numberOf(s, "radius");
        b.cushionLateralRatio = s.value("lateralRatio", 0.0);
        const json mesh = j.value("mesh", json::object());
        b.elementsAlong = mesh.value("along", b.elementsAlong);
        b.elementsAround = mesh.value("around", b.elementsAround);
        b.elementsThrough = mesh.value("through", b.elementsThrough);
        if (Status v = b.validate(); !v)
            return R::failure(v.message());
        return b;
    } catch (const json::exception& e) {
        return R::failure(std::string("a singing bowl could not be read: ") + e.what());
    }
}

SingingBowl SingingBowl::reference()
{
    SingingBowl b;
    b.id = "singing-bowl";
    b.name = "Singing bowl (illustrative)";
    b.rimRadius = 0.09;
    b.height = 0.075;
    b.baseRadius = 0.025;
    b.bottomThickness = 0.0035;
    b.rimThickness = 0.0045;
    b.material.name = "bell bronze (typical values)";
    b.material.youngsModulus = 100e9;
    b.material.poissonsRatio = 0.34;
    b.material.density = 8600.0;
    b.material.provenance = "typical of 80/20 copper-tin bell metal; illustrative, not a measured alloy";
    b.lossFactor = 0.001;
    return b;
}

// --- the revolved wall --------------------------------------------------------------------------

Result<mechanics::LayeredBody> revolvedWallBody(const RevolvedWall& w)
{
    using R = Result<mechanics::LayeredBody>;
    if (!(w.startThickness > 0.0) || !(w.endThickness > 0.0))
        return R::failure("a revolved wall needs a positive thickness at both ends of its meridian");
    mechanics::LayeredBody body;
    body.name = w.name;
    body.surface.kind = mechanics::ReferenceSurface::Kind::Revolution;
    body.surface.profile = w.meridian;
    body.surface.sweep = 2.0 * kPi;
    body.elementsU = w.elementsAlong;
    body.elementsV = w.elementsAround;
    mechanics::BodyLayer wall;
    wall.name = "wall";
    wall.material.base = w.material;
    wall.thickness.along = mechanics::LayerThickness::Along::U;
    wall.thickness.start = w.startThickness;
    wall.thickness.end = w.endThickness;
    wall.elementsThrough = w.elementsThrough;
    body.layers = {wall};
    if (Status v = body.validate(); !v)
        return R::failure(v.message());
    return body;
}

std::vector<RevolvedMode> classifyRevolvedModes(const mechanics::LayeredBody& body, const mechanics::LayeredMesh& mesh,
                                                const mechanics::SystemMatrices& system, const std::vector<double>& frequencies,
                                                const std::vector<Eigen::VectorXd>& shapes, double edgeU)
{
    const auto& model = mesh.structure;
    const size_t dofs = model.dofCount();
    // The six rigid motions about the centre of the nodes, mass-orthonormalized on the free dofs.
    Vec3 centre = Vec3::Zero();
    for (const Vec3& x : model.nodes)
        centre += x;
    centre /= double(std::max<size_t>(1, model.nodes.size()));
    std::vector<Eigen::VectorXd> rigid;
    for (int r = 0; r < 6; ++r) {
        Eigen::VectorXd full = Eigen::VectorXd::Zero(Eigen::Index(dofs));
        for (size_t n = 0; n < model.nodes.size(); ++n) {
            const Vec3 x = model.nodes[n] - centre;
            Vec3 d = Vec3::Zero();
            if (r < 3)
                d(r) = 1.0;
            else
                d = Vec3::Unit(r - 3).cross(x);
            for (int k = 0; k < 3; ++k)
                full(Eigen::Index(model.dof(n, k))) = d(k);
        }
        Eigen::VectorXd v = system.map.reduce(full);
        for (const auto& q : rigid)
            v -= q.dot(system.mass * v) * q;
        const double norm = std::sqrt(std::max(0.0, v.dot(system.mass * v)));
        if (norm > 0.0)
            rigid.push_back(v / norm);
    }
    // The outer face's nodes: the edge's (u = edgeU) and all of them, with the surface's normal.
    const auto& outer = mesh.layerFaceNodes.front()[1];
    std::vector<RevolvedMode> out;
    for (size_t k = 0; k < frequencies.size(); ++k) {
        RevolvedMode m;
        m.frequency = frequencies[k];
        m.shape = shapes[k];
        const Eigen::VectorXd reduced = system.map.reduce(m.shape);
        const Eigen::VectorXd mphi = system.mass * reduced;
        const double total = reduced.dot(mphi);
        double inRigid = 0.0;
        for (const auto& q : rigid) {
            const double c = q.dot(mphi);
            inRigid += c * c;
        }
        m.bodyFraction = total > 0.0 ? std::min(1.0, inRigid / total) : 0.0;
        std::vector<std::pair<double, double>> edge;  // (angle, displacement in the dominant direction)
        double radialPower = 0.0, tangentialPower = 0.0, axialPower = 0.0;
        std::vector<std::pair<size_t, Vec3>> edgeMotion;
        for (int node : outer) {
            const auto& uv = mesh.nodeParameter[size_t(node)];
            if (std::abs(uv[0] - edgeU) > 1e-9)
                continue;
            const Vec3 x = model.nodes[size_t(node)];
            const Vec3 radial = Vec3(x.x(), x.y(), 0.0).normalized(), tangential = Vec3(-radial.y(), radial.x(), 0.0);
            const Vec3 d = model.translation(m.shape, size_t(node));
            radialPower += d.dot(radial) * d.dot(radial);
            tangentialPower += d.dot(tangential) * d.dot(tangential);
            axialPower += d.z() * d.z();
            edgeMotion.push_back({size_t(node), d});
        }
        if (m.bodyFraction > 0.9) {
            m.kind = "body";
        } else {
            m.kind = radialPower >= tangentialPower && radialPower >= axialPower ? "bending" : tangentialPower >= axialPower ? "torsional" : "axial";
        }
        for (const auto& [node, d] : edgeMotion) {
            const Vec3 x = model.nodes[node];
            const Vec3 radial = Vec3(x.x(), x.y(), 0.0).normalized(), tangential = Vec3(-radial.y(), radial.x(), 0.0);
            const double w = m.kind == "torsional" ? d.dot(tangential) : m.kind == "axial" ? d.z() : d.dot(radial);
            edge.push_back({angleOf(x), w});
        }
        double bestPower = -1.0;
        for (int n = 0; n <= body.elementsV / 2; ++n) {
            double c = 0.0, s = 0.0;
            for (const auto& [a, w] : edge) {
                c += w * std::cos(n * a);
                s += w * std::sin(n * a);
            }
            const double power = c * c + s * s;
            if (power > bestPower * (1.0 + 1e-9)) {
                bestPower = power;
                m.nodalDiameters = n;
            }
        }
        // Nodal circles: the sign changes of the normal displacement along the meridian, at the angle of
        // the edge's largest motion, from the edge inwards; near-zero values carry no sign.
        double angle = 0.0, largest = -1.0;
        for (const auto& [a, w] : edge)
            if (std::abs(w) > largest) {
                largest = std::abs(w);
                angle = a;
            }
        std::vector<std::pair<double, double>> meridian;  // (u, normal displacement)
        for (int node : outer) {
            const auto& uv = mesh.nodeParameter[size_t(node)];
            const Vec3 x = model.nodes[size_t(node)];
            if (std::hypot(x.x(), x.y()) < 1e-9)
                continue;  // on the axis: no angle
            double d = std::abs(angleOf(x) - angle);
            d = std::min(d, 2.0 * kPi - d);
            if (d > 1e-6)
                continue;
            Vec3 p, nrm, t;
            body.surface.evaluate(uv[0], uv[1], p, nrm, t);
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
                continue;
            if (previous != 0.0 && (w > 0.0) != (previous > 0.0))
                ++changes;
            previous = w;
        }
        m.nodalCircles = m.kind == "bending" ? changes : 0;
        if (m.kind == "body")
            m.nodalDiameters = 0;
        out.push_back(std::move(m));
    }
    // Degenerate pairs: consecutive modes of the same kind and n > 0 within 0.1 % of each other.
    for (size_t k = 1; k < out.size(); ++k) {
        auto& a = out[k - 1];
        auto& c = out[k];
        if (a.partner < 0 && a.kind != "body" && a.kind == c.kind && a.nodalDiameters > 0 && a.nodalDiameters == c.nodalDiameters &&
            std::abs(c.frequency - a.frequency) <= 1e-3 * a.frequency) {
            a.partner = int(k);
            c.partner = int(k - 1);
        }
    }
    return out;
}

// --- modes --------------------------------------------------------------------------------------

namespace {

struct Built {
    mechanics::LayeredBody body;
    mechanics::LayeredMesh mesh;
    mechanics::SystemMatrices system;
    double mass = 0.0;
    int springs = 0;
};

Result<Built> buildBowl(const SingingBowl& b)
{
    using R = Result<Built>;
    if (Status v = b.validate(); !v)
        return R::failure(v.message());
    RevolvedWall wall;
    wall.meridian = b.meridian();
    wall.startThickness = b.bottomThickness;
    wall.endThickness = b.rimThickness;
    wall.material = b.material;
    wall.elementsAlong = b.elementsAlong;
    wall.elementsAround = b.elementsAround;
    wall.elementsThrough = b.elementsThrough;
    wall.name = b.name.empty() ? "singing bowl" : b.name;
    auto body = revolvedWallBody(wall);
    if (!body)
        return R::failure(body.message());
    Built out;
    out.body = body.value();
    auto mesh = mechanics::meshLayeredBody(out.body, mechanics::LayeredSupports{});
    if (!mesh)
        return R::failure(mesh.message());
    out.mesh = std::move(mesh.value());
    auto& model = out.mesh.structure;
    if (b.support == "cushion") {
        // The bottom's outer face within the cushion's radius: the lowest outer nodes, every node of the
        // outer face whose height is within a hundredth of the rim radius of the lowest and whose radius
        // is within the cushion's.
        const auto& outer = out.mesh.layerFaceNodes.front()[1];
        double lowest = 1e300;
        for (int n : outer)
            lowest = std::min(lowest, model.nodes[size_t(n)].z());
        std::vector<std::pair<int, double>> under;
        double weight = 0.0;
        for (int n : outer) {
            const Vec3& x = model.nodes[size_t(n)];
            const double r = std::hypot(x.x(), x.y());
            if (x.z() - lowest > 0.01 * b.meridian().back()[0] || r > b.cushionRadius + 1e-12)
                continue;
            under.push_back({n, r});
            weight += r;
        }
        if (under.empty() || !(weight > 0.0))
            return R::failure("no node of the bowl's bottom lies within the cushion's radius: refine the mesh or widen the cushion");
        for (const auto& [n, r] : under) {
            const double k = b.cushionStiffness * r / weight;
            mechanics::NodeSpring axial;
            axial.a = n;
            axial.direction = Vec3::UnitZ();
            axial.stiffness = k;
            axial.label = "cushion";
            model.springs.push_back(axial);
            if (b.cushionLateralRatio > 0.0)
                for (const Vec3& d : {Vec3::UnitX(), Vec3::UnitY()}) {
                    mechanics::NodeSpring side = axial;
                    side.direction = d;
                    side.stiffness = k * b.cushionLateralRatio;
                    model.springs.push_back(side);
                }
        }
        out.springs = int(model.springs.size());
    }
    if (Status v = model.validate(); !v)
        return R::failure(v.message());
    out.system = mechanics::assemble(model);
    // The mass: a rigid translation along z, M-weighted.
    Eigen::VectorXd tz = Eigen::VectorXd::Zero(Eigen::Index(model.dofCount()));
    for (size_t n = 0; n < model.nodes.size(); ++n)
        tz(Eigen::Index(model.dof(n, 2))) = 1.0;
    const Eigen::VectorXd r = out.system.map.reduce(tz);
    out.mass = r.dot(out.system.mass * r);
    return out;
}

std::vector<std::string> bowlAssumptions(const SingingBowl& b, const Built& built)
{
    std::vector<std::string> a = built.mesh.assumptions;
    a.push_back("linear elasticity of the wall (fidelity Level 1); an illustrative shape and typical bell-metal constants unless stated otherwise: "
                "the frequencies are those of this shape and material, not of a particular bowl");
    a.push_back("the bottom closed on the axis: the elements around its centre collapse into wedges and their nodes merge");
    const double aspect = b.elementAspect();
    if (aspect > 5.0)
        a.push_back("warning: the longest elements are " + std::to_string(aspect) +
                    " wall thicknesses long; 20-node elements through a thin curved wall stiffen beyond about five, so these frequencies may be "
                    "several per cent high: refine the mesh around and along (REQ-CHAT-20261130-022)");
    if (b.support == "cushion")
        a.push_back("resting on a cushion: " + std::to_string(built.springs) + " springs under the bottom within " +
                    std::to_string(b.cushionRadius * 1e3) + " mm of the axis, " + std::to_string(b.cushionStiffness) +
                    " N/m in all along the axis (and " + std::to_string(b.cushionLateralRatio) +
                    " of it sideways), spread in proportion to each node's radius; the cushion has no mass and no damping");
    else
        a.push_back("free: no support (the six rigid motions are modes at zero frequency)");
    return a;
}

}  // namespace

std::vector<const RevolvedMode*> SingingBowlModes::singing() const
{
    std::map<int, const RevolvedMode*> lowest;
    for (const auto& m : modes)
        if (m.kind == "bending" && m.nodalDiameters >= 2 && m.nodalCircles == 0 && !lowest.count(m.nodalDiameters))
            lowest[m.nodalDiameters] = &m;
    std::vector<const RevolvedMode*> out;
    for (const auto& [n, m] : lowest)
        out.push_back(m);
    return out;
}

json SingingBowlModes::toJson() const
{
    json list = json::array();
    for (const auto& m : modes)
        list.push_back({{"frequency", quantity(m.frequency, "Hz")},
                        {"kind", m.kind},
                        {"nodalDiameters", m.nodalDiameters},
                        {"nodalCircles", m.nodalCircles},
                        {"partner", m.partner},
                        {"bodyFraction", m.bodyFraction}});
    json sing = json::array();
    for (const RevolvedMode* m : singing())
        sing.push_back({{"n", m->nodalDiameters}, {"frequency", quantity(m->frequency, "Hz")}});
    return {{"format", "resonant.singing-bowl-modes"},
            {"version", 1},
            {"fidelity", "Level 1: the wall's linear elasticity (20-node solids)"},
            {"label", "simulated"},
            {"modes", list},
            {"singing", sing},
            {"bodyModes", bodyModes},
            {"elementAspect", elementAspect},
            {"mass", quantity(mass, "kg")},
            {"bounceFrequency", quantity(bounceFrequency, "Hz")},
            {"springs", springs},
            {"nodes", mesh.structure.nodes.size()},
            {"elements", mesh.structure.elements.size()},
            {"assumptions", assumptions}};
}

Result<SingingBowlModes> singingBowlModes(const SingingBowl& b, int count, JobContext* context)
{
    using R = Result<SingingBowlModes>;
    if (count < 1 || count > 80)
        return R::failure("between 1 and 80 modes can be computed");
    auto built = buildBowl(b);
    if (!built)
        return R::failure(built.message());
    if (cancelled(context))
        return R::failure("cancelled");
    auto solved = mechanics::solveModal(built.value().mesh.structure, built.value().system, count, context);
    if (!solved)
        return R::failure(solved.message());
    std::vector<double> f;
    std::vector<Eigen::VectorXd> shapes;
    for (const auto& m : solved.value().modes) {
        f.push_back(m.frequencyHz);
        shapes.push_back(m.shape);
    }
    SingingBowlModes out;
    out.modes = classifyRevolvedModes(built.value().body, built.value().mesh, built.value().system, f, shapes, 1.0);
    for (const auto& m : out.modes)
        out.bodyModes += m.kind == "body" ? 1 : 0;
    out.mass = built.value().mass;
    out.elementAspect = b.elementAspect();
    out.springs = built.value().springs;
    out.bounceFrequency = b.support == "cushion" ? std::sqrt(b.cushionStiffness / out.mass) / (2.0 * kPi) : 0.0;
    out.assumptions = bowlAssumptions(b, built.value());
    out.mesh = std::move(built.value().mesh);
    return out;
}

// --- the rim response ---------------------------------------------------------------------------

json SingingBowlResponse::toJson() const
{
    const auto split = [](const std::vector<std::complex<double>>& v) {
        json re = json::array(), im = json::array();
        for (const auto& z : v) {
            re.push_back(z.real());
            im.push_back(z.imag());
        }
        return json{{"real", re}, {"imaginary", im}, {"unit", "m"}};
    };
    return {{"format", "resonant.singing-bowl-response"},
            {"version", 1},
            {"fidelity", "Level 1: the wall's linear elasticity (20-node solids), steady harmonic response"},
            {"label", "simulated"},
            {"frequencies", {{"values", frequencies}, {"unit", "Hz"}}},
            {"atDrive", split(atDrive)},
            {"at45", split(at45)},
            {"at90", split(at90)},
            {"inputPower", {{"values", inputPower}, {"unit", "W"}}},
            {"dissipated", {{"values", dissipated}, {"unit", "W"}}},
            {"method", method},
            {"assumptions", assumptions}};
}

Result<SingingBowlResponse> singingBowlResponse(const SingingBowl& b, const SingingBowlResponseOptions& o, JobContext* context)
{
    using R = Result<SingingBowlResponse>;
    if (o.frequencies.empty())
        return R::failure("the response needs at least one frequency");
    for (double f : o.frequencies)
        if (!(f > 0.0) || !std::isfinite(f))
            return R::failure("the response's frequencies are positive");
    if (!(o.force > 0.0))
        return R::failure("the rim force needs a positive amplitude");
    if (o.direction != "radial" && o.direction != "tangential")
        return R::failure("the rim force is 'radial' (a strike) or 'tangential' (along the rim)");
    if (o.method == mechanics::HarmonicMethod::Modal && (o.modeCount < 7 || o.modeCount > 120))
        return R::failure("a modal response uses between 7 and 120 modes");
    auto built = buildBowl(b);
    if (!built)
        return R::failure(built.message());
    const auto& model = built.value().mesh.structure;
    const auto& mesh = built.value().mesh;
    // The rim's outer-face nodes at 0, 45 and 90 degrees.
    const auto& outer = mesh.layerFaceNodes.front()[1];
    const auto rimNodeAt = [&](double angle) {
        int best = -1;
        double d = 1e300;
        for (int n : outer) {
            if (std::abs(mesh.nodeParameter[size_t(n)][0] - 1.0) > 1e-9)
                continue;
            double a = std::abs(angleOf(model.nodes[size_t(n)]) - angle);
            a = std::min(a, 2.0 * kPi - a);
            if (a < d) {
                d = a;
                best = n;
            }
        }
        return best;
    };
    const int drive = rimNodeAt(0.0), n45 = rimNodeAt(0.25 * kPi), n90 = rimNodeAt(0.5 * kPi);
    if (drive < 0 || n45 < 0 || n90 < 0)
        return R::failure("the bowl's mesh has no rim nodes");
    const auto radialOf = [&](int n) {
        const Vec3 x = model.nodes[size_t(n)];
        return Vec3(x.x(), x.y(), 0.0).normalized();
    };
    mechanics::ForceInput force;
    force.label = o.direction == "radial" ? "a strike at the rim (radial, inwards)" : "a drag along the rim (tangential)";
    force.pattern = Eigen::VectorXd::Zero(Eigen::Index(model.dofCount()));
    const Vec3 radial = radialOf(drive), direction = o.direction == "radial" ? Vec3(-radial) : Vec3(-radial.y(), radial.x(), 0.0);
    for (int k = 0; k < 3; ++k)
        force.pattern(Eigen::Index(model.dof(size_t(drive), k))) = direction(k);
    force.amplitude = o.force;
    force.position = model.nodes[size_t(drive)];
    force.direction = direction;
    std::vector<mechanics::ResponsePoint> points;
    for (int n : {drive, n45, n90}) {
        mechanics::ResponsePoint p;
        p.selector = Eigen::VectorXd::Zero(Eigen::Index(model.dofCount()));
        const Vec3 r = radialOf(n);
        for (int k = 0; k < 3; ++k)
            p.selector(Eigen::Index(model.dof(size_t(n), k))) = r(k);
        p.position = model.nodes[size_t(n)];
        p.direction = r;
        p.node = size_t(n);
        points.push_back(p);
    }
    mechanics::HarmonicSettings settings;
    settings.frequenciesHz = o.frequencies;
    settings.damping.kind = mechanics::DampingKind::LossFactor;
    settings.damping.eta = b.lossFactor;
    settings.damping.materialLossFactors = false;
    settings.method = o.method;
    settings.modeCount = o.modeCount;
    settings.keepFields = o.method == mechanics::HarmonicMethod::Direct;
    if (cancelled(context))
        return R::failure("cancelled");
    auto solved = mechanics::solveHarmonic(model, built.value().system, {force}, points, settings, context);
    if (!solved)
        return R::failure(solved.message());
    SingingBowlResponse out;
    out.frequencies = o.frequencies;
    out.atDrive = solved.value().responses[0];
    out.at45 = solved.value().responses[1];
    out.at90 = solved.value().responses[2];
    out.method = solved.value().method;
    if (o.method == mechanics::HarmonicMethod::Direct) {
        if (solved.value().fields.size() != o.frequencies.size())
            return R::failure("the response's fields were not kept: " + solved.value().fieldsNote);
        for (size_t i = 0; i < o.frequencies.size(); ++i) {
            auto p = mechanics::harmonicPower(model, built.value().system, solved.value().fields[i], {force}, 2.0 * kPi * o.frequencies[i],
                                              settings.damping);
            if (!p)
                return R::failure(p.message());
            out.inputPower.push_back(p.value().input);
            out.dissipated.push_back(p.value().dissipated);
        }
    }
    out.assumptions = bowlAssumptions(b, built.value());
    out.assumptions.push_back("striking or rubbing represented as a force of one frequency at one point of the rim: the contact and the stick-slip "
                              "of a rubbing stick are not modelled");
    out.assumptions.push_back("the wall's damping a structural loss factor of " + std::to_string(b.lossFactor) + " (assumed)");
    return out;
}

}  // namespace resonant::coupling
