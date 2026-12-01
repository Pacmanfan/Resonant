#include "coupling/FpcmWaves.h"

#include "mechanics/Analyses.h"
#include "mechanics/PiezoelectricMaterials.h"
#include "mechanics/StructuralModel.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace resonant::coupling {

using nlohmann::json;
using Cx = std::complex<double>;

namespace {

constexpr double kPi = std::numbers::pi;

// The shunt's equivalent capacitance Y_s / (j omega), as a complex number; open: 0, short: none (returns false).
bool shuntCapacitance(const FpcmShunt& s, double omega, Cx& c, std::string& error)
{
    if (s.kind == "open") {
        c = 0.0;
        return true;
    }
    if (s.kind == "short")
        return false;
    if (s.kind == "capacitance") {
        if (!(s.capacitance >= 0.0)) {
            error = "a negative shunt capacitance is an active circuit, not modelled";
            return true;
        }
        c = s.capacitance;
        return true;
    }
    if (s.kind == "resistance" || s.kind == "resistance-capacitance") {
        if (!(s.resistance > 0.0) || !(omega > 0.0)) {
            error = "a resistive shunt needs a positive resistance and frequency";
            return true;
        }
        c = (1.0 / s.resistance + Cx(0.0, omega * (s.kind == "resistance" ? 0.0 : s.capacitance))) / Cx(0.0, omega);
        return true;
    }
    error = "unknown shunt '" + s.kind + "'";
    return true;
}

}  // namespace

Status FpcmPlate::validate() const
{
    if (!(length > 0.0) || !(width > 0.0) || !(thickness > 0.0) || !(youngsModulus > 0.0) || !(density > 0.0))
        return Status::failure("the plate needs a positive length, width, thickness, modulus and density");
    if (!(poissonRatio > -1.0 && poissonRatio < 0.5) || !(lossFactor >= 0.0))
        return Status::failure("the plate's Poisson ratio lies between -1 and 0.5 and its loss factor is zero or more");
    if (elementsPerCell < 1 || elementsPerCell > 8 || !(border >= 0.0) || !(borderLoss >= 0.0) || 2.0 * border >= std::min(length, width))
        return Status::failure("1 to 8 elements per cell; a non-negative border narrower than half the plate");
    return Status::success();
}

Result<FpcmLaminate> cellLaminate(const fpcm::FieldResponsiveMaterial& m, const FpcmPlate& plate, double tp, double area, const FpcmShunt& shunt, double frequency)
{
    using R = Result<FpcmLaminate>;
    auto k = fpcmPiezoConstants(m);
    if (!k)
        return R::failure(k.message());
    auto cat = mechanics::piezoelectricMaterial(m.material.reference);
    if (!cat)
        return R::failure(cat.message());
    const double Y = k.value().youngsModulus, nu = k.value().poissonRatio, d31 = k.value().d31, epsT = k.value().eps33T;
    const double e31p = d31 * Y / (1.0 - nu);
    const double eps33p = epsT - 2.0 * d31 * d31 * Y / (1.0 - nu);
    if (!(eps33p > 0.0))
        return R::failure("the plane-stress permittivity eps33^T - 2 d31^2 Y / (1 - nu) is not positive: the constants are inconsistent");
    Cx Cs;
    std::string error;
    Cx delta = 0.0;
    if (shuntCapacitance(shunt, 2.0 * kPi * frequency, Cs, error)) {
        if (!error.empty())
            return R::failure(error);
        delta = e31p * e31p / (eps33p + Cs * tp / area);
    }
    // Plane-stress reduced stiffnesses: the patch's dilatational part stiffened by the shunt.
    const Cx A = Y / (1.0 - nu * nu) + delta, B = Y * nu / (1.0 - nu * nu) + delta;
    const double hs = plate.thickness;
    const Cx As = plate.youngsModulus / (1.0 - plate.poissonRatio * plate.poissonRatio) * Cx(1.0, plate.lossFactor);
    const Cx Bs = As * plate.poissonRatio;
    // The neutral axis from the real stiffnesses (z from the substrate's bottom).
    const double zn = (As.real() * hs * hs / 2.0 + A.real() * ((hs + tp) * (hs + tp) - hs * hs) / 2.0) / (As.real() * hs + A.real() * tp);
    auto moment = [&](double zb, double zt) { return (std::pow(zt - zn, 3) - std::pow(zb - zn, 3)) / 3.0; };
    FpcmLaminate l;
    l.d11 = As * moment(0.0, hs) + A * moment(hs, hs + tp);
    l.d12 = Bs * moment(0.0, hs) + B * moment(hs, hs + tp);
    l.massPerArea = plate.density * hs + cat.value().density * tp;
    l.neutralAxis = zn;
    return l;
}

