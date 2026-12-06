#include "fabrication/MeshExport.h"

#include "archive/ZipArchive.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <system_error>

namespace resonant::fabrication {

using geometry::NamedSolid;

namespace {

constexpr double kMm = 1000.0;  // millimetres per metre

std::string number(double v)
{
    char buffer[40];
    std::snprintf(buffer, sizeof buffer, "%.10g", v);
    return buffer;
}

Status checkSolids(const std::vector<NamedSolid>& solids)
{
    if (solids.empty())
        return Status::failure("nothing to export: no solid");
    for (const NamedSolid& s : solids) {
        if (s.triangles.empty())
            return Status::failure("solid '" + s.name + "' has no triangle");
        for (const auto& t : s.triangles)
            for (std::uint32_t v : t)
                if (v >= s.positions.size())
                    return Status::failure("solid '" + s.name + "' has a triangle index out of range");
        for (const Vec3& p : s.positions)
            if (!p.allFinite())
                return Status::failure("solid '" + s.name + "' has a non-finite vertex");
    }
    return Status::success();
}

std::string xml(const std::string& s)
{
    std::string out;
    for (char c : s)
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        default: out += c;
        }
    return out;
}

std::string oneLine(std::string s)
{
    for (char& c : s)
        if (c == '\n' || c == '\r')
            c = ' ';
    return s;
}

Vec3 facetNormal(const NamedSolid& s, const std::array<std::uint32_t, 3>& t)
{
    const Vec3 n = (s.positions[t[1]] - s.positions[t[0]]).cross(s.positions[t[2]] - s.positions[t[0]]);
    const double len = n.norm();
    return len > 0 ? Vec3(n / len) : Vec3::Zero();
}

void putFloat(std::string& out, float f)
{
    char b[4];
    std::memcpy(b, &f, 4);
    out.append(b, 4);
}

std::string stlBinary(const std::vector<NamedSolid>& solids, const ExportHeader& h)
{
    std::string header = oneLine("RESONANT binary STL, millimetres: " + h.title);
    header.resize(80, ' ');
    std::uint32_t count = 0;
    for (const auto& s : solids)
        count += std::uint32_t(s.triangles.size());
    std::string out = header;
    char c[4];
    std::memcpy(c, &count, 4);
    out.append(c, 4);
    out.reserve(84 + std::size_t(count) * 50);
    for (const auto& s : solids)
        for (const auto& t : s.triangles) {
            const Vec3 n = facetNormal(s, t);
            for (int k = 0; k < 3; ++k)
                putFloat(out, float(n[k]));
            for (std::uint32_t v : t)
                for (int k = 0; k < 3; ++k)
                    putFloat(out, float(s.positions[v][k] * kMm));
            out.append(2, '\0');
        }
    return out;
}

std::string stlAscii(const std::vector<NamedSolid>& solids)
{
    std::ostringstream o;
    for (const auto& s : solids) {
        const std::string name = s.name.empty() ? std::string("solid") : oneLine(s.name);
        o << "solid " << name << '\n';
        for (const auto& t : s.triangles) {
            const Vec3 n = facetNormal(s, t);
            o << "  facet normal " << number(n.x()) << ' ' << number(n.y()) << ' ' << number(n.z()) << "\n    outer loop\n";
            for (std::uint32_t v : t) {
                const Vec3 p = s.positions[v] * kMm;
                o << "      vertex " << number(p.x()) << ' ' << number(p.y()) << ' ' << number(p.z()) << '\n';
            }
            o << "    endloop\n  endfacet\n";
        }
        o << "endsolid " << name << '\n';
    }
    return o.str();
}

std::string obj(const std::vector<NamedSolid>& solids, const ExportHeader& h)
{
    std::ostringstream o;
    o << "# " << oneLine(h.title) << "\n# " << oneLine(h.software) << ", " << h.timestamp << "\n# units: millimetres\n";
    if (!h.description.empty())
        o << "# " << oneLine(h.description) << '\n';
    std::size_t offset = 1;
    for (const auto& s : solids) {
        o << "o " << (s.name.empty() ? std::string("solid") : oneLine(s.name)) << '\n';
        for (const Vec3& p0 : s.positions) {
            const Vec3 p = p0 * kMm;
            o << "v " << number(p.x()) << ' ' << number(p.y()) << ' ' << number(p.z()) << '\n';
        }
        for (const auto& t : s.triangles)
            o << "f " << t[0] + offset << ' ' << t[1] + offset << ' ' << t[2] + offset << '\n';
        offset += s.positions.size();
    }
    return o.str();
}

std::string ply(const std::vector<NamedSolid>& solids, const ExportHeader& h)
{
    std::size_t vertices = 0, faces = 0;
    for (const auto& s : solids) {
        vertices += s.positions.size();
        faces += s.triangles.size();
    }
    std::ostringstream o;
    o << "ply\nformat ascii 1.0\ncomment " << oneLine(h.title) << "\ncomment units millimetres\n";
    for (const auto& s : solids)
        o << "comment solid " << oneLine(s.name) << '\n';
    o << "element vertex " << vertices << "\nproperty double x\nproperty double y\nproperty double z\n"
      << "element face " << faces << "\nproperty list uchar int vertex_indices\nend_header\n";
    for (const auto& s : solids)
        for (const Vec3& p0 : s.positions) {
            const Vec3 p = p0 * kMm;
            o << number(p.x()) << ' ' << number(p.y()) << ' ' << number(p.z()) << '\n';
        }
    std::size_t offset = 0;
    for (const auto& s : solids) {
        for (const auto& t : s.triangles)
            o << "3 " << t[0] + offset << ' ' << t[1] + offset << ' ' << t[2] + offset << '\n';
        offset += s.positions.size();
    }
    return o.str();
}

Result<std::string> threeMf(const std::vector<NamedSolid>& solids, const ExportHeader& h)
{
    std::ostringstream m;
    m << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
      << "<model unit=\"millimeter\" xml:lang=\"en-US\" xmlns=\"http://schemas.microsoft.com/3dmanufacturing/core/2015/02\">\n"
      << " <metadata name=\"Title\">" << xml(h.title) << "</metadata>\n"
      << " <metadata name=\"Application\">" << xml(h.software) << "</metadata>\n"
      << " <metadata name=\"CreationDate\">" << xml(h.timestamp) << "</metadata>\n";
    if (!h.description.empty())
        m << " <metadata name=\"Description\">" << xml(h.description) << "</metadata>\n";
    if (!h.author.empty())
        m << " <metadata name=\"Designer\">" << xml(h.author) << "</metadata>\n";
    m << " <resources>\n";
    for (std::size_t k = 0; k < solids.size(); ++k) {
        const auto& s = solids[k];
        m << "  <object id=\"" << k + 1 << "\" type=\"model\" name=\"" << xml(s.name) << "\">\n   <mesh>\n    <vertices>\n";
        for (const Vec3& p0 : s.positions) {
            const Vec3 p = p0 * kMm;
            m << "     <vertex x=\"" << number(p.x()) << "\" y=\"" << number(p.y()) << "\" z=\"" << number(p.z()) << "\"/>\n";
        }
        m << "    </vertices>\n    <triangles>\n";
        for (const auto& t : s.triangles)
            m << "     <triangle v1=\"" << t[0] << "\" v2=\"" << t[1] << "\" v3=\"" << t[2] << "\"/>\n";
        m << "    </triangles>\n   </mesh>\n  </object>\n";
    }
    m << " </resources>\n <build>\n";
    for (std::size_t k = 0; k < solids.size(); ++k)
        m << "  <item objectid=\"" << k + 1 << "\"/>\n";
    m << " </build>\n</model>\n";
    const std::string types =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
        "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
        "<Default Extension=\"model\" ContentType=\"application/vnd.ms-package.3dmanufacturing-3dmodel+xml\"/></Types>\n";
    const std::string rels =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Target=\"/3D/3dmodel.model\" Id=\"rel0\" Type=\"http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel\"/>"
        "</Relationships>\n";
    return archive::writeZip({{"[Content_Types].xml", types}, {"_rels/.rels", rels}, {"3D/3dmodel.model", m.str()}});
}

// ---- reading

std::vector<std::string> lines(std::string_view bytes)
{
    std::vector<std::string> out;
    std::size_t start = 0;
    while (start <= bytes.size()) {
        std::size_t end = bytes.find('\n', start);
        if (end == std::string_view::npos)
            end = bytes.size();
        std::string line(bytes.substr(start, end - start));
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        out.push_back(std::move(line));
        start = end + 1;
    }
    return out;
}

bool parseNumber(const std::string& token, double& value)
{
    if (token.empty())
        return false;
    char* end = nullptr;
    value = std::strtod(token.c_str(), &end);
    return end == token.c_str() + token.size() && std::isfinite(value);
}

Result<std::vector<NamedSolid>> readStlBinary(std::string_view b)
{
    using R = Result<std::vector<NamedSolid>>;
    std::uint32_t count = 0;
    std::memcpy(&count, b.data() + 80, 4);
    NamedSolid s;
    s.name = "stl";
    s.positions.reserve(std::size_t(count) * 3);
    for (std::uint32_t k = 0; k < count; ++k) {
        const char* f = b.data() + 84 + std::size_t(k) * 50 + 12;
        std::array<std::uint32_t, 3> t{};
        for (int v = 0; v < 3; ++v) {
            float xyz[3];
            std::memcpy(xyz, f + v * 12, 12);
            const Vec3 p(xyz[0] / kMm, xyz[1] / kMm, xyz[2] / kMm);
            if (!p.allFinite())
                return R::failure("binary STL: a non-finite vertex");
            t[std::size_t(v)] = std::uint32_t(s.positions.size());
            s.positions.push_back(p);
        }
        s.triangles.push_back(t);
    }
    return std::vector<NamedSolid>{s};
}

Result<std::vector<NamedSolid>> readStlAscii(std::string_view b)
{
    using R = Result<std::vector<NamedSolid>>;
    std::vector<NamedSolid> out;
    NamedSolid* current = nullptr;
    std::vector<Vec3> loop;
    for (const std::string& line : lines(b)) {
        std::istringstream in(line);
        std::string word;
        if (!(in >> word))
            continue;
        if (word == "solid") {
            out.emplace_back();
            current = &out.back();
            std::string rest;
            std::getline(in, rest);
            const auto first = rest.find_first_not_of(' ');
            current->name = first == std::string::npos ? std::string() : rest.substr(first);
        } else if (word == "vertex") {
            if (!current)
                return R::failure("ASCII STL: a vertex outside a solid");
            std::string xs, ys, zs;
            double x, y, z;
            if (!(in >> xs >> ys >> zs) || !parseNumber(xs, x) || !parseNumber(ys, y) || !parseNumber(zs, z))
                return R::failure("ASCII STL: an unreadable vertex: " + line);
            loop.emplace_back(x / kMm, y / kMm, z / kMm);
        } else if (word == "endloop") {
            if (loop.size() != 3 || !current)
                return R::failure("ASCII STL: a facet without three vertices");
            const auto first = std::uint32_t(current->positions.size());
            current->positions.insert(current->positions.end(), loop.begin(), loop.end());
            current->triangles.push_back({first, first + 1, first + 2});
            loop.clear();
        }
    }
    if (out.empty())
        return R::failure("ASCII STL: no solid");
    return out;
}

Result<std::vector<NamedSolid>> readObj(std::string_view b)
{
    using R = Result<std::vector<NamedSolid>>;
    std::vector<Vec3> all;
    std::vector<NamedSolid> out;
    std::map<std::size_t, std::uint32_t> local;  // global vertex -> the current solid's index
    for (const std::string& line : lines(b)) {
        std::istringstream in(line);
        std::string word;
        if (!(in >> word) || word[0] == '#')
            continue;
        if (word == "o" || word == "g") {
            std::string name;
            std::getline(in, name);
            const auto first = name.find_first_not_of(' ');
            out.emplace_back();
            out.back().name = first == std::string::npos ? std::string() : name.substr(first);
            local.clear();
        } else if (word == "v") {
            std::string xs, ys, zs;
            double x, y, z;
            if (!(in >> xs >> ys >> zs) || !parseNumber(xs, x) || !parseNumber(ys, y) || !parseNumber(zs, z))
                return R::failure("OBJ: an unreadable vertex: " + line);
            all.emplace_back(x / kMm, y / kMm, z / kMm);
        } else if (word == "f") {
            if (out.empty()) {
                out.emplace_back();
                out.back().name = "obj";
            }
            std::vector<std::uint32_t> face;
            std::string token;
            while (in >> token) {
                const std::string head = token.substr(0, token.find('/'));
                char* end = nullptr;
                const long v = std::strtol(head.c_str(), &end, 10);
                if (end != head.c_str() + head.size() || v == 0)
                    return R::failure("OBJ: an unreadable face: " + line);
                const std::size_t g = v > 0 ? std::size_t(v - 1) : std::size_t(long(all.size()) + v);
                if (g >= all.size())
                    return R::failure("OBJ: a face refers to a missing vertex");
                NamedSolid& s = out.back();
                auto it = local.find(g);
                if (it == local.end()) {
                    it = local.emplace(g, std::uint32_t(s.positions.size())).first;
                    s.positions.push_back(all[g]);
                }
                face.push_back(it->second);
            }
            if (face.size() < 3)
                return R::failure("OBJ: a face with fewer than three vertices");
            for (std::size_t k = 1; k + 1 < face.size(); ++k)
                out.back().triangles.push_back({face[0], face[k], face[k + 1]});
        }
    }
    if (out.empty())
        return R::failure("OBJ: no face");
    return out;
}

Result<std::vector<NamedSolid>> readPly(std::string_view b)
{
    using R = Result<std::vector<NamedSolid>>;
    const auto ls = lines(b);
    if (ls.empty() || ls[0] != "ply")
        return R::failure("PLY: not a PLY file");
    std::size_t vertices = 0, faces = 0, k = 1;
    bool ascii = false;
    NamedSolid s;
    s.name = "ply";
    for (; k < ls.size(); ++k) {
        std::istringstream in(ls[k]);
        std::string w;
        in >> w;
        if (w == "format") {
            std::string f;
            in >> f;
            ascii = f == "ascii";
        } else if (w == "element") {
            std::string what;
            std::size_t n = 0;
            in >> what >> n;
            if (what == "vertex")
                vertices = n;
            else if (what == "face")
                faces = n;
        } else if (w == "comment") {
            std::string kind, name;
            in >> kind;
            if (kind == "solid" && std::getline(in, name) && name.find_first_not_of(' ') != std::string::npos)
                s.name = name.substr(name.find_first_not_of(' '));
        } else if (w == "end_header") {
            ++k;
            break;
        }
    }
    if (!ascii)
        return R::failure("PLY: only ASCII PLY is read");
    if (k + vertices + faces > ls.size())
        return R::failure("PLY: the file is shorter than its header says");
    for (std::size_t v = 0; v < vertices; ++v) {
        std::istringstream in(ls[k + v]);
        std::string xs, ys, zs;
        double x, y, z;
        if (!(in >> xs >> ys >> zs) || !parseNumber(xs, x) || !parseNumber(ys, y) || !parseNumber(zs, z))
            return R::failure("PLY: an unreadable vertex");
        s.positions.emplace_back(x / kMm, y / kMm, z / kMm);
    }
    for (std::size_t f = 0; f < faces; ++f) {
        std::istringstream in(ls[k + vertices + f]);
        std::size_t n = 0;
        in >> n;
        std::vector<std::uint32_t> idx(n);
        for (auto& i : idx)
            if (!(in >> i) || i >= s.positions.size())
                return R::failure("PLY: an unreadable face");
        for (std::size_t j = 1; j + 1 < n; ++j)
            s.triangles.push_back({idx[0], idx[j], idx[j + 1]});
    }
    return std::vector<NamedSolid>{s};
}

// The value of attribute `name` in the XML element text `element`.
bool attribute(const std::string& element, const std::string& name, std::string& value)
{
    const std::string key = " " + name + "=\"";
    const auto at = element.find(key);
    if (at == std::string::npos)
        return false;
    const auto start = at + key.size(), end = element.find('"', start);
    if (end == std::string::npos)
        return false;
    value = element.substr(start, end - start);
    return true;
}

Result<std::vector<NamedSolid>> read3mf(std::string_view b)
{
    using R = Result<std::vector<NamedSolid>>;
    auto entries = archive::readZip(b);
    if (!entries)
        return R::failure("3MF: " + entries.message());
    const archive::ZipEntry* model = nullptr;
    for (const auto& e : entries.value())
        if (e.name == "3D/3dmodel.model")
            model = &e;
    if (!model)
        return R::failure("3MF: no 3D/3dmodel.model");
    const std::string& x = model->data;
    double scale = 1.0 / kMm;  // the default unit is the millimetre
    const auto modelAt = x.find("<model");
    if (modelAt != std::string::npos) {
        std::string unit;
        if (attribute(x.substr(modelAt, x.find('>', modelAt) - modelAt), "unit", unit)) {
            static const std::map<std::string, double> units = {
                {"micron", 1e-6}, {"millimeter", 1e-3}, {"centimeter", 1e-2}, {"inch", 0.0254}, {"foot", 0.3048}, {"meter", 1.0}};
            const auto it = units.find(unit);
            if (it == units.end())
                return R::failure("3MF: unknown unit '" + unit + "'");
            scale = it->second;
        }
    }
    std::vector<NamedSolid> out;
    std::size_t pos = 0;
    while ((pos = x.find("<", pos)) != std::string::npos) {
        const auto end = x.find('>', pos);
        if (end == std::string::npos)
            break;
        const std::string element = x.substr(pos, end - pos + 1);
        pos = end + 1;
        std::string v;
        if (element.rfind("<object", 0) == 0) {
            out.emplace_back();
            attribute(element, "name", out.back().name);
        } else if (element.rfind("<vertex ", 0) == 0) {
            if (out.empty())
                return R::failure("3MF: a vertex outside an object");
            double c[3];
            const char* names[3] = {"x", "y", "z"};
            for (int k = 0; k < 3; ++k)
                if (!attribute(element, names[k], v) || !parseNumber(v, c[k]))
                    return R::failure("3MF: an unreadable vertex");
            out.back().positions.emplace_back(c[0] * scale, c[1] * scale, c[2] * scale);
        } else if (element.rfind("<triangle ", 0) == 0) {
            if (out.empty())
                return R::failure("3MF: a triangle outside an object");
            std::array<std::uint32_t, 3> t{};
            const char* names[3] = {"v1", "v2", "v3"};
            for (int k = 0; k < 3; ++k) {
                double d;
                if (!attribute(element, names[k], v) || !parseNumber(v, d) || d < 0 || d >= double(out.back().positions.size()))
                    return R::failure("3MF: an unreadable triangle");
                t[std::size_t(k)] = std::uint32_t(d);
            }
            out.back().triangles.push_back(t);
        }
    }
    if (out.empty())
        return R::failure("3MF: no object");
    return out;
}

// STEP: the faceted solids, through FACETED_BREP -> CLOSED_SHELL -> FACE_SURFACE ->
// FACE_OUTER_BOUND -> POLY_LOOP -> CARTESIAN_POINT, in the file's unit (metre or millimetre).
Result<std::vector<NamedSolid>> readStep(std::string_view b)
{
    using R = Result<std::vector<NamedSolid>>;
    std::map<long, std::string> entities;  // id -> "NAME(args)"
    std::size_t pos = 0;
    const std::string text(b);
    while ((pos = text.find('#', pos)) != std::string::npos) {
        const auto eq = text.find('=', pos);
        const auto semi = text.find(";\n", pos);
        if (eq == std::string::npos || semi == std::string::npos || eq > semi) {
            ++pos;
            continue;
        }
        char* end = nullptr;
        const long id = std::strtol(text.c_str() + pos + 1, &end, 10);
        if (end != text.c_str() + eq) {
            ++pos;
            continue;
        }
        entities[id] = text.substr(eq + 1, semi - eq - 1);
        pos = semi + 1;
    }
    const auto refs = [](const std::string& s) {
        std::vector<long> v;
        for (std::size_t p = s.find('#'); p != std::string::npos; p = s.find('#', p + 1))
            v.push_back(std::strtol(s.c_str() + p + 1, nullptr, 10));
        return v;
    };
    double scale = 1.0;
    for (const auto& [id, e] : entities)
        if (e.find("LENGTH_UNIT()") != std::string::npos)
            scale = e.find(".MILLI.") != std::string::npos ? 1e-3 : 1.0;
    std::vector<NamedSolid> out;
    for (const auto& [id, e] : entities) {
        if (e.rfind("FACETED_BREP(", 0) != 0)
            continue;
        NamedSolid s;
        const auto q1 = e.find('\''), q2 = e.find('\'', q1 + 1);
        if (q1 != std::string::npos && q2 != std::string::npos)
            s.name = e.substr(q1 + 1, q2 - q1 - 1);
        const auto shellRefs = refs(e);
        if (shellRefs.empty() || !entities.count(shellRefs[0]))
            return R::failure("STEP: a faceted B-rep without its shell");
        std::map<long, std::uint32_t> pointIndex;
        for (long face : refs(entities[shellRefs[0]])) {
            const auto faceRefs = refs(entities[face]);
            if (faceRefs.empty())
                return R::failure("STEP: a face without its bound");
            const auto boundRefs = refs(entities[faceRefs[0]]);
            if (boundRefs.empty())
                return R::failure("STEP: a bound without its loop");
            const auto points = refs(entities[boundRefs[0]]);
            if (points.size() < 3)
                return R::failure("STEP: a loop with fewer than three points");
            std::vector<std::uint32_t> loop;
            for (long p : points) {
                auto it = pointIndex.find(p);
                if (it == pointIndex.end()) {
                    const std::string& cp = entities[p];
                    const auto open = cp.find("(", cp.find(','));
                    double c[3] = {0, 0, 0};
                    if (open == std::string::npos ||
                        std::sscanf(cp.c_str() + open, "(%lf,%lf,%lf)", &c[0], &c[1], &c[2]) != 3)
                        return R::failure("STEP: an unreadable point");
                    it = pointIndex.emplace(p, std::uint32_t(s.positions.size())).first;
                    s.positions.emplace_back(c[0] * scale, c[1] * scale, c[2] * scale);
                }
                loop.push_back(it->second);
            }
            for (std::size_t k = 1; k + 1 < loop.size(); ++k)
                s.triangles.push_back({loop[0], loop[k], loop[k + 1]});
        }
        out.push_back(std::move(s));
    }
    if (out.empty())
        return R::failure("STEP: no faceted solid");
    return out;
}

}  // namespace

