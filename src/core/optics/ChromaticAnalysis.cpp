#include "optics/ChromaticAnalysis.h"

#include "optics/ImageFile.h"
#include "optics/Interface.h"
#include "optics/SurfaceDesign.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <tuple>

namespace resonant::optics {

using nlohmann::json;

namespace {
struct Moments {
    Eigen::Vector2d centroid{0, 0};
    double radius = 0;
};

Moments moments(const std::vector<Eigen::Vector2d>& points, const std::vector<double>& weights)
{
    Moments m;
    double w = 0;
    for (std::size_t i = 0; i < points.size(); ++i) {
        m.centroid += weights[i] * points[i];
        w += weights[i];
    }
    if (!(w > 0))
        return m;
    m.centroid /= w;
    double r2 = 0;
    for (std::size_t i = 0; i < points.size(); ++i)
        r2 += weights[i] * (points[i] - m.centroid).squaredNorm();
    m.radius = std::sqrt(r2 / w);
    return m;
}

Moments rasterMoments(const Raster& r, const OpticalSurface& s)
{
    std::vector<Eigen::Vector2d> p;
    std::vector<double> w;
    const double W = s.width(), H = s.height();
    for (int j = 0; j < r.ny; ++j)
        for (int i = 0; i < r.nx; ++i)
            if (r.at(i, j) > 0) {
                p.emplace_back(-0.5 * W + (i + 0.5) * W / r.nx, -0.5 * H + (j + 0.5) * H / r.ny);
                w.push_back(r.at(i, j));
            }
    return moments(p, w);
}
}  // namespace

json ChromaticSettings::toJson() const
{
    return {{"wavelengths", wavelengths}, {"reference", reference}, {"trace", trace.toJson()}, {"whiteSpectrum", whiteSpectrum}, {"bands", bands}};
}

Result<ChromaticSettings> ChromaticSettings::fromJson(const json& j)
{
    using R = Result<ChromaticSettings>;
    ChromaticSettings s;
    if (!j.is_object())
        return R::failure("chromatic settings are an object");
    if (j.contains("wavelengths")) {
        if (!j["wavelengths"].is_array() || j["wavelengths"].empty())
            return R::failure("\"wavelengths\" is a list of wavelengths (m)");
        s.wavelengths.clear();
        for (const json& w : j["wavelengths"]) {
            if (!w.is_number() || !(w.get<double>() >= 200e-9 && w.get<double>() <= 2500e-9))
                return R::failure("a wavelength is between 200 and 2500 nm (given in m)");
            s.wavelengths.push_back(w.get<double>());
        }
    }
    s.reference = j.value("reference", -1);
    if (s.reference >= int(s.wavelengths.size()))
        return R::failure("\"reference\" names a channel that does not exist");
    if (j.contains("trace")) {
        auto t = TraceSettings::fromJson(j["trace"]);
        if (!t)
            return R::failure(t.message());
        s.trace = t.take();
    }
    if (j.contains("whiteSpectrum")) {
        if (auto w = Spectrum::fromJson(j["whiteSpectrum"]); !w)
            return R::failure("the white-light spectrum: " + w.message());
        s.whiteSpectrum = j["whiteSpectrum"];
    }
    s.bands = j.value("bands", s.bands);
    if (s.bands < 0 || s.bands > 64)
        return R::failure("\"bands\" is 0 (no white-light trace) to 64");
    return s;
}

Result<ChromaticResult> analyseChromatic(const DesignResult& design, const ChromaticSettings& st, const TraceControl& control)
{
    using R = Result<ChromaticResult>;
    if (st.wavelengths.empty())
        return R::failure("no wavelength to analyse");
    if (design.finalScene.sources.empty() || design.finalScene.targets.empty())
        return R::failure("the design has no source or no target");
    ChromaticResult out;
    const OpticalScene& scene = design.finalScene;
    const OpticalTarget& target = scene.targets.front();
    const Raster T = design.targetRaster();
    const std::string element = design.spec.element.value("id", std::string("lens"));
    const int n = int(st.wavelengths.size());
    const double total = 2.0 * n + (st.bands > 0 ? 1.0 : 0.0);
    int done = 0;

    // The image's size is measured on a detector three times the screen's width and height, just in
    // front of it: a design fills its screen, so the light from the element's rim lands on the
    // screen's border, and a clipped measure would jump as a scale of a fraction of a percent moved
    // whole rows across it.
    const OpticalSurface detector = OpticalSurface::plane(target.surface.center() + 1e-6 * target.surface.normal(), target.surface.normal(),
                                                          target.surface.up(), 3.0 * target.surface.width(), 3.0 * target.surface.height());
    auto traceAt = [&](double lambda, bool collimated) -> Result<TraceResult> {
        OpticalScene s = scene;
        s.settings = st.trace;
        s.settings.targetResolution = 0;
        for (OpticalSource& src : s.sources) {
            src.spectrum = Spectrum::monochromatic(lambda);
            if (collimated)
                src.kind = SourceKind::Directional;
        }
        if (collimated) {
            OpticalTarget wide = target;
            wide.id = "chromatic.detector";
            wide.absorbs = false;
            wide.surface = detector;
            wide.nx = std::min(768, 3 * std::max(target.nx, 64));
            wide.ny = std::min(768, 3 * std::max(target.ny, 64));
            s.targets.insert(s.targets.begin(), wide);
        }
        auto c = compile(s);
        if (!c)
            return Result<TraceResult>::failure(c.message());
        TraceControl tc;
        tc.cancelled = control.cancelled;
        if (control.progress)
            tc.progress = [&, d = done](double f) { control.progress((d + std::clamp(f, 0.0, 1.0)) / total); };
        ++done;
        TraceResult t = trace(c.value(), tc);
        if (t.cancelled)
            return Result<TraceResult>::failure("cancelled");
        return t;
    };

    auto compiled = compile(scene);
    if (!compiled)
        return R::failure(compiled.message());
    const CompiledScene& cs = compiled.value();
    const OpticalBoundary* face = nullptr;  // the designed surface
    const OpticalBoundary* entry = nullptr; // a plate's back face, where the light enters
    for (const OpticalBoundary& b : cs.boundaries) {
        if (b.id == element + ".front" || (b.kind == "mirror" && b.element == element))
            face = &b;
        if (b.id == element + ".back")
            entry = &b;
    }
    if (!face)
        return R::failure("the design's element '" + element + "' has no designed surface");
    const bool mirror = face->kind == "mirror";
    const OpticalSource& src = cs.sources.front();
    const Vec3 d = src.direction.normalized();
    const OpticalSurface& surf = face->surface;
    const HeightField& field = surf.field();
    const bool freeform = surf.shape() == SurfaceShape::HeightField;

    // Where light from each point of a fine grid over the aperture (cell midpoints, four per node
    // spacing) lands at a wavelength, by Snell's law at the continuous surface (no tracer), and the
    // power it carries there: the Fresnel transmission of the faces it crosses. The nodes alone are
    // too coarse a sample of a strongly curved surface (their rms radius was 1.4% off).
    auto predict = [&](double lambda, std::vector<char>& ok, std::vector<double>& weight) {
        std::vector<Eigen::Vector2d> p;
        const int nx = std::clamp(4 * ((freeform ? field.nx : 33) - 1), 16, 512), ny = std::clamp(4 * ((freeform ? field.ny : 33) - 1), 16, 512);
        const double nGlass = mirror ? 1.0 : cs.media[std::size_t(face->back)].index(lambda).real();
        const double nAir = cs.media[std::size_t(face->front)].index(lambda).real();
        p.resize(std::size_t(nx) * ny, Eigen::Vector2d::Zero());
        ok.assign(p.size(), 1);
        weight.assign(p.size(), 0.0);
        for (int j = 0; j < ny; ++j)
            for (int i = 0; i < nx; ++i) {
                const std::size_t k = std::size_t(j) * nx + i;
                const double x = -0.5 * surf.width() + surf.width() * (i + 0.5) / nx, y = -0.5 * surf.height() + surf.height() * (j + 0.5) / ny;
                const Vec3 at = surf.toWorld(Vec3(x, y, freeform ? field.at(x, y) : 0.0));
                const Vec3 normal = surf.normalAt(x, y);
                Vec3 leaving;
                double carried = 1.0;
                if (mirror) {
                    leaving = reflect(d, normal);
                } else {
                    Vec3 inside = d;
                    if (entry) {
                        const Vec3 n0 = entry->surface.normal();
                        auto in = refractDirection(d, n0, nAir, nGlass);
                        if (!in) {
                            ok[k] = 0;
                            continue;
                        }
                        carried *= 1.0 - fresnel(std::min(1.0, -d.dot(n0)), nAir, std::complex<double>(nGlass, 0.0)).reflectance;
                        inside = *in;
                    }
                    auto o = refractDirection(inside, -normal, nGlass, nAir);
                    if (!o) {
                        ok[k] = 0;
                        continue;
                    }
                    carried *= 1.0 - fresnel(std::min(1.0, inside.dot(normal)), nGlass, std::complex<double>(nAir, 0.0)).reflectance;
                    leaving = *o;
                }
                weight[k] = carried;
                auto hit = detector.intersect(at, leaving, 0.0, 1e9);
                if (!hit || !detector.inside(hit->x, hit->y)) {
                    ok[k] = 0;
                    continue;
                }
                p[k] = Eigen::Vector2d(hit->x, hit->y);
            }
        return p;
    };

    std::vector<std::vector<Eigen::Vector2d>> landing;
    std::vector<std::vector<double>> carried;
    std::vector<char> common;
    for (int c = 0; c < n; ++c) {
        if (control.cancelled && control.cancelled())
            return R::failure("cancelled");
        const double lambda = st.wavelengths[std::size_t(c)];
        ChromaticChannel ch;
        ch.wavelength = lambda;
        ch.index = mirror ? 0.0 : cs.media[std::size_t(face->back)].index(lambda).real();
        auto lit = traceAt(lambda, false);
        if (!lit)
            return R::failure(lit.message());
        ch.raster = irradianceRaster(lit.value(), target.id);
        ch.toTarget = compareImages(ch.raster, T, design.target.mask);
        const auto& L = lit.value().ledger;
        ch.efficiency = L.incident > 0 && L.onTarget.count(target.id) ? L.onTarget.at(target.id) / L.incident : 0.0;
        auto beam = traceAt(lambda, true);
        if (!beam)
            return R::failure(beam.message());
        const Moments m = rasterMoments(irradianceRaster(beam.value(), "chromatic.detector"), detector);
        ch.centroid = m.centroid;
        ch.radius = m.radius;
        std::vector<char> ok;
        std::vector<double> wts;
        landing.push_back(predict(lambda, ok, wts));
        carried.push_back(wts);
        if (common.empty())
            common = ok;
        for (std::size_t k = 0; k < ok.size(); ++k)
            common[k] = common[k] && ok[k];
        out.channels.push_back(std::move(ch));
    }
    // The predicted moments over the points every channel's ray reaches the detector from.
    for (int c = 0; c < n; ++c) {
        std::vector<Eigen::Vector2d> p;
        std::vector<double> w;
        for (std::size_t k = 0; k < common.size(); ++k)
            if (common[k]) {
                p.push_back(landing[std::size_t(c)][k]);
                w.push_back(carried[std::size_t(c)][k]);
            }
        const Moments m = moments(p, w);
        out.channels[std::size_t(c)].predictedCentroid = m.centroid;
        out.channels[std::size_t(c)].predictedRadius = m.radius;
    }
    const double designLambda = design.spec.source.spectrum.meanWavelength();
    out.reference = st.reference;
    if (out.reference < 0) {
        out.reference = 0;
        for (int c = 1; c < n; ++c)
            if (std::abs(st.wavelengths[std::size_t(c)] - designLambda) < std::abs(st.wavelengths[std::size_t(out.reference)] - designLambda))
                out.reference = c;
    }
    const ChromaticChannel& ref = out.channels[std::size_t(out.reference)];
    double rMin = 1e300, rMax = -1e300, pMin = 1e300, pMax = -1e300;
    for (ChromaticChannel& ch : out.channels) {
        ch.scale = ref.radius > 0 ? ch.radius / ref.radius : 1.0;
        ch.predictedScale = ref.predictedRadius > 0 ? ch.predictedRadius / ref.predictedRadius : 1.0;
        rMin = std::min(rMin, ch.radius);
        rMax = std::max(rMax, ch.radius);
        pMin = std::min(pMin, ch.predictedRadius);
        pMax = std::max(pMax, ch.predictedRadius);
    }
    out.lateralColour = rMax - rMin;
    out.predictedLateralColour = pMax - pMin;
    for (const ChromaticChannel& a : out.channels)
        for (const ChromaticChannel& b : out.channels) {
            out.centroidSpread = std::max(out.centroidSpread, (a.centroid - b.centroid).norm());
            out.predictedCentroidSpread = std::max(out.predictedCentroidSpread, (a.predictedCentroid - b.predictedCentroid).norm());
        }
    if (!mirror) {
        const OpticalMedium& m = cs.media[std::size_t(face->back)];
        const double nd = m.index(587.6e-9).real(), nF = m.index(486.1e-9).real(), nC = m.index(656.3e-9).real();
        out.abbe = nF > nC ? (nd - 1.0) / (nF - nC) : 0.0;
    }

    // The white-light trace: every ray at its own wavelength from the broad spectrum.
    if (st.bands > 0) {
        auto white = Spectrum::fromJson(st.whiteSpectrum);
        if (!white)
            return R::failure("the white-light spectrum: " + white.message());
        OpticalScene s = scene;
        s.settings = st.trace;
        s.settings.targetResolution = 0;
        for (OpticalSource& sr : s.sources)
            sr.spectrum = white.value();
        const double lo = 380e-9, hi = 780e-9;
        for (OpticalTarget& t : s.targets) {
            t.bands.clear();
            for (int b = 0; b < st.bands; ++b)
                t.bands.push_back({lo + (hi - lo) * b / st.bands, lo + (hi - lo) * (b + 1) / st.bands});
        }
        auto c = compile(s);
        if (!c)
            return R::failure(c.message());
        TraceControl tc;
        tc.cancelled = control.cancelled;
        TraceResult t = trace(c.value(), tc);
        if (t.cancelled)
            return R::failure("cancelled");
        out.whiteRaster = irradianceRaster(t, target.id);
        out.whiteToTarget = compareImages(out.whiteRaster, T, design.target.mask);
        out.whiteEfficiency = t.ledger.incident > 0 && t.ledger.onTarget.count(target.id) ? t.ledger.onTarget.at(target.id) / t.ledger.incident : 0.0;
        if (const IrradianceMap* map = t.map(target.id))
            out.whiteLight = colourPicture(*map, spectrumXyz(white.value()));
    }
    if (src.kind == SourceKind::Sun)
        out.blur = 2.0 * src.angularRadius * (target.surface.center() - surf.center()).norm();

    std::vector<Raster> rasters;
    std::vector<std::pair<double, double>> lines;
    for (const ChromaticChannel& ch : out.channels) {
        rasters.push_back(ch.raster);
        lines.push_back({ch.wavelength, 1.0});
    }
    out.combined = colourPicture(rasters, st.wavelengths, spectrumXyz(Spectrum::lines(lines)));

    json channels = json::array();
    for (const ChromaticChannel& ch : out.channels)
        channels.push_back({{"wavelength", ch.wavelength},
                            {"index", ch.index},
                            {"efficiency", ch.efficiency},
                            {"metrics", ch.toTarget.toJson()},
                            {"centroid", {ch.centroid.x(), ch.centroid.y()}},
                            {"radius", ch.radius},
                            {"scale", ch.scale},
                            {"predicted", {{"centroid", {ch.predictedCentroid.x(), ch.predictedCentroid.y()}},
                                           {"radius", ch.predictedRadius},
                                           {"scale", ch.predictedScale}}}});
    out.report = {{"format", "resonant.chromatic-report"},
                  {"version", 1},
                  {"element", element},
                  {"surface", mirror ? "a mirror: reflection does not depend on the wavelength" : "a refracting face"},
                  {"medium", mirror ? json(nullptr) : json(cs.mediumIds[std::size_t(face->back)])},
                  {"reference", out.reference},
                  {"channels", channels},
                  {"lateralColour", out.lateralColour},
                  {"predictedLateralColour", out.predictedLateralColour},
                  {"centroidSpread", out.centroidSpread},
                  {"predictedCentroidSpread", out.predictedCentroidSpread},
                  {"sourceBlur", out.blur},
                  {"abbe", out.abbe},
                  {"whiteLight", st.bands > 0 ? json{{"spectrum", st.whiteSpectrum}, {"bands", st.bands}, {"efficiency", out.whiteEfficiency},
                                                     {"metrics", out.whiteToTarget.toJson()}}
                                              : json(nullptr)},
                  {"settings", st.toJson()},
                  {"model", "geometric optics of incoherent light with the medium's dispersion n(lambda); each wavelength refracts by "
                            "its own Snell's law; no diffraction, interference or coherent colour mixing"},
                  {"prediction", "Snell's law with n(lambda) at the continuous surface, from a fine grid over the aperture, the ray carried "
                                 "straight to the screen and weighted by the faces' Fresnel transmission; the traced size uses a perfectly "
                                 "collimated beam, the picture the design's own source"}};
    return out;
}

Status writeChromaticOutputs(const ChromaticResult& r, const DesignResult& design, const std::string& folder)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::create_directories(folder, ec);
    if (ec)
        return Status::failure("cannot create '" + folder + "'");
    auto path = [&](const std::string& name) { return (fs::path(folder) / name).string(); };
    const Raster T = design.targetRaster();
    double sumT = 0, white = 0;
    for (double x : T.v) {
        sumT += x;
        white = std::max(white, x);
    }
    if (auto s = writeGrayPng(path("target.png"), T, white); !s)
        return s;
    for (const ChromaticChannel& ch : r.channels) {
        double sum = 0;
        for (double x : ch.raster.v)
            sum += x;
        Raster shown = ch.raster;
        for (double& x : shown.v)
            x *= sum > 0 ? sumT / sum : 0.0;
        char name[40];
        std::snprintf(name, sizeof name, "channel-%.0fnm.png", ch.wavelength * 1e9);
        if (auto s = writeGrayPng(path(name), shown, white); !s)
            return s;
    }
    if (auto s = writeColorPng(path("combined.png"), r.combined, 1.0); !s)
        return s;
    if (r.whiteLight.width > 0)
        if (auto s = writeColorPng(path("white-light.png"), r.whiteLight, 1.0); !s)
            return s;
    std::ofstream f(path("report.json"));
    if (!f)
        return Status::failure("cannot write the report in '" + folder + "'");
    f << r.report.dump(1) << "\n";
    return Status::success();
}

