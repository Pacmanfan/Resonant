#include "mechanics/PiezoelectricMaterials.h"

#include <cmath>

namespace resonant::mechanics {

namespace {

constexpr double kEps0 = 8.8541878128e-12;

// A poled ceramic (6mm symmetry) from its strain-charge data: compliances in 1e-12 m^2/N,
// d in pC/N, relative permittivities at constant stress.
PiezoelectricConstants ceramic(const char* name, const char* provenance, double s11, double s12, double s13, double s33, double s44, double s66,
                               double d31, double d33, double d15, double eps11T, double eps33T, double density)
{
    Eigen::Matrix<double, 6, 6> s = Eigen::Matrix<double, 6, 6>::Zero();
    // Voigt order xx yy zz xy yz zx (engineering shear).
    s(0, 0) = s(1, 1) = s11;
    s(0, 1) = s(1, 0) = s12;
    s(0, 2) = s(2, 0) = s(1, 2) = s(2, 1) = s13;
    s(2, 2) = s33;
    s(3, 3) = s66;
    s(4, 4) = s(5, 5) = s44;
    s *= 1e-12;
    Eigen::Matrix<double, 3, 6> d = Eigen::Matrix<double, 3, 6>::Zero();
    d(2, 0) = d(2, 1) = d31 * 1e-12;
    d(2, 2) = d33 * 1e-12;
    d(0, 5) = d(1, 4) = d15 * 1e-12;
    const Eigen::Matrix3d epsT = Eigen::Vector3d(eps11T * kEps0, eps11T * kEps0, eps33T * kEps0).asDiagonal();
    auto k = PiezoelectricConstants::fromStrainCharge(s, d, epsT, density, name, provenance);
    return k.ok() ? k.take() : PiezoelectricConstants{};
}

}  // namespace

const std::vector<PiezoelectricConstants>& piezoelectricCatalog()
{
    static const std::vector<PiezoelectricConstants> catalog = {
        PiezoelectricConstants::pzt5a(),
        ceramic("PZT-5H", "commonly tabulated strain-charge constants of a soft PZT (Berlincourt et al.; Jaffe, Cook and Jaffe); batches differ by 10-20 %",
                16.5, -4.78, -8.45, 20.7, 43.5, 42.6, -274.0, 593.0, 741.0, 3130.0, 3400.0, 7500.0),
        ceramic("PZT-4", "commonly tabulated strain-charge constants of a hard PZT (Berlincourt et al.; Jaffe, Cook and Jaffe); batches differ by 10-20 %",
                12.3, -4.05, -5.31, 15.5, 39.0, 32.7, -123.0, 289.0, 496.0, 1475.0, 1300.0, 7500.0),
    };
    return catalog;
}

Result<PiezoelectricConstants> piezoelectricMaterial(const std::string& name)
{
    std::string known;
    for (const auto& k : piezoelectricCatalog()) {
        if (k.name == name)
            return k;
        known += (known.empty() ? "" : ", ") + k.name;
    }
    return Result<PiezoelectricConstants>::failure("no piezoelectric material '" + name + "' is tabulated (known: " + known +
                                                   "); state its constants instead");
}

Result<BeamPiezoReduction> beamReduction(const PiezoelectricConstants& k)
{
    using R = Result<BeamPiezoReduction>;
    if (Status s = k.validate(); !s)
        return R::failure(s.message());
    const Eigen::Matrix<double, 6, 6> sE = k.cE.inverse();
    const Eigen::Matrix<double, 3, 6> d = k.d();
    const Eigen::Matrix3d epsT = k.epsT();
    const double s11 = sE(0, 0), s22 = sE(1, 1);
    if (std::abs(s11 - s22) > 1e-6 * std::abs(s11) || std::abs(d(2, 0) - d(2, 1)) > 1e-6 * std::abs(d(2, 0)) + 1e-18)
        return R::failure("'" + k.name + "' is not transversely isotropic about its poling axis: the beam's direction in the plane must be stated");
    if (d(2, 0) == 0.0)
        return R::failure("'" + k.name + "' has no d31: a bending layer poled across its thickness would not couple");
    BeamPiezoReduction r;
    r.material = k.name;
    r.youngsModulus = 1.0 / s11;
    r.poissonRatio = -sE(0, 1) / s11;
    r.density = k.density;
    r.d31 = d(2, 0);
    r.d33 = d(2, 2);
    r.e31Beam = r.d31 / s11;
    r.eps33T = epsT(2, 2) / kEps0;
    r.eps33Beam = (epsT(2, 2) - r.d31 * r.d31 / s11) / kEps0;
    r.k31Squared = r.d31 * r.d31 / (s11 * epsT(2, 2));
    if (!(r.eps33Beam > 0.0) || !(r.k31Squared < 1.0))
        return R::failure("'" + k.name + "' has a coupling factor k31 of one or more: its constants are inconsistent");
    r.assumptions = {"uniaxial stress along the beam in the layer (a narrow beam: T2 = T3 = 0)",
                     "the electric field across the thickness only, uniform between the electrodes",
                     "the material's 3-axis is the poling axis, across the layer; transverse isotropy about it"};
    return r;
}

}  // namespace resonant::mechanics
