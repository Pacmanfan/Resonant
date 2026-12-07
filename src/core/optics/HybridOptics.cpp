#include "optics/HybridOptics.h"

#include "optics/OpticalMaterialData.h"
#include "optics/StructuralColour.h"
#include "optics/WaveSources.h"

#include <cmath>
#include <cstdio>

namespace resonant::optics {

namespace {

constexpr double kPi = 3.141592653589793238462643383280;

std::string format(const char* f, double a = 0.0, double b = 0.0, double c = 0.0, double d = 0.0) {
    char text[512];
    std::snprintf(text, sizeof text, f, a, b, c, d);
    return text;
}

}  // namespace

Result<RayCoupling> diffractCollimatedSource(const OpticalSource& incident, const DiffractiveFace& face, std::size_t wavelengths) {
    using R = Result<RayCoupling>;
    if (incident.kind != SourceKind::Directional && incident.kind != SourceKind::Sun)
        return R::failure("the grating coupling takes collimated light (a directional or sun source): a diverging source would need "
                          "the tracer to start from given rays at the face, which the engine does not offer yet");
    if (Status ok = incident.validate(); !ok) return R::failure(ok.message());
    if (!(face.grating.period > 0.0)) return R::failure("the face's grating period is positive");
    if (face.maxOrder < 1 || face.maxOrder > 20) return R::failure("the orders considered run to 1..20");
    if (wavelengths == 0 || wavelengths > 128) return R::failure("1 to 128 wavelengths");
    const ReferenceOpticalMaterial* material = findReferenceOpticalMaterial(face.material);
    if (!material) return R::failure("unknown material '" + face.material + "'");
    const Vec3 n = face.normal.normalized();
    Vec3 k = face.axis - face.axis.dot(n) * n;
    if (!(k.norm() > 1e-9)) return R::failure("the grating's axis lies in the face, not along its normal");
    k.normalize();
    const Vec3 d = incident.direction.normalized();
    const double c = d.dot(n);
    if (std::abs(c) < std::cos(89.0 * kPi / 180.0)) return R::failure("the light meets the face at grazing incidence");
    const double t = (face.position - incident.position).dot(n) / c;
    if (t < 0.0) return R::failure("the beam travels away from the face");
    const Vec3 hit = incident.position + t * d;
    const double side = c < 0.0 ? -1.0 : 1.0;  // the way the light travels along the normal
    const double thetaI = std::acos(std::min(1.0, std::abs(c)));
    const Vec3 tangential = d - c * n;
    const double n0 = face.environmentIndex;
    const bool reflective = face.grating.mode == GratingMode::Reflection;

    RayCoupling out;
    out.ledger.incident = incident.power;
    const std::vector<SpectralSample> spectral = spectralSamples(incident.spectrum, wavelengths);
    double weights = 0.0;
    for (const SpectralSample& s : spectral) weights += s.weight;
    double minAnamorphic = 1e9, maxAnamorphic = 0.0;
    for (const SpectralSample& s : spectral) {
        const double share = incident.power * s.weight / weights;
        const std::complex<double> index = material->model.index(s.wavelength);
        GratingConditions gc;
        gc.wavelength = s.wavelength;
        gc.incidence = thetaI;
        gc.nIncident = n0;
        gc.nExit = n0;
        gc.nStructure = index.real();
        const std::vector<GratingOrder> orders = gratingOrders(face.grating, gc, face.maxOrder);
        const double coating = reflective ? fresnelReflectance(index, thetaI, n0) : 1.0;
        out.ledger.absorbed += share * (1.0 - coating);
        double all = 0.0;
        for (const GratingOrder& o : orders) {
            all += o.efficiency;
            const Vec3 tm = tangential + (o.m * s.wavelength / (n0 * face.grating.period)) * k;
            const double tt = tm.norm();
            const double power = share * coating * o.efficiency;
            if (tt >= 1.0) {
                out.ledger.evanescent += power;
                continue;
            }
            if (!(power > 1e-12 * incident.power)) continue;
            const double z = std::sqrt(1.0 - tt * tt);
            const Vec3 dir = (reflective ? Vec3(tm - side * z * n) : Vec3(tm + side * z * n)).normalized();
            DiffractedBeam b;
            b.order = o.m;
            b.wavelength = s.wavelength;
            b.efficiency = o.efficiency;
            b.power = power;
            b.direction = dir;
            b.anamorphic = std::abs(dir.dot(n)) / std::abs(c);
            minAnamorphic = std::min(minAnamorphic, b.anamorphic);
            maxAnamorphic = std::max(maxAnamorphic, b.anamorphic);
            OpticalSource src = incident;
            src.id = incident.id + format("-m%+.0f-%.0fnm", o.m, s.wavelength * 1e9);
            src.position = hit;
            src.direction = dir;
            src.spectrum = Spectrum::monochromatic(s.wavelength);
            src.power = power;
            Vec3 up = incident.up - incident.up.dot(dir) * dir;
            if (up.norm() < 1e-6) {
                const Vec3 other = std::abs(dir.x()) < 0.9 ? Vec3(Vec3::UnitX()) : Vec3(Vec3::UnitY());
                up = other - other.dot(dir) * dir;
            }
            src.up = up.normalized();
            out.ledger.diffracted += power;
            out.sources.push_back(src);
            out.beams.push_back(b);
        }
        out.ledger.evanescent += share * coating * std::max(0.0, 1.0 - all);
    }
    out.statements.push_back(format("Coupling: a grating of period %.3g µm met by collimated light at %.1f° (%.0f wavelengths); each "
                                    "propagating order leaves as a collimated beam in the direction of the vector grating equation "
                                    "with its scalar efficiency",
                                    face.grating.period * 1e6, thetaI * 180.0 / kPi, static_cast<double>(spectral.size())) +
                             (reflective ? ", times the coating's Fresnel reflectance." : "."));
    out.statements.push_back("Transferred: power and direction only; the beams are mutually incoherent (no interference between "
                             "orders or wavelengths is computed or claimed).");
    out.statements.push_back(format("Valid for many periods across the beam and periods of about 2λ or more (scalar efficiencies; "
                                    "here %.1f wavelengths at the mean wavelength).",
                                    face.grating.period / incident.spectrum.meanWavelength()));
    if (!out.beams.empty())
        out.statements.push_back(format("Each beam keeps the incident cross-section: its width in the plane of diffraction would change "
                                        "by cos θ_m / cos θ_i, here %.2f to %.2f, which is not applied.",
                                        minAnamorphic, maxAnamorphic));
    return out;
}

Result<TraceResult> traceBeyondFace(const OpticalScene& downstream, const RayCoupling& coupling) {
    if (coupling.sources.empty()) return Result<TraceResult>::failure("no light leaves the face");
    OpticalScene scene = downstream;
    scene.sources = coupling.sources;
    auto compiled = compile(scene);
    if (!compiled) return Result<TraceResult>::failure(compiled.message());
    return trace(compiled.value());
}

std::complex<double> gaussianQ(double waist, double lambda, const std::vector<ParaxialStep>& steps) {
    std::complex<double> q(0.0, kPi * waist * waist / lambda);
    for (const ParaxialStep& s : steps) {
        if (s.kind == "lens")
            q = 1.0 / (1.0 / q - 1.0 / s.focalLength);
        else
            q += s.length;
    }
    return q;
}

Result<CoherentCoupling> coherentBeamThroughElement(const CoherentBeamInput& in, compute::ThreadPool* pool) {
    using R = Result<CoherentCoupling>;
    if (!(in.power > 0.0) || !(in.wavelength > 0.0) || !(in.waist > 0.0)) return R::failure("the beam's power, wavelength and waist are positive");
    if (in.samples < 64 || in.samples > 4096 || in.samples % 2) return R::failure("the element's grid has 64 to 4096 samples a side, even");
    if (!(in.pitch > 0.0) || !(in.observation > 0.0 || (!in.after.empty() && in.observation == 0.0)))
        return R::failure("the pitch and the observation distance are positive");
    for (const ParaxialStep& s : in.after) {
        if (s.kind == "lens" && !(std::abs(s.focalLength) > 0.0)) return R::failure("a lens has a focal length");
        if (s.kind == "lens" && !(s.diameter >= 0.0)) return R::failure("a lens's diameter is at least 0");
        if (s.kind == "space" && !(s.length > 0.0)) return R::failure("a space after the element has a positive length");
        if (s.kind != "lens" && s.kind != "space") return R::failure("a step is a space or a lens, not '" + s.kind + "'");
    }
    for (const ParaxialStep& s : in.before) {
        if (s.kind == "lens" && !(std::abs(s.focalLength) > 0.0)) return R::failure("a lens has a focal length");
        if (s.kind == "space" && !(s.length >= 0.0)) return R::failure("a space has a length of at least 0");
        if (s.kind != "lens" && s.kind != "space") return R::failure("a step is a space or a lens, not '" + s.kind + "'");
    }
    const ReferenceOpticalMaterial* material = findReferenceOpticalMaterial(in.material);
    if (!material) return R::failure("unknown material '" + in.material + "'");
    const double lambdaMedium = in.wavelength / in.environmentIndex;
    const double divergence = lambdaMedium / (kPi * in.waist);
    if (divergence > 0.1) return R::failure(format("the beam diverges by %.3f rad: beyond the paraxial Gaussian (0.1 rad); use a wider waist", divergence));
    CoherentCoupling out;
    const std::complex<double> q = gaussianQ(in.waist, lambdaMedium, in.before);
    const double z = q.real(), zr = q.imag();
    if (!(zr > 0.0)) return R::failure("the paraxial steps leave no Gaussian beam");
    const double w0 = std::sqrt(lambdaMedium * zr / kPi);
    out.waistAtElement = w0 * std::sqrt(1.0 + (z / zr) * (z / zr));
    out.curvatureAtElement = std::abs(z) > 0.0 ? z * (1.0 + (zr / z) * (zr / z)) : 0.0;
    WaveGrid grid;
    grid.nx = grid.ny = in.samples;
    grid.dx = grid.dy = in.pitch;
    grid.wavelength = in.wavelength;
    grid.index = in.environmentIndex;
    GaussianBeam beam;
    beam.power = in.power;
    beam.waist = w0;
    beam.waistDistance = -z;  // z > 0: the element lies past the waist
    auto field = gaussianBeam(grid, beam);
    if (!field) return R::failure(field.message());
    out.incident = field.take();
    out.incidentPower = out.incident.power();
    const double scale = reliefPhaseScale(in.element.designWavelength, in.wavelength, GratingMode::Transmission,
                                          material->model.index(in.element.designWavelength).real(),
                                          material->model.index(in.wavelength).real(), in.environmentIndex);
    auto sampled = sampleStructure(in.element, grid, scale, 4);
    if (!sampled) return R::failure(sampled.message());
    out.transmitted = out.incident;
    for (std::size_t k = 0; k < out.transmitted.u.size(); ++k) out.transmitted.u[k] *= sampled.value().transmission.u[k];
    out.transmittedPower = out.transmitted.power();
    // Through the steps after the element, then to the observation plane.
    WaveField current = out.transmitted;
    double travelled = 0.0;
    std::vector<ParaxialStep> path = in.after;
    if (in.observation > 0.0) path.push_back({"space", in.observation, 0.0, 0.0});
    for (const ParaxialStep& step : path) {
        if (step.kind == "space") {
            PropagationRequest request;
            request.distance = step.length;
            request.pool = pool;
            auto propagated = propagate(current, request);
            if (!propagated) return R::failure(propagated.message());
            out.propagation = propagated.take();
            out.methods.push_back(out.propagation.model.method);
            current = out.propagation.field;
            travelled += step.length;
            continue;
        }
        // An ideal thin lens: the phase −k r²/2f, sampled only if its step between samples stays below π.
        const double k = current.wavenumber();
        const double xMax = 0.5 * static_cast<double>(current.nx) * current.dx, yMax = 0.5 * static_cast<double>(current.ny) * current.dy;
        const double reach = step.diameter > 0.0 ? std::min(0.5 * step.diameter, std::hypot(xMax, yMax)) : std::hypot(xMax, yMax);
        if (k * reach * std::max(current.dx, current.dy) / std::abs(step.focalLength) > kPi)
            return R::failure(format("the lens of %.4g m cannot be sampled on the field's grid (%.3g µm): its phase steps by more than π "
                                     "between samples at its edge; use a longer focal length or a smaller aperture",
                                     step.focalLength, current.dx * 1e6));
        for (std::size_t j = 0; j < current.ny; ++j)
            for (std::size_t i = 0; i < current.nx; ++i) {
                const double x = current.x(i), y = current.y(j);
                const double r2 = x * x + y * y;
                Amplitude& u = current.u[j * current.nx + i];
                if (step.diameter > 0.0 && r2 > 0.25 * step.diameter * step.diameter)
                    u = 0.0;
                else
                    u *= std::polar(1.0, -0.5 * k * r2 / step.focalLength);
            }
        out.statements.push_back(format("An ideal thin lens of %.4g m (paraxial phase, aberration-free) %.4g m after the element",
                                        step.focalLength, travelled) +
                                 (step.diameter > 0.0 ? format(", %.3g mm clear aperture.", step.diameter * 1e3) : std::string(".")));
    }
    out.observed = current;
    out.observedPower = out.observed.power();
    if (in.rays) {
        const WaveField& f = out.observed;
        const double k0 = f.wavenumber();
        double peak = 0.0;
        for (const Amplitude& a : f.u) peak = std::max(peak, std::norm(a));
        const std::size_t stride = std::max<std::size_t>(1, in.rayStride);
        for (std::size_t j = 1; j + 1 < f.ny; j += stride)
            for (std::size_t i = 1; i + 1 < f.nx; i += stride) {
                const Amplitude u = f.at(i, j);
                const double intensity = std::norm(u);
                if (intensity < 1e-3 * peak) continue;
                const Amplitude ux = (f.at(i + 1, j) - f.at(i - 1, j)) / (2.0 * f.dx);
                const Amplitude uy = (f.at(i, j + 1) - f.at(i, j - 1)) / (2.0 * f.dy);
                // A local plane wave needs neighbours of similar amplitude and a phase step below π/2.
                const double ratio = std::norm(f.at(i + 1, j)) / intensity, ratioY = std::norm(f.at(i, j + 1)) / intensity;
                const double kx = std::imag(std::conj(u) * ux) / intensity, ky = std::imag(std::conj(u) * uy) / intensity;
                if (ratio < 0.25 || ratio > 4.0 || ratioY < 0.25 || ratioY > 4.0 || std::abs(kx) * f.dx > 0.5 * kPi ||
                    std::abs(ky) * f.dy > 0.5 * kPi) {
                    ++out.raysLeftOut;
                    continue;
                }
                const double a = kx / k0, b = ky / k0;
                if (a * a + b * b >= 1.0) {
                    ++out.raysLeftOut;
                    continue;
                }
                FieldRay r;
                r.origin = Vec3(f.x(i), f.y(j), travelled);
                r.direction = Vec3(a, b, std::sqrt(1.0 - a * a - b * b));
                r.power = intensity * f.dx * f.dy * static_cast<double>(stride * stride);
                out.rays.push_back(r);
            }
    }
    out.statements.push_back(format("Coupling: a Gaussian beam (w₀ = %.3g mm at %.0f nm) carried to the element by the ABCD law "
                                    "(paraxial, aberration-free thin lenses): 1/e² radius %.3g mm there, wavefront radius ",
                                    in.waist * 1e3, in.wavelength * 1e9, out.waistAtElement * 1e3) +
                             (out.curvatureAtElement != 0.0 ? format("%.4g m.", out.curvatureAtElement) : std::string("flat.")));
    out.statements.push_back("Transferred: the complex field (phase and amplitude, one polarization component); the element "
                             "multiplies it by its sampled transmission (thin element) and the wave engine propagates it: " +
                             out.propagation.model.method + ".");
    if (out.observedPower < 0.99 * out.transmittedPower)
        out.statements.push_back(format("%.1f %% of the light leaving the element reaches the observation plane's window (lens "
                                        "apertures and the window's edge take the rest).",
                                        100.0 * out.observedPower / std::max(out.transmittedPower, 1e-300)));
    if (out.incidentPower < 0.99 * in.power)
        out.statements.push_back(format("The element's window holds %.1f %% of the beam: the rest falls outside it and is not "
                                        "computed.",
                                        100.0 * out.incidentPower / in.power));
    if (in.rays)
        out.statements.push_back(format("Rays from the field's local spatial frequencies (the local plane-wave decomposition): %.0f "
                                        "rays; %.0f samples left out where the field varies too fast (speckle, a dark core) for a "
                                        "local plane wave.",
                                        static_cast<double>(out.rays.size()), static_cast<double>(out.raysLeftOut)));
    return out;
}

}  // namespace resonant::optics