json FpcmWaveField::toJson(bool withField) const
{
    json j{{"frequency", {{"value", frequency}, {"unit", "Hz"}}},
           {"grid", {{"nodesX", nodesX}, {"nodesY", nodesY}, {"dx", dx}, {"dy", dy}, {"unit", "m"}}},
           {"targetEnergy", targetEnergy},
           {"totalEnergy", {{"value", totalEnergy}, {"unit", "J"}}},
           {"power", {{"input", inputPower}, {"dissipated", dissipatedPower}, {"unit", "W"}}},
           {"substrateWavelength", {{"value", substrateWavelength}, {"unit", "m"}}},
           {"elementsPerWavelength", elementsPerWavelength},
           {"cellLossFactor", cellLossFactor},
           {"cellBendingStiffness", cellBendingStiffness},
           {"fidelity", fidelity},
           {"assumptions", assumptions},
           {"warnings", warnings}};
    if (withField) {
        json re = json::array(), im = json::array();
        for (const auto& w : displacement) {
            re.push_back(w.real());
            im.push_back(w.imag());
        }
        j["displacement"] = {{"real", re}, {"imag", im}, {"unit", "m"}};
        j["energyDensity"] = {{"values", energyDensity}, {"unit", "J/m^2"}};
    }
    return j;
}

