#include "coupling/HarvesterStructures.h"

#include <cmath>
#include <numbers>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;
const TwoPort kIdentity = {Complex(1.0), Complex(0.0), Complex(0.0), Complex(1.0)};

TwoPort mul(const TwoPort& a, const TwoPort& b)
{
    return {a[0] * b[0] + a[1] * b[2], a[0] * b[1] + a[1] * b[3], a[2] * b[0] + a[3] * b[2], a[2] * b[1] + a[3] * b[3]};
}

std::array<Complex, 2> applyTwoPort(const TwoPort& t, const std::array<Complex, 2>& s)
{
    return {t[0] * s[0] + t[1] * s[1], t[2] * s[0] + t[3] * s[1]};
}

double area(double radius)
{
    return kPi * radius * radius;
}

// A fluid layer's (p, v) matrix as a (p, U) two-port of the channel's cross-section.
TwoPort layerTwoPort(const acoustics::AcousticLayer& layer, double radius, double f)
{
    const acoustics::TransferMatrix m = acoustics::layerTransferMatrix(layer, f);
    const double S = area(radius);
    return {m[0], m[1] / S, m[2] * S, m[3]};
}

TwoPort elementTwoPort(const StructureElement& e, double f)
{
    if (e.kind == "horn") {
        // manipulators/Horn's own Webster integration; the spec was validated when the network was built.
        auto t = manipulators::hornTransferMatrix(e.horn, f);
        return t.ok() ? t.value() : TwoPort{Complex(std::nan("")), Complex(0.0), Complex(0.0), Complex(std::nan(""))};
    }
    if (e.kind == "resonator-cell")
        return manipulators::resonatorDuctCell(e.resonator, f);
    return layerTwoPort(e.layer, e.inRadius, f);
}

double positive(const json& j, const char* key, std::string& missing)
{
    const double v = j.value(key, 0.0);
    if (!(v > 0.0) || !std::isfinite(v))
        missing = key;
    return v;
}

}  // namespace

Result<StructureNetwork> structureNetwork(const HarvesterStructure& structure, const BellMedium& medium)
{
    using R = Result<StructureNetwork>;
    StructureNetwork net;
    net.kind = structure.kind;
    if (structure.kind == "none")
        return net;
    const json& p = structure.parameters;
    std::string missing;
    auto fluidLayer = [&](double thickness) {
        acoustics::AcousticLayer l;
        l.thickness = thickness;
        l.density = medium.density;
        l.soundSpeed = medium.soundSpeed;
        l.attenuation = medium.attenuation;
        return l;
    };
    if (structure.kind == "duct") {
        StructureElement e;
        e.kind = "duct";
        e.inRadius = e.outRadius = positive(p, "radius", missing);
        e.length = positive(p, "length", missing);
        e.layer = fluidLayer(e.length);
        net.elements.push_back(e);
        net.assumptions.push_back("a rigid uniform channel: plane waves only, no boundary-layer loss at its walls");
    } else if (structure.kind == "horn") {
        StructureElement e;
        e.kind = "horn";
        const std::string profile = p.value("profile", std::string("exponential"));
        if (profile == "conical")
            e.horn.profile = manipulators::HornProfile::Conical;
        else if (profile == "exponential")
            e.horn.profile = manipulators::HornProfile::Exponential;
        else if (profile == "hyperbolic")
            e.horn.profile = manipulators::HornProfile::Hyperbolic;
        else
            return R::failure("a horn's profile is conical, exponential or hyperbolic");
        e.horn.mouthRadius = positive(p, "mouthRadius", missing);
        e.horn.throatRadius = positive(p, "throatRadius", missing);
        e.horn.length = positive(p, "length", missing);
        e.horn.flare = p.value("flare", e.horn.flare);
        e.horn.density = medium.density;
        e.horn.soundSpeed = medium.soundSpeed;
        e.horn.steps = p.value("steps", e.horn.steps);
        if (missing.empty()) {
            if (Status v = e.horn.validate(); !v)
                return R::failure("the horn: " + v.message());
            if (!(e.horn.mouthRadius > e.horn.throatRadius))
                return R::failure("the horn narrows from its mouth to its throat at the collector");
        }
        e.inRadius = e.horn.mouthRadius;
        e.outRadius = e.horn.throatRadius;
        e.length = e.horn.length;
        net.elements.push_back(e);
        net.assumptions.push_back("the Webster horn equation: a one-parameter wave whose front is nearly plane, a gradual flare, rigid lossless walls");
    } else if (structure.kind == "resonator-duct") {
        const double radius = positive(p, "radius", missing);
        const double spacing = positive(p, "spacing", missing);
        const int cells = p.value("cells", 0);
        if (cells < 1)
            return R::failure("a resonator duct has at least one cell");
        const json res = p.value("resonator", json::object());
        const std::vector<double> scale = p.value("cavityLengthScale", std::vector<double>{});
        if (!scale.empty() && int(scale.size()) != cells)
            return R::failure("the cavity-length scale of a graded resonator duct names every cell");
        for (int i = 0; i < cells && missing.empty(); ++i) {
            StructureElement e;
            e.kind = "resonator-cell";
            e.inRadius = e.outRadius = radius;
            e.length = spacing;
            e.resonator.ductRadius = radius;
            e.resonator.spacing = spacing;
            auto& h = e.resonator.resonator;
            h.neckRadius = positive(res, "neckRadius", missing);
            h.neckLength = positive(res, "neckLength", missing);
            h.cavityRadius = positive(res, "cavityRadius", missing);
            h.cavityLength = positive(res, "cavityLength", missing) * (scale.empty() ? 1.0 : scale[size_t(i)]);
            h.flanged = true;
            h.density = medium.density;
            h.soundSpeed = medium.soundSpeed;
            h.viscousLoss = res.value("viscousLoss", true);
            if (missing.empty())
                if (Status v = e.resonator.validate(); !v)
                    return R::failure("the resonator duct's cell " + std::to_string(i) + ": " + v.message());
            net.elements.push_back(e);
        }
        net.assumptions.push_back("Helmholtz side branches on a rigid channel (lumped, each opening into the channel without free-field radiation), plane "
                                  "waves between them");
    } else if (structure.kind == "layered") {
        const double radius = positive(p, "radius", missing);
        const int repeat = p.value("repeat", 1);
        if (repeat < 1)
            return R::failure("a layered structure repeats its layers at least once");
        const json layers = p.value("layers", json::array());
        if (layers.empty())
            return R::failure("a layered structure has at least one layer");
        for (int r = 0; r < repeat && missing.empty(); ++r)
            for (const json& l : layers) {
                StructureElement e;
                e.kind = "layer";
                e.inRadius = e.outRadius = radius;
                e.layer.thickness = positive(l, "thickness", missing);
                e.layer.density = positive(l, "density", missing);
                e.layer.soundSpeed = positive(l, "soundSpeed", missing);
                e.layer.attenuation = l.value("attenuation", 0.0);
                e.length = e.layer.thickness;
                net.elements.push_back(e);
            }
        net.assumptions.push_back("fluid layers filling the channel: plane waves at normal incidence, no shear (a solid layer is a fluid of its density "
                                  "and longitudinal speed, exact only at normal incidence)");
    } else {
        return R::failure("the acoustic structure '" + structure.kind + "' is not implemented: none, duct, horn, resonator-duct, layered");
    }
    if (!missing.empty())
        return R::failure("the " + structure.kind + " needs a positive '" + missing + "'");
    net.mouthRadius = net.elements.front().inRadius;
    net.exitRadius = net.elements.back().outRadius;
    for (const auto& e : net.elements)
        net.length += e.length;
    return net;
}

