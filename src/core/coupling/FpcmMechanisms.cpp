#include "coupling/FpcmMechanisms.h"

#include "fpcm/Mechanisms.h"
#include "mechanics/PiezoelectricMaterials.h"

#include <cmath>
#include <numbers>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kEps0 = 8.8541878128e-12;
constexpr double kPi = std::numbers::pi;

const fpcm::ControlInput* controlOfKind(const fpcm::FieldResponsiveMaterial& m, const std::string& kind)
{
    for (const auto& c : m.controls)
        if (c.kind == kind)
            return &c;
    return nullptr;
}

void classify(const fpcm::FieldResponsiveMaterial& m, const FpcmCellInput& in, FpcmResponse& out)
{
    for (const auto& c : m.controls) {
        auto it = in.controls.find(c.id);
        if (it == in.controls.end())
            continue;
        const fpcm::Envelope e = m.envelope.classify(c.kind, it->second);
        out.envelope[c.id] = std::string(fpcm::toString(e));
        if (e == fpcm::Envelope::Unsupported)
            out.warnings.push_back("the control '" + c.id + "' = " + std::to_string(it->second) + " " + c.unit + " is " + std::string(fpcm::toString(e)) +
                                   ": the result is not supported by the material's data");
        else if (e != fpcm::Envelope::Validated)
            out.warnings.push_back("the control '" + c.id + "' is " + std::string(fpcm::toString(e)));
    }
}

Result<FpcmResponse> inducedStrain(const fpcm::FieldResponsiveMaterial& m, const FpcmPiezoConstants& k, const FpcmCellInput& in)
{
    using R = Result<FpcmResponse>;
    const fpcm::ControlInput* v = controlOfKind(m, "electric-potential");
    if (!v)
        return R::failure("'" + m.id + "' has no electric-potential control: the converse strain needs the electrodes' potential difference");
    auto it = in.controls.find(v->id);
    if (it == in.controls.end())
        return R::failure("the cell's control '" + v->id + "' (V) is not given");
    if (!(in.thickness > 0.0))
        return R::failure("the layer's thickness between the electrodes must be positive (m)");
    FpcmResponse out;
    out.fidelity = "material point; reduced-order field: uniform across the layer between full face electrodes (no fringing)";
    const double E = it->second / in.thickness;
    out.electricField = E;
    const double s11 = 1.0 / k.youngsModulus, s12 = -k.poissonRatio * s11;
    FpcmPropertyValue strain{"mechanical.strain", "geometric", "1", {k.d31 * E, k.d31 * E, k.d33 * E}, {},
                             "free layer: S1 = S2 = d31 E3, S3 = d33 E3 (the shape changes; c^E unchanged)"};
    FpcmPropertyValue prestress{"mechanical.prestress", "effective", "Pa", {-k.d31 * E / (s11 + s12), -k.d31 * E / s11}, {},
                                "restrained in plane: T1 = T2 = -d31 E3 / (s11 + s12) (biaxial); T1 = -d31 E3 / s11 (a strip, uniaxial); c^E unchanged"};
    out.properties = {strain, prestress};
    out.assumptions = {"linear piezoelectricity about the poled state: the field well below the coercive field (the envelope states its range)",
                       "a thin layer: the field across the thickness only (E3), in-plane stresses only (plane stress, T3 = 0)",
                       "the constants: " + k.material};
    return out;
}

Result<FpcmResponse> shuntStiffness(const fpcm::FieldResponsiveMaterial& m, const FpcmPiezoConstants& k, const FpcmCellInput& in)
{
    using R = Result<FpcmResponse>;
    (void)m;
    if (!in.shunt)
        return R::failure("the shunt-stiffness mechanism needs the cell's shunt (open, short, capacitance, resistance or resistance-capacitance)");
    if (!(in.thickness > 0.0) || !(in.area > 0.0))
        return R::failure("the shunted cell needs its layer thickness (m) and electrode area (m^2)");
    const FpcmShunt& s = *in.shunt;
    const double CT = k.eps33T * in.area / in.thickness;  // the free (stress-free) capacitance
    const double w = 2.0 * kPi * in.frequency;
    using C = std::complex<double>;
    // The fraction C^T / (C^T + C_s) of the open-circuit stiffening that the shunt leaves.
    C fraction;
    if (s.kind == "open") {
        fraction = 1.0;
    } else if (s.kind == "short") {
        fraction = 0.0;
    } else if (s.kind == "capacitance") {
        if (!(s.capacitance >= 0.0))
            return R::failure("a shunt capacitance cannot be negative here: a negative capacitance is an active circuit, not modelled");
        fraction = CT / (CT + s.capacitance);
    } else if (s.kind == "resistance" || s.kind == "resistance-capacitance") {
        if (!(s.resistance > 0.0))
            return R::failure("a resistive shunt needs a positive resistance (ohm)");
        if (!(w > 0.0))
            return R::failure("a resistive shunt's effect depends on the frequency: give it (Hz)");
        if (s.kind == "resistance-capacitance" && !(s.capacitance >= 0.0))
            return R::failure("a shunt capacitance cannot be negative here");
        // C_s = Y_s / (j omega), Y_s = 1/R (+ j omega C).
        const C Cs = (1.0 / s.resistance + C(0.0, w * (s.kind == "resistance" ? 0.0 : s.capacitance))) / C(0.0, w);
        fraction = CT / (CT + Cs);
    } else {
        return R::failure("unknown shunt '" + s.kind + "' (open, short, capacitance, resistance, resistance-capacitance)");
    }
    const C Y = k.youngsModulus / (1.0 - k.k31Squared * fraction);
    FpcmResponse out;
    out.fidelity = "material point, uniaxial in-plane stress (the 31 mode), a linear passive shunt";
    FpcmPropertyValue stiffness{"mechanical.stiffness", "effective", "Pa", {Y.real(), Y.imag() / Y.real()}, Y,
                                "Y_eff = Y^E / (1 - k31^2 C^T / (C^T + C_s)): [real part (Pa), loss factor]; the material's c^E is unchanged"};
    out.properties = {stiffness};
    out.assumptions = {"uniaxial in-plane stress along 1, the field across the thickness (the 31 mode of a thin layer)",
                       "a linear passive shunt; switching between shunts at zero voltage (switching losses not modelled)",
                       "the constants: " + k.material, "the free capacitance C^T = eps33^T A / t = " + std::to_string(CT) + " F"};
    return out;
}

}  // namespace