Result<FpcmWaveField> solvePlateWave(const fpcm::Workspace& w, const FpcmConfiguration& cfg, const FpcmPlate& plate, const FpcmWaveSource& source,
                                     const std::vector<FpcmWaveTarget>& targets, double frequency)
{
    using R = Result<FpcmWaveField>;
    if (Status v = w.validate(); !v)
        return R::failure(v.message());
    if (Status v = plate.validate(); !v)
        return R::failure(v.message());
    if (!(frequency > 0.0))
        return R::failure("the wave field needs a positive frequency");
    const fpcm::ProgrammableRegion* r = w.region(cfg.region);
    if (!r)
        return R::failure("there is no programmable region '" + cfg.region + "'");
    if (int(cfg.cells.size()) != r->cellCount())
        return R::failure("the configuration commands " + std::to_string(cfg.cells.size()) + " cells of " + std::to_string(r->cellCount()));
    const fpcm::FieldResponsiveMaterial* m = w.material(r->material);
    if (m->mechanism != "piezoelectric.shunt-stiffness")
        return R::failure("the plate's flexural waves see the shunt-stiffness mechanism; '" + m->mechanism +
                          "' acts through in-plane prestress, which needs a plate's geometric stiffness (not modelled)");
    const double cellX = r->length / r->cellsX, cellY = r->width / r->cellsY;
    const double dx = cellX / plate.elementsPerCell, dy = cellY / plate.elementsPerCell;
    auto onGrid = [](double v, double d) { return std::abs(v / d - std::round(v / d)) < 1e-6; };
    if (!onGrid(plate.length, dx) || !onGrid(plate.width, dy) || !onGrid(plate.regionX, dx) || !onGrid(plate.regionY, dy))
        return R::failure("the plate's extent and the region's position must be multiples of the element size (" + std::to_string(dx * 1e3) + " x " +
                          std::to_string(dy * 1e3) + " mm): the cells lie on the element grid");
    if (plate.regionX < 0.0 || plate.regionY < 0.0 || plate.regionX + r->length > plate.length * (1 + 1e-9) || plate.regionY + r->width > plate.width * (1 + 1e-9))
        return R::failure("the region does not lie on the plate");
    const int ex = int(std::round(plate.length / dx)), ey = int(std::round(plate.width / dy));
    if (ex * ey > 40000)
        return R::failure("the plate would need " + std::to_string(ex * ey) + " elements (at most 40000): use fewer elements per cell or a smaller plate");
    const double omega = 2.0 * kPi * frequency;
    const double area = cellX * cellY;

    FpcmWaveField out;
    out.frequency = frequency;
    out.nodesX = ex + 1;
    out.nodesY = ey + 1;
    out.dx = dx;
    out.dy = dy;
    const double Ds = plate.youngsModulus * std::pow(plate.thickness, 3) / (12.0 * (1.0 - plate.poissonRatio * plate.poissonRatio));
    const double ks = std::pow(omega * omega * plate.density * plate.thickness / Ds, 0.25);
    out.substrateWavelength = 2.0 * kPi / ks;
    out.elementsPerWavelength = out.substrateWavelength / std::max(dx, dy);
    if (out.elementsPerWavelength < 8.0)
        out.warnings.push_back("only " + std::to_string(out.elementsPerWavelength) + " elements per flexural wavelength: the field is under-resolved");

    mechanics::StructuralModel model;
    model.kind = mechanics::ElementKind::Plate;
    for (int j = 0; j <= ey; ++j)
        for (int i = 0; i <= ex; ++i)
            model.nodes.push_back(Vec3(i * dx, j * dy, 0.0));
    model.fixed.assign(model.nodes.size(), 0);
    // Materials: the substrate (graded through the border) and one per cell.
    mechanics::ElasticMaterial substrate;
    substrate.name = plate.substrate;
    substrate.youngsModulus = plate.youngsModulus;
    substrate.poissonsRatio = plate.poissonRatio;
    substrate.density = plate.density;
    substrate.lossFactor = plate.lossFactor;
    substrate.lossFactorStated = true;
    substrate.provenance = plate.provenance;
    std::vector<int> cellMaterial(size_t(r->cellCount()), 0);
    std::vector<double> cellThickness(size_t(r->cellCount()), 0.0), cellMass(size_t(r->cellCount()), 0.0);
    out.cellLossFactor.assign(size_t(r->cellCount()), 0.0);
    out.cellBendingStiffness.assign(size_t(r->cellCount()), 0.0);
    model.materials.push_back(substrate);
    for (int c = 0; c < r->cellCount(); ++c) {
        if (!cfg.cells[size_t(c)].shunt)
            return R::failure("cell " + std::to_string(c) + " has no shunt: every cell of the plate's patches needs one");
        auto lam = cellLaminate(*m, plate, r->thickness, area, *cfg.cells[size_t(c)].shunt, frequency);
        if (!lam)
            return R::failure("cell " + std::to_string(c) + ": " + lam.message());
        const double h = plate.thickness + r->thickness;
        const double nuEq = lam.value().d12.real() / lam.value().d11.real();
        mechanics::ElasticMaterial e;
        e.name = "cell " + std::to_string(c);
        e.poissonsRatio = nuEq;
        e.youngsModulus = 12.0 * (1.0 - nuEq * nuEq) * lam.value().d11.real() / (h * h * h);
        e.density = lam.value().massPerArea / h;
        e.lossFactor = lam.value().d11.imag() / lam.value().d11.real();
        e.lossFactorStated = true;
        e.provenance = "the laminate of the substrate and the shunted patch";
        cellMaterial[size_t(c)] = int(model.materials.size());
        cellThickness[size_t(c)] = h;
        cellMass[size_t(c)] = lam.value().massPerArea;
        out.cellLossFactor[size_t(c)] = e.lossFactor;
        out.cellBendingStiffness[size_t(c)] = lam.value().d11.real();
        model.materials.push_back(e);
    }
    std::vector<double> elementMass;  // kg/m^2 per element
    for (int j = 0; j < ey; ++j)
        for (int i = 0; i < ex; ++i) {
            mechanics::Element el;
            const int n0 = j * (ex + 1) + i;
            el.nodes[0] = n0;
            el.nodes[1] = n0 + 1;
            el.nodes[2] = n0 + ex + 2;
            el.nodes[3] = n0 + ex + 1;
            const double xc = (i + 0.5) * dx, yc = (j + 0.5) * dy;
            const double lx = xc - plate.regionX, ly = yc - plate.regionY;
            if (lx > 0.0 && lx < r->length && ly > 0.0 && ly < r->width) {
                const int c = std::min(int(ly / cellY), r->cellsY - 1) * r->cellsX + std::min(int(lx / cellX), r->cellsX - 1);
                el.material = cellMaterial[size_t(c)];
                el.thickness = cellThickness[size_t(c)];
                elementMass.push_back(cellMass[size_t(c)]);
            } else {
                el.thickness = plate.thickness;
                el.material = 0;
                const double d = std::min({xc, yc, plate.length - xc, plate.width - yc});
                if (plate.border > 0.0 && d < plate.border) {
                    mechanics::ElasticMaterial b = substrate;
                    b.name = "absorbing border";
                    b.lossFactor = plate.lossFactor + (plate.borderLoss - plate.lossFactor) * std::pow(1.0 - d / plate.border, 2);
                    el.material = int(model.materials.size());
                    model.materials.push_back(b);
                }
                elementMass.push_back(plate.density * plate.thickness);
            }
            model.elements.push_back(el);
        }
    if (Status v = model.validate(); !v)
        return R::failure(v.message());
    const mechanics::SystemMatrices sys = mechanics::assemble(model);
    // The source.
    mechanics::ForceInput f;
    f.label = "source";
    f.pattern = Eigen::VectorXd::Zero(Eigen::Index(model.dofCount()));
    if (source.kind == "line") {
        if (!(source.position > 0.0 && source.position < plate.length))
            return R::failure("the line source lies on the plate");
        const int i = int(std::round(source.position / dx));
        for (int j = 0; j <= ey; ++j)
            f.pattern[Eigen::Index(model.dof(size_t(j * (ex + 1) + i), 0))] = source.amplitude * dy * ((j == 0 || j == ey) ? 0.5 : 1.0);
    } else if (source.kind == "point") {
        const int i = int(std::round(source.position / dx)), j = int(std::round(source.y / dy));
        if (i < 0 || i > ex || j < 0 || j > ey)
            return R::failure("the point source lies on the plate");
        f.pattern[Eigen::Index(model.dof(size_t(j * (ex + 1) + i), 0))] = source.amplitude;
    } else {
        return R::failure("the source is a line or a point, not '" + source.kind + "'");
    }
    f.amplitude = 1.0;
    mechanics::ResponsePoint p;
    p.label = "source";
    p.selector = f.pattern;
    mechanics::HarmonicSettings hs;
    hs.frequenciesHz = {frequency};
    hs.damping.kind = mechanics::DampingKind::LossFactor;
    hs.method = mechanics::HarmonicMethod::Direct;
    hs.keepFields = true;
    auto solved = mechanics::solveHarmonic(model, sys, {f}, {p}, hs);
    if (!solved)
        return R::failure(solved.message());
    if (solved.value().fields.empty())
        return R::failure("the harmonic solution kept no field: " + solved.value().fieldsNote);
    const Eigen::VectorXcd& u = solved.value().fields.front();
    out.displacement.resize(model.nodes.size());
    for (size_t n = 0; n < model.nodes.size(); ++n)
        out.displacement[n] = u[Eigen::Index(model.dof(n, 0))];
    // Energies by element: 1/4 m'' omega^2 mean |w|^2 times the area.
    std::vector<double> nodeMassSum(model.nodes.size(), 0.0), nodeMassCount(model.nodes.size(), 0.0);
    for (size_t e = 0; e < model.elements.size(); ++e) {
        const auto& el = model.elements[e];
        double w2 = 0.0;
        for (int k = 0; k < 4; ++k) {
            w2 += std::norm(out.displacement[size_t(el.nodes[size_t(k)])]);
            nodeMassSum[size_t(el.nodes[size_t(k)])] += elementMass[e];
            nodeMassCount[size_t(el.nodes[size_t(k)])] += 1.0;
        }
        const double energy = 0.25 * elementMass[e] * omega * omega * (w2 / 4.0) * dx * dy;
        out.totalEnergy += energy;
        const double xc = model.nodes[size_t(el.nodes[0])].x() + 0.5 * dx, yc = model.nodes[size_t(el.nodes[0])].y() + 0.5 * dy;
        for (const auto& t : targets)
            if (xc > t.x0 && xc < t.x1 && yc > t.y0 && yc < t.y1)
                out.targetEnergy[t.id] += energy;
    }
    for (const auto& t : targets)
        out.targetEnergy.emplace(t.id, 0.0);
    out.energyDensity.resize(model.nodes.size());
    for (size_t n = 0; n < model.nodes.size(); ++n)
        out.energyDensity[n] = 0.25 * (nodeMassSum[n] / std::max(1.0, nodeMassCount[n])) * omega * omega * std::norm(out.displacement[n]);
    // The power balance: the source's input against the loss factors' dissipation.
    double pin = 0.0;
    for (Eigen::Index d = 0; d < f.pattern.size(); ++d)
        if (f.pattern[d] != 0.0)
            pin += -0.5 * omega * f.pattern[d] * u[d].imag();
    Eigen::VectorXcd ur(Eigen::Index(sys.map.freeCount()));
    for (size_t k = 0; k < sys.map.freeCount(); ++k)
        ur[Eigen::Index(k)] = u[Eigen::Index(sys.map.model[k])];
    const Eigen::VectorXcd ku = sys.lossStiffness.cast<Cx>() * ur;
    out.inputPower = pin;
    out.dissipatedPower = 0.5 * omega * ur.dot(ku).real();
    if (std::abs(out.inputPower - out.dissipatedPower) > 1e-6 * std::max(std::abs(out.inputPower), 1e-300))
        out.warnings.push_back("the input and the dissipated power differ by " + std::to_string(std::abs(out.inputPower - out.dissipatedPower) / std::abs(out.inputPower)) +
                               " (relative)");
    out.fidelity = "Kirchhoff plate finite elements (ACM rectangles, " + std::to_string(model.elements.size()) +
                   " elements, direct harmonic solution with complex stiffness); each patch cell a two-layer laminate with its shunted patch";
    out.assumptions = {"thin plates (Kirchhoff): no shear deformation or rotary inertia; the patch cells as equivalent isotropic plates with the laminate's "
                       "D11, D12 and mass per area",
                       "the patch in plane stress, its field across the thickness, its electrodes closed by the cell's shunt: the dilatational stiffness "
                       "e31p^2 / (eps33p + C_s t / A) added (an effective change; c^E and the shear stiffness unchanged)",
                       "perfect bonding, no bond layer, no electrode mass",
                       plate.border > 0.0 ? "an absorbing border of " + std::to_string(plate.border * 1e3) + " mm, its loss factor rising quadratically to " +
                                                std::to_string(plate.borderLoss) + " at the edge: it reflects a little (configurations are compared on the same plate)"
                                          : "no absorbing border: the free edges reflect",
                       "energies: the time-averaged kinetic energy 1/4 m'' omega^2 |w|^2 by element"};
    return out;
}

