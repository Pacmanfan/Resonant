#include "coupling/FpcmLens.h"

#include "coupling/FpcmMechanisms.h"
#include "coupling/FpcmOptimization.h"
#include "simulation/Job.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <numbers>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

std::string fmt(const char* format, double a)
{
    char b[96];
    std::snprintf(b, sizeof b, format, a);
    return b;
}

// A number with a few significant digits, for the conclusions.
std::string num(double v, int digits = 3)
{
    char b[64];
    std::snprintf(b, sizeof b, "%.*g", digits, v);
    return b;
}

std::string mm(double metres) { return fmt("%.1f mm", metres * 1e3); }

double roundTo(double v, double step) { return std::max(step, std::round(v / step) * step); }

Status cancelled(JobContext* context)
{
    if (context && context->cancelRequested())
        return Status::failure("cancelled");
    return Status::success();
}

void progress(JobContext* context, double fraction, const std::string& message)
{
    if (context)
        context->reportProgress(fraction, message);
}

json mapsJson(const std::vector<FpcmPropertyMap>& maps)
{
    json a = json::array();
    for (const auto& m : maps)
        a.push_back(m.toJson());
    return a;
}

}  // namespace

// --- the lens law -------------------------------------------------------------------------------------

json FpcmLensProfile::toJson() const
{
    return {{"id", id}, {"axisOffset", axisOffset}, {"halfAperture", halfAperture}, {"contrast", contrast}, {"unit", "m"}};
}

json FpcmLensProgram::toJson() const
{
    json cs = json::array();
    for (const auto& c : cells) {
        json shunt{{"kind", c.shunt.kind}};
        if (c.shunt.kind == "capacitance")
            shunt["capacitance"] = c.shunt.capacitance;
        cs.push_back({{"ix", c.ix},
                      {"iy", c.iy},
                      {"shunt", shunt},
                      {"targetWavenumber", c.targetWavenumber},
                      {"wavenumber", c.wavenumber},
                      {"bendingStiffness", c.bendingStiffness},
                      {"lossFactor", c.lossFactor},
                      {"shuntLossFactor", c.shuntLossFactor},
                      {"openFraction", c.openFraction}});
    }
    return {{"region", region},
            {"profile", profile},
            {"frequency", {{"value", frequency}, {"unit", "Hz"}}},
            {"wavenumber", {{"short", shortWavenumber}, {"open", openWavenumber}, {"substrate", substrateWavenumber}, {"unit", "rad/m"}}},
            {"cells", cs},
            {"configuration", configuration.toJson()},
            {"largestMismatch", largestMismatch},
            {"assumptions", assumptions},
            {"warnings", warnings}};
}

