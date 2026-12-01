#include "mechanics/HarmonicPower.h"

namespace resonant::mechanics {

Result<HarmonicPower> harmonicPower(const StructuralModel& model, const SystemMatrices& system, const Eigen::VectorXcd& field,
                                    const std::vector<ForceInput>& forces, double omega, const Damping& damping)
{
    if (damping.kind == DampingKind::ModalRatio)
        return Result<HarmonicPower>::failure("modal-ratio damping has no damping matrix: its dissipated power is not defined here");
    if (static_cast<size_t>(field.size()) != model.dofCount())
        return Result<HarmonicPower>::failure("the field does not have the model's dofs");
    if (!(omega > 0.0))
        return Result<HarmonicPower>::failure("the angular frequency must be positive");
    Eigen::VectorXcd f = Eigen::VectorXcd::Zero(field.size());
    for (const ForceInput& in : forces) {
        if (in.pattern.size() != field.size())
            return Result<HarmonicPower>::failure("a force pattern does not have the model's dofs");
        f += in.pattern.cast<std::complex<double>>() * in.phasor(omega);
    }
    HarmonicPower p;
    p.input = 0.5 * omega * (f.array() * field.conjugate().array()).imag().sum();
    Eigen::VectorXcd u(static_cast<Eigen::Index>(system.map.freeCount()));
    for (size_t k = 0; k < system.map.freeCount(); ++k)
        u(static_cast<Eigen::Index>(k)) = field(static_cast<Eigen::Index>(system.map.model[k]));
    const Eigen::SparseMatrix<std::complex<double>> z = dynamicStiffness(system, omega, damping);
    const Eigen::SparseMatrix<double> zi = z.imag();
    p.dissipated = 0.5 * omega * (u.adjoint() * (zi.cast<std::complex<double>>() * u))(0).real();
    p.kinetic = 0.25 * omega * omega * (u.adjoint() * (system.mass.cast<std::complex<double>>() * u))(0).real();
    p.strain = 0.25 * (u.adjoint() * (system.stiffness.cast<std::complex<double>>() * u))(0).real();
    return p;
}

}  // namespace resonant::mechanics
