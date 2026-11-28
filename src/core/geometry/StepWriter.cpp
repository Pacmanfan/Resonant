#include "geometry/StepWriter.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <cctype>
#include <sstream>

namespace resonant::geometry {

namespace {

std::string real(double v)
{
    char buffer[40];
    std::snprintf(buffer, sizeof buffer, "%.12E", v);  // always with a decimal point, as STEP requires
    return buffer;
}

// A STEP string: printable ASCII, apostrophes doubled, backslashes doubled.
std::string text(const std::string& s)
{
    std::string out;
    for (char c : s) {
        if (c == '\'')
            out += "''";
        else if (c == '\\')
            out += "\\\\";
        else if (static_cast<unsigned char>(c) >= 32 && static_cast<unsigned char>(c) < 127)
            out += c;
        else
            out += '_';
    }
    return out;
}

Status check(const NamedSolid& s)
{
    if (s.triangles.empty())
        return Status::failure("the solid '" + s.name + "' has no triangle");
    for (const auto& t : s.triangles) {
        for (std::uint32_t i : t)
            if (i >= s.positions.size())
                return Status::failure("the solid '" + s.name + "' refers to a missing vertex");
        if ((s.positions[t[1]] - s.positions[t[0]]).cross(s.positions[t[2]] - s.positions[t[0]]).norm() == 0.0)
            return Status::failure("the solid '" + s.name + "' has a degenerate triangle");
    }
    return Status::success();
}

}  // namespace

double enclosedVolume(const NamedSolid& s)
{
    double v = 0.0;
    for (const auto& t : s.triangles)
        v += s.positions[t[0]].dot(s.positions[t[1]].cross(s.positions[t[2]])) / 6.0;
    return v;
}

bool isClosedSurface(const NamedSolid& s, std::string* why)
{
    // Positions identified within 1e-9 of the solid's size.
    Vec3 lo = Vec3::Constant(1e300), hi = Vec3::Constant(-1e300);
    for (const Vec3& p : s.positions) {
        lo = lo.cwiseMin(p);
        hi = hi.cwiseMax(p);
    }
    const double tol = std::max(1e-15, 1e-9 * (hi - lo).maxCoeff());
    std::map<std::array<long long, 3>, int> ids;
    std::vector<int> id(s.positions.size());
    for (size_t i = 0; i < s.positions.size(); ++i) {
        const std::array<long long, 3> k{std::llround(s.positions[i].x() / tol), std::llround(s.positions[i].y() / tol), std::llround(s.positions[i].z() / tol)};
        id[i] = ids.emplace(k, static_cast<int>(ids.size())).first->second;
    }
    std::map<std::pair<int, int>, int> directed;
    for (const auto& t : s.triangles)
        for (size_t k = 0; k < 3; ++k)
            ++directed[{id[t[k]], id[t[(k + 1) % 3]]}];
    for (const auto& [edge, count] : directed) {
        const auto reverse = directed.find({edge.second, edge.first});
        if (count != 1 || reverse == directed.end() || reverse->second != 1) {
            if (why)
                *why = "an edge of '" + s.name + "' is used " + std::to_string(count) + " time(s) one way and " +
                       std::to_string(reverse == directed.end() ? 0 : reverse->second) + " the other";
            return false;
        }
    }
    return true;
}

Result<std::string> writeStepSolids(const std::vector<NamedSolid>& solids, const StepHeader& h)
{
    using R = Result<std::string>;
    if (solids.empty())
        return R::failure("nothing to export: no solid");
    for (const auto& s : solids)
        if (Status st = check(s); !st)
            return R::failure(st.message());
    std::ostringstream data;
    int next = 1;
    auto entity = [&](const std::string& body) {
        const int id = next++;
        data << '#' << id << '=' << body << ";\n";
        return id;
    };
    auto ref = [](int id) { return "#" + std::to_string(id); };
    const int app = entity("APPLICATION_CONTEXT('automotive design')");
    entity("APPLICATION_PROTOCOL_DEFINITION('international standard','automotive_design',2000," + ref(app) + ")");
    const int productContext = entity("PRODUCT_CONTEXT(''," + ref(app) + ",'mechanical')");
    const int definitionContext = entity("PRODUCT_DEFINITION_CONTEXT('part definition'," + ref(app) + ",'design')");
    const int length = entity("( LENGTH_UNIT() NAMED_UNIT(*) SI_UNIT($,.METRE.) )");
    const int angle = entity("( NAMED_UNIT(*) PLANE_ANGLE_UNIT() SI_UNIT($,.RADIAN.) )");
    const int solidAngle = entity("( NAMED_UNIT(*) SI_UNIT($,.STERADIAN.) SOLID_ANGLE_UNIT() )");
    const int uncertainty = entity("UNCERTAINTY_MEASURE_WITH_UNIT(LENGTH_MEASURE(1.E-09)," + ref(length) + ",'distance_accuracy_value','confusion accuracy')");
    const int context = entity("( GEOMETRIC_REPRESENTATION_CONTEXT(3) GLOBAL_UNCERTAINTY_ASSIGNED_CONTEXT((" + ref(uncertainty) +
                               ")) GLOBAL_UNIT_ASSIGNED_CONTEXT((" + ref(length) + "," + ref(angle) + "," + ref(solidAngle) +
                               ")) REPRESENTATION_CONTEXT('Context3D','3D context') )");
    const int origin = entity("CARTESIAN_POINT('',(" + real(0) + "," + real(0) + "," + real(0) + "))");
    const int zAxis = entity("DIRECTION('',(" + real(0) + "," + real(0) + "," + real(1) + "))");
    const int xAxis = entity("DIRECTION('',(" + real(1) + "," + real(0) + "," + real(0) + "))");
    const int placement = entity("AXIS2_PLACEMENT_3D(''," + ref(origin) + "," + ref(zAxis) + "," + ref(xAxis) + ")");
    for (const NamedSolid& s : solids) {
        std::vector<int> point(s.positions.size(), 0);
        for (size_t i = 0; i < s.positions.size(); ++i)
            point[i] = entity("CARTESIAN_POINT('',(" + real(s.positions[i].x()) + "," + real(s.positions[i].y()) + "," + real(s.positions[i].z()) + "))");
        std::string faces;
        for (const auto& t : s.triangles) {
            const Vec3 a = s.positions[t[0]], b = s.positions[t[1]], c = s.positions[t[2]];
            const Vec3 n = (b - a).cross(c - a).normalized();
            const Vec3 x = (b - a).normalized();
            const int normal = entity("DIRECTION('',(" + real(n.x()) + "," + real(n.y()) + "," + real(n.z()) + "))");
            const int reference = entity("DIRECTION('',(" + real(x.x()) + "," + real(x.y()) + "," + real(x.z()) + "))");
            const int frame = entity("AXIS2_PLACEMENT_3D(''," + ref(point[t[0]]) + "," + ref(normal) + "," + ref(reference) + ")");
            const int plane = entity("PLANE(''," + ref(frame) + ")");
            const int loop = entity("POLY_LOOP('',(" + ref(point[t[0]]) + "," + ref(point[t[1]]) + "," + ref(point[t[2]]) + "))");
            const int bound = entity("FACE_OUTER_BOUND(''," + ref(loop) + ",.T.)");
            const int face = entity("FACE_SURFACE('',(" + ref(bound) + ")," + ref(plane) + ",.T.)");
            faces += (faces.empty() ? "" : ",") + ref(face);
        }
        const int shell = entity("CLOSED_SHELL('',(" + faces + "))");
        const int brep = entity("FACETED_BREP('" + text(s.name) + "'," + ref(shell) + ")");
        const int representation = entity("FACETED_BREP_SHAPE_REPRESENTATION('" + text(s.name) + "',(" + ref(brep) + "," + ref(placement) + ")," + ref(context) + ")");
        const int product = entity("PRODUCT('" + text(s.name) + "','" + text(s.name) + "','" + text(s.description) + "',(" + ref(productContext) + "))");
        entity("PRODUCT_RELATED_PRODUCT_CATEGORY('part',$,(" + ref(product) + "))");
        const int formation = entity("PRODUCT_DEFINITION_FORMATION('',''," + ref(product) + ")");
        const int definition = entity("PRODUCT_DEFINITION('design',''," + ref(formation) + "," + ref(definitionContext) + ")");
        const int shape = entity("PRODUCT_DEFINITION_SHAPE('',''," + ref(definition) + ")");
        entity("SHAPE_DEFINITION_REPRESENTATION(" + ref(shape) + "," + ref(representation) + ")");
    }
    std::ostringstream out;
    out << "ISO-10303-21;\nHEADER;\n"
        << "FILE_DESCRIPTION(('" << text(h.description) << "'),'2;1');\n"
        << "FILE_NAME('" << text(h.fileName) << "','" << text(h.timestamp) << "',('" << text(h.author) << "'),('" << text(h.organization) << "'),'"
        << text(h.system) << "','" << text(h.system) << "','');\n"
        << "FILE_SCHEMA(('AUTOMOTIVE_DESIGN { 1 0 10303 214 1 1 1 1 }'));\nENDSEC;\nDATA;\n"
        << data.str() << "ENDSEC;\nEND-ISO-10303-21;\n";
    return R(out.str());
}

Result<std::string> writeStlSolids(const std::vector<NamedSolid>& solids)
{
    using R = Result<std::string>;
    if (solids.empty())
        return R::failure("nothing to export: no solid");
    std::ostringstream out;
    out.precision(9);
    for (const NamedSolid& s : solids) {
        if (Status st = check(s); !st)
            return R::failure(st.message());
        std::string name;
        for (char c : s.name)
            name += std::isspace(static_cast<unsigned char>(c)) ? '_' : c;
        out << "solid " << name << "\n";
        for (const auto& t : s.triangles) {
            const Vec3 a = s.positions[t[0]], b = s.positions[t[1]], c = s.positions[t[2]];
            const Vec3 n = (b - a).cross(c - a).normalized();
            out << "  facet normal " << n.x() << ' ' << n.y() << ' ' << n.z() << "\n    outer loop\n";
            for (const Vec3* p : {&a, &b, &c})
                out << "      vertex " << p->x() << ' ' << p->y() << ' ' << p->z() << "\n";
            out << "    endloop\n  endfacet\n";
        }
        out << "endsolid " << name << "\n";
    }
    return R(out.str());
}

}  // namespace resonant::geometry