Result<FpcmLensProgram> programLens(const fpcm::Workspace& w, const std::string& regionId, const FpcmPlate& plate, double frequency,
                                    const FpcmLensProfile& profile)
{
    using R = Result<FpcmLensProgram>;
    const fpcm::ProgrammableRegion* r = w.region(regionId);
    if (!r)
        return R::failure("the workspace has no region '" + regionId + "'");
    const fpcm::FieldResponsiveMaterial* m = w.material(r->material);
    if (!m || m->mechanism != "piezoelectric.shunt-stiffness")
        return R::failure("a lens is programmed on a region of shunted patches (mechanism piezoelectric.shunt-stiffness); '" + regionId + "' is not one");
    if (!(frequency > 0.0))
        return R::failure("the lens law needs the frequency (Hz): the laminates' wavenumbers depend on it");
    const double halfAperture = profile.halfAperture > 0.0 ? profile.halfAperture : r->width / 2.0;
    if (!(profile.contrast > 0.0 && profile.contrast <= 1.0))
        return R::failure("a profile's contrast is the share of the achievable range it uses: above 0, at most 1");
    if (Status v = plate.validate(); !v)
        return R::failure(v.message());
    auto k = fpcmPiezoConstants(*m);
    if (!k)
        return R::failure(k.message());
    const double cellX = r->length / r->cellsX, cellY = r->width / r->cellsY, area = cellX * cellY, tp = r->thickness;
    const double omega = 2.0 * kPi * frequency;
    // The same laminate as the plate solver's (coupling/FpcmWaves), and its flexural wavenumber.
    auto laminate = [&](const FpcmShunt& s) { return cellLaminate(*m, plate, tp, area, s, frequency); };
    auto shortLam = laminate({"short", 0.0, 0.0});
    auto openLam = laminate({"open", 0.0, 0.0});
    if (!shortLam || !openLam)
        return R::failure(shortLam ? openLam.message() : shortLam.message());
    const double mass = shortLam.value().massPerArea;
    auto wavenumberOf = [&](double d11) { return std::pow(mass * omega * omega / d11, 0.25); };
    FpcmLensProgram out;
    out.region = regionId;
    out.profile = profile.id;
    out.frequency = frequency;
    out.shortWavenumber = wavenumberOf(shortLam.value().d11.real());
    out.openWavenumber = wavenumberOf(openLam.value().d11.real());
    const double Ds = plate.youngsModulus * std::pow(plate.thickness, 3) / (12.0 * (1.0 - plate.poissonRatio * plate.poissonRatio));
    out.substrateWavenumber = std::pow(omega * omega * plate.density * plate.thickness / Ds, 0.25);
    // The plane-stress permittivity: the share of the open-circuit stiffening a capacitance leaves.
    const double nu = k.value().poissonRatio, Y = k.value().youngsModulus, d31 = k.value().d31;
    const double eps33p = k.value().eps33T - 2.0 * d31 * d31 * Y / (1.0 - nu), e31p = d31 * Y / (1.0 - nu);
    const double CT = k.value().eps33T * area / tp;
    // The patch layer's dilatational stiffness with its shunt (complex: a resistance would dissipate).
    auto shuntLossOf = [&](const FpcmShunt& s) {
        using Cx = std::complex<double>;
        Cx delta = 0.0;
        if (s.kind == "open")
            delta = e31p * e31p / eps33p;
        else if (s.kind == "capacitance")
            delta = e31p * e31p / (Cx(eps33p) + Cx(s.capacitance * tp / area));
        const Cx a = Y / (1.0 - nu * nu) + delta;
        return a.imag() / a.real();
    };
    const double axis = r->width / 2.0 + profile.axisOffset;
    out.configuration.id = profile.id;
    out.configuration.region = regionId;
    out.configuration.frequency = frequency;
    out.configuration.source = "the lens law (coupling/FpcmLens), profile '" + profile.id + "'";
    for (int iy = 0; iy < r->cellsY; ++iy) {
        const double y = (iy + 0.5) * cellY;
        const double u = std::min(1.0, std::pow((y - axis) / halfAperture, 2));
        const double target = out.shortWavenumber - profile.contrast * (out.shortWavenumber - out.openWavenumber) * u;
        FpcmShunt shunt{"short", 0.0, 0.0};
        double fraction = 0.0;
        if (u >= 1.0 && profile.contrast >= 1.0) {
            shunt = {"open", 0.0, 0.0};
            fraction = 1.0;
        } else if (u > 0.0) {
            // Bisection on log C: a larger capacitance leaves less of the open-circuit stiffening.
            const double targetD = mass * omega * omega / std::pow(target, 4);
            double lo = std::log(CT * 1e-8), hi = std::log(CT * 1e8);
            for (int it = 0; it < 120; ++it) {
                const double mid = 0.5 * (lo + hi);
                auto l = laminate({"capacitance", std::exp(mid), 0.0});
                if (!l)
                    return R::failure(l.message());
                (l.value().d11.real() > targetD ? lo : hi) = mid;
            }
            shunt = {"capacitance", std::exp(0.5 * (lo + hi)), 0.0};
            fraction = eps33p / (eps33p + shunt.capacitance * tp / area);
        }
        auto l = laminate(shunt);
        if (!l)
            return R::failure(l.message());
        for (int ix = 0; ix < r->cellsX; ++ix) {
            FpcmLensCell c;
            c.ix = ix;
            c.iy = iy;
            c.shunt = shunt;
            c.targetWavenumber = target;
            c.bendingStiffness = l.value().d11.real();
            c.lossFactor = l.value().d11.imag() / l.value().d11.real();
            c.shuntLossFactor = shuntLossOf(shunt);
            c.wavenumber = wavenumberOf(c.bendingStiffness);
            c.openFraction = fraction;
            out.largestMismatch = std::max(out.largestMismatch, std::abs(c.wavenumber - target) / target);
            out.cells.push_back(c);
            out.configuration.cells.push_back({{}, shunt});
        }
    }
    out.configuration.notes = {"k(y) = k_short - c (k_short - k_open) min(1, ((y - axis) / a)^2), axis " + mm(axis) + " across the region, a = " +
                               mm(halfAperture) + ", c = " + num(profile.contrast)};
    out.assumptions = {"the lens law: each cell's capacitance found by bisection on the plate solver's own laminate (cellLaminate), so that its "
                       "flexural wavenumber (m'' omega^2 / Re D11)^(1/4) meets the target; the profile is sampled at the cells' centres (cell-constant)",
                       "ideal passive shunts: a short, an exact lossless capacitance or an open circuit across each cell's electrodes",
                       "the shunt changes the patch's effective dilatational stiffness (RES-FPCM-020); its mass and c^E are unchanged"};
    const double wavelength = 2.0 * kPi / out.shortWavenumber;
    if (cellY > wavelength / 2.0)
        out.warnings.push_back("the cells (" + mm(cellY) + " across) are wider than half the laminate's wavelength (" + mm(wavelength) +
                               "): the profile is sampled coarsely");
    return out;
}

// --- the focus -----------------------------------------------------------------------------------------

json FpcmFocus::toJson() const
{
    return {{"peak", {{"x", peakX}, {"y", peakY}, {"unit", "m"}}},
            {"peakEnergyDensity", peakEnergyDensity},
            {"baselineAtPeak", baselineAtPeak},
            {"gain", gain},
            {"centroidY", centroidY},
            {"width", width},
            {"window", window},
            {"windowEnergy", windowEnergy},
            {"baselineWindowEnergy", baselineWindowEnergy},
            {"windowRatio", windowRatio},
            {"transverse", {{"y", transverseY}, {"configured", transverse}, {"baseline", baselineTransverse}, {"unit", "J/m^2"}}},
            {"axial", {{"x", axialX}, {"configured", axial}, {"baseline", baselineAxial}, {"unit", "J/m^2"}}},
            {"units", {{"energyDensity", "J/m^2"}, {"energy", "J"}, {"length", "m"}}}};
}

