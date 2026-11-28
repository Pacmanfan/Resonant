#include "coupling/MatterVisualization.h"

#include "coupling/MatterAnalyses.h"
#include "materials/Material.h"
#include "mechanics/LayeredSolid.h"
#include "mechanics/PiezoelectricSolid.h"
#include "mechanics/StructuralModel.h"

#include <Eigen/Eigenvalues>

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>

namespace resonant::coupling {

using nlohmann::json;
namespace mech = mechanics;

namespace {

// The six faces of a 20-node element: corners, then the midpoints of their edges.
constexpr int kFaces[6][8] = {{0, 3, 2, 1, 11, 10, 9, 8},   {4, 5, 6, 7, 12, 13, 14, 15}, {0, 1, 5, 4, 8, 17, 12, 16},
                              {2, 3, 7, 6, 10, 19, 14, 18}, {1, 2, 6, 5, 9, 18, 13, 17},  {0, 4, 7, 3, 16, 15, 19, 11}};

struct ViewMesh {
    std::vector<Vec3> nodes;
    std::vector<std::array<int, 20>> elements;
    std::vector<int> elementLayer;        // the body layer
    std::vector<size_t> source;           // the element's index in the solver's model
    std::vector<std::array<double, 2>> nodeParameter;  // (u, v) per node, when the mesh has them
};

ViewMesh fromLayered(const mech::LayeredMesh& m)
{
    ViewMesh v;
    v.nodes = m.structure.nodes;
    v.nodeParameter = m.nodeParameter;
    for (size_t e = 0; e < m.structure.elements.size(); ++e) {
        std::array<int, 20> n{};
        for (size_t q = 0; q < 20; ++q)
            n[q] = m.structure.elements[e].nodes[q];
        v.elements.push_back(n);
        v.elementLayer.push_back(m.elementLayer[e]);
        v.source.push_back(e);
    }
    return v;
}

ViewMesh fromThermal(const mech::LayeredThermalResult& t)
{
    ViewMesh v;
    v.nodes = t.nodes;
    v.elements = t.elements;
    v.elementLayer = t.elementLayer;
    for (size_t e = 0; e < t.elements.size(); ++e)
        v.source.push_back(e);
    return v;
}

// Node positions identified within a tolerance, so faces of elements that do not share
// nodes (interface elements) are still recognized as one surface.
struct Points {
    std::vector<int> id;  // per node: its point
    explicit Points(const std::vector<Vec3>& nodes, double size)
    {
        const double tol = std::max(1e-12, 1e-9 * size);
        std::map<std::array<long long, 3>, int> seen;
        id.resize(nodes.size());
        for (size_t n = 0; n < nodes.size(); ++n) {
            const std::array<long long, 3> key{std::llround(nodes[n].x() / tol), std::llround(nodes[n].y() / tol), std::llround(nodes[n].z() / tol)};
            id[n] = seen.emplace(key, static_cast<int>(seen.size())).first->second;
        }
    }
};

struct FaceOwner {
    int element = 0, face = 0;
};

// Every face of the given elements by its corner points: which elements own it.
std::map<std::array<int, 4>, std::vector<FaceOwner>> faceOwners(const ViewMesh& m, const Points& p, const std::vector<char>* include = nullptr)
{
    std::map<std::array<int, 4>, std::vector<FaceOwner>> out;
    for (size_t e = 0; e < m.elements.size(); ++e) {
        if (include && !(*include)[e])
            continue;
        for (int f = 0; f < 6; ++f) {
            std::array<int, 4> key{};
            for (size_t c = 0; c < 4; ++c)
                key[c] = p.id[static_cast<size_t>(m.elements[e][static_cast<size_t>(kFaces[f][c])])];
            std::sort(key.begin(), key.end());
            out[key].push_back({static_cast<int>(e), f});
        }
    }
    return out;
}

std::array<int, 8> faceNodes(const ViewMesh& m, const FaceOwner& o)
{
    std::array<int, 8> q{};
    for (size_t k = 0; k < 8; ++k)
        q[k] = m.elements[static_cast<size_t>(o.element)][static_cast<size_t>(kFaces[o.face][k])];
    return q;
}

// The quadratic face as eight triangles around its centre (through its edge midpoints).
// `vertex` returns the index of a node's vertex; `centre` appends the face's centre vertex.
template <class V, class C, class T>
void triangulate(const std::array<int, 8>& q, V vertex, C centre, T& triangles)
{
    const std::uint32_t mid = centre(q);
    const std::array<int, 8> ring{q[0], q[4], q[1], q[5], q[2], q[6], q[3], q[7]};
    for (size_t r = 0; r < 8; ++r)
        triangles.push_back({mid, vertex(ring[r]), vertex(ring[(r + 1) % 8])});
}

Vec3 faceCentre(const ViewMesh& m, const std::array<int, 8>& q)
{
    Vec3 c = Vec3::Zero();
    for (size_t k = 0; k < 4; ++k)
        c += -0.25 * m.nodes[static_cast<size_t>(q[k])] + 0.5 * m.nodes[static_cast<size_t>(q[4 + k])];
    return c;
}

Vec3 elementCentre(const ViewMesh& m, size_t e)
{
    Vec3 c = Vec3::Zero();
    for (size_t k = 0; k < 8; ++k)
        c += m.nodes[static_cast<size_t>(m.elements[e][k])];
    return c / 8.0;
}

double signedVolume(const ViewSurface& s)
{
    double v = 0.0;
    for (const auto& t : s.triangles)
        v += s.positions[t[0]].dot(s.positions[t[1]].cross(s.positions[t[2]])) / 6.0;
    return v;
}

double largestDimension(const std::vector<Vec3>& nodes)
{
    if (nodes.empty())
        return 0.0;
    Vec3 lo = nodes.front(), hi = nodes.front();
    for (const Vec3& n : nodes) {
        lo = lo.cwiseMin(n);
        hi = hi.cwiseMax(n);
    }
    return (hi - lo).maxCoeff();
}

// The geometry of a meshed body: regions, layer boundaries, interfaces, directions.
void addGeometry(MatterView& view, const ViewMesh& m, const Points& p, const mech::LayeredBody& body, const std::vector<std::pair<int, std::string>>& origins,
                 const matter::Architecture& a, const matter::Stack& stack)
{
    const auto owners = faceOwners(m, p);
    const auto regionOf = [&](int element) { return origins[static_cast<size_t>(m.elementLayer[static_cast<size_t>(element)])].second; };
    // Regions: the faces on which a region ends (the body's surface, or another region).
    std::map<std::string, ViewSurface> regions;
    std::map<std::string, std::map<int, std::uint32_t>> vertexOf;
    for (const auto& [key, list] : owners) {
        for (const FaceOwner& o : list) {
            const std::string region = regionOf(o.element);
            const bool boundary = list.size() == 1 || std::any_of(list.begin(), list.end(), [&](const FaceOwner& x) { return regionOf(x.element) != region; });
            if (!boundary)
                continue;
            ViewSurface& s = regions[region];
            auto& vertices = vertexOf[region];
            const auto q = faceNodes(m, o);
            triangulate(
                q,
                [&](int node) {
                    const int point = p.id[static_cast<size_t>(node)];
                    auto [it, added] = vertices.emplace(point, static_cast<std::uint32_t>(s.positions.size()));
                    if (added)
                        s.positions.push_back(m.nodes[static_cast<size_t>(node)]);
                    return it->second;
                },
                [&](const std::array<int, 8>& face) {
                    s.positions.push_back(faceCentre(m, face));
                    return static_cast<std::uint32_t>(s.positions.size() - 1);
                },
                s.triangles);
            s.outer.resize(s.triangles.size(), static_cast<char>(list.size() == 1));
        }
    }
    for (auto& [id, s] : regions) {
        s.id = id;
        const matter::FunctionalRegion* r = a.region(id);
        s.label = r && !r->name.empty() ? r->name : id;
        s.material = r ? r->materialId : std::string();
        if (signedVolume(s) < 0.0)
            for (auto& t : s.triangles)
                std::swap(t[1], t[2]);
        view.regions.push_back(std::move(s));
    }
    // Layer boundaries on the outer surface: an edge shared by outer faces of different layers.
    struct Edge {
        std::set<int> layers;
        int a = 0, mid = 0, b = 0;
    };
    std::map<std::pair<int, int>, Edge> edges;
    for (const auto& [key, list] : owners) {
        if (list.size() != 1)
            continue;
        const auto q = faceNodes(m, list.front());
        for (size_t c = 0; c < 4; ++c) {
            const int na = q[c], nb = q[(c + 1) % 4];
            const int pa = p.id[static_cast<size_t>(na)], pb = p.id[static_cast<size_t>(nb)];
            Edge& e = edges[{std::min(pa, pb), std::max(pa, pb)}];
            e.layers.insert(m.elementLayer[static_cast<size_t>(list.front().element)]);
            e.a = na;
            e.mid = q[4 + c];
            e.b = nb;
        }
    }
    for (const auto& [pair, e] : edges)
        if (e.layers.size() > 1) {
            view.layerBoundaries.push_back({m.nodes[static_cast<size_t>(e.a)], m.nodes[static_cast<size_t>(e.mid)]});
            view.layerBoundaries.push_back({m.nodes[static_cast<size_t>(e.mid)], m.nodes[static_cast<size_t>(e.b)]});
        }
    // Declared interfaces: the perimeter of the faces between layer i and i + 1.
    for (size_t i = 0; i < body.interfaces.size(); ++i) {
        const mech::LayerInterface& li = body.interfaces[i];
        if (li.provenance.rfind("interface '", 0) != 0)
            continue;
        std::map<std::pair<int, int>, std::pair<int, std::array<int, 3>>> count;
        for (const auto& [key, list] : owners) {
            if (list.size() != 2)
                continue;
            const int la = m.elementLayer[static_cast<size_t>(list[0].element)], lb = m.elementLayer[static_cast<size_t>(list[1].element)];
            if (std::min(la, lb) != static_cast<int>(i) || std::max(la, lb) != static_cast<int>(i) + 1)
                continue;
            const auto q = faceNodes(m, list.front());
            for (size_t c = 0; c < 4; ++c) {
                const int pa = p.id[static_cast<size_t>(q[c])], pb = p.id[static_cast<size_t>(q[(c + 1) % 4])];
                auto& slot = count[{std::min(pa, pb), std::max(pa, pb)}];
                ++slot.first;
                slot.second = {q[c], q[4 + c], q[(c + 1) % 4]};
            }
        }
        ViewInterface vi;
        vi.id = li.name;
        vi.mechanical = li.mechanical ? std::string(mech::toString(*li.mechanical)) : std::string("none stated");
        if (!li.mechanical)
            if (const matter::Interface* declared = [&]() -> const matter::Interface* {
                    for (const auto& x : a.interfaces)
                        if (x.id == li.name)
                            return &x;
                    return nullptr;
                }())
                if (const matter::InterfaceModel* model = declared->modelFor("mechanical"))
                    vi.mechanical = model->kind + " (not represented by the 3D solid)";
        vi.thermal = !li.thermal ? "none stated" : *li.thermal == mech::InterfaceThermal::Resistance ? "contact resistance" : "perfect";
        for (const auto& [pair, slot] : count)
            if (slot.first == 1) {
                vi.outline.push_back({m.nodes[static_cast<size_t>(slot.second[0])], m.nodes[static_cast<size_t>(slot.second[1])]});
                vi.outline.push_back({m.nodes[static_cast<size_t>(slot.second[1])], m.nodes[static_cast<size_t>(slot.second[2])]});
            }
        view.interfaces.push_back(std::move(vi));
    }
    // Directions: the in-plane material axis of oriented layers, the principal axis of a
    // tensor conductivity. The element's own axes give the surface directions.
    for (size_t e = 0; e < m.elements.size(); ++e) {
        const auto& [stackLayer, regionId] = origins[static_cast<size_t>(m.elementLayer[e])];
        const matter::FunctionalRegion* r = a.region(regionId);
        if (!r)
            continue;
        const auto& n = m.elements[e];
        const Vec3 x0 = m.nodes[static_cast<size_t>(n[0])], x1 = m.nodes[static_cast<size_t>(n[1])], x3 = m.nodes[static_cast<size_t>(n[3])];
        const double size = std::min((x1 - x0).norm(), (x3 - x0).norm());
        const Vec3 centre = elementCentre(m, e);
        if (!r->anisotropic.empty() && !m.nodeParameter.empty()) {
            Vec3 eu = (x1 - x0).normalized(), ev = (x3 - x0).normalized();
            if (m.nodeParameter[static_cast<size_t>(n[1])][0] < m.nodeParameter[static_cast<size_t>(n[0])][0])
                eu = -eu;
            if (m.nodeParameter[static_cast<size_t>(n[3])][1] < m.nodeParameter[static_cast<size_t>(n[0])][1])
                ev = -ev;
            ev = (ev - ev.dot(eu) * eu).normalized();
            const double angle = stack.layers[static_cast<size_t>(stackLayer)].angle;
            view.directions.push_back({centre, 0.4 * size * (std::cos(angle) * eu + std::sin(angle) * ev), stack.layers[static_cast<size_t>(stackLayer)].id,
                                       "material axis 1"});
        }
        for (const auto& f : a.materialFields)
            if (f.region == regionId && f.property == "thermal.conductivity" && f.rank == materials::FieldRank::Symmetric3) {
                auto k = f.tensorAt(centre);
                if (!k)
                    continue;
                Eigen::SelfAdjointEigenSolver<Eigen::Matrix3d> es(Eigen::Matrix3d(k.value()));
                const Eigen::Vector3d lambda = es.eigenvalues();
                if (lambda(2) <= 1.01 * lambda(0))
                    continue;  // isotropic within 1 %: no direction to show
                view.directions.push_back({centre, 0.4 * size * Vec3(es.eigenvectors().col(2)), stack.layers[static_cast<size_t>(stackLayer)].id,
                                           "conductivity principal axis"});
            }
    }
}

// A field on the boundary of the included elements: one value per element (flat) or per node.
ViewField surfaceField(const ViewMesh& m, const Points& p, const std::vector<char>& include, const std::vector<double>& perElement,
                       const std::vector<double>* perNode)
{
    ViewField f;
    const auto owners = faceOwners(m, p, &include);
    for (const auto& [key, list] : owners) {
        if (list.size() != 1)
            continue;
        const FaceOwner& o = list.front();
        const auto q = faceNodes(m, o);
        const double flat = perElement.empty() ? 0.0 : perElement[static_cast<size_t>(o.element)];
        triangulate(
            q,
            [&](int node) {
                f.positions.push_back(m.nodes[static_cast<size_t>(node)]);
                f.values.push_back(perNode ? (*perNode)[static_cast<size_t>(node)] : flat);
                return static_cast<std::uint32_t>(f.positions.size() - 1);
            },
            [&](const std::array<int, 8>& face) {
                f.positions.push_back(faceCentre(m, face));
                double v = flat;
                if (perNode) {
                    v = 0.0;
                    for (size_t k = 0; k < 4; ++k)
                        v += -0.25 * (*perNode)[static_cast<size_t>(face[k])] + 0.5 * (*perNode)[static_cast<size_t>(face[4 + k])];
                }
                f.values.push_back(v);
                return static_cast<std::uint32_t>(f.positions.size() - 1);
            },
            f.triangles);
    }
    if (!f.values.empty()) {
        // The range of the solver's own values (the centre of a nodal face is the quadratic face's own value).
        f.minimum = std::numeric_limits<double>::infinity();
        f.maximum = -std::numeric_limits<double>::infinity();
        if (perNode) {
            for (size_t e = 0; e < m.elements.size(); ++e)
                if (include[e])
                    for (int n : m.elements[e]) {
                        f.minimum = std::min(f.minimum, (*perNode)[static_cast<size_t>(n)]);
                        f.maximum = std::max(f.maximum, (*perNode)[static_cast<size_t>(n)]);
                    }
        } else {
            for (size_t e = 0; e < m.elements.size(); ++e)
                if (include[e]) {
                    f.minimum = std::min(f.minimum, perElement[e]);
                    f.maximum = std::max(f.maximum, perElement[e]);
                }
        }
    }
    return f;
}

double vonMises(const Eigen::Matrix<double, 6, 1>& s)
{
    return std::sqrt(0.5 * ((s(0) - s(1)) * (s(0) - s(1)) + (s(1) - s(2)) * (s(1) - s(2)) + (s(2) - s(0)) * (s(2) - s(0))) +
                     3.0 * (s(3) * s(3) + s(4) * s(4) + s(5) * s(5)));
}

json linesJson(const std::vector<ViewLine>& lines)
{
    json out = json::array();
    for (const ViewLine& l : lines)
        out.push_back({l.from.x(), l.from.y(), l.from.z(), l.to.x(), l.to.y(), l.to.z()});
    return out;
}

json flat(const std::vector<Vec3>& positions)
{
    json out = json::array();
    for (const Vec3& x : positions) {
        out.push_back(x.x());
        out.push_back(x.y());
        out.push_back(x.z());
    }
    return out;
}

json flat(const std::vector<std::array<std::uint32_t, 3>>& triangles)
{
    json out = json::array();
    for (const auto& t : triangles)
        for (std::uint32_t i : t)
            out.push_back(i);
    return out;
}

}  // namespace

json MatterView::toJson() const
{
    json rs = json::array();
    for (const ViewSurface& s : regions)
        rs.push_back({{"id", s.id},
                      {"label", s.label},
                      {"material", s.material},
                      {"positions", flat(s.positions)},
                      {"triangles", flat(s.triangles)},
                      {"outer", std::vector<int>(s.outer.begin(), s.outer.end())}});
    json is = json::array();
    for (const ViewInterface& i : interfaces)
        is.push_back({{"id", i.id}, {"mechanical", i.mechanical}, {"thermal", i.thermal}, {"outline", linesJson(i.outline)}});
    json ds = json::array();
    for (const ViewGlyph& g : directions)
        ds.push_back({{"at", {g.at.x(), g.at.y(), g.at.z()}}, {"direction", {g.direction.x(), g.direction.y(), g.direction.z()}}, {"layer", g.layer}, {"basis", g.basis}});
    json out{{"architecture", architecture},
             {"stack", stack},
             {"frame", "the stack's own frame: x along its length, y across it, z its normal from the base (m)"},
             {"elements", elements},
             {"size", size},
             {"regions", rs},
             {"layerBoundaries", linesJson(layerBoundaries)},
             {"interfaces", is},
             {"directions", ds},
             {"notes", notes}};
    if (field)
        out["field"] = {{"key", field->key},
                        {"label", field->label},
                        {"unit", field->unit},
                        {"sampling", field->sampling},
                        {"source", field->source},
                        {"minimum", field->minimum},
                        {"maximum", field->maximum},
                        {"positions", flat(field->positions)},
                        {"values", field->values},
                        {"triangles", flat(field->triangles)}};
    return out;
}

const std::vector<ViewFieldInfo>& matterViewFields()
{
    static const std::vector<ViewFieldInfo> fields{
        {"property.density", "Density", "kg/m^3", "per element", "the layers' materials and density fields"},
        {"property.youngsModulus", "Young's modulus (E_z = 1 / S33 of a stiffness field)", "Pa", "per element", "the layers' materials and stiffness fields"},
        {"property.conductivity", "Thermal conductivity (k_zz of a tensor field)", "W/(m K)", "per element", "the layers' conductivities and fields"},
        {"stress.vonMises", "Von Mises stress", "Pa", "per element", "a static analysis: options.loads (and supports)"},
        {"strain.equivalent", "Equivalent strain", "1", "per element", "a static analysis: options.loads (and supports)"},
        {"energy.strainDensity", "Strain-energy density", "J/m^3", "per element", "a static analysis: options.loads (and supports)"},
        {"displacement.magnitude", "Displacement magnitude", "m", "per node", "a static analysis: options.loads (and supports)"},
        {"temperature", "Temperature", "K", "per node", "steady conduction: options.thermal (default 373.15 K inside, 293.15 K outside)"},
        {"electric.field", "Electric field magnitude", "V/m", "per element",
         "the piezoelectric static solution with options.voltage across the piezoelectric layers (default 1 V)"},
        {"magnetic.field", "Magnetic field", "A/m", "-",
         "unavailable: no magnetic solver represents an architected stack (magnetostrictive models are lumped)", false},
    };
    return fields;
}

Result<MatterView> buildMatterView(const matter::Architecture& a, const std::string& stackId, const MaterialLibrary& library, const std::string& field,
                                   const json& options)
{
    using R = Result<MatterView>;
    const matter::Stack* stack = a.stack(stackId);
    if (!stack)
        return R::failure("the architecture has no stack '" + stackId + "'");
    const ViewFieldInfo* info = nullptr;
    for (const auto& f : matterViewFields())
        if (f.key == field)
            info = &f;
    if (!field.empty() && !info)
        return R::failure("'" + field + "' is not a field of the material view (matterViewFields lists them)");
    if (info && !info->available)
        return R::failure(info->label + " is " + info->needs);
    MatterView view;
    view.architecture = a.id;
    view.stack = stackId;
    const bool thermal = field == "property.conductivity" || field == "temperature";
    std::vector<std::string> notes;
    std::vector<std::pair<int, std::string>> origins;
    auto supports = layeredSupportsOf(options);
    if (!supports)
        return R::failure(supports.message());

    ViewMesh mesh;
    mech::LayeredBody body;
    std::vector<double> perElement, perNode;
    bool nodal = false;
    std::vector<char> include;
    std::string source;
    if (field == "electric.field") {
        auto pb = piezoelectricBodyOfStack(a, stackId, options, library, &notes);
        if (!pb)
            return R::failure(pb.message());
        mech::PiezoelectricBody piezo = pb.value();
        const double voltage = options.contains("voltage") && options["voltage"].is_number() ? options["voltage"].get<double>() : 1.0;
        piezo.terminals = {{"load", mech::Terminal::Kind::Driven, voltage, 0.0}};
        auto loads = layeredLoadsOf(options);
        if (!loads)
            return R::failure(loads.message());
        auto r = mech::solvePiezoStatic(piezo, supports.value(), loads.value());
        if (!r)
            return R::failure(r.message());
        // The origins of the body layers, for the regions.
        auto plain = layeredBodyOfStack(a, stackId, options, library, false, nullptr, &origins);
        if (!plain)
            return R::failure(plain.message());
        body = piezo.body;
        mesh = fromLayered(r.value().mesh);
        std::set<int> piezoLayers;
        for (const auto& l : piezo.piezo)
            piezoLayers.insert(l.layer);
        perElement.assign(mesh.elements.size(), 0.0);
        include.assign(mesh.elements.size(), 0);
        const auto& model = r.value().mesh.structure;
        for (size_t e = 0; e < mesh.elements.size(); ++e) {
            if (!piezoLayers.count(mesh.elementLayer[e]))
                continue;
            include[e] = 1;
            double det = 0.0;
            const auto g = mech::solid20Gradients(mech::solid20Positions(model, model.elements[mesh.source[e]]), 0, 0, 0, det);
            Eigen::Matrix<double, 20, 1> phi;
            for (size_t q = 0; q < 20; ++q)
                phi(static_cast<Eigen::Index>(q)) = r.value().potential[static_cast<size_t>(mesh.elements[e][q])];
            perElement[e] = (g.transpose() * phi).norm();
        }
        source = r.value().fidelity + "; " + std::to_string(voltage) + " V across the electrodes";
        notes.push_back("the electric field is solved in the piezoelectric layers only (the other layers carry no potential in this model)");
    } else if (thermal) {
        auto b = layeredBodyOfStack(a, stackId, options, library, true, &notes, &origins);
        if (!b)
            return R::failure(b.message());
        body = b.value();
        const json t = options.value("thermal", json::object());
        mech::LayeredThermalBoundary bc;
        if (t.contains("innerTemperature"))
            bc.innerTemperature = t["innerTemperature"].get<double>();
        if (t.contains("outerTemperature"))
            bc.outerTemperature = t["outerTemperature"].get<double>();
        if (t.contains("innerFlux"))
            bc.innerFlux = t["innerFlux"].get<double>();
        if (t.contains("outerConvection") && t["outerConvection"].is_array() && t["outerConvection"].size() == 2)
            bc.outerConvection = std::array<double, 2>{t["outerConvection"][0].get<double>(), t["outerConvection"][1].get<double>()};
        if (!bc.innerTemperature && !bc.outerTemperature && !bc.outerConvection && !bc.innerFlux) {
            bc.innerTemperature = 373.15;
            bc.outerTemperature = 293.15;
            if (field == "temperature")
                notes.push_back("no thermal condition given: the inner face at 373.15 K and the outer at 293.15 K");
        }
        auto r = mech::solveLayeredConduction(body, bc);
        if (!r)
            return R::failure(r.message());
        mesh = fromThermal(r.value());
        if (field == "temperature") {
            perNode = r.value().temperature;
            nodal = true;
            source = r.value().fidelity;
        }
    } else {
        const bool solve = field == "stress.vonMises" || field == "strain.equivalent" || field == "energy.strainDensity" || field == "displacement.magnitude";
        auto b = layeredBodyOfStack(a, stackId, options, library, false, &notes, &origins, !solve);
        if (!b)
            return R::failure(b.message());
        body = b.value();
        const bool staticField = field == "stress.vonMises" || field == "strain.equivalent" || field == "energy.strainDensity" || field == "displacement.magnitude";
        if (staticField) {
            auto loads = layeredLoadsOf(options);
            if (!loads)
                return R::failure(loads.message());
            const auto& l = loads.value();
            if (l.innerPressure == 0.0 && l.outerPressure == 0.0 && l.outerTraction.norm() == 0.0 && l.edgeForces.empty())
                return R::failure(info->label + " needs a static analysis: give options.loads (innerPressure, outerPressure, outerTraction or edgeForces)");
            auto r = mech::solveLayeredStatic(body, supports.value(), l);
            if (!r)
                return R::failure(r.message());
            mesh = fromLayered(r.value().mesh);
            const auto& model = r.value().mesh.structure;
            const Eigen::VectorXd& u = r.value().displacement;
            source = r.value().fidelity;
            if (field == "displacement.magnitude") {
                perNode.resize(model.nodes.size());
                for (size_t n = 0; n < model.nodes.size(); ++n)
                    perNode[n] = model.translation(u, n).norm();
                nodal = true;
            } else {
                perElement.resize(mesh.elements.size());
                for (size_t e = 0; e < mesh.elements.size(); ++e) {
                    const auto& element = model.elements[mesh.source[e]];
                    const Eigen::Matrix<double, 6, 1> s = mech::solidStress(model, element, u, 0, 0, 0);
                    if (field == "stress.vonMises") {
                        perElement[e] = vonMises(s);
                        continue;
                    }
                    double det = 0.0;
                    const auto g = mech::solid20Gradients(mech::solid20Positions(model, element), 0, 0, 0, det);
                    Eigen::Matrix<double, 60, 1> ue;
                    for (size_t q = 0; q < 20; ++q)
                        for (int k = 0; k < 3; ++k)
                            ue(static_cast<Eigen::Index>(3 * q + static_cast<size_t>(k))) = u(static_cast<Eigen::Index>(model.dof(static_cast<size_t>(element.nodes[q]), k)));
                    const Eigen::Matrix<double, 6, 1> strain = mech::solid20StrainMatrix(g) * ue;  // engineering shear
                    if (field == "energy.strainDensity") {
                        perElement[e] = 0.5 * s.dot(strain);
                    } else {
                        const double mean = (strain(0) + strain(1) + strain(2)) / 3.0;
                        const double dev = (strain(0) - mean) * (strain(0) - mean) + (strain(1) - mean) * (strain(1) - mean) + (strain(2) - mean) * (strain(2) - mean) +
                                           0.5 * (strain(3) * strain(3) + strain(4) * strain(4) + strain(5) * strain(5));
                        perElement[e] = std::sqrt(2.0 / 3.0 * dev);
                    }
                }
            }
        } else {
            auto m = mech::meshLayeredGeometry(body);
            if (!m)
                return R::failure(m.message());
            mesh = fromLayered(m.value());
        }
    }
    view.size = largestDimension(mesh.nodes);
    view.elements = static_cast<int>(mesh.elements.size());
    const Points points(mesh.nodes, view.size);
    addGeometry(view, mesh, points, body, origins, a, *stack);

    // Material properties, element by element (at the element's centre: fields are evaluated there).
    if (field.rfind("property.", 0) == 0) {
        perElement.resize(mesh.elements.size());
        for (size_t e = 0; e < mesh.elements.size(); ++e) {
            const mech::LayerMaterial& lm = body.layers[static_cast<size_t>(mesh.elementLayer[e])].material;
            const Vec3 centre = elementCentre(mesh, e);
            double v = 0.0;
            if (field == "property.density") {
                v = lm.base.density;
                if (const auto* f = lm.field("mechanical.density"))
                    if (auto t = f->tensorAt(centre))
                        v = t.value()(0, 0);
            } else if (field == "property.youngsModulus") {
                v = lm.base.youngsModulus;
                if (const auto* f = lm.field("mechanical.stiffness"))
                    if (auto t = f->tensorAt(centre))
                        v = 1.0 / Eigen::MatrixXd(t.value()).inverse()(2, 2);
            } else {
                v = lm.conductivity.value_or(0.0);
                if (const auto* f = lm.field("thermal.conductivity"))
                    if (auto t = f->tensorAt(centre))
                        v = t.value().rows() == 1 ? t.value()(0, 0) : t.value()(2, 2);
            }
            perElement[e] = v;
        }
        source = "the layers' materials and fields, at each element's centre";
        std::map<int, int> split;
        for (const auto& [layer, region] : origins)
            ++split[layer];
        if (std::any_of(split.begin(), split.end(), [](const auto& entry) { return entry.second > 1; }))
            notes.push_back("graded layers are divided into sublayers of constant properties (options.sublayers): the colour steps are the model's, not the material's");
    }
    if (!field.empty()) {
        if (include.empty())
            include.assign(mesh.elements.size(), 1);
        ViewField f = surfaceField(mesh, points, include, perElement, nodal ? &perNode : nullptr);
        f.key = info->key;
        f.label = info->label;
        f.unit = info->unit;
        f.sampling = nodal ? "per node" : "per element";
        f.source = source;
        view.field = std::move(f);
    }
    view.notes = notes;
    view.notes.push_back("drawn in the stack's own frame: x along its length, y across it, z its normal from the base");
    return view;
}

}  // namespace resonant::coupling
