#include "optics/OpticalSource.h"

#include "optics/Sampling.h"

#include <cmath>
#include <limits>
#include <map>
#include <sstream>

namespace resonant::optics {

using nlohmann::json;

namespace {
constexpr double kPi = 3.14159265358979323846;

Vec3 vec(const json& j, const char* key, const Vec3& fallback)
{
    if (!j.contains(key))
        return fallback;
    const json& a = j.at(key);
    if (!a.is_array() || a.size() != 3)
        return Vec3::Constant(std::numeric_limits<double>::quiet_NaN());
    return Vec3(a[0].get<double>(), a[1].get<double>(), a[2].get<double>());
}

// FNV-1a: the same on every platform, unlike std::hash.
std::uint64_t fnv1a(const std::string& text)
{
    std::uint64_t h = 1469598103934665603ull;
    for (unsigned char c : text) {
        h ^= c;
        h *= 1099511628211ull;
    }
    return h;
}

json arr(const Vec3& v)
{
    return json::array({v.x(), v.y(), v.z()});
}

// The aperture's two in-plane axes: `up` made perpendicular to the normal.
void apertureAxes(const Vec3& normal, const Vec3& up, Vec3& u, Vec3& v)
{
    Vec3 w = up - normal * normal.dot(up);
    if (w.norm() < 1e-9)
        orthonormalBasis(normal, u, w);
    v = w.normalized();
    u = v.cross(normal).normalized();
}
}  // namespace

std::string toString(SourceKind kind)
{
    switch (kind) {
    case SourceKind::Directional: return "directional";
    case SourceKind::Sun: return "sun";
    case SourceKind::Point: return "point";
    case SourceKind::Extended: return "extended";
    case SourceKind::Spotlight: return "spotlight";
    case SourceKind::Led: return "led";
    case SourceKind::Laser: return "laser";
    }
    return "directional";
}

Status OpticalSource::validate() const
{
    if (!(power > 0) || !std::isfinite(power))
        return Status::failure("source '" + id + "': the power must be positive");
    if (!direction.allFinite() || direction.norm() < 1e-12)
        return Status::failure("source '" + id + "': the direction must be a non-zero vector");
    if (!position.allFinite() || !up.allFinite())
        return Status::failure("source '" + id + "': the position and up vector must be finite");
    const bool aperture = kind == SourceKind::Directional || kind == SourceKind::Sun || kind == SourceKind::Extended || kind == SourceKind::Led;
    if (aperture && kind != SourceKind::Led && (!(apertureWidth > 0) || (apertureShape == "rectangle" && !(apertureHeight > 0))))
        return Status::failure("source '" + id + "': the aperture needs a positive size");
    if (apertureShape != "rectangle" && apertureShape != "disc")
        return Status::failure("source '" + id + "': the aperture is a rectangle or a disc");
    if (kind == SourceKind::Directional && profile == "gaussian" && !(beamRadius > 0))
        return Status::failure("source '" + id + "': a Gaussian profile needs its 1/e^2 radius");
    if (kind == SourceKind::Directional && profile != "uniform" && profile != "gaussian")
        return Status::failure("source '" + id + "': the profile is uniform or gaussian");
    if (kind == SourceKind::Sun && !(angularRadius >= 0 && angularRadius < 0.5))
        return Status::failure("source '" + id + "': the sun's angular radius is between 0 and 0.5 rad");
    if ((kind == SourceKind::Point || kind == SourceKind::Spotlight) && !(halfAngle > 0 && halfAngle <= kPi))
        return Status::failure("source '" + id + "': the cone half-angle is in (0, pi]");
    if (!(exponent >= 0))
        return Status::failure("source '" + id + "': the cos^m exponent must be >= 0");
    if (kind == SourceKind::Laser && (!(waist > 0) || !(m2 >= 1.0) || !(divergence >= 0)))
        return Status::failure("source '" + id + "': a laser needs a positive waist, M^2 >= 1 and a divergence >= 0");
    return Status::success();
}

Ray OpticalSource::emit(std::uint64_t index, std::uint64_t count, std::uint64_t seed) const
{
    const std::uint64_t s = mix64(seed ^ mix64(fnv1a(id)));
    auto q = [&](std::uint32_t d) { return haltonUniform(s, index, d); };
    const Vec3 axis = direction.normalized();
    Vec3 u, v;
    apertureAxes(axis, up, u, v);
    Ray r;
    r.index = index;
    r.power = power / double(std::max<std::uint64_t>(count, 1));
    r.initialPower = r.power;
    r.wavelength = spectrum.sample(q(4));
    // A point of the aperture or emitter.
    auto aperturePoint = [&]() -> Vec3 {
        if (apertureShape == "disc") {
            double x, y;
            uniformDisc(q(0), q(1), x, y);
            return position + u * (0.5 * apertureWidth * x) + v * (0.5 * apertureWidth * y);
        }
        return position + u * ((q(0) - 0.5) * apertureWidth) + v * ((q(1) - 0.5) * apertureHeight);
    };
    switch (kind) {
    case SourceKind::Directional:
        if (profile == "gaussian") {
            double z1, z2;
            standardNormalPair(q(0), q(1), z1, z2);
            r.origin = position + u * (0.5 * beamRadius * z1) + v * (0.5 * beamRadius * z2);
        } else {
            r.origin = aperturePoint();
        }
        r.direction = axis;
        break;
    case SourceKind::Sun:
        r.origin = aperturePoint();
        r.direction = angularRadius > 0 ? uniformCone(axis, angularRadius, q(2), q(3)) : axis;
        break;
    case SourceKind::Point:
        r.origin = position;
        r.direction = uniformCone(axis, halfAngle, q(2), q(3));
        break;
    case SourceKind::Spotlight:
        r.origin = position;
        r.direction = cosinePowerCone(axis, exponent, halfAngle, q(2), q(3));
        break;
    case SourceKind::Extended:
        r.origin = aperturePoint();
        r.direction = cosinePowerCone(axis, exponent, kPi / 2, q(2), q(3));
        break;
    case SourceKind::Led: {
        double x, y;
        uniformDisc(q(0), q(1), x, y);
        r.origin = position + u * (0.5 * apertureWidth * x) + v * (0.5 * apertureWidth * y);
        r.direction = cosinePowerCone(axis, exponent, kPi / 2, q(2), q(3));
        break;
    }
    case SourceKind::Laser: {
        double z1, z2, a1, a2;
        standardNormalPair(q(0), q(1), z1, z2);
        standardNormalPair(q(2), q(3), a1, a2);
        const double theta = divergence > 0 ? divergence : m2 * r.wavelength / (kPi * waist);
        r.origin = position + u * (0.5 * waist * z1) + v * (0.5 * waist * z2);
        r.direction = (axis + u * (0.5 * theta * a1) + v * (0.5 * theta * a2)).normalized();
        break;
    }
    }
    r.initialDirection = r.direction;
    return r;
}

std::string OpticalSource::model() const
{
    std::ostringstream o;
    o << toString(kind) << " source of " << power << " W";
    switch (kind) {
    case SourceKind::Directional: o << ", collimated over a " << apertureShape << (profile == "gaussian" ? " with a Gaussian profile" : ""); break;
    case SourceKind::Sun: o << ", directions uniform over a disc of angular radius " << angularRadius * 1e3 << " mrad (no limb darkening)"; break;
    case SourceKind::Point: o << ", uniform in a cone of half-angle " << halfAngle * 180 / kPi << " deg"; break;
    case SourceKind::Spotlight: o << ", cos^" << exponent << " in a cone of half-angle " << halfAngle * 180 / kPi << " deg"; break;
    case SourceKind::Extended: o << ", an emitting " << apertureShape << " with cos^" << exponent << " emission"; break;
    case SourceKind::Led: o << ", an emitting disc of " << apertureWidth * 1e3 << " mm with cos^" << exponent << " emission"; break;
    case SourceKind::Laser: o << ", a Gaussian beam as incoherent rays (waist " << waist * 1e3 << " mm, M^2 " << m2 << "); coherence not modelled"; break;
    }
    o << "; spectrum " << spectrum.kind();
    return o.str();
}

json OpticalSource::toJson() const
{
    json j = {{"id", id},
              {"name", name},
              {"kind", toString(kind)},
              {"power", power},
              {"spectrum", spectrum.toJson()},
              {"position", arr(position)},
              {"direction", arr(direction)},
              {"up", arr(up)}};
    switch (kind) {
    case SourceKind::Directional:
        j["aperture"] = {{"shape", apertureShape}, {"width", apertureWidth}, {"height", apertureHeight}};
        j["profile"] = profile;
        if (profile == "gaussian")
            j["beamRadius"] = beamRadius;
        break;
    case SourceKind::Sun:
        j["aperture"] = {{"shape", apertureShape}, {"width", apertureWidth}, {"height", apertureHeight}};
        j["angularRadius"] = angularRadius;
        break;
    case SourceKind::Point: j["halfAngle"] = halfAngle; break;
    case SourceKind::Spotlight:
        j["halfAngle"] = halfAngle;
        j["exponent"] = exponent;
        break;
    case SourceKind::Extended:
        j["aperture"] = {{"shape", apertureShape}, {"width", apertureWidth}, {"height", apertureHeight}};
        j["exponent"] = exponent;
        break;
    case SourceKind::Led:
        j["emitterDiameter"] = apertureWidth;
        j["exponent"] = exponent;
        break;
    case SourceKind::Laser:
        j["waist"] = waist;
        j["m2"] = m2;
        if (divergence > 0)
            j["divergence"] = divergence;
        break;
    }
    return j;
}

Result<OpticalSource> OpticalSource::fromJson(const json& j)
{
    using R = Result<OpticalSource>;
    if (!j.is_object())
        return R::failure("a source is an object");
    OpticalSource s;
    s.id = j.value("id", std::string("source"));
    s.name = j.value("name", s.id);
    const std::string kind = j.value("kind", std::string("directional"));
    const std::map<std::string, SourceKind> kinds = {{"directional", SourceKind::Directional}, {"sun", SourceKind::Sun},
                                                     {"point", SourceKind::Point},             {"extended", SourceKind::Extended},
                                                     {"spotlight", SourceKind::Spotlight},     {"led", SourceKind::Led},
                                                     {"laser", SourceKind::Laser}};
    const auto k = kinds.find(kind);
    if (k == kinds.end())
        return R::failure("unknown source kind '" + kind + "' (directional, sun, point, extended, spotlight, led, laser)");
    s.kind = k->second;
    s.power = j.value("power", 1.0);
    if (j.contains("spectrum")) {
        auto sp = Spectrum::fromJson(j.at("spectrum"));
        if (!sp)
            return R::failure("source '" + s.id + "': " + sp.message());
        s.spectrum = sp.take();
    } else if (s.kind == SourceKind::Led) {
        s.spectrum = Spectrum::whiteLed();
    } else if (s.kind == SourceKind::Laser) {
        s.spectrum = Spectrum::monochromatic(532e-9);
    }
    s.position = vec(j, "position", s.position);
    s.direction = vec(j, "direction", s.direction);
    s.up = vec(j, "up", s.up);
    if (j.contains("aperture")) {
        const json& a = j.at("aperture");
        s.apertureShape = a.value("shape", std::string("rectangle"));
        s.apertureWidth = a.value("width", a.value("diameter", s.apertureWidth));
        s.apertureHeight = a.value("height", s.apertureWidth);
    }
    s.profile = j.value("profile", s.profile);
    s.beamRadius = j.value("beamRadius", s.beamRadius);
    s.angularRadius = j.value("angularRadius", s.angularRadius);
    s.halfAngle = j.value("halfAngle", s.kind == SourceKind::Spotlight ? 0.5 : s.halfAngle);
    s.exponent = j.value("exponent", s.exponent);
    if (s.kind == SourceKind::Led) {
        s.apertureShape = "disc";
        s.apertureWidth = j.value("emitterDiameter", 1e-3);
    }
    s.waist = j.value("waist", s.waist);
    s.m2 = j.value("m2", s.m2);
    s.divergence = j.value("divergence", s.divergence);
    if (Status ok = s.validate(); !ok)
        return R::failure(ok.message());
    s.direction.normalize();
    return s;
}

}  // namespace resonant::optics