json FpcmWaveComparison::toJson() const
{
    json t = json::array();
    for (const auto& x : targets)
        t.push_back({{"id", x.id}, {"baseline", x.baseline}, {"configured", x.configured}, {"ratio", x.ratio}, {"suppression", x.suppression},
                     {"baselineShare", x.baselineShare}, {"configuredShare", x.configuredShare}, {"unit", "J"}});
    return {{"targets", t},
            {"peak", {{"baseline", {baselinePeakX, baselinePeakY}}, {"configured", {configuredPeakX, configuredPeakY}}, {"unit", "m"}}}};
}

Result<FpcmWaveComparison> compareWaveFields(const FpcmWaveField& b, const FpcmWaveField& c, const FpcmWaveTarget& search)
{
    using R = Result<FpcmWaveComparison>;
    if (b.nodesX != c.nodesX || b.nodesY != c.nodesY || std::abs(b.dx - c.dx) > 1e-12 || std::abs(b.frequency - c.frequency) > 1e-9 * b.frequency)
        return R::failure("the fields are on different plates or frequencies: they are not compared");
    FpcmWaveComparison out;
    for (const auto& [id, eb] : b.targetEnergy) {
        auto it = c.targetEnergy.find(id);
        if (it == c.targetEnergy.end())
            continue;
        FpcmTargetComparison t;
        t.id = id;
        t.baseline = eb;
        t.configured = it->second;
        t.ratio = eb > 0.0 ? it->second / eb : 0.0;
        t.suppression = eb > 0.0 ? 1.0 - it->second / eb : 0.0;
        t.baselineShare = b.totalEnergy > 0.0 ? eb / b.totalEnergy : 0.0;
        t.configuredShare = c.totalEnergy > 0.0 ? it->second / c.totalEnergy : 0.0;
        out.targets.push_back(t);
    }
    auto peak = [&](const FpcmWaveField& f, double& px, double& py) {
        double best = -1.0;
        for (int j = 0; j < f.nodesY; ++j)
            for (int i = 0; i < f.nodesX; ++i) {
                const double x = i * f.dx, y = j * f.dy;
                if (x < search.x0 || x > search.x1 || y < search.y0 || y > search.y1)
                    continue;
                const double e = f.energyDensity[size_t(j * f.nodesX + i)];
                if (e > best)
                    best = e, px = x, py = y;
            }
    };
    peak(b, out.baselinePeakX, out.baselinePeakY);
    peak(c, out.configuredPeakX, out.configuredPeakY);
    return out;
}

}  // namespace resonant::coupling
