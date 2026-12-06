#include "fabrication/FabricationGeometry.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

namespace resonant::fabrication {

using nlohmann::json;

namespace {

constexpr double kInf = std::numeric_limits<double>::infinity();

std::string length(double m)
{
    char b[48];
    const double a = std::abs(m);
    if (a > 0 && a < 1e-3)
        std::snprintf(b, sizeof b, "%.3g µm", m * 1e6);
    else
        std::snprintf(b, sizeof b, "%.3g mm", m * 1e3);
    return b;
}

std::string volume(double m3)
{
    char b[48];
    std::snprintf(b, sizeof b, "%.3g mL", m3 * 1e6);
    return b;
}

// Where a face of the plate goes in a solid: x scaled, y and z scaled and (flip) turned over
// about the x axis, z offset.
struct Placement {
    double k = 1.0;
    bool flip = false;
    double offset = 0.0;

    Vec3 apply(double x, double y, double z) const
    {
        return flip ? Vec3(k * x, -k * y, -k * z + offset) : Vec3(k * x, k * y, k * z + offset);
    }
    void plate(double X, double Y, double& x, double& y) const
    {
        x = X / k;
        y = flip ? -Y / k : Y / k;
    }
    void matrix(double m[4][4]) const
    {
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 4; ++c)
                m[r][c] = 0.0;
        m[0][0] = k;
        m[1][1] = flip ? -k : k;
        m[2][2] = flip ? -k : k;
        m[2][3] = offset;
        m[3][3] = 1.0;
    }
};

// Vertical probes through a solid's surface: the heights where the line through (X, Y) meets
// its triangles (vertical triangles are skipped: a probe runs along them).
class Prober {
public:
    explicit Prober(const NamedSolid& s) : s_(s)
    {
        lo_ = Vec3::Constant(kInf);
        hi_ = -lo_;
        for (const Vec3& p : s.positions) {
            lo_ = lo_.cwiseMin(p);
            hi_ = hi_.cwiseMax(p);
        }
        const double n = std::max<double>(1.0, double(s.triangles.size()) / 4.0);
        const double sx = std::max(hi_.x() - lo_.x(), 1e-12), sy = std::max(hi_.y() - lo_.y(), 1e-12);
        cell_ = std::sqrt(sx * sy / n);
        nx_ = std::clamp(int(std::ceil(sx / cell_)), 1, 4096);
        ny_ = std::clamp(int(std::ceil(sy / cell_)), 1, 4096);
        bins_.assign(std::size_t(nx_) * std::size_t(ny_), {});
        for (std::uint32_t t = 0; t < s.triangles.size(); ++t) {
            const Vec3 &a = s.positions[s.triangles[t][0]], &b = s.positions[s.triangles[t][1]], &c = s.positions[s.triangles[t][2]];
            const double area = std::abs((b.x() - a.x()) * (c.y() - a.y()) - (c.x() - a.x()) * (b.y() - a.y()));
            if (area <= 1e-24)
                continue;
            const int i0 = binX(std::min({a.x(), b.x(), c.x()})), i1 = binX(std::max({a.x(), b.x(), c.x()}));
            const int j0 = binY(std::min({a.y(), b.y(), c.y()})), j1 = binY(std::max({a.y(), b.y(), c.y()}));
            for (int j = j0; j <= j1; ++j)
                for (int i = i0; i <= i1; ++i)
                    bins_[std::size_t(j) * std::size_t(nx_) + std::size_t(i)].push_back(t);
        }
    }

    void heights(double X, double Y, std::vector<double>& out) const
    {
        out.clear();
        if (X < lo_.x() - 1e-9 || X > hi_.x() + 1e-9 || Y < lo_.y() - 1e-9 || Y > hi_.y() + 1e-9)
            return;
        for (std::uint32_t t : bins_[std::size_t(binY(Y)) * std::size_t(nx_) + std::size_t(binX(X))]) {
            const Vec3 &a = s_.positions[s_.triangles[t][0]], &b = s_.positions[s_.triangles[t][1]], &c = s_.positions[s_.triangles[t][2]];
            const double v0x = b.x() - a.x(), v0y = b.y() - a.y(), v1x = c.x() - a.x(), v1y = c.y() - a.y();
            const double px = X - a.x(), py = Y - a.y();
            const double d = v0x * v1y - v1x * v0y;
            const double u = (px * v1y - v1x * py) / d, v = (v0x * py - px * v0y) / d;
            constexpr double eps = 1e-9;
            if (u < -eps || v < -eps || u + v > 1.0 + eps)
                continue;
            out.push_back(a.z() + u * (b.z() - a.z()) + v * (c.z() - a.z()));
        }
    }

private:
    int binX(double x) const { return std::clamp(int((x - lo_.x()) / cell_), 0, nx_ - 1); }
    int binY(double y) const { return std::clamp(int((y - lo_.y()) / cell_), 0, ny_ - 1); }