const std::vector<MeshFormatInfo>& meshFormats()
{
    static const std::vector<MeshFormatInfo> list = {
        {MeshFormat::StlBinary, "stl-binary", "stl", "STL (binary)", "mm"},
        {MeshFormat::StlAscii, "stl-ascii", "stl", "STL (text)", "mm"},
        {MeshFormat::Obj, "obj", "obj", "OBJ", "mm"},
        {MeshFormat::Ply, "ply", "ply", "PLY", "mm"},
        {MeshFormat::ThreeMf, "3mf", "3mf", "3MF", "mm"},
        {MeshFormat::Step, "step", "step", "STEP (faceted)", "m (declared in the file)"},
    };
    return list;
}

const MeshFormatInfo& meshFormatInfo(MeshFormat format)
{
    for (const auto& f : meshFormats())
        if (f.format == format)
            return f;
    return meshFormats().front();
}

std::optional<MeshFormat> meshFormatFromId(const std::string& id)
{
    for (const auto& f : meshFormats())
        if (f.id == id)
            return f.format;
    return std::nullopt;
}

Result<std::string> writeMesh(const std::vector<NamedSolid>& solids, MeshFormat format, const ExportHeader& header)
{
    using R = Result<std::string>;
    if (Status st = checkSolids(solids); !st)
        return R::failure(st.message());
    switch (format) {
    case MeshFormat::StlBinary:
        return stlBinary(solids, header);
    case MeshFormat::StlAscii:
        return stlAscii(solids);
    case MeshFormat::Obj:
        return obj(solids, header);
    case MeshFormat::Ply:
        return ply(solids, header);
    case MeshFormat::ThreeMf:
        return threeMf(solids, header);
    case MeshFormat::Step: {
        geometry::StepHeader h;
        h.description = header.description.empty() ? header.title : header.description;
        h.timestamp = header.timestamp;
        h.author = header.author;
        h.system = header.software;
        return geometry::writeStepSolids(solids, h);
    }
    }
    return R::failure("unknown mesh format");
}