TwoPort structureTransfer(const StructureNetwork& network, double f)
{
    TwoPort t = kIdentity;
    for (const auto& e : network.elements)
        t = mul(t, elementTwoPort(e, f));
    return t;
}

StructureFlow structureFlow(const StructureNetwork& network, double f, Complex pEnd, Complex uEnd)
{
    StructureFlow out;
    std::array<Complex, 2> state = {pEnd, uEnd};
    out.outflow = 0.5 * std::real(pEnd * std::conj(uEnd));
    out.elementLoss.assign(network.elements.size(), 0.0);
    for (size_t i = network.elements.size(); i-- > 0;) {
        const StructureElement& e = network.elements[i];
        const std::array<Complex, 2> after = state;
        state = applyTwoPort(elementTwoPort(e, f), state);
        if (e.kind == "resonator-cell") {
            // The side branch at the cell's centre: half a segment before it.
            acoustics::AcousticLayer half;
            half.thickness = 0.5 * e.resonator.spacing;
            half.density = e.resonator.resonator.density;
            half.soundSpeed = e.resonator.resonator.soundSpeed;
            const std::array<Complex, 2> centre = applyTwoPort(layerTwoPort(half, e.inRadius, f), after);
            manipulators::HelmholtzSpec branch = e.resonator.resonator;
            branch.radiationLoss = false;
            const Complex z = manipulators::helmholtzImpedance(branch, f);
            out.elementLoss[i] = 0.5 * std::real(1.0 / z) * std::norm(centre[0]);
        } else {
            // A lossless element passes the flux on (its loss is the flux difference: zero without attenuation).
            out.elementLoss[i] = 0.5 * std::real(state[0] * std::conj(state[1])) - 0.5 * std::real(after[0] * std::conj(after[1]));
        }
        out.dissipated += out.elementLoss[i];
    }
    out.inflow = 0.5 * std::real(state[0] * std::conj(state[1]));
    return out;
}

std::vector<StructureStation> structureStations(const StructureNetwork& network, double f, Complex pEnd, Complex uEnd, int pointsPerDuct)
{
    // From the end towards the mouth: the state before each element is its matrix applied to the state after it.
    std::vector<StructureStation> back;
    double end = 0.0;
    for (const auto& e : network.elements)
        end += e.length;
    std::array<Complex, 2> state = {pEnd, uEnd};
    double position = end;
    back.push_back({position, network.elements.empty() ? network.exitRadius : network.elements.back().outRadius, state[0], state[1]});
    for (size_t i = network.elements.size(); i-- > 0;) {
        const StructureElement& e = network.elements[i];
        const std::array<Complex, 2> after = state;
        if ((e.kind == "duct" || e.kind == "layer") && pointsPerDuct > 1) {
            for (int k = 1; k < pointsPerDuct; ++k) {
                acoustics::AcousticLayer part = e.layer;
                part.thickness = e.layer.thickness * double(k) / pointsPerDuct;
                const auto s = applyTwoPort(layerTwoPort(part, e.inRadius, f), after);
                back.push_back({position - e.length * double(k) / pointsPerDuct, e.inRadius, s[0], s[1]});
            }
        }
        state = applyTwoPort(elementTwoPort(e, f), after);
        position -= e.length;
        back.push_back({position, e.inRadius, state[0], state[1]});
    }
    return {back.rbegin(), back.rend()};
}

}  // namespace resonant::coupling