    const NamedSolid& s_;
    Vec3 lo_, hi_;
    double cell_ = 1.0;
    int nx_ = 1, ny_ = 1;
    std::vector<std::vector<std::uint32_t>> bins_;
};

// Measures a solid against one face of the plate placed by `pl`.
SurfaceTrace traceFace(const NamedSolid& solid, const PlateOptic& optic, const std::string& face, const Placement& pl,
                       const std::string& placement, int subdivisions, double tolerance)
{
    SurfaceTrace tr;
    tr.face = face;
    tr.placement = placement;
    tr.tolerance = tolerance;
    pl.matrix(tr.transform);
    const PlateFace& f = face == "front" ? optic.front : optic.back;
    const auto z = [&](double x, double y) { return face == "front" ? optic.top(x, y) : optic.bottom(x, y); };
    const Prober probe(solid);
    std::vector<double> hits;
    const auto deviation = [&](double x, double y, bool& found) {
        const Vec3 p = pl.apply(x, y, z(x, y));
        probe.heights(p.x(), p.y(), hits);
        found = !hits.empty();
        double best = kInf;
        for (double hz : hits)
            best = std::min(best, std::abs(hz - p.z()));
        return best;
    };
    const double w = optic.width, h = optic.height;
    for (int j = 0; j < f.ny; ++j)
        for (int i = 0; i < f.nx; ++i) {
            const double x = -0.5 * w + w * double(i) / double(f.nx - 1), y = -0.5 * h + h * double(j) / double(f.ny - 1);
            bool found = false;
            const double d = deviation(x, y, found);
            ++tr.nodes;
            if (found) {
                ++tr.nodesFound;
                tr.nodeDeviation = std::max(tr.nodeDeviation, d);
            }
        }
    // Between the samples: inside each mesh cell (the design's cells, subdivided).
    const int cx = (f.nx - 1) * subdivisions, cy = (f.ny - 1) * subdivisions;
    const bool fine = double(cx) * double(cy) * 5.0 <= 600000.0;
    static const double fractions[5][2] = {{0.5, 0.5}, {0.25, 0.25}, {0.75, 0.25}, {0.25, 0.75}, {0.75, 0.75}};
    const int perCell = fine ? 5 : 1;
    const int stride = fine ? 1 : std::max(1, int(std::ceil(std::sqrt(double(cx) * double(cy) / 600000.0))));
    for (int j = 0; j < cy; j += stride)
        for (int i = 0; i < cx; i += stride)
            for (int s = 0; s < perCell; ++s) {
                const double x = -0.5 * w + w * (double(i) + fractions[s][0]) / double(cx);
                const double y = -0.5 * h + h * (double(j) + fractions[s][1]) / double(cy);
                bool found = false;
                const double d = deviation(x, y, found);
                ++tr.samples;
                if (found) {
                    ++tr.samplesFound;
                    tr.samplingDeviation = std::max(tr.samplingDeviation, d);
                }
            }
    return tr;
}

// The steepest slope of a face between its design samples (rad).
double steepest(const PlateOptic& optic, const PlateFace& f, bool front)
{
    const auto z = [&](double x, double y) { return front ? optic.top(x, y) : optic.bottom(x, y); };
    const double dx = optic.width / (f.nx - 1), dy = optic.height / (f.ny - 1);
    double worst = 0;
    for (int j = 0; j + 1 < f.ny; ++j)
        for (int i = 0; i + 1 < f.nx; ++i) {
            const double x = -0.5 * optic.width + dx * i, y = -0.5 * optic.height + dy * j;
            const double gx = (z(x + dx, y) - z(x, y)) / dx, gy = (z(x, y + dy) - z(x, y)) / dy;
            worst = std::max(worst, std::atan(std::hypot(gx, gy)));
        }
    return worst;
}

std::string degrees(double rad)
{
    char b[32];
    std::snprintf(b, sizeof b, "%.0f°", rad * 180.0 / 3.14159265358979323846);
    return b;
}

}  // namespace

// ---- the optic and the options

Status PlateOptic::validate() const
{
    if (!(std::isfinite(width) && width > 0 && std::isfinite(height) && height > 0 && std::isfinite(thickness) && thickness > 0))
        return Status::failure("the optic needs a positive width, height and thickness");
    for (const PlateFace* f : {&front, &back})
        if (f->nx < 2 || f->ny < 2 || f->nx > 4097 || f->ny > 4097)
            return Status::failure("each face needs 2 to 4097 samples each way");
    for (const PlateFace* f : {&front, &back})
        for (int j = 0; j < f->ny; ++j)
            for (int i = 0; i < f->nx; ++i) {
                const double x = -0.5 * width + width * double(i) / double(f->nx - 1);
                const double y = -0.5 * height + height * double(j) / double(f->ny - 1);
                const double t = top(x, y), b = bottom(x, y);
                if (!std::isfinite(t) || !std::isfinite(b))
                    return Status::failure("a face's height is not finite");
                if (!(t > b))
                    return Status::failure("the optic's faces meet or cross: it has no thickness at (" + length(x) + ", " + length(y) + ")");
            }
    return Status::success();
}

const std::vector<std::string>& fabricationWorkflowIds()
{
    static const std::vector<std::string> v = {"negative-mold", "positive-master"};
    return v;
}

