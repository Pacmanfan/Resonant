#include "fpcm/Mechanisms.h"

namespace resonant::fpcm {

const std::vector<std::string>& families()
{
    static const std::vector<std::string> f = {"piezoelectric",   "ferroelectric", "electroactive-polymer", "liquid-crystal", "electrorheological",
                                               "magnetostrictive", "magnetic",     "thermal",               "phase-change",   "electrochemical"};
    return f;
}

const std::vector<Mechanism>& mechanisms()
{
    static const std::vector<Mechanism> m = {
        {"piezoelectric.induced-strain",
         "piezoelectric",
         "Converse piezoelectric strain and prestress",
         "implemented",
         {"electric-potential"},
         {"electric-field (from the electrodes' potentials)", "polarization (poled, fixed)"},
         {{"mechanical.strain", "geometric", "free: S = d E (the layer deforms; the shape changes)"},
          {"mechanical.prestress", "effective", "restrained: T = c^E S - e^T E, with S held by the structure: the induced stress -e^T E"}},
         {"the electrostatic potential in the piezoelectric layers (electrode boundary conditions)", "linear elasticity of the layered body"},
         {"mechanics/PiezoelectricSolid: the coupled displacement-potential finite elements with electrodes (REQ-CHAT-20261128-065)",
          "mechanics/PiezoelectricMaterials: tabulated PZT and PVDF constants"},
         {},
         "linear piezoelectricity: fields well below the coercive field, small strains, the poled state fixed; at a material point with the "
         "field uniform across a thin layer between full face electrodes (coupling/FpcmMechanisms) until the solved potential replaces it "
         "(REQ-CHAT-20261128-155)",
         "REQ-CHAT-20261128-154"},
        {"piezoelectric.shunt-stiffness",
         "piezoelectric",
         "Electrically shunted piezoelectric stiffness",
         "implemented",
         {"shunt-impedance"},
         {"the electrodes' shunt (open, short, a capacitance)"},
         {{"mechanical.stiffness", "effective",
           "the electrodes' charge condition: Y_eff = Y^E / (1 - k31^2 C^T / (C^T + C_s)) of the layer (k = k_sc + theta^2 / (C_p + C_s) of a "
           "mode), from short circuit (C_s infinite) to open circuit (C_s = 0); the material's c^E is unchanged"},
          {"mechanical.damping", "effective", "a resistive shunt dissipates: loss factor k31^2 x / (1 + (1 - k31^2) x^2), x = omega R C^T"}},
         {"the coupled structure-circuit system of each patch"},
         {"mechanics/TuningMechanisms: the capacitive shunt of one mode (REQ-CHAT-20261128-128)", "conversion/Transduction: the two-way coupled system"},
         {},
         "the 31 mode of a thin layer in uniaxial in-plane stress at a material point (coupling/FpcmMechanisms): Y_eff = Y^E / (1 - k31^2 C^T / "
         "(C^T + C_s)), complex with a resistive shunt; linear passive shunts (a negative capacitance is active, not modelled); switching at "
         "zero voltage (switching losses not modelled)",
         "REQ-CHAT-20261128-154"},
        {"piezoelectric.prestress-stiffening",
         "piezoelectric",
         "Stiffening by field-induced in-plane prestress",
         "interface",
         {"electric-potential"},
         {"in-plane stress resultant N (from the restrained converse strain)"},
         {{"mechanical.stiffness", "effective", "geometric stiffness of a prestressed plate: D grad^4 w - N grad^2 w (bending waves stiffen under tension)"}},
         {"a plate or membrane with geometric (stress) stiffness"},
         {"mechanics/TuningMechanisms: an axially preloaded beam k(T) = k0 (1 + T/P_E)", "mechanics/StructuralModel: Kirchhoff plates, pre-tensioned membranes"},
         {"the plate's geometric stiffness matrix from a prestress field (REQ-CHAT-20261128-156, -158)"},
         "small prestress against the buckling load; the field below the coercive field",
         "REQ-CHAT-20261128-156"},
        {"ferroelectric.domain-switching",
         "ferroelectric",
         "Ferroelectric domain switching",
         "interface",
         {"electric-field"},
         {"remanent polarization", "remanent strain"},
         {{"piezoelectric.coupling", "intrinsic", "the coupling tensor follows the remanent polarization (sign and magnitude)"},
          {"mechanical.strain", "geometric", "the remanent strain of switched domains"}},
         {"a hysteretic polarization model coupled to the piezoelectric solid"},
         {"electromagnetics/Hysteresis: a Preisach model (magnetic)"},
         {"a ferroelectric switching model (a Preisach or phase-field polarization law) and its calibration; not a voltage-to-stiffness lookup"},
         "not modelled",
         ""},
        {"electroactive.dielectric-elastomer",
         "electroactive-polymer",
         "Dielectric elastomer (Maxwell stress)",
         "interface",
         {"electric-potential"},
         {"stretch", "electric field"},
         {{"mechanical.strain", "geometric", "Maxwell pressure p = eps0 eps_r E^2 squeezes the film"},
          {"mechanical.stiffness", "effective", "the electrostatic stress softens the film (electromechanical instability at the pull-in stretch)"}},
         {"large-deformation hyperelasticity with an electrostatic stress", "breakdown and pull-in checks"},
         {},
         {"a hyperelastic large-strain solver; each polymer's own constitutive model"},
         "not modelled",
         ""},
        {"liquid-crystal.director",
         "liquid-crystal",
         "Field-driven molecular director orientation",
         "interface",
         {"electric-field"},
         {"director orientation (a unit vector field)"},
         {{"mechanical.stiffness", "intrinsic", "the anisotropic tensor rotates with the director: C(n) = R(n) C R(n)^T (molecular orientation, not grain rotation)"}},
         {"the director's balance of Frank elasticity and dielectric torque"},
         {"materials/MaterialField: tensor fields with their frames", "matter: orientations of regions"},
         {"the director equilibrium and dynamics (Frank constants, dielectric anisotropy, rotational viscosity)"},
         "not modelled",
         ""},
        {"electrorheological.yield",
         "electrorheological",
         "Electrorheological fluid yield and damping",
         "interface",
         {"electric-field"},
         {"field-dependent yield stress"},
         {{"mechanical.damping", "effective", "Bingham-like yield tau_y(E) and viscosity: energy dissipated per cycle"}},
         {"a field-dependent rheological model with its frequency and strain-rate range"},
         {},
         {"an electrorheological constitutive model and its range"},
         "not modelled",
         ""},
        {"magnetostrictive.bias",
         "magnetostrictive",
         "Magnetostriction about a bias field",
         "interface",
         {"magnetic-field"},
         {"bias field"},
         {{"mechanical.strain", "geometric", "linear magnetostriction about the bias: S = s^H T + d H"}},
         {"the coupled magnetostrictive rod or solid"},
         {"mechanics/Magnetostrictive: a linear rod about its bias (REQ-CHAT-20261126-020)"},
         {"the adapter to programmable regions; the bias-dependent constants (the delta-E effect) are not modelled"},
         "linear about the bias",
         ""},
        {"magnetic.permeability", "magnetic", "Field-dependent magnetic response", "interface", {"magnetic-field"}, {"magnetization"},
         {{"magnetic.permeability", "intrinsic", "a hysteretic B(H)"}}, {"a magnetostatic field solution"},
         {"electromagnetics/Hysteresis: Preisach"}, {"a magnetostatic solver for regions"}, "not modelled", ""},
        {"thermal.expansion-prestress", "thermal", "Thermally induced strain and prestress", "interface", {"temperature"}, {"temperature field"},
         {{"mechanical.prestress", "effective", "restrained thermal strain alpha dT: the stress -c alpha dT"}}, {"thermal and mechanical solution"},
         {"mechanics/ThermalLoads: thermal strain loads", "multiphysics: temperature-dependent property laws"},
         {"the adapter to programmable regions"}, "linear thermoelasticity", ""},
        {"phase-change.transformation", "phase-change", "Phase transformation of the material", "interface", {"temperature"}, {"phase fraction"},
         {{"mechanical.stiffness", "intrinsic", "the phases' stiffnesses mixed by the phase fraction"}}, {"a transformation kinetics model"},
         {"thermal/PhaseChange: latent heat and entropy"}, {"the transformation's constitutive model"}, "not modelled", ""},
        {"electrochemical.ionic", "electrochemical", "Ionic and electrochemical actuation", "interface", {"electric-potential"}, {"ion concentration"},
         {{"mechanical.strain", "geometric", "swelling with the ion concentration"}}, {"ion transport and swelling"}, {}, {"everything: no model"},
         "not modelled", ""},
    };
    return m;
}

const Mechanism* findMechanism(std::string_view id)
{
    for (const auto& m : mechanisms())
        if (m.id == id)
            return &m;
    return nullptr;
}

}  // namespace resonant::fpcm
