#include "optics/StrokeFont.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <map>
#include <sstream>

namespace resonant::optics {

using V2 = Eigen::Vector2d;

namespace {
constexpr double kPi = 3.14159265358979323846;

// Glyph centre lines on a cap height of 1, baseline 0, left edge 0. Polylines are separated by ';'
// and their points by ','; "a cx cy rx ry a0 a1" appends an elliptical arc from angle a0 to a1
// (degrees, counter-clockwise from +x; a1 < a0 runs clockwise).
struct Glyph {
    double width;
    const char* path;
};

const std::map<char, Glyph>& glyphs()
{
    static const std::map<char, Glyph> g = {
        {'A', {0.8, "0 0, 0.4 1, 0.8 0; 0.15 0.33, 0.65 0.33"}},
        {'B', {0.62, "0 0, 0 1, 0.36 1, a 0.36 0.76 0.24 0.24 90 -90, 0 0.52; 0 0.52, 0.36 0.52, a 0.36 0.26 0.26 0.26 90 -90, 0 0"}},
        {'C', {0.75, "a 0.42 0.5 0.42 0.5 42 318"}},
        {'D', {0.7, "0 0, 0 1, 0.25 1, a 0.25 0.5 0.45 0.5 90 -90, 0 0"}},
        {'E', {0.58, "0.58 1, 0 1, 0 0, 0.58 0; 0 0.5, 0.5 0.5"}},
        {'F', {0.56, "0.56 1, 0 1, 0 0; 0 0.5, 0.48 0.5"}},
        {'G', {0.82, "a 0.42 0.5 0.42 0.5 42 360, 0.48 0.5"}},
        {'H', {0.7, "0 0, 0 1; 0.7 0, 0.7 1; 0 0.5, 0.7 0.5"}},
        {'I', {0.0, "0 0, 0 1"}},
        {'J', {0.52, "0.52 1, 0.52 0.27, a 0.26 0.27 0.26 0.27 0 -180"}},
        {'K', {0.64, "0 0, 0 1; 0.64 1, 0 0.36; 0.2 0.55, 0.64 0"}},
        {'L', {0.54, "0 1, 0 0, 0.54 0"}},
        {'M', {0.86, "0 0, 0 1, 0.43 0.28, 0.86 1, 0.86 0"}},
        {'N', {0.7, "0 0, 0 1, 0.7 0, 0.7 1"}},
        {'O', {0.86, "a 0.43 0.5 0.43 0.5 0 360"}},
        {'P', {0.6, "0 0, 0 1, 0.33 1, a 0.33 0.73 0.27 0.27 90 -90, 0 0.46"}},
        {'Q', {0.86, "a 0.43 0.5 0.43 0.5 0 360; 0.5 0.24, 0.84 -0.06"}},
        {'R', {0.63, "0 0, 0 1, 0.33 1, a 0.33 0.73 0.27 0.27 90 -90, 0 0.46; 0.3 0.46, 0.63 0"}},
        {'S', {0.62, "a 0.31 0.75 0.29 0.25 18 270, a 0.31 0.25 0.31 0.25 90 -162"}},
        {'T', {0.7, "0 1, 0.7 1; 0.35 1, 0.35 0"}},
        {'U', {0.68, "0 1, 0 0.34, a 0.34 0.34 0.34 0.34 180 360, 0.68 1"}},
        {'V', {0.76, "0 1, 0.38 0, 0.76 1"}},
        {'W', {1.04, "0 1, 0.25 0, 0.52 0.72, 0.79 0, 1.04 1"}},
        {'X', {0.7, "0 0, 0.7 1; 0 1, 0.7 0"}},
        {'Y', {0.72, "0 1, 0.36 0.48, 0.72 1; 0.36 0.48, 0.36 0"}},
        {'Z', {0.64, "0 1, 0.64 1, 0 0, 0.64 0"}},
        {'0', {0.6, "a 0.3 0.5 0.3 0.5 0 360"}},
        {'1', {0.32, "0 0.78, 0.32 1, 0.32 0"}},
        {'2', {0.6, "a 0.3 0.7 0.3 0.3 165 -25, 0 0, 0.62 0"}},
        {'3', {0.6, "a 0.29 0.76 0.27 0.24 150 -90, a 0.29 0.27 0.31 0.27 90 -150"}},
        {'4', {0.66, "0.5 0, 0.5 1, 0 0.3, 0.66 0.3"}},
        {'5', {0.6, "0.58 1, 0.06 1, 0.02 0.56, a 0.3 0.32 0.3 0.32 128 -150"}},
        {'6', {0.6, "a 0.3 0.62 0.3 0.38 55 180, a 0.3 0.3 0.3 0.3 180 540"}},
        {'7', {0.6, "0 1, 0.6 1, 0.18 0"}},
        {'8', {0.6, "a 0.3 0.76 0.25 0.24 0 360; a 0.3 0.27 0.3 0.27 0 360"}},
        {'9', {0.6, "a 0.3 0.38 0.3 0.38 235 360, a 0.3 0.7 0.3 0.3 0 360"}},
        {'.', {0.0, "0 0, 0 0"}},
        {',', {0.1, "0.1 0.04, 0 -0.16"}},
        {'-', {0.4, "0 0.45, 0.4 0.45"}},
        {'!', {0.0, "0 1, 0 0.3; 0 0, 0 0"}},
        {'?', {0.56, "a 0.28 0.72 0.28 0.28 160 -60, 0.28 0.3; 0.28 0, 0.28 0"}},
        {'\'', {0.0, "0 1, 0 0.72"}},
        {':', {0.0, "0 0.62, 0 0.62; 0 0, 0 0"}},
        {'/', {0.5, "0 -0.05, 0.5 1.05"}},
        {'+', {0.56, "0 0.45, 0.56 0.45; 0.28 0.17, 0.28 0.73"}},
        {'&', {0.72, "0.72 0, a 0.25 0.77 0.18 0.23 -50 225, a 0.3 0.27 0.3 0.27 135 300, 0.72 0.42"}},
        {'(', {0.22, "a 0.5 0.5 0.5 0.62 125 235"}},
        {')', {0.22, "a -0.28 0.5 0.5 0.62 55 -55"}},
    };
    return g;
}

std::vector<Polyline> parse(const char* path)
{
    std::vector<Polyline> out(1);
    std::string s(path);
    std::size_t pos = 0;
    while (pos <= s.size()) {
        const std::size_t end = s.find_first_of(",;", pos);
        const std::string item = s.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
        std::istringstream in(item);
        std::string head;
        in >> head;
        if (head == "a") {
            double cx, cy, rx, ry, a0, a1;
            in >> cx >> cy >> rx >> ry >> a0 >> a1;
            const int n = std::max(4, int(std::ceil(std::abs(a1 - a0) / 8.0)));
            for (int k = 0; k <= n; ++k) {
                const double a = (a0 + (a1 - a0) * k / n) * kPi / 180.0;
                out.back().push_back(V2(cx + rx * std::cos(a), cy + ry * std::sin(a)));
            }
        } else if (!head.empty()) {
            double y = 0;
            in >> y;
            out.back().push_back(V2(std::stod(head), y));
        }
        if (end == std::string::npos)
            break;
        if (s[end] == ';')
            out.emplace_back();
        pos = end + 1;
    }
    return out;
}
}  // namespace

double penWidth(const std::string& weight)
{
    if (weight == "light")
        return 0.08;
    if (weight == "regular")
        return 0.12;
    if (weight == "bold")
        return 0.17;
    if (weight == "black")
        return 0.22;
    return 0.0;
}

TextLayout layoutText(const std::string& text, const TextStyle& style)
{
    TextLayout out;
    out.pen = penWidth(style.weight) > 0 ? penWidth(style.weight) : penWidth("bold");
    std::vector<std::string> lines(1);
    for (char c : text) {
        if (c == '\n')
            lines.emplace_back();
        else
            lines.back() += c;
    }
    out.lines = int(lines.size());
    out.left = out.bottom = std::numeric_limits<double>::infinity();
    out.right = out.top = -out.left;
    const double gap = out.pen + std::max(0.0, style.letterSpacing), space = 0.45;
    for (std::size_t l = 0; l < lines.size(); ++l) {
        const double baseline = -double(l) * style.lineSpacing;
        // The line's glyphs left to right, then centred.
        std::vector<Polyline> strokes;
        double x = 0;
        bool first = true;
        for (char raw : lines[l]) {
            const char c = char(std::toupper(static_cast<unsigned char>(raw)));
            if (c == ' ') {
                x += space;
                continue;
            }
            auto it = glyphs().find(c);
            if (it == glyphs().end())
                it = glyphs().find('?');
            if (!first)
                x += gap;
            first = false;
            for (Polyline p : parse(it->second.path)) {
                for (V2& q : p)
                    q += V2(x, baseline);
                strokes.push_back(std::move(p));
            }
            x += it->second.width;
        }
        for (Polyline& p : strokes) {
            for (V2& q : p) {
                q.x() -= 0.5 * x;
                out.left = std::min(out.left, q.x() - 0.5 * out.pen);
                out.right = std::max(out.right, q.x() + 0.5 * out.pen);
                out.bottom = std::min(out.bottom, q.y() - 0.5 * out.pen);
                out.top = std::max(out.top, q.y() + 0.5 * out.pen);
            }
            out.strokes.push_back(std::move(p));
        }
    }
    if (out.strokes.empty())
        out.left = out.right = out.bottom = out.top = 0;
    return out;
}

}  // namespace resonant::optics