Result<ChromaticStudySpec> ChromaticStudySpec::fromJson(const json& j, const std::string& baseDirectory)
{
    using R = Result<ChromaticStudySpec>;
    if (!j.is_object())
        return R::failure("a chromatic study is a JSON object");
    ChromaticStudySpec s;
    s.baseDirectory = baseDirectory;
    s.design = j;
    const json c = j.value("chromatic", json::object());
    s.design.erase("chromatic");
    if (!c.is_object())
        return R::failure("\"chromatic\" is an object");
    auto st = ChromaticSettings::fromJson(c);
    if (!st)
        return R::failure("chromatic: " + st.message());
    s.settings = st.take();
    if (auto d = DesignSpec::fromJson(s.design, baseDirectory); !d)
        return R::failure(d.message());
    for (const json& v : c.value("variants", json::array())) {
        ChromaticVariant cv;
        cv.id = v.value("id", std::string());
        cv.name = v.value("name", cv.id);
        cv.patch = v.value("patch", json::object());
        if (cv.id.empty() || cv.id == "base" || !cv.patch.is_object())
            return R::failure("a chromatic variant has an id (not \"base\") and a \"patch\" object");
        for (const ChromaticVariant& o : s.variants)
            if (o.id == cv.id)
                return R::failure("two chromatic variants are called '" + cv.id + "'");
        json patched = s.design;
        patched.merge_patch(cv.patch);
        if (auto d = DesignSpec::fromJson(patched, baseDirectory); !d)
            return R::failure("variant '" + cv.id + "': " + d.message());
        s.variants.push_back(std::move(cv));
    }
    return s;
}

