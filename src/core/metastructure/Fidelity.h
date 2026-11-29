#pragma once

// The fidelity of a result about an engineered wave structure (RES-META-014,
// RES-META-018): six classes, each with what it assumes. Every analysis of
// such a structure names one, next to its own model description.
#include <string>
#include <string_view>
#include <vector>

namespace resonant::metastructure {

enum class Fidelity {
    AnalyticalUnitCell,      // closed-form relations of one cell (transfer matrices, lumped dispersion)
    ReducedOrder,            // a few degrees of freedom stand for the structure (lumped resonators, circuits)
    Modal,                   // eigenmodes of a cell or a structure (Bloch eigenproblems, modal superposition)
    FrequencyDomainSpatial,  // the field in space at one frequency
    TransientSpatial,        // the field in space and time
    FullyCoupledMultiphysics // several domains solved together
};

std::string_view toString(Fidelity fidelity);
bool fidelityFromString(std::string_view text, Fidelity& out);
// What the class assumes and where it stops being valid, as sentences for a result's notes.
std::vector<std::string> assumptionsOf(Fidelity fidelity);
const std::vector<Fidelity>& allFidelities();

}  // namespace resonant::metastructure