Result<FpcmFocus> focusOf(const FpcmWaveField& f, const FpcmWaveField& b, const FpcmWaveTarget& search, double window)
{
    using R = Result<FpcmFocus>;
    if (b.nodesX != f.nodesX || b.nodesY != f.nodesY || std::abs(b.dx - f.dx) > 1e-12 || std::abs(b.frequency - f.frequency) > 1e-9 * f.frequency)
        return R::failure("the fields are on different plates or frequencies: no focus is compared");
    if (f.energyDensity.empty() || b.energyDensity.empty())
        return R::failure("the fields carry no energy density");
    FpcmFocus out;
    out.window = window;
    auto inside = [&](int i, int j) {  // nodes on the search region's edges included (a nanometre's tolerance)
        const double x = i * f.dx, y = j * f.dy, e = 1e-9;
        return x >= search.x0 - e && x <= search.x1 + e && y >= search.y0 - e && y <= search.y1 + e;
    };
    int pi = -1, pj = -1;
    double best = -1.0;
    for (int j = 0; j < f.nodesY; ++j)
        for (int i = 0; i < f.nodesX; ++i)
            if (inside(i, j) && f.energyDensity[size_t(j * f.nodesX + i)] > best) {
                best = f.energyDensity[size_t(j * f.nodesX + i)];
                pi = i;
                pj = j;
            }
    if (pi < 0)
        return R::failure("the search region holds no node of the plate");
    auto at = [](const FpcmWaveField& x, int i, int j) { return x.energyDensity[size_t(j * x.nodesX + i)]; };
    out.peakX = pi * f.dx;
    out.peakY = pj * f.dy;
    out.peakEnergyDensity = best;
    out.baselineAtPeak = at(b, pi, pj);
    out.gain = out.baselineAtPeak > 0.0 ? best / out.baselineAtPeak : 0.0;
    // The transverse cut through the peak (within the search region) and the axial one (the whole plate).
    double sum = 0.0, moment = 0.0;
    int j0 = pj, j1 = pj;
    for (int j = 0; j < f.nodesY; ++j)
        if (inside(pi, j)) {
            const double e = at(f, pi, j);
            out.transverseY.push_back(j * f.dy);
            out.transverse.push_back(e);
            out.baselineTransverse.push_back(at(b, pi, j));
            sum += e;
            moment += e * j * f.dy;
            j0 = std::min(j0, j);
            j1 = std::max(j1, j);
        }
    out.centroidY = sum > 0.0 ? moment / sum : out.peakY;
    // The full width at half maximum, interpolated linearly where the cut falls below half (else to its end).
    const double half = best / 2.0;
    double lower = j0 * f.dy, upper = j1 * f.dy;
    for (int j = pj; j > j0; --j)
        if (at(f, pi, j - 1) < half) {
            const double e0 = at(f, pi, j - 1), e1 = at(f, pi, j);
            lower = (j - 1 + (half - e0) / (e1 - e0)) * f.dy;
            break;
        }
    for (int j = pj; j < j1; ++j)
        if (at(f, pi, j + 1) < half) {
            const double e0 = at(f, pi, j), e1 = at(f, pi, j + 1);
            upper = (j + (e0 - half) / (e0 - e1)) * f.dy;
            break;
        }
    out.width = upper - lower;
    for (int i = 0; i < f.nodesX; ++i) {
        out.axialX.push_back(i * f.dx);
        out.axial.push_back(at(f, i, pj));
        out.baselineAxial.push_back(at(b, i, pj));
    }
    // The energy within the window around the peak (node sums times the node area).
    for (int j = 0; j < f.nodesY; ++j)
        for (int i = 0; i < f.nodesX; ++i)
            if (std::abs(i * f.dx - out.peakX) <= window + 1e-12 && std::abs(j * f.dy - out.peakY) <= window + 1e-12) {
                out.windowEnergy += at(f, i, j) * f.dx * f.dy;
                out.baselineWindowEnergy += at(b, i, j) * f.dx * f.dy;
            }
    out.windowRatio = out.baselineWindowEnergy > 0.0 ? out.windowEnergy / out.baselineWindowEnergy : 0.0;
    return out;
}

// --- the voltage-driven alternative ----------------------------------------------------------------------

json FpcmPrestressAssessment::toJson() const
{
    return {{"region", region},
            {"material", material},
            {"voltages", voltages},
            {"meanField", {{"value", meanField}, {"unit", "V/m"}}},
            {"prestress", {{"value", prestress}, {"unit", "Pa"}}},
            {"layerThickness", {{"value", layerThickness}, {"unit", "m"}}},
            {"resultant", {{"free", freeResultant}, {"restrained", restrainedResultant}, {"unit", "N/m"}}},
            {"wavenumber", {{"value", wavenumber}, {"restrained", restrainedWavenumber}, {"unit", "rad/m"}}},
            {"relativeChange", relativeChange},
            {"shuntRelativeChange", shuntRelativeChange},
            {"ratio", ratio},
            {"energy",
             {{"supplied", suppliedEnergy},
              {"stored", storedEnergy},
              {"area", area},
              {"perArea", energyPerArea},
              {"cyclePerArea", cycleEnergyPerArea},
              {"units", {{"energy", "J"}, {"area", "m^2"}, {"perArea", "J/m^2"}}}}},
            {"envelope", envelope},
            {"fidelity", fidelity},
            {"assumptions", assumptions},
            {"warnings", warnings}};
}