Status FabricationOptions::validate() const
{
    if (std::find(fabricationWorkflowIds().begin(), fabricationWorkflowIds().end(), workflow) == fabricationWorkflowIds().end())
        return Status::failure("workflow: negative-mold or positive-master");
    if (subdivisions < 1 || subdivisions > 8)
        return Status::failure("subdivisions: a whole number from 1 to 8");
    if (!(shrinkage >= 0.0 && shrinkage <= 0.1))
        return Status::failure("shrinkage: from 0 to 0.1");
    const std::pair<const char*, double> lengths[] = {
        {"moldBase", moldBase},           {"moldWall", moldWall},         {"channelWidth", channelWidth},
        {"channelDepth", channelDepth},   {"postSize", postSize},         {"postHeight", postHeight},
        {"supportMargin", supportMargin}, {"supportThickness", supportThickness}, {"keySize", keySize},
        {"keyHeight", keyHeight},         {"boxClearance", boxClearance}, {"boxWall", boxWall},
        {"boxFloor", boxFloor},           {"boxCover", boxCover},         {"partingThickness", partingThickness},
        {"minimumWall", minimumWall},     {"minimumFeature", minimumFeature}, {"surfaceTolerance", surfaceTolerance}};
    for (const auto& [name, v] : lengths)
        if (!(std::isfinite(v) && v > 0.0 && v <= 1.0))
            return Status::failure(std::string(name) + ": a length more than 0 and at most 1 m");
    if (!(maxDemoldSlope > 0.0 && maxDemoldSlope <= 1.5707963267948966))
        return Status::failure("maxDemoldSlope: more than 0 and at most 90 degrees (in radians)");
    if (maxTriangles < 1000)
        return Status::failure("maxTriangles: at least 1000");
    return Status::success();
}

json FabricationOptions::toJson() const
{
    return {{"workflow", workflow},
            {"subdivisions", subdivisions},
            {"shrinkage", shrinkage},
            {"moldBase", moldBase},
            {"moldWall", moldWall},
            {"overflowChannels", overflowChannels},
            {"channelWidth", channelWidth},
            {"channelDepth", channelDepth},
            {"coverPosts", coverPosts},
            {"postSize", postSize},
            {"postHeight", postHeight},
            {"supportBase", supportBase},
            {"supportMargin", supportMargin},
            {"supportThickness", supportThickness},
            {"registrationKeys", registrationKeys},
            {"keySize", keySize},
            {"keyHeight", keyHeight},
            {"moldBox", moldBox},
            {"boxClearance", boxClearance},
            {"boxWall", boxWall},
            {"boxFloor", boxFloor},
            {"boxCover", boxCover},
            {"partingThickness", partingThickness},
            {"minimumWall", minimumWall},
            {"minimumFeature", minimumFeature},
            {"surfaceTolerance", surfaceTolerance},
            {"maxDemoldSlope", maxDemoldSlope},
            {"maxTriangles", maxTriangles},
            {"checkSelfIntersections", checkSelfIntersections}};
}

Result<FabricationOptions> FabricationOptions::fromJson(const json& j, const FabricationOptions& base)
{
    using R = Result<FabricationOptions>;
    if (!j.is_object())
        return R::failure("fabrication options must be an object");
    FabricationOptions o = base;
    const json known = base.toJson();
    for (const auto& [key, value] : j.items()) {
        if (!known.contains(key))
            return R::failure("unknown fabrication option '" + key + "'");
        const json& like = known[key];
        if (like.is_string() && !value.is_string())
            return R::failure(key + ": a string");
        if (like.is_boolean() && !value.is_boolean())
            return R::failure(key + ": true or false");
        if (like.is_number_integer() && !value.is_number_integer())
            return R::failure(key + ": a whole number");
        if (like.is_number() && !value.is_number())
            return R::failure(key + ": a number");
        if (key == "maxTriangles" && value.get<std::int64_t>() < 0)
            return R::failure(key + ": a whole number of at least 1000");
    }
    const auto num = [&](const char* k, double& v) {
        if (j.contains(k))
            v = j[k].get<double>();
    };
    const auto flag = [&](const char* k, bool& v) {
        if (j.contains(k))
            v = j[k].get<bool>();
    };
    if (j.contains("workflow"))
        o.workflow = j["workflow"].get<std::string>();
    if (j.contains("subdivisions"))
        o.subdivisions = j["subdivisions"].get<int>();
    if (j.contains("maxTriangles"))
        o.maxTriangles = j["maxTriangles"].get<std::size_t>();
    num("shrinkage", o.shrinkage);
    num("moldBase", o.moldBase);
    num("moldWall", o.moldWall);
    flag("overflowChannels", o.overflowChannels);
    num("channelWidth", o.channelWidth);
    num("channelDepth", o.channelDepth);
    flag("coverPosts", o.coverPosts);
    num("postSize", o.postSize);
    num("postHeight", o.postHeight);
    flag("supportBase", o.supportBase);
    num("supportMargin", o.supportMargin);
    num("supportThickness", o.supportThickness);
    flag("registrationKeys", o.registrationKeys);
    num("keySize", o.keySize);
    num("keyHeight", o.keyHeight);
    flag("moldBox", o.moldBox);
    num("boxClearance", o.boxClearance);
    num("boxWall", o.boxWall);
    num("boxFloor", o.boxFloor);
    num("boxCover", o.boxCover);
    num("partingThickness", o.partingThickness);
    num("minimumWall", o.minimumWall);
    num("minimumFeature", o.minimumFeature);
    num("surfaceTolerance", o.surfaceTolerance);
    num("maxDemoldSlope", o.maxDemoldSlope);
    flag("checkSelfIntersections", o.checkSelfIntersections);
    if (Status s = o.validate(); !s)
        return R::failure(s.message());
    return o;
}