const FpcmPropertyValue* FpcmResponse::property(const std::string& id) const
{
    for (const auto& p : properties)
        if (p.property == id)
            return &p;
    return nullptr;
}

json FpcmResponse::toJson() const
{
    json props = json::array();
    for (const auto& p : properties) {
        json j{{"property", p.property}, {"kind", p.kind}, {"unit", p.unit}, {"values", p.values}, {"relation", p.relation}};
        if (p.complexValue != std::complex<double>(0.0, 0.0))
            j["complex"] = {p.complexValue.real(), p.complexValue.imag()};
        props.push_back(j);
    }
    return {{"mechanism", mechanism}, {"material", material},   {"materialRevision", materialRevision}, {"fidelity", fidelity},
            {"electricField", {{"value", electricField}, {"unit", "V/m"}}}, {"properties", props}, {"envelope", envelope},
            {"assumptions", assumptions}, {"warnings", warnings}};
}

const std::vector<std::string>& implementedMechanisms()
{
    static const std::vector<std::string> ids = {"piezoelectric.induced-strain", "piezoelectric.shunt-stiffness"};
    return ids;
}

Result<FpcmPiezoConstants> fpcmPiezoConstants(const fpcm::FieldResponsiveMaterial& m)
{
    using R = Result<FpcmPiezoConstants>;
    if (m.material.source != "piezoelectric-catalog")
        return R::failure("'" + m.id + "' references a " + m.material.source +
                          " material: the piezoelectric mechanisms read the tabulated tensors (source piezoelectric-catalog)");
    auto c = mechanics::piezoelectricMaterial(m.material.reference);
    if (!c)
        return R::failure(c.message());
    auto red = mechanics::beamReduction(c.value());
    if (!red)
        return R::failure(red.message());
    FpcmPiezoConstants k;
    k.material = m.material.reference + " (" + c.value().provenance + ")";
    k.youngsModulus = red.value().youngsModulus;
    k.poissonRatio = red.value().poissonRatio;
    k.d31 = red.value().d31;
    k.d33 = red.value().d33;
    k.eps33T = red.value().eps33T * kEps0;
    auto use = [&](const char* key, double& value, double scale = 1.0) {
        auto it = m.parameters.find(key);
        if (it != m.parameters.end()) {
            value = it->second.value * scale;
            k.sources.push_back(std::string(key) + ": the material's own (" + it->second.provenance + ")");
        } else {
            k.sources.push_back(std::string(key) + ": " + m.material.reference + " tabulated");
        }
    };
    use("youngsModulus", k.youngsModulus);
    use("poissonRatio", k.poissonRatio);
    use("d31", k.d31);
    use("d33", k.d33);
    use("eps33T", k.eps33T, kEps0);  // relative permittivity
    if (!(k.youngsModulus > 0.0) || !(k.eps33T > 0.0) || !(k.poissonRatio > -1.0 && k.poissonRatio < 0.5))
        return R::failure("'" + m.id + "': the modulus and permittivity must be positive and the Poisson ratio between -1 and 0.5");
    k.k31Squared = k.d31 * k.d31 * k.youngsModulus / k.eps33T;
    if (!(k.k31Squared < 1.0))
        return R::failure("'" + m.id + "': the coupling k31^2 = d31^2 / (s11^E eps33^T) must be below one (it is " + std::to_string(k.k31Squared) + ")");
    return k;
}

Result<FpcmResponse> evaluateMechanism(const fpcm::FieldResponsiveMaterial& m, const FpcmCellInput& in)
{
    using R = Result<FpcmResponse>;
    if (Status v = m.validate(); !v)
        return R::failure(v.message());
    const fpcm::Mechanism* mech = fpcm::findMechanism(m.mechanism);
    if (!mech || mech->status != "implemented")
        return R::failure("the mechanism '" + m.mechanism + "' is an interface: its physics is not implemented" +
                          (mech && !mech->missing.empty() ? " (missing: " + mech->missing.front() + ")" : std::string()));
    auto k = fpcmPiezoConstants(m);
    if (!k)
        return R::failure(k.message());
    Result<FpcmResponse> r = m.mechanism == "piezoelectric.induced-strain"   ? inducedStrain(m, k.value(), in)
                             : m.mechanism == "piezoelectric.shunt-stiffness" ? shuntStiffness(m, k.value(), in)
                                                                              : R::failure("no evaluator for '" + m.mechanism + "'");
    if (!r)
        return r;
    FpcmResponse out = r.take();
    out.mechanism = m.mechanism;
    out.material = m.id;
    out.materialRevision = m.revision();
    classify(m, in, out);
    for (const auto& s : k.value().sources)
        out.assumptions.push_back(s);
    return out;
}

}  // namespace resonant::coupling