Result<FpcmPrestressAssessment> assessPrestressControl(const fpcm::Workspace& w, const std::string& regionId, const std::map<std::string, double>& voltages,
                                                       const FpcmFieldSettings& settings, const FpcmPlate& plate, double patchThickness, double cellArea,
                                                       const fpcm::FieldResponsiveMaterial& shuntMaterial, double frequency)
{
    using R = Result<FpcmPrestressAssessment>;
    const fpcm::ProgrammableRegion* r = w.region(regionId);
    if (!r)
        return R::failure("the workspace has no region '" + regionId + "'");
    const fpcm::FieldResponsiveMaterial* m = w.material(r->material);
    if (!m || m->mechanism != "piezoelectric.induced-strain")
        return R::failure("the prestress investigation needs a voltage-driven region (mechanism piezoelectric.induced-strain); '" + regionId + "' is not one");
    if (!(frequency > 0.0))
        return R::failure("the wavenumber change needs the frequency (Hz)");
    auto field = solveControlField(w, regionId, voltages, settings);
    if (!field)
        return R::failure(field.message());
    auto cfg = configurationFromField(w, field.value());
    if (!cfg)
        return R::failure(cfg.message());
    auto maps = evaluateConfiguration(w, cfg.value());
    if (!maps)
        return R::failure(maps.message());
    FpcmPrestressAssessment out;
    out.region = regionId;
    out.material = m->id;
    out.voltages = voltages;
    for (const auto& c : field.value().cells)
        out.meanField += c.meanField / double(field.value().cells.size());
    const FpcmPropertyMap* prestress = nullptr;
    for (const auto& map : maps.value())
        if (map.property == "mechanical.prestress" && map.component == 0)
            prestress = &map;
    if (!prestress || prestress->values.empty())
        return R::failure("the induced-strain mechanism gave no biaxial prestress map");
    for (double v : prestress->values)
        out.prestress += v / double(prestress->values.size());
    out.layerThickness = r->thickness;
    out.freeResultant = 0.0;
    out.restrainedResultant = out.prestress * r->thickness;
    // The wave medium: the lens's patch, short-circuited for the wave by the ideal voltage source.
    auto lam = cellLaminate(shuntMaterial, plate, patchThickness, cellArea, {"short", 0.0, 0.0}, frequency);
    auto open = cellLaminate(shuntMaterial, plate, patchThickness, cellArea, {"open", 0.0, 0.0}, frequency);
    if (!lam || !open)
        return R::failure(lam ? open.message() : lam.message());
    const double D = lam.value().d11.real(), mass = lam.value().massPerArea, omega = 2.0 * kPi * frequency;
    const double N = out.restrainedResultant;
    out.wavenumber = std::pow(mass * omega * omega / D, 0.25);
    out.restrainedWavenumber = std::sqrt((-N + std::sqrt(N * N + 4.0 * D * mass * omega * omega)) / (2.0 * D));
    out.relativeChange = out.restrainedWavenumber / out.wavenumber - 1.0;
    out.shuntRelativeChange = std::pow(D / open.value().d11.real(), 0.25) - 1.0;
    out.ratio = std::abs(out.relativeChange) > 0.0 ? std::abs(out.shuntRelativeChange) / std::abs(out.relativeChange) : 0.0;
    out.suppliedEnergy = field.value().suppliedEnergy;
    out.storedEnergy = field.value().storedEnergy;
    out.area = r->length * r->width;
    out.energyPerArea = out.suppliedEnergy / out.area;
    out.cycleEnergyPerArea = 2.0 * out.energyPerArea;
    out.envelope = field.value().channelEnvelope;
    out.fidelity = "the control field: the coupled static piezoelectric solid (monolithic); the prestress: the induced-strain mechanism at each cell's "
                   "solved field (one way); the wavenumber: the closed-form dispersion D k^4 + N k^2 = m'' omega^2 of a uniform laminate under a "
                   "uniform in-plane resultant - an estimate, because the plate solver has no geometric stiffness";
    out.assumptions = {"a plate free in plane: the patch's and the substrate's induced in-plane forces balance, the resultant is zero and the flexural "
                       "wavenumber does not change to first order (the static curvature's shell coupling is not assessed)",
                       "a plate restrained in plane at its edges: the patch's restrained biaxial prestress times its thickness is the resultant "
                       "(the substrate unstressed); buckling under compression is not assessed",
                       "the wave sees the patch short-circuited: an ideal voltage source has no impedance at the wave's frequency",
                       "the driven region stands for one cell of the lens: the same layer thickness, the same catalog material"};
    if (m->material.reference != shuntMaterial.material.reference)
        out.warnings.push_back("the driven region's material (" + m->material.reference + ") is not the lens's (" + shuntMaterial.material.reference +
                               "): the comparison mixes two materials");
    if (std::abs(r->thickness - patchThickness) > 1e-9)
        out.warnings.push_back("the driven region's layer is " + mm(r->thickness) + " thick, the lens's patches " + mm(patchThickness));
    for (const auto& wmsg : field.value().warnings)
        out.warnings.push_back(wmsg);
    return out;
}

// --- the design ---------------------------------------------------------------------------------------

