#include "mechanics/ModalHarvester.h"

#include <cmath>

namespace resonant::mechanics {


Result<ModalHarvesterModel> modalHarvester(const HarvesterSpec& spec, int modes, double rootStiffness)
{
    using R = Result<ModalHarvesterModel>;
    // The lumped model validates the specification and gives the capacitances, the
    // damping and the connection: one source for what both models share.
    auto lumped = harvesterModel(spec);
    if (!lumped.ok())
        return R::failure(lumped.message());
    const BeamSection section = beamSection(spec.plies);
    const double L = spec.length, b = spec.width;
    BeamModalSpec beam;
    beam.length = L;
    beam.bendingStiffness = section.bendingStiffness * b;
    beam.massPerLength = section.massPerArea * b;
    beam.tipMass = spec.tipMass;
    beam.rootStiffness = rootStiffness;
    beam.modes = modes;
    auto shapes = beamModes(beam);
    if (!shapes.ok())
        return R::failure(shapes.message());
    ModalHarvesterModel m;
    m.shapes = shapes.value().modes;
    m.capacitance = lumped.value().capacitance;
    m.layerCapacitance = lumped.value().layerCapacitance;
    m.dampingRatio = lumped.value().dampingRatio;
    m.dampingSource = lumped.value().dampingSource;
    m.neutralAxis = section.neutralAxis;
    m.bendingStiffness = beam.bendingStiffness;
    m.massPerLength = beam.massPerLength;
    for (const auto& pl : spec.piezo)
        m.layerOffset.push_back(section.centroid[pl.ply] - section.neutralAxis);
    m.layerTheta.assign(spec.piezo.size(), {});
    for (const BeamMode& shape : m.shapes) {
        m.mass.push_back(shape.modalMass);
        m.stiffness.push_back(shape.stiffness);
        m.damping.push_back(2.0 * m.dampingRatio * std::sqrt(shape.stiffness * shape.modalMass));
        m.shortCircuitHz.push_back(shape.frequency);
        double thetaSum = 0.0, thetaOverC = 0.0, invC = 0.0;
        for (size_t i = 0; i < spec.piezo.size(); ++i) {
            const PiezoLayer& pl = spec.piezo[i];
            const double e31 = pl.d31 * section.axialModulus[pl.ply];
            // The slope difference of the mode across the electrode, per metre: d phi / d s / L.
            const double theta = e31 * pl.poling * b * m.layerOffset[i] * (shape.slope(pl.end) - shape.slope(pl.start)) / L;
            m.layerTheta[i].push_back(theta);
            thetaSum += theta;
            thetaOverC += theta / m.layerCapacitance[i];
            invC += 1.0 / m.layerCapacitance[i];
        }
        m.theta.push_back(spec.connection == "series" ? thetaOverC / invC : thetaSum);
    }
    m.assumptions = {std::to_string(modes) + " bending mode(s) of the layered beam by Rayleigh-Ritz, each with its tip deflection as coordinate",
                     "Euler-Bernoulli bending of a narrow beam; perfect bonding of every layer",
                     "linear piezoelectricity; equipotential electrodes",
                     "viscous modal damping, the same ratio for every mode: " + m.dampingSource};
    for (const auto& a : shapes.value().assumptions)
        m.assumptions.push_back(a);
    return m;
}

}  // namespace resonant::mechanics