// ---- results

bool SurfaceTrace::withinTolerance() const
{
    return nodesFound == nodes && samplesFound == samples && nodeDeviation <= 1e-9 && samplingDeviation <= tolerance;
}

json SurfaceTrace::toJson() const
{
    json m = json::array();
    for (const auto& row : transform)
        m.push_back({row[0], row[1], row[2], row[3]});
    return {{"face", face},
            {"placement", placement},
            {"transform", m},
            {"designSamples", nodes},
            {"designSamplesFound", nodesFound},
            {"maxDeviationAtSamples", nodeDeviation},
            {"probesBetweenSamples", samples},
            {"probesFound", samplesFound},
            {"maxDeviationBetweenSamples", samplingDeviation},
            {"tolerance", tolerance},
            {"withinTolerance", withinTolerance()}};
}

json DerivedSolid::toJson() const
{
    json surfacesJson = json::array();
    for (const auto& s : surfaces)
        surfacesJson.push_back(s.toJson());
    return {{"role", role}, {"label", label}, {"name", solid.name}, {"description", solid.description}, {"mesh", mesh.toJson()},
            {"opticalSurfaces", surfacesJson}};
}

bool FabricationResult::geometryValid() const
{
    for (const auto& s : solids)
        if (!s.mesh.valid())
            return false;
    return !solids.empty();
}

const DerivedSolid* FabricationResult::find(const std::string& role) const
{
    for (const auto& s : solids)
        if (s.role == role)
            return &s;
    return nullptr;
}

json FabricationResult::report(const PlateOptic& optic, const FabricationOptions& options, const std::string& createdUtc) const
{
    json solidsJson = json::array();
    for (const auto& s : solids)
        solidsJson.push_back(s.toJson());
    return {{"format", "resonant.fabrication-report"},
            {"version", 1},
            {"createdUtc", createdUtc},
            {"workflow", workflow},
            {"scale", scale},
            {"optic",
             {{"name", optic.name},
              {"width", optic.width},
              {"height", optic.height},
              {"thickness", optic.thickness},
              {"front", {{"shaped", !optic.front.flat}, {"samples", {optic.front.nx, optic.front.ny}}}},
              {"back", {{"shaped", !optic.back.flat}, {"samples", {optic.back.nx, optic.back.ny}}}},
              {"source", optic.source}}},
            {"options", options.toJson()},
            {"units", {{"model", "m"}, {"files", "mm in STL, OBJ, PLY and 3MF; STEP declares metres"}}},
            {"solids", solidsJson},
            {"steps", steps},
            {"intendedChanges", intendedChanges},
            {"geometryWarnings", geometryWarnings},
            {"surfaceWarnings", surfaceWarnings},
            {"notes", notes},
            {"figures", figures},
            {"geometryValid", geometryValid()},
            {"statement", "The optical design is authoritative: every solid is derived from it. Geometric validity (closed, manifold, "
                          "no self-intersection) is not optical quality: see surfaceWarnings."}};
}

// ---- generation

