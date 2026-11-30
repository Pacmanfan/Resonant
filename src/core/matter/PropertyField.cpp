#include "matter/PropertyField.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>

namespace resonant::matter {

using nlohmann::json;

const std::vector<std::string>& fieldKinds()
{
    static const std::vector<std::string> kinds{"constant", "linear", "power-law", "exponential", "table", "polynomial", "steps", "expression", "combined"};
    return kinds;
}

double PropertyField::at(double s) const
{
    s = std::clamp(s, 0.0, 1.0);
    // Geometry-driven: the normalized distance from the nearest end of the axis.
    return value(measure == "distance" ? 1.0 - std::abs(2.0 * s - 1.0) : s);
}

double PropertyField::value(double s) const
{
    if (kind == "polynomial") {
        double sum = 0.0;
        for (size_t k = coefficients.size(); k-- > 0;)
            sum = sum * s + coefficients[k];  // Horner
        return sum;
    }
    if (kind == "steps") {
        if (table.empty())
            return std::nan("");
        double v = table.front().second;
        for (const auto& [start, stepValue] : table)
            if (s >= start)
                v = stepValue;
        return v;
    }
    if (kind == "expression") {
        if (parsedText_ != expression || parsed_.empty()) {
            auto parsed = optimization::Expression::parse(expression);
            if (!parsed)
                return std::nan("");
            parsed_ = parsed.value();
            parsedText_ = expression;
        }
        auto v = parsed_.evaluate({{"s", s}});
        return v ? v.value() : std::nan("");
    }
    if (kind == "combined") {
        double out = combination == "product" ? 1.0 : 0.0;
        for (const auto& term : terms) {
            const double v = term.at(s);
            out = combination == "product" ? out * v : out + v;
        }
        return out;
    }
    if (kind == "constant")
        return from;
    if (kind == "linear")
        return from + (to - from) * s;
    if (kind == "power-law")
        return from + (to - from) * std::pow(s, exponent);
    if (kind == "exponential") {
        // from * (to / from)^s: a constant relative gradient (from and to of one sign).
        return from * std::pow(to / from, s);
    }
    if (kind == "table") {
        if (table.empty())
            return std::nan("");
        if (s <= table.front().first)
            return table.front().second;
        for (size_t i = 1; i < table.size(); ++i)
            if (s <= table[i].first) {
                const auto& [s0, v0] = table[i - 1];
                const auto& [s1, v1] = table[i];
                return s1 > s0 ? v0 + (v1 - v0) * (s - s0) / (s1 - s0) : v1;
            }
        return table.back().second;
    }
    return std::nan("");
}

namespace {

double simpson(const std::function<double(double)>& f, double a, double b, double fa, double fm, double fb, double whole, double tol, int depth)
{
    const double m = 0.5 * (a + b);
    const double lm = 0.5 * (a + m), rm = 0.5 * (m + b);
    const double flm = f(lm), frm = f(rm);
    const double left = (m - a) / 6.0 * (fa + 4.0 * flm + fm);
    const double right = (b - m) / 6.0 * (fm + 4.0 * frm + fb);
    if (depth <= 0 || std::abs(left + right - whole) <= 15.0 * tol)
        return left + right + (left + right - whole) / 15.0;
    return simpson(f, a, m, fa, flm, fm, left, tol / 2.0, depth - 1) + simpson(f, m, b, fm, frm, fb, right, tol / 2.0, depth - 1);
}

double integrate(const std::function<double(double)>& f, double a, double b)
{
    const double fa = f(a), fm = f(0.5 * (a + b)), fb = f(b);
    const double whole = (b - a) * (fa + 4.0 * fm + fb) / 6.0;
    const double scale = std::max({std::abs(fa), std::abs(fm), std::abs(fb), 1e-300});
    return simpson(f, a, b, fa, fm, fb, whole, 1e-13 * scale * (b - a), 40);
}

double integrate(const std::function<double(double)>& f)
{
    // Split at the table's knots (kinks) so that each piece is smooth.
    const double fa = f(0.0), fm = f(0.5), fb = f(1.0);
    const double whole = (fa + 4.0 * fm + fb) / 6.0;
    const double scale = std::max({std::abs(fa), std::abs(fm), std::abs(fb), 1e-300});
    return simpson(f, 0.0, 1.0, fa, fm, fb, whole, 1e-13 * scale, 40);
}

}  // namespace

namespace {

bool plain(const PropertyField& f)
{
    return f.measure != "distance";
}

// Whether the field needs the piecewise integration: a kind that may jump or kink.
bool piecewise(const PropertyField& f)
{
    return !plain(f) || f.kind == "steps" || f.kind == "combined";
}

// The integral of g(field) over s in [0, 1], piece by piece between the field's
// jumps and kinks, each end of a piece evaluated just inside it.
double integratePieces(const PropertyField& f, const std::function<double(double)>& g)
{
    std::vector<double> cuts{0.0, 1.0};
    for (double d : f.discontinuities())
        cuts.push_back(d);
    if (!plain(f))
        cuts.push_back(0.5);
    std::function<void(const PropertyField&)> knots = [&](const PropertyField& field) {
        if (field.kind == "table")
            for (const auto& [s, v] : field.table) {
                cuts.push_back(plain(f) ? s : 0.5 * s);
                if (!plain(f))
                    cuts.push_back(1.0 - 0.5 * s);
            }
        for (const auto& t : field.terms)
            knots(t);
    };
    knots(f);
    std::sort(cuts.begin(), cuts.end());
    double sum = 0.0;
    for (size_t i = 1; i < cuts.size(); ++i) {
        const double a = cuts[i - 1], b = cuts[i];
        if (b - a < 1e-12)
            continue;
        const double eps = 1e-9 * (b - a);
        sum += integrate([&](double s) { return g(f.at(std::clamp(s, a + eps, b - eps))); }, a, b);
    }
    return sum;
}

}  // namespace

double PropertyField::mean() const
{
    if (piecewise(*this))
        return integratePieces(*this, [](double v) { return v; });
    if (kind == "constant")
        return from;
    if (kind == "table") {
        double sum = 0.0;
        double prevS = 0.0, prevV = at(0.0);
        for (const auto& [s, v] : table) {
            if (s <= prevS)
                continue;
            sum += 0.5 * (prevV + v) * (s - prevS);
            prevS = s;
            prevV = v;
        }
        sum += prevV * (1.0 - prevS);
        return sum;
    }
    return integrate([this](double s) { return at(s); });
}

double PropertyField::harmonicMean() const
{
    if (piecewise(*this))
        return 1.0 / integratePieces(*this, [](double v) { return 1.0 / v; });
    if (kind == "constant")
        return from;
    if (kind == "table") {
        // Piecewise linear: the exact integral of 1/v on each piece.
        double sum = 0.0;
        double prevS = 0.0, prevV = at(0.0);
        auto piece = [](double s0, double v0, double s1, double v1) {
            if (std::abs(v1 - v0) <= 1e-14 * std::abs(v0))
                return (s1 - s0) / v0;
            return (s1 - s0) * std::log(v1 / v0) / (v1 - v0);
        };
        for (const auto& [s, v] : table) {
            if (s <= prevS)
                continue;
            sum += piece(prevS, prevV, s, v);
            prevS = s;
            prevV = v;
        }
        if (prevS < 1.0)
            sum += (1.0 - prevS) / prevV;
        return 1.0 / sum;
    }
    if (kind == "linear" && std::abs(to - from) > 1e-14 * std::abs(from))
        return (to - from) / std::log(to / from);  // the exact series combination of a linear profile
    return 1.0 / integrate([this](double s) { return 1.0 / at(s); });
}

namespace {

// The kinds whose extremes lie at the ends of the axis.
bool monotonic(const PropertyField& f)
{
    return plain(f) && (f.kind == "constant" || f.kind == "linear" || f.kind == "power-law" || f.kind == "exponential");
}

// The extremes of a field that need not be monotonic, on 1025 positions and at its jumps.
std::pair<double, double> sampledRange(const PropertyField& f)
{
    double lo = std::numeric_limits<double>::infinity(), hi = -lo;
    auto take = [&](double s) {
        const double v = f.at(s);
        lo = std::min(lo, v);
        hi = std::max(hi, v);
    };
    for (int i = 0; i <= 1024; ++i)
        take(i / 1024.0);
    for (double d : f.discontinuities()) {
        take(std::max(0.0, d - 1e-9));
        take(std::min(1.0, d + 1e-9));
    }
    return {lo, hi};
}

}  // namespace

double PropertyField::minimum() const
{
    if (!monotonic(*this) && !(kind == "table" && plain(*this)))
        return sampledRange(*this).first;
    double lo = std::numeric_limits<double>::infinity();
    if (kind == "table") {
        for (const auto& [s, v] : table)
            lo = std::min(lo, v);
        return lo;
    }
    return std::min(at(0.0), at(1.0));  // the analytic kinds are monotonic
}

double PropertyField::maximum() const
{
    if (!monotonic(*this) && !(kind == "table" && plain(*this)))
        return sampledRange(*this).second;
    double hi = -std::numeric_limits<double>::infinity();
    if (kind == "table") {
        for (const auto& [s, v] : table)
            hi = std::max(hi, v);
        return hi;
    }
    return std::max(at(0.0), at(1.0));
}

std::vector<double> PropertyField::discretize(int n) const
{
    std::vector<double> out;
    for (int i = 0; i < n; ++i)
        out.push_back(at((i + 0.5) / n));
    return out;
}

double PropertyField::discretizationError(int n) const
{
    auto series = [this](int m) {
        double sum = 0.0;
        for (double v : discretize(m))
            sum += 1.0 / (m * v);
        return 1.0 / sum;
    };
    const double a = series(n), b = series(2 * n);
    return std::abs(a - b) / std::abs(b);
}

std::vector<double> PropertyField::discontinuities() const
{
    std::vector<double> measured;
    if (kind == "steps")
        for (size_t i = 1; i < table.size(); ++i)
            if (table[i].second != table[i - 1].second)
                measured.push_back(table[i].first);
    if (kind == "combined")
        for (const auto& t : terms)
            for (double d : t.discontinuities())
                measured.push_back(d);
    std::vector<double> out;
    for (double d : measured) {
        if (measure == "distance") {
            // The measured coordinate d is reached at s = d / 2 and at s = 1 - d / 2.
            out.push_back(0.5 * d);
            if (d < 1.0)
                out.push_back(1.0 - 0.5 * d);
        } else {
            out.push_back(d);
        }
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

PropertyBounds propertyBounds(const std::string& property)
{
    PropertyBounds b;
    auto positive = [&](const std::string& why) {
        b.hasLower = true;
        b.lower = 0.0;
        b.reason = why;
    };
    if (property.rfind("fraction:", 0) == 0) {
        b.hasLower = b.hasUpper = b.lowerInclusive = b.upperInclusive = true;
        b.upper = 1.0;
        b.reason = "a volume fraction lies between 0 and 1";
    } else if (property == "microstructure.porosity") {
        b.hasLower = b.hasUpper = b.lowerInclusive = true;
        b.upper = 1.0;
        b.reason = "a porosity lies between 0 and 1, and a region that is all pore is not a material";
    } else if (property == "mechanical.density") {
        positive("mass is positive");
    } else if (property == "mechanical.youngsModulus" || property == "mechanical.shearModulus" || property == "mechanical.bulkModulus") {
        positive("a modulus that is not positive stores no or negative strain energy: the material is unstable");
    } else if (property == "mechanical.poissonsRatio") {
        b.hasLower = b.hasUpper = true;
        b.lower = -1.0;
        b.upper = 0.5;
        b.reason = "an isotropic solid is stable only for a Poisson's ratio between -1 and 0.5 (positive shear and bulk moduli)";
    } else if (property == "mechanical.lossFactor" || property == "electromagnetic.lossTangent") {
        b.hasLower = b.lowerInclusive = true;
        b.reason = "a passive material dissipates: its loss is not negative";
    } else if (property == "thermal.thermalConductivity" || property == "electromagnetic.conductivity") {
        b.hasLower = true;
        b.lowerInclusive = property == "electromagnetic.conductivity";
        b.reason = "a negative conductivity would drive a flow up its gradient (the second law)";
    } else if (property == "thermal.specificHeat") {
        positive("a heat capacity that is not positive is thermodynamically unstable");
    } else if (property == "electromagnetic.relativePermittivity" || property == "electromagnetic.relativePermeability") {
        positive("a static relative permittivity or permeability that is not positive stores negative field energy");
    }
    return b;
}

Status PropertyField::validate() const
{
    if (id.empty())
        return Status::failure("a property field needs an id");
    if (region.empty())
        return Status::failure("the field '" + id + "' names no region");
    if (property.empty())
        return Status::failure("the field '" + id + "' names no property");
    if (std::find(fieldKinds().begin(), fieldKinds().end(), kind) == fieldKinds().end())
        return Status::failure("the field '" + id + "' has an unknown kind '" + kind + "'");
    if (kind == "table") {
        if (table.size() < 2)
            return Status::failure("the tabulated field '" + id + "' needs at least two points");
        for (size_t i = 0; i < table.size(); ++i) {
            if (table[i].first < 0.0 || table[i].first > 1.0)
                return Status::failure("the field '" + id + "' has a position outside [0, 1]");
            if (i > 0 && table[i].first <= table[i - 1].first)
                return Status::failure("the field '" + id + "' has positions that do not increase");
            if (!std::isfinite(table[i].second))
                return Status::failure("the field '" + id + "' has a value that is not finite");
        }
    } else if (kind == "steps") {
        if (table.empty())
            return Status::failure("the layered field '" + id + "' needs at least one step");
        if (table.front().first != 0.0)
            return Status::failure("the first step of the layered field '" + id + "' starts at 0");
        for (size_t i = 0; i < table.size(); ++i) {
            if (table[i].first < 0.0 || table[i].first >= 1.0)
                return Status::failure("the field '" + id + "' has a step that starts outside [0, 1)");
            if (i > 0 && table[i].first <= table[i - 1].first)
                return Status::failure("the field '" + id + "' has steps that do not advance");
            if (!std::isfinite(table[i].second))
                return Status::failure("the field '" + id + "' has a value that is not finite");
        }
    } else if (kind == "polynomial") {
        if (coefficients.empty())
            return Status::failure("the polynomial field '" + id + "' needs its coefficients");
        for (double c : coefficients)
            if (!std::isfinite(c))
                return Status::failure("the field '" + id + "' has a coefficient that is not finite");
    } else if (kind == "expression") {
        auto parsed = optimization::Expression::parse(expression);
        if (!parsed)
            return Status::failure("the expression of the field '" + id + "' does not parse: " + parsed.message());
        for (const auto& name : parsed.value().names())
            if (name != "s")
                return Status::failure("the expression of the field '" + id + "' uses '" + name + "': a field function depends on s only");
        for (double s : {0.0, 0.25, 0.5, 0.75, 1.0})
            if (auto v = parsed.value().evaluate({{"s", s}}); !v)
                return Status::failure("the expression of the field '" + id + "' has no finite value at s = " + std::to_string(s) + ": " + v.message());
    } else if (kind == "combined") {
        if (combination != "sum" && combination != "product")
            return Status::failure("the combined field '" + id + "' is a sum or a product");
        if (terms.size() < 2)
            return Status::failure("the combined field '" + id + "' needs at least two terms");
        for (PropertyField term : terms) {
            // A term takes its region from the field it belongs to. Its own values are not
            // held to the property's range: only the combination is (below).
            term.region = region;
            term.property = "term of " + property;
            if (term.id.empty())
                term.id = id + " (term)";
            if (term.kind == "combined")
                return Status::failure("a term of the combined field '" + id + "' is itself combined: write the terms out");
            if (Status status = term.validate(); !status)
                return Status::failure("a term of '" + id + "': " + status.message());
        }
    } else if (!std::isfinite(from) || !std::isfinite(to)) {
        return Status::failure("the field '" + id + "' has values that are not finite");
    }
    if (measure != "position" && measure != "distance")
        return Status::failure("the field '" + id + "' measures the position along its axis or the distance from the nearest end, not '" + measure + "'");
    if (continuous) {
        const auto jumps = discontinuities();
        if (!jumps.empty())
            return Status::failure("the field '" + id + "' must be continuous, but it jumps at s = " + std::to_string(jumps.front()) + " (from " +
                                   std::to_string(at(std::max(0.0, jumps.front() - 1e-9))) + " to " + std::to_string(at(std::min(1.0, jumps.front() + 1e-9))) + ")");
    }
    // The physical range of the property, over the whole field.
    const PropertyBounds bounds = propertyBounds(property);
    if (bounds.hasLower || bounds.hasUpper) {
        const double lo = minimum(), hi = maximum();
        if (bounds.hasLower && (bounds.lowerInclusive ? lo < bounds.lower : lo <= bounds.lower))
            return Status::failure("the field '" + id + "' takes the value " + std::to_string(lo) + " for " + property + ": " + bounds.reason);
        if (bounds.hasUpper && (bounds.upperInclusive ? hi > bounds.upper : hi >= bounds.upper))
            return Status::failure("the field '" + id + "' takes the value " + std::to_string(hi) + " for " + property + ": " + bounds.reason);
    }
    if (kind == "exponential" && (from == 0.0 || from * to <= 0.0))
        return Status::failure("the exponential field '" + id + "' needs end values of one sign");
    if (kind == "power-law" && !(exponent > 0.0))
        return Status::failure("the power-law field '" + id + "' needs a positive exponent");
    if (realizable && process.empty())
        return Status::failure("the field '" + id + "' is marked realizable but names no process");
    return Status::success();
}

json PropertyField::toJson() const
{
    json j{{"id", id}, {"region", region}, {"property", property}, {"axis", axis}, {"kind", kind}, {"from", from}, {"to", to},
           {"exponent", exponent}, {"unit", unit}, {"realizable", realizable}, {"process", process}, {"provenance", provenance}, {"note", note}};
    json t = json::array();
    for (const auto& [s, v] : table)
        t.push_back(json::array({s, v}));
    j["table"] = t;
    // The further grading functions, written only when used.
    if (!coefficients.empty())
        j["coefficients"] = coefficients;
    if (!expression.empty())
        j["expression"] = expression;
    if (kind == "combined") {
        j["combination"] = combination;
        json ts = json::array();
        for (const auto& term : terms)
            ts.push_back(term.toJson());
        j["terms"] = ts;
    }
    if (measure != "position")
        j["measure"] = measure;
    if (continuous)
        j["continuous"] = true;
    return j;
}

Result<PropertyField> PropertyField::fromJson(const json& j)
{
    if (!j.is_object())
        return Result<PropertyField>::failure("a property field is an object");
    PropertyField f;
    f.id = j.value("id", std::string());
    f.region = j.value("region", std::string());
    f.property = j.value("property", std::string());
    f.axis = j.value("axis", std::string("stack"));
    f.kind = j.value("kind", std::string("linear"));
    f.from = j.value("from", 0.0);
    f.to = j.value("to", f.from);
    f.exponent = j.value("exponent", 1.0);
    f.unit = j.value("unit", std::string());
    f.realizable = j.value("realizable", false);
    f.process = j.value("process", std::string());
    f.provenance = j.value("provenance", std::string("unstated"));
    f.note = j.value("note", std::string());
    const json table = j.value("table", json::array());
    for (const json& p : table) {
        if (!p.is_array() || p.size() != 2 || !p[0].is_number() || !p[1].is_number())
            return Result<PropertyField>::failure("the field '" + f.id + "' has a table entry that is not [position, value]");
        f.table.emplace_back(p[0].get<double>(), p[1].get<double>());
    }
    const json coefficients = j.value("coefficients", json::array());
    for (const json& c : coefficients)
        if (c.is_number())
            f.coefficients.push_back(c.get<double>());
    f.expression = j.value("expression", std::string());
    f.combination = j.value("combination", std::string());
    f.measure = j.value("measure", std::string("position"));
    f.continuous = j.value("continuous", false);
    const json terms = j.value("terms", json::array());
    for (json term : terms) {
        if (!term.is_object())
            return Result<PropertyField>::failure("a term of the field '" + f.id + "' is not an object");
        // A term takes its region from the field it belongs to; only the combination is
        // held to the property's range.
        term["region"] = f.region;
        term["property"] = "term of " + f.property;
        if (!term.contains("id") || term["id"].get<std::string>().empty())
            term["id"] = f.id + "." + std::to_string(f.terms.size());
        auto parsed = PropertyField::fromJson(term);
        if (!parsed)
            return Result<PropertyField>::failure(parsed.message());
        f.terms.push_back(parsed.value());
    }
    if (Status s = f.validate(); !s)
        return Result<PropertyField>::failure(s.message());
    return f;
}

}  // namespace resonant::matter
