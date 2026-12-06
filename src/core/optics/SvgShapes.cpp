#include "optics/SvgShapes.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>

namespace resonant::optics {

using V2 = Eigen::Vector2d;

namespace {
constexpr double kPi = 3.14159265358979323846;

// An affine transform [a c e; b d f].
struct Affine {
    double a = 1, b = 0, c = 0, d = 1, e = 0, f = 0;
    V2 operator()(const V2& p) const { return V2(a * p.x() + c * p.y() + e, b * p.x() + d * p.y() + f); }
    Affine operator*(const Affine& o) const
    {
        return {a * o.a + c * o.b, b * o.a + d * o.b, a * o.c + c * o.d, b * o.c + d * o.d, a * o.e + c * o.f + e, b * o.e + d * o.f + f};
    }
    double scale() const { return std::sqrt(std::abs(a * d - b * c)); }
};

std::vector<double> numbers(const std::string& s)
{
    std::vector<double> out;
    const char* p = s.c_str();
    while (*p) {
        if (std::isdigit(static_cast<unsigned char>(*p)) || *p == '-' || *p == '+' || *p == '.') {
            char* end = nullptr;
            const double v = std::strtod(p, &end);
            if (end == p) {
                ++p;
                continue;
            }
            out.push_back(v);
            p = end;
        } else {
            ++p;
        }
    }
    return out;
}

Affine parseTransform(const std::string& s)
{
    Affine t;
    std::size_t pos = 0;
    while (true) {
        const std::size_t open = s.find('(', pos);
        if (open == std::string::npos)
            break;
        const std::size_t close = s.find(')', open);
        if (close == std::string::npos)
            break;
        std::string name = s.substr(pos, open - pos);
        name.erase(std::remove_if(name.begin(), name.end(), [](char ch) { return std::isspace(static_cast<unsigned char>(ch)) || ch == ','; }), name.end());
        const std::vector<double> v = numbers(s.substr(open + 1, close - open - 1));
        Affine m;
        if (name == "matrix" && v.size() == 6)
            m = {v[0], v[1], v[2], v[3], v[4], v[5]};
        else if (name == "translate" && !v.empty())
            m = {1, 0, 0, 1, v[0], v.size() > 1 ? v[1] : 0.0};
        else if (name == "scale" && !v.empty())
            m = {v[0], 0, 0, v.size() > 1 ? v[1] : v[0], 0, 0};
        else if (name == "rotate" && !v.empty()) {
            const double r = v[0] * kPi / 180, cs = std::cos(r), sn = std::sin(r);
            m = {cs, sn, -sn, cs, 0, 0};
            if (v.size() == 3)
                m = Affine{1, 0, 0, 1, v[1], v[2]} * m * Affine{1, 0, 0, 1, -v[1], -v[2]};
        } else if (name == "skewX" && !v.empty())
            m = {1, 0, std::tan(v[0] * kPi / 180), 1, 0, 0};
        else if (name == "skewY" && !v.empty())
            m = {1, std::tan(v[0] * kPi / 180), 0, 1, 0, 0};
        t = t * m;
        pos = close + 1;
    }
    return t;
}

// The SVG path grammar, flattened.
std::vector<Polyline> parsePath(const std::string& d)
{
    std::vector<Polyline> rings;
    V2 cur(0, 0), start(0, 0), lastCtrl(0, 0);
    char lastCmd = 0;
    std::size_t i = 0;
    auto skip = [&] {
        while (i < d.size() && (std::isspace(static_cast<unsigned char>(d[i])) || d[i] == ','))
            ++i;
    };
    auto number = [&](double& v) {
        skip();
        if (i >= d.size())
            return false;
        const char* b = d.c_str() + i;
        char* e = nullptr;
        v = std::strtod(b, &e);
        if (e == b)
            return false;
        i += std::size_t(e - b);
        return true;
    };
    auto flag = [&](double& v) {  // arc flags may be written without separators ("a1 1 0 01 ...")
        skip();
        if (i < d.size() && (d[i] == '0' || d[i] == '1')) {
            v = d[i] - '0';
            ++i;
            return true;
        }
        return false;
    };
    auto lineTo = [&](const V2& p) {
        if (rings.empty())
            rings.push_back({cur});
        rings.back().push_back(p);
        cur = p;
    };
    auto cubic = [&](const V2& p1, const V2& p2, const V2& p3) {
        const V2 p0 = cur;
        const int n = std::clamp(int(((p1 - p0).norm() + (p2 - p1).norm() + (p3 - p2).norm()) / 2.0), 8, 64);
        for (int k = 1; k <= n; ++k) {
            const double t = double(k) / n, s = 1 - t;
            lineTo(s * s * s * p0 + 3 * s * s * t * p1 + 3 * s * t * t * p2 + t * t * t * p3);
        }
    };
    auto arc = [&](double rx, double ry, double phiDeg, bool large, bool sweep, const V2& p) {
        // Endpoint to centre parameterization (SVG 1.1, appendix F.6).
        const V2 p0 = cur;
        rx = std::abs(rx);
        ry = std::abs(ry);
        if (rx == 0 || ry == 0 || (p - p0).norm() == 0) {
            lineTo(p);
            return;
        }
        const double phi = phiDeg * kPi / 180, cs = std::cos(phi), sn = std::sin(phi);
        const V2 h = 0.5 * (p0 - p);
        const V2 q(cs * h.x() + sn * h.y(), -sn * h.x() + cs * h.y());
        const double lambda = q.x() * q.x() / (rx * rx) + q.y() * q.y() / (ry * ry);
        if (lambda > 1) {
            rx *= std::sqrt(lambda);
            ry *= std::sqrt(lambda);
        }
        const double num = rx * rx * ry * ry - rx * rx * q.y() * q.y() - ry * ry * q.x() * q.x();
        const double den = rx * rx * q.y() * q.y() + ry * ry * q.x() * q.x();
        double k = std::sqrt(std::max(0.0, num / den));
        if (large == sweep)
            k = -k;
        const V2 cq(k * rx * q.y() / ry, -k * ry * q.x() / rx);
        const V2 c = V2(cs * cq.x() - sn * cq.y(), sn * cq.x() + cs * cq.y()) + 0.5 * (p0 + p);
        auto angle = [](const V2& u, const V2& v) {
            return std::atan2(u.x() * v.y() - u.y() * v.x(), u.dot(v));
        };
        const V2 u1((q.x() - cq.x()) / rx, (q.y() - cq.y()) / ry), u2((-q.x() - cq.x()) / rx, (-q.y() - cq.y()) / ry);
        const double t1 = angle(V2(1, 0), u1);
        double dt = angle(u1, u2);
        if (!sweep && dt > 0)
            dt -= 2 * kPi;
        else if (sweep && dt < 0)
            dt += 2 * kPi;
        const int n = std::clamp(int(std::abs(dt) / (kPi / 24)), 4, 96);
        for (int m = 1; m <= n; ++m) {
            const double t = t1 + dt * m / n;
            const V2 e(rx * std::cos(t), ry * std::sin(t));
            lineTo(m == n ? p : V2(cs * e.x() - sn * e.y() + c.x(), sn * e.x() + cs * e.y() + c.y()));
        }
    };
    char cmd = 0;
    while (true) {
        skip();
        if (i >= d.size())
            break;
        if (std::isalpha(static_cast<unsigned char>(d[i])) && d[i] != 'e' && d[i] != 'E')
            cmd = d[i++];
        else if (cmd == 0)
            break;
        const bool rel = std::islower(static_cast<unsigned char>(cmd));
        const V2 base = rel ? cur : V2(0, 0);
        double x, y, x1, y1, x2, y2, rx, ry, rot, la, sw;
        switch (std::toupper(static_cast<unsigned char>(cmd))) {
        case 'M':
            if (!number(x) || !number(y))
                return rings;
            cur = base + V2(x, y);
            start = cur;
            rings.push_back({cur});
            cmd = rel ? 'l' : 'L';  // further pairs are line-tos
            break;
        case 'L':
            if (!number(x) || !number(y))
                return rings;
            lineTo(base + V2(x, y));
            break;
        case 'H':
            if (!number(x))
                return rings;
            lineTo(V2(rel ? cur.x() + x : x, cur.y()));
            break;
        case 'V':
            if (!number(y))
                return rings;
            lineTo(V2(cur.x(), rel ? cur.y() + y : y));
            break;
        case 'C':
            if (!number(x1) || !number(y1) || !number(x2) || !number(y2) || !number(x) || !number(y))
                return rings;
            lastCtrl = base + V2(x2, y2);
            cubic(base + V2(x1, y1), lastCtrl, base + V2(x, y));
            break;
        case 'S': {
            if (!number(x2) || !number(y2) || !number(x) || !number(y))
                return rings;
            const char lc = char(std::toupper(static_cast<unsigned char>(lastCmd)));
            const V2 c1 = (lc == 'C' || lc == 'S') ? 2 * cur - lastCtrl : cur;
            lastCtrl = base + V2(x2, y2);
            cubic(c1, lastCtrl, base + V2(x, y));
            break;
        }
        case 'Q': {
            if (!number(x1) || !number(y1) || !number(x) || !number(y))
                return rings;
            const V2 q = base + V2(x1, y1), e = base + V2(x, y);
            lastCtrl = q;
            cubic(cur + 2.0 / 3 * (q - cur), e + 2.0 / 3 * (q - e), e);
            break;
        }
        case 'T': {
            if (!number(x) || !number(y))
                return rings;
            const char lc = char(std::toupper(static_cast<unsigned char>(lastCmd)));
            const V2 q = (lc == 'Q' || lc == 'T') ? 2 * cur - lastCtrl : cur, e = base + V2(x, y);
            lastCtrl = q;
            cubic(cur + 2.0 / 3 * (q - cur), e + 2.0 / 3 * (q - e), e);
            break;
        }
        case 'A':
            if (!number(rx) || !number(ry) || !number(rot) || !flag(la) || !flag(sw) || !number(x) || !number(y))
                return rings;
            arc(rx, ry, rot, la != 0, sw != 0, base + V2(x, y));
            break;
        case 'Z':
            cur = start;
            if (!rings.empty() && rings.back().size() > 1)
                rings.push_back({cur});
            break;
        default:
            return rings;
        }
        lastCmd = cmd;
    }
    rings.erase(std::remove_if(rings.begin(), rings.end(), [](const Polyline& r) { return r.size() < 2; }), rings.end());
    return rings;
}

struct Element {
    std::string name;
    std::map<std::string, std::string> attributes;
    bool closing = false, selfClosing = false;
};

// The element tags of the document, in order (comments, declarations and text skipped).
std::vector<Element> tokenize(const std::string& s)
{
    std::vector<Element> out;
    std::size_t i = 0;
    while ((i = s.find('<', i)) != std::string::npos) {
        if (s.compare(i, 4, "<!--") == 0) {
            const std::size_t e = s.find("-->", i);
            i = e == std::string::npos ? s.size() : e + 3;
            continue;
        }
        if (s.compare(i, 2, "<?") == 0 || s.compare(i, 2, "<!") == 0) {
            const std::size_t e = s.find('>', i);
            i = e == std::string::npos ? s.size() : e + 1;
            continue;
        }
        Element el;
        ++i;
        if (i < s.size() && s[i] == '/') {
            el.closing = true;
            ++i;
        }
        const std::size_t nameEnd = s.find_first_of(" \t\r\n/>", i);
        if (nameEnd == std::string::npos)
            break;
        el.name = s.substr(i, nameEnd - i);
        if (const std::size_t colon = el.name.find(':'); colon != std::string::npos)
            el.name = el.name.substr(colon + 1);
        i = nameEnd;
        while (i < s.size() && s[i] != '>') {
            if (s[i] == '/') {
                el.selfClosing = true;
                ++i;
                continue;
            }
            if (std::isspace(static_cast<unsigned char>(s[i]))) {
                ++i;
                continue;
            }
            const std::size_t eq = s.find('=', i);
            if (eq == std::string::npos)
                break;
            std::string key = s.substr(i, eq - i);
            key.erase(std::remove_if(key.begin(), key.end(), [](char ch) { return std::isspace(static_cast<unsigned char>(ch)); }), key.end());
            std::size_t q = eq + 1;
            while (q < s.size() && std::isspace(static_cast<unsigned char>(s[q])))
                ++q;
            if (q >= s.size() || (s[q] != '"' && s[q] != '\''))
                break;
            const std::size_t qe = s.find(s[q], q + 1);
            if (qe == std::string::npos)
                break;
            el.attributes[key] = s.substr(q + 1, qe - q - 1);
            i = qe + 1;
        }
        out.push_back(std::move(el));
        if (i < s.size())
            ++i;
    }
    return out;
}

struct Style {
    std::string fill = "black", stroke = "none", fillRule = "nonzero";
    double strokeWidth = 1, opacity = 1, fillOpacity = 1, strokeOpacity = 1;
    Affine transform;
};

void applyAttributes(Style& st, const std::map<std::string, std::string>& attrs)
{
    std::map<std::string, std::string> all = attrs;
    if (auto it = attrs.find("style"); it != attrs.end()) {
        std::istringstream in(it->second);
        std::string decl;
        while (std::getline(in, decl, ';')) {
            const std::size_t colon = decl.find(':');
            if (colon == std::string::npos)
                continue;
            auto trim = [](std::string v) {
                v.erase(0, v.find_first_not_of(" \t\r\n"));
                v.erase(v.find_last_not_of(" \t\r\n") + 1);
                return v;
            };
            all[trim(decl.substr(0, colon))] = trim(decl.substr(colon + 1));
        }
    }
    auto num = [&](const char* key, double& v) {
        if (auto it = all.find(key); it != all.end()) {
            const std::vector<double> n = numbers(it->second);
            if (!n.empty())
                v = n[0];
        }
    };
    if (auto it = all.find("fill"); it != all.end())
        st.fill = it->second;
    if (auto it = all.find("stroke"); it != all.end())
        st.stroke = it->second;
    if (auto it = all.find("fill-rule"); it != all.end())
        st.fillRule = it->second;
    num("stroke-width", st.strokeWidth);
    double o = 1;
    num("opacity", o);
    st.opacity *= o;
    num("fill-opacity", st.fillOpacity);
    num("stroke-opacity", st.strokeOpacity);
}

double attr(const Element& e, const char* key, double fallback = 0)
{
    auto it = e.attributes.find(key);
    if (it == e.attributes.end())
        return fallback;
    const std::vector<double> n = numbers(it->second);
    return n.empty() ? fallback : n[0];
}

Polyline ellipse(double cx, double cy, double rx, double ry)
{
    Polyline p;
    const int n = std::clamp(int(2 * kPi * std::max(rx, ry) / 2.0), 24, 180);
    for (int k = 0; k < n; ++k)
        p.push_back(V2(cx + rx * std::cos(2 * kPi * k / n), cy + ry * std::sin(2 * kPi * k / n)));
    return p;
}
}  // namespace

Result<SvgDrawing> parseSvg(const std::string& text)
{
    using R = Result<SvgDrawing>;
    const std::vector<Element> elements = tokenize(text);
    SvgDrawing out;
    std::vector<Style> stack{Style()};
    bool sawSvg = false;
    int skipDepth = 0;  // inside <defs>, <clipPath>, <mask>, <pattern>, <symbol>, <style>
    for (const Element& e : elements) {
        static const char* skipped[] = {"defs", "clipPath", "mask", "pattern", "symbol", "style", "metadata", "title", "desc", "linearGradient", "radialGradient", "text", "marker"};
        const bool isSkipped = std::any_of(std::begin(skipped), std::end(skipped), [&](const char* n) { return e.name == n; });
        if (isSkipped) {
            if (e.closing)
                skipDepth = std::max(0, skipDepth - 1);
            else if (!e.selfClosing) {
                if (skipDepth == 0)
                    ++out.ignored;
                ++skipDepth;
            }
            continue;
        }
        if (skipDepth > 0)
            continue;
        if (e.closing) {
            if ((e.name == "g" || e.name == "svg" || e.name == "a") && stack.size() > 1)
                stack.pop_back();
            continue;
        }
        Style st = stack.back();
        applyAttributes(st, e.attributes);
        if (auto it = e.attributes.find("transform"); it != e.attributes.end())
            st.transform = stack.back().transform * parseTransform(it->second);
        if (e.name == "svg") {
            if (!sawSvg) {
                sawSvg = true;
                if (auto it = e.attributes.find("viewBox"); it != e.attributes.end()) {
                    const std::vector<double> v = numbers(it->second);
                    if (v.size() == 4) {
                        out.minX = v[0];
                        out.minY = v[1];
                        out.width = v[2];
                        out.height = v[3];
                    }
                }
                if (out.width <= 0 || out.height <= 0) {
                    out.width = attr(e, "width");
                    out.height = attr(e, "height");
                }
            }
            if (!e.selfClosing)
                stack.push_back(st);
            continue;
        }
        if (e.name == "g" || e.name == "a") {
            if (!e.selfClosing)
                stack.push_back(st);
            continue;
        }
        std::vector<Polyline> rings;
        bool closed = true;
        if (e.name == "path") {
            auto it = e.attributes.find("d");
            if (it != e.attributes.end())
                rings = parsePath(it->second);
        } else if (e.name == "rect") {
            const double x = attr(e, "x"), y = attr(e, "y"), w = attr(e, "width"), h = attr(e, "height");
            if (w > 0 && h > 0)
                rings.push_back({V2(x, y), V2(x + w, y), V2(x + w, y + h), V2(x, y + h)});
        } else if (e.name == "circle") {
            const double r = attr(e, "r");
            if (r > 0)
                rings.push_back(ellipse(attr(e, "cx"), attr(e, "cy"), r, r));
        } else if (e.name == "ellipse") {
            const double rx = attr(e, "rx"), ry = attr(e, "ry");
            if (rx > 0 && ry > 0)
                rings.push_back(ellipse(attr(e, "cx"), attr(e, "cy"), rx, ry));
        } else if (e.name == "polygon" || e.name == "polyline") {
            auto it = e.attributes.find("points");
            if (it != e.attributes.end()) {
                const std::vector<double> v = numbers(it->second);
                Polyline p;
                for (std::size_t k = 0; k + 1 < v.size(); k += 2)
                    p.push_back(V2(v[k], v[k + 1]));
                if (p.size() >= 2)
                    rings.push_back(p);
            }
            closed = e.name == "polygon";
        } else if (e.name == "line") {
            rings.push_back({V2(attr(e, "x1"), attr(e, "y1")), V2(attr(e, "x2"), attr(e, "y2"))});
            closed = false;
        } else {
            ++out.ignored;
            continue;
        }
        if (rings.empty())
            continue;
        for (Polyline& r : rings)
            for (V2& p : r)
                p = st.transform(p);
        const bool fills = closed || e.name == "polyline";
        if (fills && st.fill != "none" && e.name != "line") {
            SvgShape s;
            s.rings = rings;
            s.filled = true;
            s.evenOdd = st.fillRule == "evenodd";
            s.opacity = st.opacity * st.fillOpacity;
            out.shapes.push_back(std::move(s));
        }
        if (st.stroke != "none" && st.strokeWidth > 0) {
            SvgShape s;
            s.rings = rings;
            if (closed)
                for (Polyline& r : s.rings)
                    if (r.size() > 2)
                        r.push_back(r.front());
            s.filled = false;
            s.strokeWidth = st.strokeWidth * st.transform.scale();
            s.opacity = st.opacity * st.strokeOpacity;
            out.shapes.push_back(std::move(s));
        }
    }
    if (!sawSvg)
        return R::failure("not an SVG document (no <svg> element)");
    if (!(out.width > 0 && out.height > 0)) {
        // No view box: the shapes' bounds.
        double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
        for (const SvgShape& s : out.shapes)
            for (const Polyline& r : s.rings)
                for (const V2& p : r) {
                    x0 = std::min(x0, p.x());
                    y0 = std::min(y0, p.y());
                    x1 = std::max(x1, p.x());
                    y1 = std::max(y1, p.y());
                }
        if (!(x1 > x0 && y1 > y0))
            return R::failure("the SVG document has no size and no shapes");
        out.minX = x0;
        out.minY = y0;
        out.width = x1 - x0;
        out.height = y1 - y0;
    }
    if (out.shapes.empty())
        return R::failure("the SVG document has no shapes Resonant reads (path, rect, circle, ellipse, polygon, polyline, line)");
    return out;
}

Result<SvgDrawing> readSvgFile(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return Result<SvgDrawing>::failure("cannot read the SVG file '" + path + "'");
    std::ostringstream s;
    s << in.rdbuf();
    return parseSvg(s.str());
}

}  // namespace resonant::optics
