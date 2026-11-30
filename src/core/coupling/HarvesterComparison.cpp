#include "coupling/HarvesterComparison.h"

#include "coupling/HarvesterMaterials.h"

#include <algorithm>
#include <cmath>

namespace resonant::coupling {

using nlohmann::json;

namespace {

json quantity(double value, const char* unit)
{
    return {{"value", value}, {"unit", unit}};
}

double ratio(double a, double b)
{
    return b > 0.0 ? a / b : 0.0;
}

bool sameIncidentWave(const ElectricBellSystem& a, const ElectricBellSystem& b)
{
    auto close = [](double x, double y) { return std::abs(x - y) <= 1e-9 * std::max({std::abs(x), std::abs(y), 1e-30}); };
    return a.source.model == b.source.model && close(a.source.amplitude, b.source.amplitude) && (a.source.direction - b.source.direction).norm() < 1e-12 &&
           close(a.medium.density, b.medium.density) && close(a.medium.soundSpeed, b.medium.soundSpeed);
}

}  // namespace

HarvesterBandwidth harvesterBandwidth(const HarvesterFrequencyResponse& r, double fraction)
{
    HarvesterBandwidth b;
    b.fraction = fraction;
    if (r.frequency.size() < 2)
        return b;
    const auto it = std::max_element(r.loadPower.begin(), r.loadPower.end());
    const size_t k = size_t(it - r.loadPower.begin());
    b.peakPower = std::max(*it, r.peakPower);
    b.peakFrequency = r.peakPower >= *it ? r.powerResonance : r.frequency[k];
    const double threshold = fraction * b.peakPower;
    auto crossing = [&](size_t i, size_t j) {  // between grid points i and j, linear in the power
        const double pi = r.loadPower[i], pj = r.loadPower[j];
        const double t = pj != pi ? (threshold - pi) / (pj - pi) : 0.0;
        return r.frequency[i] + std::clamp(t, 0.0, 1.0) * (r.frequency[j] - r.frequency[i]);
    };
    size_t lo = k, hi = k;
    while (lo > 0 && r.loadPower[lo - 1] >= threshold)
        --lo;
    while (hi + 1 < r.frequency.size() && r.loadPower[hi + 1] >= threshold)
        ++hi;
    b.lower = lo > 0 ? crossing(lo - 1, lo) : r.frequency.front();
    b.upper = hi + 1 < r.frequency.size() ? crossing(hi, hi + 1) : r.frequency.back();
    b.truncated = lo == 0 || hi + 1 == r.frequency.size();
    b.width = b.upper - b.lower;
    for (size_t i = 0; i + 1 < r.frequency.size(); ++i) {
        const bool a = r.loadPower[i] >= threshold, c = r.loadPower[i + 1] >= threshold;
        if (a && c)
            b.total += r.frequency[i + 1] - r.frequency[i];
        else if (a != c)
            b.total += a ? crossing(i, i + 1) - r.frequency[i] : r.frequency[i + 1] - crossing(i, i + 1);
    }
    return b;
}

json HarvesterDesignResult::toJson() const
{
    return {{"id", id},
            {"label", label},
            {"category", category},
            {"powerResonance", quantity(powerResonance, "Hz")},
            {"availablePower", quantity(availablePower, "W")},
            {"incidentPowerOnAperture", quantity(incidentPowerOnAperture, "W")},
            {"absorbed", quantity(absorbed, "W")},
            {"mechanicalInput", quantity(mechanicalInput, "W")},
            {"transferred", quantity(transferred, "W")},
            {"loadPower", quantity(loadPower, "W")},
            {"captureEfficiency", captureEfficiency},
            {"overallEfficiency", overallEfficiency},
            {"conversionEfficiency", conversionEfficiency},
            {"deliveryEfficiency", deliveryEfficiency},
            {"bandwidth", quantity(bandwidth, "Hz")},
            {"bandAboveThreshold", quantity(bandAboveThreshold, "Hz")},
            {"bandwidthBasis", bandwidthBasis},
            {"mass", quantity(mass, "kg")},
            {"peakStress", quantity(peakStress, "Pa")},
            {"usefulEnergy", quantity(usefulEnergy, "J")},
            {"fidelity", fidelity},
            {"maxStageResidual", maxStageResidual},
            {"verified", verified},
            {"gain",
             {{"availability", availabilityGain},
              {"collection", collectionGain},
              {"coupling", couplingGain},
              {"conversion", conversionGain},
              {"delivery", deliveryGain},
              {"overall", overallGain}}},
            {"attribution", attribution}};
}

json HarvesterComparison::toJson() const
{
    json d = json::array();
    for (const auto& x : designs)
        d.push_back(x.toJson());
    return {{"baseline", baseline}, {"designs", d}, {"notes", notes}};
}

Result<HarvesterComparison> compareHarvesterDesigns(const std::vector<HarvesterDesign>& designs, const HarvesterComparisonOptions& options)
{
    using R = Result<HarvesterComparison>;
    if (designs.empty())
        return R::failure("a comparison needs at least one design");
    if (!(options.startHz > 0.0) || !(options.endHz > options.startHz) || options.points < 3)
        return R::failure("a comparison needs 0 < start < end and at least three frequencies");
    if (!(options.bandwidthFraction > 0.0 && options.bandwidthFraction < 1.0))
        return R::failure("the useful band's threshold is a fraction of the peak power between 0 and 1");
    if (!(options.interval > 0.0))
        return R::failure("the useful energy needs a positive interval");
    for (const auto& d : designs) {
        if (Status v = d.device.validate(); !v)
            return R::failure("the design '" + d.id + "': " + v.message());
        if (!sameIncidentWave(d.device.system, designs.front().device.system))
            return R::failure("the design '" + d.id + "' meets another incident wave than the baseline: a comparison needs the same source and medium");
    }
    HarvesterComparison out;
    out.baseline = designs.front().id;
    for (const auto& d : designs) {
        auto fr = harvesterFrequencyResponse(d.device, options.startHz, options.endHz, options.points, options.solve);
        if (!fr)
            return R::failure("the design '" + d.id + "': " + fr.message());
        auto r = solveHarvesterHarmonic(d.device, fr.value().powerResonance, options.solve);
        if (!r)
            return R::failure("the design '" + d.id + "': " + r.message());
        const auto& x = r.value();
        HarvesterDesignResult res;
        res.id = d.id;
        res.label = d.label;
        res.category = d.category;
        res.powerResonance = fr.value().powerResonance;
        res.availablePower = x.availableKnown ? x.availablePower : 0.0;
        res.incidentPowerOnAperture = x.incidentPowerOnAperture;
        res.absorbed = x.absorbed;
        res.mechanicalInput = x.mechanicalInput;
        res.transferred = x.transferred;
        res.loadPower = x.loadPower;
        res.captureEfficiency = ratio(x.mechanicalInput, res.availablePower);
        res.overallEfficiency = ratio(x.loadPower, res.availablePower);
        res.conversionEfficiency = ratio(x.transferred, x.mechanicalInput);
        res.deliveryEfficiency = ratio(x.loadPower, x.transferred);
        const HarvesterBandwidth band = harvesterBandwidth(fr.value(), options.bandwidthFraction);
        res.bandwidth = band.width;
        res.bandAboveThreshold = band.total;
        res.bandwidthBasis = "the contiguous band around the peak where the load's power is at least " + std::to_string(options.bandwidthFraction).substr(0, 4) +
                             " of the peak, between " + std::to_string(options.startHz).substr(0, 6) + " and " + std::to_string(options.endHz).substr(0, 6) +
                             " Hz" + (band.truncated ? " (it reaches an end of the range)" : "");
        auto system = harvesterSystem(d.device);
        if (!system)
            return R::failure(system.message());
        std::vector<ElectricBellSystem> all = {system.value()};
        all.insert(all.end(), d.device.cavityResonators.begin(), d.device.cavityResonators.end());
        for (const auto& s : all) {
            for (const auto& l : s.resonator.layers)
                res.mass += l.density * l.thickness * s.resonator.length * s.resonator.width;
            res.mass += s.resonator.tipMass;
        }
        for (const auto& rr : x.resonators)
            res.peakStress = std::max(res.peakStress, rr.maxStress);
        res.usefulEnergy = x.loadPower * options.interval;
        auto desc = describeHarvester(d.device);
        if (desc.ok())
            for (const auto& st : desc.value().stages)
                res.fidelity.push_back(std::string(toString(st.stage)) + ": " + std::string(toString(st.fidelity)));
        for (const auto& s : x.report.stages)
            if (s.relative)
                res.maxStageResidual = std::max(res.maxStageResidual, std::abs(*s.relative));
        res.verified = x.verified;
        out.designs.push_back(std::move(res));
    }
    const HarvesterDesignResult& base = out.designs.front();
    for (auto& d : out.designs) {
        d.availabilityGain = ratio(d.availablePower, base.availablePower);
        d.collectionGain = ratio(ratio(d.absorbed, d.availablePower), ratio(base.absorbed, base.availablePower));
        d.couplingGain = ratio(ratio(d.mechanicalInput, d.absorbed), ratio(base.mechanicalInput, base.absorbed));
        d.conversionGain = ratio(d.conversionEfficiency, base.conversionEfficiency);
        d.deliveryGain = ratio(d.deliveryEfficiency, base.deliveryEfficiency);
        d.overallGain = ratio(d.loadPower, base.loadPower);
        if (&d == &base) {
            d.attribution = "the baseline";
            continue;
        }
        const std::vector<std::pair<const char*, double>> factors = {{"the aperture's available power", d.availabilityGain},
                                                                     {"acoustic collection (matching at the aperture)", d.collectionGain},
                                                                     {"coupling into the cantilevers (losses in the neck and the structure)", d.couplingGain},
                                                                     {"electromechanical conversion", d.conversionGain},
                                                                     {"delivery to the load", d.deliveryGain}};
        std::string changed;
        for (const auto& f : factors)
            if (f.second > 0.0 && std::abs(std::log(f.second)) > std::log(1.1))
                changed += (changed.empty() ? "" : "; ") + std::string(f.first) + " x" + std::to_string(f.second).substr(0, 5);
        d.attribution = changed.empty() ? "no stage changes by more than 10 %" : "the load's power x" + std::to_string(d.overallGain).substr(0, 6) + ": " + changed;
    }
    out.notes = {"each design at its own power resonance in the swept range, under the same incident wave",
                 "the gain's factors multiply exactly to the load's power ratio: a factor near one did not change",
                 "the mass is the cantilevers' (layers and tip masses); the walls of the collector and of the structure are not counted",
                 "the useful energy is the steady average power over the interval: no start-up transient"};
    return out;
}

}  // namespace resonant::coupling