Result<FabricationResult> generateFabrication(const PlateOptic& optic, const FabricationOptions& o)
{
    using R = Result<FabricationResult>;
    if (Status s = optic.validate(); !s)
        return R::failure(s.message());
    if (Status s = o.validate(); !s)
        return R::failure(s.message());
    const bool frontShaped = !optic.front.flat, backShaped = !optic.back.flat;
    if (o.workflow == "negative-mold" && frontShaped && backShaped)
        return R::failure("both faces of the optic are shaped: a direct negative mold would need two parts with the optic between them, "
                          "which this version does not make; choose the positive-master workflow");

    FabricationResult r;
    r.workflow = o.workflow;
    r.scale = 1.0 / (1.0 - o.shrinkage);
    const double k = r.scale, w = optic.width, h = optic.height;
    const int sub = o.subdivisions;
    ValidationOptions vo;
    vo.selfIntersections = o.checkSelfIntersections;
    const auto lines = [&](const PlateFace& f, double scale, std::vector<double>& xs, std::vector<double>& ys) {
        xs = evenLines(-0.5 * w * scale, 0.5 * w * scale, (f.nx - 1) * sub);
        ys = evenLines(-0.5 * h * scale, 0.5 * h * scale, (f.ny - 1) * sub);
    };
    const auto add = [&](DerivedSolid d) {
        d.mesh = validateSolid(d.solid, vo);
        r.solids.push_back(std::move(d));
    };
    if (o.shrinkage > 0)
        r.intendedChanges.push_back("Shrinkage allowance: the mold and the master are " + std::to_string(k).substr(0, 6) +
                                    " times the optic in every direction, so a material that shrinks by " +
                                    std::to_string(o.shrinkage * 100).substr(0, 4) + " % gives the designed optic.");

    // The optic itself, standing on its lowest point.
    double opticVolume = 0;
    {
        std::vector<double> txs, tys, bxs, bys;
        lines(optic.front, 1.0, txs, tys);
        lines(optic.back, 1.0, bxs, bys);
        double lowest = kInf;
        for (double y : bys)
            for (double x : bxs)
                lowest = std::min(lowest, optic.bottom(x, y));
        const Placement pl{1.0, false, -lowest};
        auto slab = buildSlab({txs, tys, [&](double x, double y) { return optic.top(x, y) - lowest; }},
                              {bxs, bys, [&](double x, double y) { return optic.bottom(x, y) - lowest; }}, optic.name,
                              "The optic, derived from the optical design");
        if (!slab)
            return R::failure(slab.message());
        DerivedSolid d;
        d.role = "optic";
        d.label = "The optic";
        d.solid = slab.take();
        d.surfaces.push_back(traceFace(d.solid, optic, "front", pl, "the front face on top, the back face's lowest point at z = 0", sub,
                                       o.surfaceTolerance));
        d.surfaces.push_back(traceFace(d.solid, optic, "back", pl, "the back face underneath", sub, o.surfaceTolerance));
        add(std::move(d));
        opticVolume = r.solids.back().mesh.volume;
        r.figures["opticVolume"] = opticVolume;
    }

    if (o.workflow == "negative-mold") {
        const bool flip = frontShaped;  // the shaped face faces down, onto the cavity floor
        const PlateFace& floorFace = flip ? optic.front : optic.back;
        const std::string floorName = flip ? "front" : "back", freeName = flip ? "back" : "front";
        const auto floorZ = [&](double x, double y) { return flip ? optic.top(x, y) : optic.bottom(x, y); };
        const double freeZ = flip ? optic.bottom(0, 0) : optic.top(0, 0);
        Placement pl{k, flip, 0.0};
        std::vector<double> cxs, cys;
        lines(floorFace, k, cxs, cys);
        double lowest = kInf;
        for (double Y : cys)
            for (double X : cxs) {
                double x, y;
                pl.plate(X, Y, x, y);
                lowest = std::min(lowest, pl.apply(x, y, floorZ(x, y)).z());
            }
        pl.offset = o.moldBase - lowest;
        const double fill = pl.apply(0, 0, freeZ).z();
        const auto floorAt = [&, pl](double X, double Y) {
            double x, y;
            pl.plate(X, Y, x, y);
            return pl.apply(x, y, floorZ(x, y)).z();
        };
        const double hw = 0.5 * k * w, hh = 0.5 * k * h;
        const double rimX = hw + o.moldWall, rimY = hh + o.moldWall;
        const double outX = rimX + (o.coverPosts ? o.postSize : 0.0), outY = rimY + (o.coverPosts ? o.postSize : 0.0);
        const double cw = std::min(o.channelWidth, 0.8 * 2.0 * hh);
        double channelDepth = o.channelDepth;
        if (o.overflowChannels) {
            double edge = kInf;
            for (double Y : cys)
                if (std::abs(Y) <= 0.5 * cw + 1e-12)
                    for (double X : {-hw, hw})
                        edge = std::min(edge, fill - floorAt(X, Y));
            for (double Y : {-0.5 * cw, 0.5 * cw})
                for (double X : {-hw, hw})
                    edge = std::min(edge, fill - floorAt(X, Y));
            if (channelDepth > 0.5 * edge) {
                channelDepth = 0.5 * edge;
                r.notes.push_back("The overflow channels are " + length(channelDepth) + " deep, half the cavity's depth at its edge, instead of " +
                                  length(o.channelDepth) + ".");
            }
        }
        ReliefGrid g;
        g.xs = cxs;
        g.ys = cys;
        for (double v : {-rimX, rimX, -outX, outX})
            g.xs.push_back(v);
        for (double v : {-rimY, rimY, -outY, outY})
            g.ys.push_back(v);
        if (o.overflowChannels) {
            g.ys.push_back(-0.5 * cw);
            g.ys.push_back(0.5 * cw);
        }
        g.xs = mergeLines(g.xs);
        g.ys = mergeLines(g.ys);
        g.base = 0.0;
        g.fill(ReliefGrid::Cell::Flat, fill);
        g.surface = floorAt;
        for (int j = 0; j < g.ny(); ++j)
            for (int i = 0; i < g.nx(); ++i) {
                const double x = g.centerX(i), y = g.centerY(j);
                if (std::abs(x) < hw && std::abs(y) < hh)
                    g.set(i, j, ReliefGrid::Cell::Surface);
                else if (o.overflowChannels && std::abs(y) < 0.5 * cw)
                    g.set(i, j, ReliefGrid::Cell::Flat, fill - channelDepth);
                else if (o.coverPosts && std::abs(x) > rimX && std::abs(y) > rimY)
                    g.set(i, j, ReliefGrid::Cell::Flat, fill + o.postHeight);
            }
        auto mold = buildRelief(g, optic.name + "-mold", "Direct negative mold (open, one part) for " + optic.name);
        if (!mold)
            return R::failure(mold.message());
        DerivedSolid d;
        d.role = "mold";
        d.label = "The mold";
        d.solid = mold.take();
        d.surfaces.push_back(traceFace(d.solid, optic, floorName, pl,
                                       "the cavity floor: the optic's " + floorName + " face" + (flip ? ", turned to face down" : "") +
                                           "; its " + freeName + " face is the resin's surface at the fill level",
                                       sub, o.surfaceTolerance));
        add(std::move(d));

        r.figures["fillLevel"] = fill;
        r.figures["moldSize"] = {2 * outX, 2 * outY, fill + (o.coverPosts ? o.postHeight : 0.0)};
        r.figures["coverPlate"] = {2 * rimX, 2 * rimY};
        r.figures["resinVolume"] = opticVolume * k * k * k;
        r.steps.push_back("Generated the mold cavity: the optic's " + floorName + " face" + (flip ? ", turned to face down," : "") +
                          " is the cavity floor; its flat " + freeName + " face is the resin's surface at the fill level, " + length(fill) +
                          " above the mold's underside.");
        std::string structure = "Added the mold structure: a base " + length(o.moldBase) + " thick under the deepest point, a rim " +
                                length(o.moldWall) + " wide at the fill level";
        if (o.overflowChannels)
            structure += ", two overflow channels " + length(cw) + " wide and " + length(channelDepth) + " deep through the rim";
        if (o.coverPosts)
            structure += ", four corner posts " + length(o.postSize) + " square and " + length(o.postHeight) +
                         " high that locate a cover plate of " + length(2 * rimX) + " x " + length(2 * rimY);
        r.steps.push_back(structure + ".");
        r.steps.push_back("Validated the mold mesh (closure, orientation, self-intersections) and measured its cavity floor against the design.");
        r.steps.push_back("Ready to export the printable mold.");
        r.notes.push_back("Pour about " + volume(opticVolume * k * k * k) + " of resin into the cavity, slightly overfilled, then lower a flat " +
                          "glass or acrylic cover plate onto the rim" + (o.coverPosts ? " between the corner posts" : "") +
                          ": it forms the optic's flat face, and the excess leaves through the overflow channels.");
        r.notes.push_back("The cavity's side walls are vertical (no draft): a flexible mold, or a printed mold you can break away, releases "
                          "them; a rigid reusable mold needs a draft, which LumaForge does not add because it would change the optic's edge.");
        if (o.moldBase < o.minimumWall)
            r.geometryWarnings.push_back("The mold's base under the cavity's deepest point is " + length(o.moldBase) + ", thinner than the minimum wall of " +
                                         length(o.minimumWall) + ".");
        if (o.moldWall < o.minimumWall)
            r.geometryWarnings.push_back("The rim is " + length(o.moldWall) + " wide, thinner than the minimum wall of " + length(o.minimumWall) + ".");
        if (o.overflowChannels && cw < o.minimumFeature)
            r.geometryWarnings.push_back("The overflow channels are " + length(cw) + " wide, below the smallest feature of " + length(o.minimumFeature) +
                                         ": they may close up when printed.");
        if (o.coverPosts && o.postSize < o.minimumFeature)
            r.geometryWarnings.push_back("The corner posts are " + length(o.postSize) + " square, below the smallest feature of " +
                                         length(o.minimumFeature) + ".");
        const double slope = steepest(optic, floorFace, flip);
        if (slope > o.maxDemoldSlope)
            r.geometryWarnings.push_back("The cavity floor is as steep as " + degrees(slope) + " (more than " + degrees(o.maxDemoldSlope) +
                                         "): the cast optic may not release from a rigid mold, and air may be trapped there.");
        r.surfaceWarnings.push_back("The cavity floor forms the optic's " + floorName + " face: the mold's surface finish is copied onto it.");
        r.surfaceWarnings.push_back("The cover plate forms the flat face: its flatness and finish are the face's.");
    } else {
        double masterTop = 0, masterHalfX = 0, masterHalfY = 0, masterVolume = 0;
        const double hw = 0.5 * k * w, hh = 0.5 * k * h;
        if (frontShaped && backShaped) {
            Placement pl{k, false, 0.0};
            std::vector<double> txs, tys, bxs, bys;
            lines(optic.front, k, txs, tys);
            lines(optic.back, k, bxs, bys);
            double lowest = kInf;
            for (double Y : bys)
                for (double X : bxs)
                    lowest = std::min(lowest, k * optic.bottom(X / k, Y / k));
            pl.offset = -lowest;
            auto slab = buildSlab({txs, tys, [&, pl](double X, double Y) { return pl.apply(X / k, Y / k, optic.top(X / k, Y / k)).z(); }},
                                  {bxs, bys, [&, pl](double X, double Y) { return pl.apply(X / k, Y / k, optic.bottom(X / k, Y / k)).z(); }},
                                  optic.name + "-master", "Positive master of " + optic.name);
            if (!slab)
                return R::failure(slab.message());
            DerivedSolid d;
            d.role = "master";
            d.label = "The master";
            d.solid = slab.take();
            d.surfaces.push_back(traceFace(d.solid, optic, "front", pl, "the front face on top", sub, o.surfaceTolerance));
            d.surfaces.push_back(traceFace(d.solid, optic, "back", pl, "the back face underneath", sub, o.surfaceTolerance));
            add(std::move(d));
            masterHalfX = hw;
            masterHalfY = hh;
            const double margin = o.boxClearance;
            ReliefGrid g;
            g.xs = {-hw - margin, -hw, hw, hw + margin};
            g.ys = {-hh - margin, -hh, hh, hh + margin};
            g.fill(ReliefGrid::Cell::Flat, o.partingThickness);
            g.set(1, 1, ReliefGrid::Cell::Empty);
            auto plate = buildRelief(g, optic.name + "-parting-plate", "Parting plate at the mid-plane of " + optic.name + "'s master");
            if (!plate)
                return R::failure(plate.message());
            DerivedSolid p;
            p.role = "parting-plate";
            p.label = "The parting plate";
            p.solid = plate.take();
            add(std::move(p));
            r.figures["partingPlaneHeight"] = pl.apply(0, 0, 0).z();
            r.steps.push_back("Generated the positive master: the optic" + std::string(k != 1.0 ? " scaled for shrinkage" : "") +
                              ", both faces shaped, so it has no flat face to stand on.");
            r.steps.push_back("Prepared it for a two-part secondary mold: the parting plate surrounds the master at its mid-plane, " +
                              length(pl.apply(0, 0, 0).z()) + " above its lowest point.");
            r.notes.push_back("Hold the master in the parting plate, pour the first half of the mold over one face, remove the plate, apply a release "
                              "agent and pour the second half over the other face.");
        } else {
            const bool flip = backShaped;  // the shaped face up
            const PlateFace& shapedFace = flip ? optic.back : optic.front;
            const std::string shapedName = flip ? "back" : "front";
            const auto shapedZ = [&](double x, double y) { return flip ? optic.bottom(x, y) : optic.top(x, y); };
            const double flatZ = flip ? optic.top(0, 0) : optic.bottom(0, 0);
            const double standOn = o.supportBase ? o.supportThickness : 0.0;
            Placement pl{k, flip, 0.0};
            pl.offset = standOn - pl.apply(0, 0, flatZ).z();
            const auto shapedAt = [&, pl](double X, double Y) {
                double x, y;
                pl.plate(X, Y, x, y);
                return pl.apply(x, y, shapedZ(x, y)).z();
            };
            ReliefGrid g;
            lines(shapedFace, k, g.xs, g.ys);
            const double sx = hw + o.supportMargin, sy = hh + o.supportMargin;
            bool keys = o.supportBase && o.registrationKeys;
            if (keys && o.keySize >= o.supportMargin) {
                keys = false;
                r.geometryWarnings.push_back("The registration keys (" + length(o.keySize) + ") do not fit on the support margin (" +
                                             length(o.supportMargin) + "): they were left out.");
            }
            const double kx = hw + 0.5 * o.supportMargin, ky = hh + 0.5 * o.supportMargin, ks = 0.5 * o.keySize;
            if (o.supportBase) {
                for (double v : {-sx, sx})
                    g.xs.push_back(v);
                for (double v : {-sy, sy})
                    g.ys.push_back(v);
                if (keys) {
                    for (double v : {-kx - ks, -kx + ks, kx - ks, kx + ks})
                        g.xs.push_back(v);
                    for (double v : {-ky - ks, -ky + ks, ky - ks, ky + ks})
                        g.ys.push_back(v);
                }
                g.xs = mergeLines(g.xs);
                g.ys = mergeLines(g.ys);
            }
            g.base = 0.0;
            g.fill(ReliefGrid::Cell::Flat, o.supportThickness);
            g.surface = shapedAt;
            for (int j = 0; j < g.ny(); ++j)
                for (int i = 0; i < g.nx(); ++i) {
                    const double x = g.centerX(i), y = g.centerY(j);
                    if (std::abs(x) < hw && std::abs(y) < hh)
                        g.set(i, j, ReliefGrid::Cell::Surface);
                    else if (keys && std::abs(std::abs(x) - kx) < ks && std::abs(std::abs(y) - ky) < ks)
                        g.set(i, j, ReliefGrid::Cell::Flat, o.supportThickness + o.keyHeight);
                }
            auto master = buildRelief(g, optic.name + "-master", "Positive master of " + optic.name);
            if (!master)
                return R::failure(master.message());
            DerivedSolid d;
            d.role = "master";
            d.label = "The master";
            d.solid = master.take();
            d.surfaces.push_back(traceFace(d.solid, optic, shapedName, pl,
                                           "the optic's " + shapedName + " face on top" +
                                               (o.supportBase ? ", its flat face merged into the support base" : ", its flat face at z = 0"),
                                           sub, o.surfaceTolerance));
            add(std::move(d));
            masterHalfX = o.supportBase ? sx : hw;
            masterHalfY = o.supportBase ? sy : hh;
            r.steps.push_back("Generated the positive master: the optic" + std::string(k != 1.0 ? " scaled for shrinkage" : "") + ", its shaped " +
                              shapedName + " face up" +
                              (o.supportBase ? ", standing on a support base " + length(o.supportThickness) + " thick and " +
                                                   length(o.supportMargin) + " wider than the optic on each side"
                                             : std::string()) +
                              ".");
            r.steps.push_back(keys ? "Prepared it for the secondary mold: four registration keys " + length(o.keySize) + " square on the support base."
                                   : "Prepared it for the secondary mold: no registration keys (a one-part mold poured over the master needs none).");
            if (o.supportBase && o.supportMargin < o.minimumWall)
                r.geometryWarnings.push_back("The support margin is " + length(o.supportMargin) + ", less than the minimum wall of " +
                                             length(o.minimumWall) + ".");
        }
        const DerivedSolid* master = r.find("master");
        masterTop = master->mesh.max.z();
        masterVolume = master->mesh.volume;
        if (o.moldBox) {
            const double ax = masterHalfX + o.boxClearance, ay = masterHalfY + o.boxClearance;
            ReliefGrid g;
            g.xs = {-ax - o.boxWall, -ax, ax, ax + o.boxWall};
            g.ys = {-ay - o.boxWall, -ay, ay, ay + o.boxWall};
            g.fill(ReliefGrid::Cell::Flat, o.boxFloor + masterTop + o.boxCover);
            g.set(1, 1, ReliefGrid::Cell::Flat, o.boxFloor);
            auto box = buildRelief(g, optic.name + "-mold-box", "Mold box for the secondary mold of " + optic.name);
            if (!box)
                return R::failure(box.message());
            DerivedSolid d;
            d.role = "mold-box";
            d.label = "The mold box";
            d.solid = box.take();
            add(std::move(d));
            const double silicone = 4 * ax * ay * (masterTop + o.boxCover) - masterVolume;
            r.figures["moldBoxInterior"] = {2 * ax, 2 * ay, masterTop + o.boxCover};
            r.figures["siliconeVolume"] = silicone;
            r.steps.push_back("Generated the reference geometry for the secondary mold: a mold box with " + length(o.boxClearance) +
                              " clearance around the master and walls " + length(o.boxWall) + " thick, its rim " + length(o.boxCover) +
                              " above the master's top; it takes about " + volume(silicone) + " of mold material.");
            if (o.boxWall < o.minimumWall)
                r.geometryWarnings.push_back("The mold box's walls are " + length(o.boxWall) + ", thinner than the minimum wall of " +
                                             length(o.minimumWall) + ".");
            if (o.boxClearance < 0.005)
                r.geometryWarnings.push_back("The mold box leaves only " + length(o.boxClearance) +
                                             " around the master: the secondary mold's walls will be thin and may tear.");
        }
        r.figures["masterHeight"] = masterTop;
        r.steps.push_back("Validated the meshes and measured the master's optical surface against the design; ready to export.");
        r.surfaceWarnings.push_back("The secondary mold copies the master's surface, print lines and all: smooth the master's optical face "
                                    "before molding.");
    }

    // The meshes, and what the optical surfaces can be expected to be.
    for (const auto& s : r.solids) {
        for (const std::string& p : s.mesh.problems())
            r.geometryWarnings.push_back(s.label + ": " + p);
        if (s.mesh.triangles > o.maxTriangles)
            r.geometryWarnings.push_back(s.label + " has " + std::to_string(s.mesh.triangles) + " triangles, more than " +
                                         std::to_string(o.maxTriangles) + ": slicers and CAD tools may struggle; use fewer subdivisions.");
        for (const auto& t : s.surfaces) {
            if (t.nodesFound < t.nodes || t.samplesFound < t.samples)
                r.geometryWarnings.push_back(s.label + ": the " + t.face + " face was not found at " +
                                             std::to_string((t.nodes - t.nodesFound) + (t.samples - t.samplesFound)) + " probe(s).");
            if (t.nodeDeviation > 1e-9)
                r.geometryWarnings.push_back(s.label + ": the " + t.face + " face departs from the design by " + length(t.nodeDeviation) +
                                             " at its samples.");
            if (t.samplingDeviation > t.tolerance)
                r.surfaceWarnings.push_back(s.label + ": between the design's samples the " + t.face + " face's facets depart from the design surface by up to " +
                                            length(t.samplingDeviation) + " (tolerance " + length(t.tolerance) +
                                            "): the mesh's resolution is insufficient; use more subdivisions.");
        }
    }
    r.surfaceWarnings.push_back("A valid mesh is not an optically adequate surface. 3D printing leaves layer steps and roughness far larger than "
                                "the light's wavelength (about 0.5 µm): the optical surfaces need smoothing (polishing, a clear coat, or casting "
                                "against a smooth surface) before they behave like the simulated ones, which are perfectly smooth.");
    return r;
}

}  // namespace resonant::fabrication