Result<ChromaticStudy> runChromaticStudy(const ChromaticStudySpec& spec, const std::string& fidelity, const TraceControl& control)
{
    using R = Result<ChromaticStudy>;
    ChromaticStudy out;
    std::vector<std::tuple<std::string, std::string, json>> runs{{"base", spec.design.value("name", std::string("the design")), spec.design}};
    for (const ChromaticVariant& v : spec.variants) {
        json patched = spec.design;
        patched.merge_patch(v.patch);
        runs.emplace_back(v.id, v.name, patched);
    }
    json cases = json::array();
    const double total = double(runs.size());
    for (std::size_t k = 0; k < runs.size(); ++k) {
        json file = std::get<2>(runs[k]);
        if (!fidelity.empty())
            file["settings"]["fidelity"] = fidelity;
        auto d = DesignSpec::fromJson(file, spec.baseDirectory);
        if (!d)
            return R::failure(std::get<0>(runs[k]) + ": " + d.message());
        TraceControl dc;
        dc.cancelled = control.cancelled;
        auto design = runDesign(d.value(), dc);
        if (!design)
            return R::failure(std::get<0>(runs[k]) + ": " + design.message());
        ChromaticSettings st = spec.settings;
        st.trace.fidelity = design.value().spec.settings.fidelity;
        TraceControl ac;
        ac.cancelled = control.cancelled;
        if (control.progress)
            ac.progress = [&, k](double f) { control.progress((double(k) + f) / total); };
        auto chroma = analyseChromatic(design.value(), st, ac);
        if (!chroma)
            return R::failure(std::get<0>(runs[k]) + ": " + chroma.message());
        ChromaticStudyCase c{std::get<0>(runs[k]), std::get<1>(runs[k]), design.take(), chroma.take()};
        const ChromaticResult& r = c.chromatic;
        cases.push_back({{"id", c.id},
                         {"name", c.name},
                         {"medium", r.report["medium"]},
                         {"abbe", r.abbe},
                         {"screen", {c.design.spec.target.surface.width(), c.design.spec.target.surface.height()}},
                         {"designNcc", c.design.finalMetrics.ncc},
                         {"efficiency", c.design.finalEfficiency},
                         {"sag", c.design.surface.sag},
                         {"maxSlope", c.design.surface.maxSlope},
                         {"lateralColour", r.lateralColour},
                         {"predictedLateralColour", r.predictedLateralColour},
                         {"centroidSpread", r.centroidSpread},
                         {"predictedCentroidSpread", r.predictedCentroidSpread},
                         {"sourceBlur", r.blur},
                         {"whiteNcc", r.whiteToTarget.ncc}});
        out.cases.push_back(std::move(c));
    }
    out.report = {{"format", "resonant.chromatic-study"},
                  {"version", 1},
                  {"id", spec.design.value("id", std::string())},
                  {"cases", cases},
                  {"settings", spec.settings.toJson()},
                  {"model", "each case designed at its source's wavelength, then traced at each channel's wavelength and under the broad "
                            "spectrum; geometric optics of incoherent light, no diffraction"}};
    return out;
}

Status writeChromaticStudy(const ChromaticStudy& study, const std::string& folder)
{
    namespace fs = std::filesystem;
    for (const ChromaticStudyCase& c : study.cases) {
        const std::string sub = c.id == "base" ? folder : (fs::path(folder) / ("variant-" + c.id)).string();
        if (auto s = writeChromaticOutputs(c.chromatic, c.design, sub); !s)
            return s;
    }
    std::ofstream f((fs::path(folder) / "study.json").string());
    if (!f)
        return Status::failure("cannot write the study in '" + folder + "'");
    f << study.report.dump(1) << "\n";
    return Status::success();
}

}  // namespace resonant::optics