json FpcmLensDesign::toJson() const
{
    json profs = json::array();
    for (const auto& p : profiles)
        profs.push_back(p.toJson());
    json settings{{"elementsPerCell", fieldSettings.elementsPerCell}, {"elementsThrough", fieldSettings.elementsThrough}, {"supports", fieldSettings.supports}};
    if (fieldSettings.substrate)
        settings["substrate"] = {{"name", fieldSettings.substrate->name},
                                 {"youngsModulus", fieldSettings.substrate->youngsModulus},
                                 {"poissonRatio", fieldSettings.substrate->poissonRatio},
                                 {"density", fieldSettings.substrate->density},
                                 {"thickness", fieldSettings.substrate->thickness},
                                 {"provenance", fieldSettings.substrate->provenance}};
    return {{"id", id},
            {"region", region},
            {"drivenRegion", drivenRegion},
            {"drivenVoltages", drivenVoltages},
            {"frequency", frequency},
            {"substrate",
             {{"name", substrate.substrate},
              {"youngsModulus", substrate.youngsModulus},
              {"poissonRatio", substrate.poissonRatio},
              {"density", substrate.density},
              {"thickness", substrate.thickness},
              {"lossFactor", substrate.lossFactor},
              {"provenance", substrate.provenance},
              {"elementsPerCell", substrate.elementsPerCell},
              {"border", substrate.border},
              {"borderLoss", substrate.borderLoss}}},
            {"gap", gap},
            {"focalLength", focalLength},
            {"window", window},
            {"sourceAmplitude", sourceAmplitude},
            {"profiles", profs},
            {"fieldSettings", settings},
            {"provenance", provenance},
            {"units", {{"length", "m"}, {"frequency", "Hz"}, {"voltage", "V"}, {"sourceAmplitude", "N/m"}}}};
}

FpcmLensDesign epewl1Design()
{
    FpcmLensDesign d;
    d.region = "epewl-lens";
    d.drivenRegion = "epewl-driven-cell";
    d.drivenVoltages = {{"bias", 150.0}};
    d.frequency = 20000.0;
    d.substrate.substrate = "aluminium (illustrative)";
    d.substrate.youngsModulus = 70e9;
    d.substrate.poissonRatio = 0.33;
    d.substrate.density = 2700.0;
    d.substrate.thickness = 1e-3;
    d.substrate.lossFactor = 0.002;
    d.substrate.provenance = "illustrative values for aluminium";
    d.substrate.elementsPerCell = 4;
    d.substrate.border = 0.045;    // two flexural wavelengths at 20 kHz
    d.substrate.borderLoss = 2.0;  // a numerical absorber, not a material
    d.gap = 0.025;
    d.focalLength = 0.2;
    d.window = 0.0;
    d.sourceAmplitude = 1.0;
    d.profiles = {{"on-axis", 0.0, 0.0, 1.0}, {"shifted", 0.03, 0.0, 1.0}};
    d.fieldSettings.elementsPerCell = 2;
    d.fieldSettings.elementsThrough = 1;
    d.fieldSettings.supports = "clamped-edges";
    d.provenance = "EPEWL-1 reference design: illustrative values, nothing measured";
    return d;
}

Result<FpcmLensDesign> lensDesignFromJson(const json& j, const FpcmLensDesign& base)
{
    using R = Result<FpcmLensDesign>;
    if (j.is_null())
        return base;
    if (!j.is_object())
        return R::failure("a lens design is an object");
    FpcmLensDesign d = base;
    d.id = j.value("id", d.id);
    d.region = j.value("region", d.region);
    d.drivenRegion = j.value("drivenRegion", d.drivenRegion);
    if (j.contains("drivenVoltages")) {
        d.drivenVoltages.clear();
        const json v = j["drivenVoltages"];
        if (!v.is_object())
            return R::failure("drivenVoltages is an object of channel: V");
        for (const auto& [k, x] : v.items())
            d.drivenVoltages[k] = x.get<double>();
    }
    d.frequency = j.value("frequency", d.frequency);
    if (j.contains("substrate")) {
        const json s = j["substrate"];
        if (!s.is_object())
            return R::failure("the substrate is an object");
        d.substrate.substrate = s.value("name", d.substrate.substrate);
        d.substrate.youngsModulus = s.value("youngsModulus", d.substrate.youngsModulus);
        d.substrate.poissonRatio = s.value("poissonRatio", d.substrate.poissonRatio);
        d.substrate.density = s.value("density", d.substrate.density);
        d.substrate.thickness = s.value("thickness", d.substrate.thickness);
        d.substrate.lossFactor = s.value("lossFactor", d.substrate.lossFactor);
        d.substrate.provenance = s.value("provenance", d.substrate.provenance);
        d.substrate.elementsPerCell = s.value("elementsPerCell", d.substrate.elementsPerCell);
        d.substrate.border = s.value("border", d.substrate.border);
        d.substrate.borderLoss = s.value("borderLoss", d.substrate.borderLoss);
    }
    d.gap = j.value("gap", d.gap);
    d.focalLength = j.value("focalLength", d.focalLength);
    d.window = j.value("window", d.window);
    d.sourceAmplitude = j.value("sourceAmplitude", d.sourceAmplitude);
    if (j.contains("profiles")) {
        d.profiles.clear();
        const json ps = j["profiles"];
        if (!ps.is_array())
            return R::failure("the profiles are an array");
        for (const auto& p : ps) {
            FpcmLensProfile x;
            x.id = p.value("id", std::string("profile " + std::to_string(d.profiles.size() + 1)));
            x.axisOffset = p.value("axisOffset", 0.0);
            x.halfAperture = p.value("halfAperture", 0.0);
            x.contrast = p.value("contrast", 1.0);
            d.profiles.push_back(x);
        }
    }
    if (j.contains("fieldSettings")) {
        const json s = j["fieldSettings"];
        d.fieldSettings.elementsPerCell = s.value("elementsPerCell", d.fieldSettings.elementsPerCell);
        d.fieldSettings.elementsThrough = s.value("elementsThrough", d.fieldSettings.elementsThrough);
        d.fieldSettings.supports = s.value("supports", d.fieldSettings.supports);
    }
    d.provenance = j.value("provenance", d.provenance);
    return d;
}