Status writeMeshFile(const std::filesystem::path& path, const std::vector<NamedSolid>& solids, MeshFormat format, const ExportHeader& header)
{
    auto bytes = writeMesh(solids, format, header);
    if (!bytes)
        return Status::failure(bytes.message());
    std::filesystem::path temporary = path;
    temporary += ".partial";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out)
            return Status::failure("cannot write " + temporary.string());
        out.write(bytes.value().data(), std::streamsize(bytes.value().size()));
        if (!out)
            return Status::failure("cannot write " + temporary.string());
    }
    std::error_code ec;
    std::filesystem::rename(temporary, path, ec);
    if (ec) {
        std::filesystem::remove(temporary, ec);
        return Status::failure("cannot replace " + path.string());
    }
    return Status::success();
}

Result<std::vector<NamedSolid>> readMesh(std::string_view bytes, MeshFormat format)
{
    using R = Result<std::vector<NamedSolid>>;
    switch (format) {
    case MeshFormat::StlBinary:
    case MeshFormat::StlAscii: {
        if (bytes.size() >= 84) {
            std::uint32_t count = 0;
            std::memcpy(&count, bytes.data() + 80, 4);
            if (84 + std::uint64_t(count) * 50 == bytes.size())
                return readStlBinary(bytes);
        }
        if (bytes.substr(0, 5) == "solid")
            return readStlAscii(bytes);
        return R::failure("STL: neither binary nor ASCII STL");
    }
    case MeshFormat::Obj:
        return readObj(bytes);
    case MeshFormat::Ply:
        return readPly(bytes);
    case MeshFormat::ThreeMf:
        return read3mf(bytes);
    case MeshFormat::Step:
        return readStep(bytes);
    }
    return R::failure("unknown mesh format");
}

Result<std::vector<NamedSolid>> readMeshFile(const std::filesystem::path& path, MeshFormat format)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return Result<std::vector<NamedSolid>>::failure("cannot read " + path.string());
    std::ostringstream s;
    s << in.rdbuf();
    return readMesh(s.str(), format);
}

}  // namespace resonant::fabrication
