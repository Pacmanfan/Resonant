#include "acoustics/BlochModes.h"

#include <cmath>
#include <numbers>

namespace resonant::acoustics {

nlohmann::json BlochModeReport::toJson(bool withField) const
{
    nlohmann::json j{{"band", band}, {"wavevector", {wavevector.x(), wavevector.y(), wavevector.z()}}, {"frequencyHz", frequencyHz},
                     {"matrixEnergyFraction", matrixEnergyFraction}, {"regionEnergyFraction", regionEnergyFraction},
                     {"matrixCompressibilityFraction", matrixCompressibilityFraction},
                     {"regionCompressibilityFraction", regionCompressibilityFraction}, {"matrixPressureFraction", matrixPressureFraction},
                     {"matrixAreaFraction", matrixAreaFraction}, {"regionPressureFraction", regionPressureFraction},
                     {"regionAreaFraction", regionAreaFraction}, {"peakPosition", {peakPosition.x(), peakPosition.y(), peakPosition.z()}},
                     {"participation", participation},
                     {"groupVelocity", groupVelocity}, {"groupVelocityRatio", groupVelocityRatio}, {"mirrorParity", mirrorParity},
                     {"mirror", mirror}, {"degenerate", degenerate}, {"classification", classification}, {"evidence", evidence}};
    if (withField)
        j["field"] = {{"gridSize", gridSize}, {"real", real}, {"imaginary", imaginary}};
    return j;
}

Result<BlochModeReport> inspectBlochMode(const metastructure::UnitCell& cell, const StructureMaterials& materials, const Vec3& k, int band,
                                         const BlochOptions& requested, int gridSize, const Vec3& direction)
{
    using R = Result<BlochModeReport>;
    using namespace metastructure;
    BlochOptions options = requested;
    options.bands = std::max(options.bands, band + 2);
    auto prepared = BlochCell::create(cell, materials, options);
    if (!prepared)
        return R::failure(prepared.message());
    const BlochCell& bloch = prepared.value();
    if (band < 0 || static_cast<size_t>(band) >= bloch.basisSize())
        return R::failure("band " + std::to_string(band) + " does not exist in this truncation");
    if (gridSize < 8 || gridSize > 512)
        return R::failure("the mode grid has 8 to 512 points per translation");
    const int d = cell.lattice.dimensions;
    if (d > 2)
        return R::failure("mode inspection is available for one- and two-dimensional cells");
    Eigen::MatrixXcd amplitudes;
    const std::vector<double> f = bloch.modes(k, options.bands, amplitudes);
    BlochModeReport out;
    out.band = band;
    out.wavevector = k;
    out.frequencyHz = f[static_cast<size_t>(band)];
    for (size_t n = 0; n < f.size(); ++n)
        if (static_cast<int>(n) != band && std::abs(f[n] - out.frequencyHz) <= 1e-4 * std::max(1.0, out.frequencyHz))
            out.degenerate = true;
    const Eigen::VectorXcd mode = amplitudes.col(band);

    // The field and the energy shares, on the cell's grid.
    const int n1 = gridSize, n2 = d > 1 ? gridSize : 1;
    out.gridSize = gridSize;
    std::vector<Complex> p(static_cast<size_t>(n1) * static_cast<size_t>(n2));
    double peak = 0.0, sum2 = 0.0, sum4 = 0.0, energy = 0.0, compliance = 0.0;
    std::map<std::string, double> regionEnergy, regionCompliance, regionPressure, regionArea;
    double matrixEnergy = 0.0, matrixCompliance = 0.0, matrixPressure = 0.0, matrixArea = 0.0;
    for (const CellRegion& r : cell.regions) {
        regionEnergy[r.id] = 0.0;
        regionCompliance[r.id] = 0.0;
        regionPressure[r.id] = 0.0;
        regionArea[r.id] = 0.0;
    }
    for (int j = 0; j < n2; ++j)
        for (int i = 0; i < n1; ++i) {
            const Vec3 x = cell.lattice.position(Vec3((i + 0.5) / n1, d > 1 ? (j + 0.5) / n2 : 0.0, 0.0));
            const Complex value = bloch.pressureAt(k, mode, x);
            p[static_cast<size_t>(j) * static_cast<size_t>(n1) + static_cast<size_t>(i)] = value;
            const double m2 = std::norm(value);
            if (std::sqrt(m2) > peak) {
                peak = std::sqrt(m2);
                out.peakPosition = Vec3((i + 0.5) / n1, d > 1 ? (j + 0.5) / n2 : 0.0, 0.0);
            }
            sum2 += m2;
            sum4 += m2 * m2;
            const CellRegion* r = cell.regionAt(x);
            const StructureMaterial* m = materials.find(r ? r->materialId : cell.matrixMaterialId);
            const double c = 1.0 / m->bulkModulus();
            energy += m2 * c;
            compliance += c;
            (r ? regionEnergy[r->id] : matrixEnergy) += m2 * c;
            (r ? regionCompliance[r->id] : matrixCompliance) += c;
            (r ? regionPressure[r->id] : matrixPressure) += m2;
            (r ? regionArea[r->id] : matrixArea) += 1.0;
        }
    const double count = static_cast<double>(p.size());
    out.participation = sum4 > 0.0 ? (sum2 / count) * (sum2 / count) / (sum4 / count) : 0.0;
    out.matrixEnergyFraction = energy > 0.0 ? matrixEnergy / energy : 0.0;
    out.matrixCompressibilityFraction = matrixCompliance / compliance;
    out.matrixPressureFraction = sum2 > 0.0 ? matrixPressure / sum2 : 0.0;
    out.matrixAreaFraction = matrixArea / count;
    for (const auto& [id, e] : regionEnergy) {
        out.regionEnergyFraction[id] = energy > 0.0 ? e / energy : 0.0;
        out.regionCompressibilityFraction[id] = regionCompliance[id] / compliance;
        out.regionPressureFraction[id] = sum2 > 0.0 ? regionPressure[id] / sum2 : 0.0;
        out.regionAreaFraction[id] = regionArea[id] / count;
    }
    // Fix the arbitrary phase so that the largest value is real and positive, and normalize.
    Complex phase = 1.0;
    for (const Complex& v : p)
        if (std::abs(v) >= peak * (1.0 - 1e-12)) {
            phase = std::conj(v) / std::abs(v);
            break;
        }
    out.real.reserve(p.size());
    out.imaginary.reserve(p.size());
    for (const Complex& v : p) {
        const Complex w = peak > 0.0 ? v * phase / peak : Complex(0.0);
        out.real.push_back(w.real());
        out.imaginary.push_back(w.imag());
    }

    // Group velocity along the wavevector, by a centred difference of this band.
    const Vec3 along = k.norm() > 1e-9 * cell.lattice.reciprocal()[0].norm() ? Vec3(k.normalized()) : Vec3(direction.normalized());
    const double dk = 1e-4 * cell.lattice.reciprocal()[0].norm();
    const std::vector<double> fPlus = bloch.frequencies(k + dk * along, band + 1), fMinus = bloch.frequencies(k - dk * along, band + 1);
    out.groupVelocity = 2.0 * std::numbers::pi * (fPlus[static_cast<size_t>(band)] - fMinus[static_cast<size_t>(band)]) / (2.0 * dk);
    const double qLong = 1e-3 * cell.lattice.reciprocal()[0].norm();
    const double longSpeed = 2.0 * std::numbers::pi * bloch.frequencies(qLong * along, 1)[0] / qLong;
    out.groupVelocityRatio = longSpeed > 0.0 ? out.groupVelocity / longSpeed : 0.0;

    // Mirror parity: for a two-dimensional cell with the mirror that keeps the wavevector's line.
    if (d == 2 && !out.degenerate) {
        const std::vector<std::string> symmetries = cell.symmetries();
        const bool alongX = std::abs(along.y()) < 1e-9, alongY = std::abs(along.x()) < 1e-9;
        const char* name = alongX ? "mirror-y" : alongY ? "mirror-x" : nullptr;
        if (name && std::find(symmetries.begin(), symmetries.end(), name) != symmetries.end()) {
            out.mirror = name;
            // Compare p at a point and at its mirror image about the cell's centre.
            const Vec3 c = cell.lattice.position(Vec3(0.5, 0.5, 0.0));
            Complex overlap = 0.0;
            double norm = 0.0;
            for (int j = 0; j < n2; ++j)
                for (int i = 0; i < n1; ++i) {
                    const Vec3 x = cell.lattice.position(Vec3((i + 0.5) / n1, (j + 0.5) / n2, 0.0));
                    Vec3 image = x;
                    if (alongX)
                        image.y() = 2.0 * c.y() - x.y();
                    else
                        image.x() = 2.0 * c.x() - x.x();
                    const Complex a = p[static_cast<size_t>(j) * static_cast<size_t>(n1) + static_cast<size_t>(i)];
                    const Complex b = bloch.pressureAt(k, mode, image);
                    overlap += std::conj(a) * b;
                    norm += std::norm(a);
                }
            const double parity = norm > 0.0 ? (overlap / norm).real() : 0.0;
            if (parity > 0.98)
                out.mirrorParity = 1;
            else if (parity < -0.98)
                out.mirrorParity = -1;
            out.evidence.push_back("overlap of the mode with its image under " + std::string(name) + ": " + std::to_string(parity));
        } else {
            out.mirror = name ? "the cell does not have the mirror that keeps this wavevector" : "the wavevector is not along a mirror line that is tested";
        }
    } else if (out.degenerate) {
        out.mirror = "degenerate with another band: a parity of one mode is not defined";
    }

    // Classification, with the numbers it rests on.
    std::string concentratedIn;
    for (const auto& [id, share] : out.regionPressureFraction)
        if (share > 0.6 && share > 2.0 * out.regionAreaFraction[id])
            concentratedIn = id;
    const bool flat = std::abs(out.groupVelocityRatio) < 0.05 && k.norm() > 1e-9 * cell.lattice.reciprocal()[0].norm();
    if (!concentratedIn.empty()) {
        out.classification.push_back("concentrated in " + concentratedIn);
        out.evidence.push_back(std::to_string(100.0 * out.regionPressureFraction[concentratedIn]) + " % of |p|^2 in region '" + concentratedIn +
                               "', which covers " + std::to_string(100.0 * out.regionAreaFraction[concentratedIn]) + " % of the cell");
    } else if (out.participation < 0.25) {
        out.classification.push_back("concentrated");
        out.evidence.push_back("participation ratio " + std::to_string(out.participation) + ": the pressure sits in a small part of the cell");
    }
    if (out.mirrorParity == -1)
        out.classification.push_back("antisymmetric (deaf)");
    if (flat) {
        out.classification.push_back("flat band");
        out.evidence.push_back("group velocity " + std::to_string(out.groupVelocityRatio) + " of the long-wave speed");
    }
    if (concentratedIn.empty() && out.participation > 0.5) {
        out.classification.push_back("extended");
        out.evidence.push_back("participation ratio " + std::to_string(out.participation));
    }
    if (out.classification.empty()) {
        out.classification.push_back("unclassified");
        out.evidence.push_back("participation ratio " + std::to_string(out.participation) + ", group velocity ratio " +
                               std::to_string(out.groupVelocityRatio) + ": neither clearly extended nor clearly concentrated");
    }
    return out;
}

}  // namespace resonant::acoustics