// --- the study ---------------------------------------------------------------------------------------------

Result<FpcmPlate> lensPlate(const fpcm::Workspace& w, const FpcmLensDesign& d)
{
    using R = Result<FpcmPlate>;
    const fpcm::ProgrammableRegion* r = w.region(d.region);
    if (!r)
        return R::failure("the workspace has no region '" + d.region + "' (the design's region of shunted patches)");
    if (d.substrate.elementsPerCell < 1)
        return R::failure("the plate needs at least one element per cell");
    if (!(d.gap > 0.0) || !(d.focalLength > 0.0) || !(d.substrate.border >= 0.0))
        return R::failure("the layout needs a positive gap and focal length and a non-negative border (m)");
    const double dx = r->length / r->cellsX / d.substrate.elementsPerCell, dy = r->width / r->cellsY / d.substrate.elementsPerCell;
    FpcmPlate p = d.substrate;
    const double borderX = d.substrate.border > 0.0 ? roundTo(d.substrate.border, dx) : 0.0;
    const double borderY = d.substrate.border > 0.0 ? roundTo(d.substrate.border, dy) : 0.0;
    p.regionX = borderX + roundTo(d.gap, dx);
    p.regionY = borderY;
    p.length = p.regionX + r->length + roundTo(d.focalLength, dx) + borderX;
    p.width = p.regionY + r->width + borderY;
    p.border = std::min(borderX, borderY);
    if (Status v = p.validate(); !v)
        return R::failure(v.message());
    return p;
}

json FpcmLensStudy::toJson() const
{
    json cs = json::array();
    for (const auto& c : cases)
        cs.push_back({{"profile", c.profile.toJson()},
                      {"program", c.program.toJson()},
                      {"properties", mapsJson(c.maps)},
                      {"state", c.state.toJson()},
                      {"field", c.field.toJson(false)},
                      {"comparison", c.comparison.toJson()},
                      {"focus", c.focus.toJson()},
                      {"shuntLoss", c.shuntLoss}});
    json out{{"format", kFpcmLensStudyFormat},
             {"design", design.toJson()},
             {"plate",
              {{"length", plate.length},
               {"width", plate.width},
               {"regionX", plate.regionX},
               {"regionY", plate.regionY},
               {"thickness", plate.thickness},
               {"border", plate.border},
               {"elementsPerCell", plate.elementsPerCell},
               {"unit", "m"}}},
             {"source", {{"kind", source.kind}, {"position", source.position}, {"amplitude", source.amplitude}, {"units", {{"position", "m"}, {"amplitude", "N/m"}}}}},
             {"search", {{"x0", search.x0}, {"y0", search.y0}, {"x1", search.x1}, {"y1", search.y1}, {"unit", "m"}}},
             {"baseline",
              {{"configuration", baseline.toJson()},
               {"properties", mapsJson(baselineMaps)},
               {"field", baselineField.toJson(false)},
               {"focus", baselineFocus.toJson()}}},
             {"cases", cs},
             {"between",
              {{"axisShift", axisShift}, {"focusShiftX", focusShiftX}, {"focusShiftY", focusShiftY}, {"fieldDifference", fieldDifference}, {"unit", "m"}}},
             {"conclusions", conclusions},
             {"limitations", limitations},
             {"note", "every number is calculated by the application from the stated models; a prediction of the model, not a validated device"}};
    if (prestress)
        out["prestress"] = prestress->toJson();
    else
        out["prestress"] = {{"note", prestressNote}};
    return out;
}

