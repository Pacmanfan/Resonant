#include "mechanics/InterfaceResponse.h"

#include <cmath>
#include <complex>
#include <cstdio>
#include <numbers>

namespace resonant::mechanics {

namespace {

using Complex = std::complex<double>;

std::string number(double v)
{
    char buffer[40];
    std::snprintf(buffer, sizeof buffer, "%.4g", v);
    return buffer;
}

}  // namespace

Result<SeriesResponse> seriesResponse(const std::vector<SeriesLayer>& layers, const std::vector<SeriesInterface>& interfaces, const SeriesLoad& load)
{
    using R = Result<SeriesResponse>;
    if (layers.empty())
        return R::failure("a stack has at least one layer");
    if (interfaces.size() + 1 != layers.size())
        return R::failure("a stack of " + std::to_string(layers.size()) + " layers has " + std::to_string(layers.size() - 1) + " interfaces, not " +
                          std::to_string(interfaces.size()));
    for (const auto& l : layers) {
        if (!(l.thickness > 0.0) || !(l.normalModulus > 0.0) || !(l.shearModulus > 0.0))
            return R::failure("the layer '" + l.id + "' needs a positive thickness and positive moduli");
        if (l.lossFactor < 0.0)
            return R::failure("the layer '" + l.id + "' has a negative loss factor");
    }
    for (const auto& i : interfaces) {
        if (i.kind == SeriesInterface::Kind::FiniteStiffness && (!(i.normalStiffness > 0.0) || !(i.shearStiffness > 0.0)))
            return R::failure("the finite-stiffness interface '" + i.id + "' needs positive normal and shear stiffnesses");
        if (i.kind == SeriesInterface::Kind::Frictional && i.friction < 0.0)
            return R::failure("the frictional interface '" + i.id + "' has a negative friction coefficient");
        if (i.lossFactor < 0.0)
            return R::failure("the interface '" + i.id + "' has a negative loss factor");
    }
    const double sigma = load.normalStress, tau = std::abs(load.shearStress);
    const double pressure = std::max(-sigma, 0.0);
    const double pi = std::numbers::pi;

    SeriesResponse out;
    double perfectNormal = 0.0, perfectShear = 0.0;  // compliances, m^3/N
    Complex normalCompliance = 0.0, shearCompliance = 0.0;
    double normalEnergyLoss = 0.0;  // sum eta_j c_j
    for (const auto& l : layers) {
        const double cn = l.thickness / l.normalModulus, cs = l.thickness / l.shearModulus;
        perfectNormal += cn;
        perfectShear += cs;
        normalCompliance += cn / Complex(1.0, l.lossFactor);
        shearCompliance += cs / Complex(1.0, l.lossFactor);
        normalEnergyLoss += l.lossFactor * cn;
        LayerResponse r;
        r.id = l.id;
        r.storedEnergy = 0.5 * (sigma * sigma * cn + tau * tau * cs);
        r.dissipatedPerCycle = pi * l.lossFactor * (sigma * sigma * cn + tau * tau * cs);
        out.layers.push_back(r);
    }
    out.normalStiffnessPerfect = 1.0 / perfectNormal;
    out.shearStiffnessPerfect = 1.0 / perfectShear;

    double realNormal = perfectNormal;  // sum of real compliances, for the energy form
    for (const auto& i : interfaces) {
        InterfaceResponse r;
        r.id = i.id;
        r.state = "bonded";
        double cn = 0.0, cs = 0.0;
        const bool spring = i.kind == SeriesInterface::Kind::FiniteStiffness;
        if (spring || std::isfinite(i.normalStiffness))
            cn = i.kind == SeriesInterface::Kind::Perfect ? 0.0 : 1.0 / i.normalStiffness;
        if (spring || (i.kind == SeriesInterface::Kind::Frictional && std::isfinite(i.shearStiffness)))
            cs = 1.0 / i.shearStiffness;
        // Contact: no tension across a frictional or sliding interface.
        const bool contact = i.kind == SeriesInterface::Kind::Frictional || i.kind == SeriesInterface::Kind::Sliding;
        if (contact && sigma > 0.0) {
            r.state = "open";
            out.carriesNormal = false;
            out.carriesShear = false;
            out.notes.push_back("the interface '" + i.id + "' carries no tension: under " + number(sigma) + " Pa it opens, and the stack carries neither the normal nor the shear stress");
        } else if (i.kind == SeriesInterface::Kind::Sliding) {
            r.state = "sliding";
            if (tau > 0.0) {
                out.carriesShear = false;
                out.notes.push_back("the sliding interface '" + i.id + "' transfers no shear: the stack carries none");
            }
        } else if (i.kind == SeriesInterface::Kind::Frictional) {
            const double capacity = i.friction * pressure;
            if (tau > capacity) {
                r.state = "slipping";
                out.carriesShear = false;
                out.notes.push_back("the shear stress " + number(tau) + " Pa exceeds mu p = " + number(capacity) + " Pa at '" + i.id +
                                    "': it slips, and the stack carries at most " + number(capacity) + " Pa");
            } else {
                r.state = "sticking";
            }
        }
        if (r.state != "open") {
            r.normalJump = sigma * cn;
            r.storedEnergy = 0.5 * sigma * sigma * cn;
            r.dissipatedPerCycle = pi * i.lossFactor * sigma * sigma * cn;
            normalCompliance += cn / Complex(1.0, i.lossFactor);
            normalEnergyLoss += i.lossFactor * cn;
            realNormal += cn;
        }
        if (r.state == "bonded" || r.state == "sticking") {
            r.shearJump = tau * cs;
            r.storedEnergy += 0.5 * tau * tau * cs;
            r.dissipatedPerCycle += pi * i.lossFactor * tau * tau * cs;
            shearCompliance += cs / Complex(1.0, i.lossFactor);
        } else if (r.state == "slipping") {
            // The slider at its capacity; the sticking spring stretched to it.
            const double capacity = i.friction * pressure;
            r.shearJump = std::numeric_limits<double>::infinity();
            r.storedEnergy += 0.5 * capacity * capacity * cs;
        }
        if (i.normalStrength && i.shearStrength && *i.normalStrength > 0.0 && *i.shearStrength > 0.0) {
            const double tn = std::max(sigma, 0.0) / *i.normalStrength, ts = (out.carriesShear ? tau : 0.0) / *i.shearStrength;
            r.failureIndex = tn * tn + ts * ts;
        }
        if (i.adhesionEnergy && *i.adhesionEnergy > 0.0)
            r.energyOverAdhesion = r.storedEnergy / *i.adhesionEnergy;
        out.interfaces.push_back(r);
    }

    if (out.carriesNormal) {
        const Complex k = 1.0 / normalCompliance;
        out.normalStiffness = k.real();
        out.normalLossFactor = k.imag() / k.real();
        out.normalLossFactorEnergy = normalEnergyLoss / realNormal;
    }
    if (out.carriesShear) {
        const Complex k = 1.0 / shearCompliance;
        out.shearStiffness = k.real();
        out.shearLossFactor = k.imag() / k.real();
    }
    for (const auto& l : out.layers) {
        out.storedEnergy += l.storedEnergy;
        out.dissipatedPerCycle += l.dissipatedPerCycle;
    }
    for (const auto& i : out.interfaces) {
        out.storedEnergy += i.storedEnergy;
        out.dissipatedPerCycle += i.dissipatedPerCycle;
    }
    if (out.storedEnergy > 0.0) {
        for (auto& l : out.layers)
            l.energyShare = l.storedEnergy / out.storedEnergy;
        for (auto& i : out.interfaces)
            i.energyShare = i.storedEnergy / out.storedEnergy;
    }
    return out;
}

double jenkinsDissipation(double stiffness, double slipTraction, double amplitude)
{
    if (!(stiffness > 0.0) || !(slipTraction >= 0.0) || !(amplitude > 0.0))
        return 0.0;
    const double stick = slipTraction / stiffness;
    return amplitude <= stick ? 0.0 : 4.0 * slipTraction * (amplitude - stick);
}

}  // namespace resonant::mechanics
