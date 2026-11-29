#include "metastructure/Fidelity.h"

namespace resonant::metastructure {

std::string_view toString(Fidelity fidelity)
{
    switch (fidelity) {
    case Fidelity::AnalyticalUnitCell: return "analytical unit-cell model";
    case Fidelity::ReducedOrder: return "reduced-order model";
    case Fidelity::Modal: return "modal model";
    case Fidelity::FrequencyDomainSpatial: return "frequency-domain spatial model";
    case Fidelity::TransientSpatial: return "transient spatial model";
    case Fidelity::FullyCoupledMultiphysics: return "fully coupled multiphysics model";
    }
    return "analytical unit-cell model";
}

const std::vector<Fidelity>& allFidelities()
{
    static const std::vector<Fidelity> all{Fidelity::AnalyticalUnitCell,     Fidelity::ReducedOrder,     Fidelity::Modal,
                                           Fidelity::FrequencyDomainSpatial, Fidelity::TransientSpatial, Fidelity::FullyCoupledMultiphysics};
    return all;
}

bool fidelityFromString(std::string_view text, Fidelity& out)
{
    for (Fidelity f : allFidelities())
        if (toString(f) == text) {
            out = f;
            return true;
        }
    return false;
}

std::vector<std::string> assumptionsOf(Fidelity fidelity)
{
    switch (fidelity) {
    case Fidelity::AnalyticalUnitCell:
        return {"one cell, infinitely repeated or in a stated finite number, described by closed-form relations",
                "valid for the wave type and direction the relations are derived for (plane waves along the stated axis)",
                "ends, finite width and fields the relations do not contain are left out"};
    case Fidelity::ReducedOrder:
        return {"a few lumped degrees of freedom stand for the structure",
                "valid while the lumped elements are small against the wavelength", "the field inside an element is not resolved"};
    case Fidelity::Modal:
        return {"eigenmodes of the discretized cell or structure; a Bloch analysis treats the cell as infinitely repeated",
                "accuracy is set by the discretization (basis size or mesh), reported as a convergence measure",
                "linear and lossless unless stated; a finite structure's ends are not in a Bloch analysis"};
    case Fidelity::FrequencyDomainSpatial:
        return {"the steady field in space at one frequency", "linear; transients and other frequencies are not in the result"};
    case Fidelity::TransientSpatial:
        return {"the field in space and time on a grid, from the stated equations",
                "accuracy is set by the cells per wavelength and the time step (numerical dispersion is reported)",
                "the structure is stepped at the cell size; features smaller than a few cells are not resolved"};
    case Fidelity::FullyCoupledMultiphysics:
        return {"several physical domains solved together with their exchange terms", "each domain keeps its own model's limits"};
    }
    return {};
}

}  // namespace resonant::metastructure