Result<FpcmLensStudy> runLensStudy(const fpcm::Workspace& w, const FpcmLensDesign& design, JobContext* context)
{
    using R = Result<FpcmLensStudy>;
    if (Status v = w.validate(); !v)
        return R::failure(v.message());
    const fpcm::ProgrammableRegion* r = w.region(design.region);
    if (!r)
        return R::failure("the workspace has no region '" + design.region + "' (the design's region of shunted patches)");
    const fpcm::FieldResponsiveMaterial* m = w.material(r->material);
    if (!m || m->mechanism != "piezoelectric.shunt-stiffness")
        return R::failure("the lens's region '" + design.region + "' must carry shunted patches (mechanism piezoelectric.shunt-stiffness)");
    if (!(design.frequency > 0.0))
        return R::failure("the design needs a positive frequency (Hz)");
    if (design.profiles.empty())
        return R::failure("the design needs at least one electrical configuration (a profile)");
    auto plate = lensPlate(w, design);
    if (!plate)
        return R::failure(plate.message());
    FpcmLensStudy s;
    s.design = design;
    s.plate = plate.value();
    const double dx = r->length / r->cellsX / s.plate.elementsPerCell;
    s.source = {"line", s.plate.regionX - roundTo(design.gap / 2.0, dx), 0.0, design.sourceAmplitude};
    s.search = {"focal zone", s.plate.regionX + r->length + dx, s.plate.border, s.plate.length - s.plate.border, s.plate.width - s.plate.border};
    const std::vector<FpcmWaveTarget> targets = {s.search};
    const int steps = 2 + int(design.profiles.size());
    // The baseline: every patch short-circuited (the material's c^E).
    progress(context, 0.0, "the baseline");
    s.baseline.id = "baseline";
    s.baseline.region = design.region;
    s.baseline.frequency = design.frequency;
    s.baseline.source = "every patch short-circuited (the material's c^E)";
    s.baseline.cells.assign(size_t(r->cellCount()), {{}, FpcmShunt{"short", 0.0, 0.0}});
    auto baseMaps = evaluateConfiguration(w, s.baseline);
    if (!baseMaps)
        return R::failure(baseMaps.message());
    s.baselineMaps = baseMaps.take();
    auto baseField = solvePlateWave(w, s.baseline, s.plate, s.source, targets, design.frequency);
    if (!baseField)
        return R::failure(baseField.message());
    s.baselineField = baseField.take();
    const double substrateWavelength = s.baselineField.substrateWavelength;
    const double window = design.window > 0.0 ? design.window : substrateWavelength / 4.0;
    auto baseFocus = focusOf(s.baselineField, s.baselineField, s.search, window);
    if (!baseFocus)
        return R::failure(baseFocus.message());
    s.baselineFocus = baseFocus.take();
    // Every electrical configuration of the design.
    for (size_t k = 0; k < design.profiles.size(); ++k) {
        if (Status st = cancelled(context); !st)
            return R::failure(st.message());
        const FpcmLensProfile& profile = design.profiles[k];
        progress(context, double(k + 1) / steps, "configuration '" + profile.id + "'");
        FpcmLensCase c;
        c.profile = profile;
        if (c.profile.halfAperture <= 0.0)
            c.profile.halfAperture = r->width / 2.0;
        auto program = programLens(w, design.region, s.plate, design.frequency, c.profile);
        if (!program)
            return R::failure("configuration '" + profile.id + "': " + program.message());
        c.program = program.take();
        auto maps = evaluateConfiguration(w, c.program.configuration);
        if (!maps)
            return R::failure(maps.message());
        c.maps = maps.take();
        auto state = snapshotFromConfiguration(w, c.program.configuration, profile.id, "fpcm.plate-wave");
        if (!state)
            return R::failure("configuration '" + profile.id + "': " + state.message());
        c.state = state.take();
        auto field = solvePlateWave(w, c.program.configuration, s.plate, s.source, targets, design.frequency);
        if (!field)
            return R::failure(field.message());
        c.field = field.take();
        auto cmp = compareWaveFields(s.baselineField, c.field, s.search);
        if (!cmp)
            return R::failure(cmp.message());
        c.comparison = cmp.take();
        auto focus = focusOf(c.field, s.baselineField, s.search, window);
        if (!focus)
            return R::failure(focus.message());
        c.focus = focus.take();
        for (const auto& cell : c.program.cells)
            c.shuntLoss = std::max(c.shuntLoss, cell.shuntLossFactor);
        s.cases.push_back(std::move(c));
    }
    if (s.cases.size() >= 2) {
        const FpcmLensCase &a = s.cases[0], &b = s.cases[1];
        s.axisShift = b.profile.axisOffset - a.profile.axisOffset;
        s.focusShiftX = b.focus.peakX - a.focus.peakX;
        s.focusShiftY = b.focus.peakY - a.focus.peakY;
        double diff = 0.0, norm = 0.0;
        const auto& fa = a.field;
        for (int j = 0; j < fa.nodesY; ++j)
            for (int i = 0; i < fa.nodesX; ++i) {
                const double x = i * fa.dx, y = j * fa.dy;
                if (x < s.search.x0 || x > s.search.x1 || y < s.search.y0 || y > s.search.y1)
                    continue;
                const size_t n = size_t(j * fa.nodesX + i);
                diff += std::norm(b.field.displacement[n] - fa.displacement[n]);
                norm += std::norm(fa.displacement[n]);
            }
        s.fieldDifference = norm > 0.0 ? std::sqrt(diff / norm) : 0.0;
    }
    // The voltage-driven alternative: induced strain and prestress.
    if (Status st = cancelled(context); !st)
        return R::failure(st.message());
    progress(context, double(steps - 1) / steps, "the voltage-driven alternative");
    if (design.drivenRegion.empty()) {
        s.prestressNote = "no voltage-driven region in the design: the prestress mechanism is not investigated";
    } else if (!w.region(design.drivenRegion)) {
        s.prestressNote = "the workspace has no region '" + design.drivenRegion + "': the prestress mechanism is not investigated";
    } else {
        FpcmFieldSettings settings = design.fieldSettings;
        if (!settings.substrate)
            settings.substrate = FpcmFieldSettings::Substrate{design.substrate.substrate, design.substrate.youngsModulus, design.substrate.poissonRatio,
                                                              design.substrate.density, design.substrate.thickness, design.substrate.provenance};
        const double cellArea = (r->length / r->cellsX) * (r->width / r->cellsY);
        auto a = assessPrestressControl(w, design.drivenRegion, design.drivenVoltages, settings, s.plate, r->thickness, cellArea, *m, design.frequency);
        if (!a)
            return R::failure("the voltage-driven alternative: " + a.message());
        s.prestress = a.take();
    }
    progress(context, 1.0, "the conclusions");
    // The conclusions, formed from the numbers.
    const double regionEnd = s.plate.regionX + r->length;
    s.conclusions.push_back("Baseline (every patch short): the largest energy density behind the region lies at (" + mm(s.baselineFocus.peakX) + ", " +
                            mm(s.baselineFocus.peakY) + ") on the plate.");
    for (const auto& c : s.cases) {
        s.conclusions.push_back(
            "Configuration '" + c.profile.id + "' (axis " + fmt("%+.1f mm", c.profile.axisOffset * 1e3) + " from the region's centre line, half-aperture " +
            mm(c.profile.halfAperture) + ", " + std::to_string(std::count_if(c.program.cells.begin(), c.program.cells.end(),
                                                                         [](const FpcmLensCell& x) { return x.shunt.kind == "capacitance"; })) +
            " cells on a capacitance): the largest energy density lies at (" + mm(c.focus.peakX) + ", " + mm(c.focus.peakY) + "), " +
            mm(c.focus.peakX - regionEnd) + " behind the region, " + num(c.focus.gain) + " times the baseline's at that point; the window of +-" +
            mm(c.focus.window) + " holds " + num(c.focus.windowRatio) + " times the baseline's energy; the transverse width at half maximum is " +
            mm(c.focus.width) + ".");
    }
    if (s.cases.size() >= 2) {
        const bool follows = s.axisShift != 0.0 && s.focusShiftY * s.axisShift > 0.0 && std::abs(s.focusShiftY) >= s.baselineField.dy;
        s.conclusions.push_back("Moving the axis by " + fmt("%+.1f mm", s.axisShift * 1e3) + " moved the focus by " + fmt("%+.1f mm", s.focusShiftY * 1e3) +
                                " across and " + fmt("%+.1f mm", s.focusShiftX * 1e3) + " along the plate" +
                                (follows ? " - the focus follows the electrical configuration" : " - the focus did not follow the axis") +
                                "; the two fields differ by " + num(100.0 * s.fieldDifference, 2) + " % (RMS over the focal zone).");
    }
    double shuntLoss = 0.0;
    for (const auto& c : s.cases)
        shuntLoss = std::max(shuntLoss, c.shuntLoss);
    s.conclusions.push_back("Control energy of the shunts: the short and capacitive shunts are passive and reactive - the largest loss factor any shunt gives "
                            "its patch layer is " +
                            num(shuntLoss) +
                            ", so they take no time-averaged power from the wave and need none from a supply to hold a configuration; the "
                            "source's input power equals the dissipated power in every field (" +
                            num(s.baselineField.inputPower) + " W in the baseline). The energy to switch a shunt is the switch's, not modelled.");
    if (s.prestress) {
        const auto& p = *s.prestress;
        std::string volts;
        for (const auto& [ch, v] : p.voltages)
            volts += (volts.empty() ? "" : ", ") + ch + " " + num(v) + " V";
        s.conclusions.push_back("Voltage-driven alternative (" + volts + ", mean solved field " + num(p.meanField) + " V/m): the restrained prestress " +
                                num(p.prestress) + " Pa gives a membrane resultant of " + num(p.restrainedResultant) +
                                " N/m in a plate held in plane, which changes the flexural wavenumber by " + num(100.0 * p.relativeChange, 2) +
                                " % - against " + num(100.0 * p.shuntRelativeChange, 2) + " % between short and open shunts (" + num(p.ratio, 2) +
                                " times larger); in a free plate the resultant is zero and nothing changes. Charging the driven cell takes 1/2 sum V Q = " +
                                num(p.suppliedEnergy) + " J (" + num(p.energyPerArea) + " J/m^2), held without power by an ideal dielectric; a full cycle "
                                "through a resistive drive costs " +
                                num(p.cycleEnergyPerArea) + " J/m^2.");
    } else {
        s.conclusions.push_back(s.prestressNote + ".");
    }
    const double lam = 2.0 * kPi / (s.cases.empty() ? s.baselineField.substrateWavelength : s.cases.front().program.shortWavenumber);
    const double range = s.cases.empty() ? 0.0 : s.cases.front().program.openWavenumber / s.cases.front().program.shortWavenumber - 1.0;
    s.limitations = {
        "The contrast is bounded by the mechanism: between short and open patches the laminate's flexural wavenumber changes by " +
            num(100.0 * range, 2) +
            " % (one-sided patches, the material's planar coupling) - a weak gradient-index lens whose focal gain is modest and whose focal zone is long.",
        "The profile is sampled by cells of " + mm(r->width / r->cellsY) + " across, " + num(lam / (r->width / r->cellsY), 2) +
            " per wavelength of the laminate; each cell is a cell-constant laminate with abrupt steps between cells.",
        "Ideal shunts: exact, lossless capacitances, shorts and opens. A programmable capacitor bank has finite steps, losses and switch capacitance, and "
        "switching costs the switches' energy - none modelled. Negative capacitances (active circuits), which would widen the range, are refused.",
        "The plate model has no geometric stiffness: the voltage-driven (prestress) mechanism is assessed by a closed-form estimate of a uniform restrained "
        "laminate, not by a field solution; induced free strain changes the shape (a static curvature), not the wavenumber, to first order.",
        "Kirchhoff plate finite elements: no shear deformation or rotary inertia; the patch cells as equivalent isotropic plates; perfect bonding, no bond "
        "layer, no electrode mass.",
        "The absorbing border reflects a little: the baseline and the configurations are compared on the same plate and frequency only.",
        "Illustrative values, nothing measured: the material's calibration status is '" + m->calibration.status +
            "'; every result is a prediction of the model, not a validated device."};
    return s;
}

}  // namespace resonant::coupling
