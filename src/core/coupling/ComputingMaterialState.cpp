// The material stage of programmable physical computing and material-state encoding (Prompt 37,
// REQ-CHAT-20261128-164, RES-PHC-057..059). See the header for the chain and the encoding's rules.
#include "coupling/ComputingMaterialState.h"

#include "computing/ComputingDesign.h"
#include "coupling/FpcmSwitching.h"
#include "fpcm/Mechanisms.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace resonant::coupling {

using nlohmann::json;
using computing::MaterialShunt;
using computing::MaterialStateSetting;

namespace {

std::string num(double v)
{
    std::ostringstream s;
    s << v;
    return s.str();
}

double valueOf(const json& params, const char* name, double fallback)
{
    if (!params.contains(name))
        return fallback;
    const json& v = params[name];
    if (v.is_object() && v.contains("value") && v["value"].is_number())
        return v["value"].get<double>();
    if (v.is_number())
        return v.get<double>();
    return fallback;
}

std::string textOf(const json& params, const char* name, const std::string& fallback)
{
    return params.contains(name) && params[name].is_string() ? params[name].get<std::string>() : fallback;
}

std::vector<double> listOf(const json& params, const char* name)
{
    std::vector<double> out;
    if (!params.contains(name))
        return out;
    const json& v = params[name];
    const json& list = v.is_object() && v.contains("value") ? v["value"] : v;
    if (list.is_array())
        for (const json& x : list)
            if (x.is_number())
                out.push_back(x.get<double>());
    return out;
}

bool covers(const MaterialStateSetting& s, const std::string& region, int cell)
{
    return s.region == region && (s.cells.empty() || std::find(s.cells.begin(), s.cells.end(), cell) != s.cells.end());
}

}  // namespace

// --- one cell ------------------------------------------------------------------------------------

json MaterialCell::toJson() const
{
    json c = json::object();
    for (const auto& [k, v] : controls)
        c[k] = v;
    json out = {{"region", region},
                {"cell", cell},
                {"material", material},
                {"materialRevision", materialRevision},
                {"mechanism", mechanism},
                {"length", length},
                {"width", width},
                {"thickness", thickness},
                {"controls", c},
                {"source", source}};
    if (shunt)
        out["shunt"] = {{"kind", shunt->kind}, {"capacitance", shunt->capacitance}, {"resistance", shunt->resistance}};
    return out;
}

Result<MaterialCell> materialCell(const fpcm::Workspace& w, const computing::Configuration& c, const std::string& regionId, int cell)
{
    using R = Result<MaterialCell>;
    const fpcm::ProgrammableRegion* region = w.region(regionId);
    if (!region)
        return R::failure("the programmable region '" + regionId + "' is not in the project's field-programmable materials");
    if (cell < 0 || cell >= region->cellCount())
        return R::failure("the region '" + regionId + "' has " + std::to_string(region->cellCount()) + " cells: there is no cell " + std::to_string(cell));
    const fpcm::FieldResponsiveMaterial* m = w.material(region->material);
    if (!m)
        return R::failure("the region '" + regionId + "' names the material '" + region->material + "', which is not defined");
    const auto setting = std::find_if(c.materialStates.begin(), c.materialStates.end(), [&](const MaterialStateSetting& s) { return covers(s, regionId, cell); });
    if (setting == c.materialStates.end())
        return R::failure("the configuration " + c.identity.id + " states no material state of cell " + std::to_string(cell) + " of '" + regionId + "'");
    MaterialCell out;
    out.region = regionId;
    out.cell = cell;
    out.material = m->id;
    out.materialRevision = m->revision();
    out.mechanism = m->mechanism;
    out.length = region->length / region->cellsX;
    out.width = region->width / region->cellsY;
    out.thickness = region->thickness;
    std::map<std::string, double> byChannel = setting->controls;
    if (!setting->snapshot.empty()) {
        const auto snap = std::find_if(w.history.begin(), w.history.end(), [&](const fpcm::StateSnapshot& s) { return s.id == setting->snapshot; });
        if (snap == w.history.end())
            return R::failure("the state snapshot '" + setting->snapshot + "' is not in the project's field-programmable materials");
        if (snap->kind != "commanded")
            return R::failure("a configuration commands a state: the snapshot '" + setting->snapshot + "' is " + snap->kind);
        byChannel = snap->controls;
        out.source = "snapshot " + snap->id;
    } else {
        out.source = "configuration " + c.identity.id + ", setting " + std::to_string(setting - c.materialStates.begin());
    }
    for (const auto& [channelId, value] : byChannel) {
        const fpcm::ControlChannel* channel = w.channel(channelId);
        if (!channel)
            return R::failure("'" + channelId + "' is not a control channel of the project's field-programmable materials");
        if (std::none_of(m->controls.begin(), m->controls.end(), [&](const fpcm::ControlInput& x) { return x.id == channel->input; }))
            return R::failure("the channel " + channelId + " drives '" + channel->input + "', which is not a control input of " + m->id);
        out.controls[channel->input] = value;
    }
    out.shunt = setting->shunt;
    return out;
}

FpcmCellInput cellInput(const MaterialCell& cell, double frequencyHz)
{
    FpcmCellInput in;
    in.controls = cell.controls;
    in.thickness = cell.thickness;
    in.area = cell.area();
    in.frequency = frequencyHz;
    if (cell.shunt)
        in.shunt = FpcmShunt{cell.shunt->kind, cell.shunt->capacitance, cell.shunt->resistance};
    return in;
}

Result<FpcmResponse> cellResponse(const fpcm::Workspace& w, const MaterialCell& cell, double frequencyHz)
{
    const fpcm::FieldResponsiveMaterial* m = w.material(cell.material);
    if (!m)
        return Result<FpcmResponse>::failure("the material '" + cell.material + "' is not defined");
    return evaluateMechanism(*m, cellInput(cell, frequencyHz));
}

Result<double> propertyValue(const FpcmResponse& r, const std::string& property, int component)
{
    const FpcmPropertyValue* p = r.property(property);
    if (!p) {
        std::string has;
        for (const auto& x : r.properties)
            has += (has.empty() ? "" : ", ") + x.property;
        return Result<double>::failure("the mechanism " + r.mechanism + " gives no " + property + " (it gives " + has + ")");
    }
    if (component < 0 || static_cast<size_t>(component) >= p->values.size())
        return Result<double>::failure(property + " has " + std::to_string(p->values.size()) + " components: there is no component " + std::to_string(component));
    return p->values[static_cast<size_t>(component)];
}

// --- material-state encoding ---------------------------------------------------------------------

json MaterialEncodingSpec::toJson() const
{
    return {{"encoding", encoding},
            {"device", device},
            {"element", element},
            {"region", region},
            {"cells", cells},
            {"base", base},
            {"control", control},
            {"channel", channel},
            {"minimum", minimum},
            {"maximum", maximum},
            {"resolution", resolution},
            {"unit", control == "shunt-capacitance" ? "F" : "V"},
            {"levels", levels},
            {"mapping", mapping},
            {"readout", readout},
            {"property", property},
            {"component", component},
            {"frequency", frequencyHz},
            {"settlingTime", settlingTime},
            {"readoutUncertainty", readoutUncertainty},
            {"valueRange", {valueMin, valueMax}},
            {"alphabet", alphabet}};
}

double MaterialSupport::quantize(double c) const
{
    const double q = minimum + std::round((c - minimum) / resolution) * resolution;
    return std::clamp(q, minimum, maximum);
}

Result<MaterialSupport> materialSupport(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& w, const std::string& deviceId,
                                        const std::string& elementId)
{
    using R = Result<MaterialSupport>;
    const computing::PhysicalComputingDevice* dev = design.device(deviceId);
    if (!dev)
        return R::failure("the design has no device '" + deviceId + "'");
    MaterialSupport s;
    s.device = deviceId;
    s.element = elementId;
    const auto element = std::find_if(dev->programmableElements.begin(), dev->programmableElements.end(),
                                      [&](const computing::ProgrammableElement& x) { return x.id == elementId; });
    if (element == dev->programmableElements.end())
        return R::failure("'" + elementId + "' is not a programmable element of " + deviceId);
    s.region = element->region;
    const fpcm::ProgrammableRegion* region = w.region(s.region);
    if (!region)
        return R::failure("the programmable region '" + s.region + "' is not in the project's field-programmable materials");
    const fpcm::FieldResponsiveMaterial* m = w.material(region->material);
    if (!m)
        return R::failure("the region's material '" + region->material + "' is not defined");
    s.cells = element->cells;
    if (s.cells.empty())
        for (int i = 0; i < region->cellCount(); ++i)
            s.cells.push_back(i);
    // The device's declared support: the control, its range and its step.
    const computing::EncodingSupport* support = nullptr;
    for (const auto& x : dev->encodings)
        if (x.kind == "material-state" && std::find(x.channels.begin(), x.channels.end(), elementId) != x.channels.end())
            support = &x;
    if (!support)
        return R::failure("the device " + deviceId + " declares no material-state support on its element " + elementId);
    s.control = textOf(support->limits, "control", "");
    s.channel = textOf(support->limits, "channel", "");
    s.minimum = valueOf(support->limits, "minimum", 0.0);
    s.maximum = valueOf(support->limits, "maximum", 0.0);
    s.resolution = valueOf(support->limits, "resolution", 0.0);
    s.levels = listOf(support->limits, "levels");
    if (!(s.maximum > s.minimum) || !(s.resolution > 0.0))
        return R::failure("the device's material-state support states a range (minimum < maximum) and a positive resolution (step)");
    if (s.control == "shunt-capacitance") {
        if (std::none_of(m->controls.begin(), m->controls.end(), [](const fpcm::ControlInput& x) { return x.kind == "shunt-impedance"; }))
            return R::failure("the material " + m->id + " takes no shunt: its state cannot carry a shunt capacitance");
        if (s.minimum < 0.0)
            return R::failure("a passive shunt capacitance is zero (open) or more; a negative capacitance is an active circuit, not modelled");
    } else if (s.control == "electric-potential") {
        const fpcm::ControlChannel* ch = w.channel(s.channel);
        if (!ch)
            return R::failure("the material-state support names the channel '" + s.channel + "', which is not in the project's materials");
        const auto input = std::find_if(m->controls.begin(), m->controls.end(), [&](const fpcm::ControlInput& x) { return x.id == ch->input; });
        if (input == m->controls.end() || input->kind != "electric-potential")
            return R::failure("the channel " + s.channel + " does not drive an electric-potential input of " + m->id);
        // Only the validated range carries information: nothing is encoded where the model is unvalidated.
        for (double v : {s.minimum, s.maximum})
            if (const fpcm::Envelope env = m->envelope.classify(input->kind, v); env != fpcm::Envelope::Validated)
                return R::failure("the support's range reaches " + num(v) + " V, which is " + std::string(fpcm::toString(env)) + " for " + m->id +
                                  ": a material state carries information in the validated range only");
    } else {
        return R::failure("unknown material-state control '" + s.control + "' (shunt-capacitance, electric-potential)");
    }
    for (double l : s.levels)
        if (l < s.minimum || l > s.maximum)
            return R::failure("the level " + num(l) + " is outside the support's range");
    if (m->transition.kind == "threshold" || m->transition.kind == "hysteresis")
        return R::failure("a " + m->transition.kind + " transition needs a switching model, which is not implemented: the state is not set");
    return s;
}

Result<MaterialEncodingSpec> materialEncodingSpec(const computing::PhysicalComputingDesign& source, const fpcm::Workspace& w,
                                                  const computing::InformationEncoding& e)
{
    using R = Result<MaterialEncodingSpec>;
    if (e.kind != "material-state")
        return R::failure("the encoding " + e.id + " is " + e.kind + ", not material-state");
    auto normalized = computing::normalizeDesign(source);
    if (!normalized)
        return R::failure(normalized.message());
    const computing::PhysicalComputingDesign& design = normalized.value();
    const computing::InformationEncoding* enc = nullptr;
    for (const auto& x : design.encodings)
        if (x.id == e.id)
            enc = &x;
    if (!enc)
        enc = &e;
    if (enc->channels.size() != 1)
        return R::failure("a material-state encoding is carried by one programmable element (its channel)");
    auto support = materialSupport(design, w, enc->device, enc->channels.front());
    if (!support)
        return R::failure(support.message());
    MaterialEncodingSpec s;
    static_cast<MaterialSupport&>(s) = support.value();
    s.encoding = enc->id;
    const fpcm::FieldResponsiveMaterial* m = w.material(w.region(s.region)->material);
    const json& p = enc->parameters;
    s.base = textOf(p, "base", "");
    const computing::Configuration* base = design.configuration(s.base);
    if (!base || base->device != s.device)
        return R::failure("the encoding's base configuration '" + s.base + "' is not a configuration of " + s.device);
    s.mapping = textOf(p, "mapping", "control");
    s.readout = textOf(p, "readout", "property");
    s.property = textOf(p, "property", "mechanical.stiffness");
    s.component = static_cast<int>(valueOf(p, "component", 0.0));
    s.frequencyHz = valueOf(p, "frequency", 0.0);
    s.settlingTime = valueOf(p, "settlingTime", 0.0);
    s.readoutUncertainty = valueOf(p, "readoutUncertainty", 0.0);
    const computing::InformationRepresentation* rep = design.representation(enc->representation);
    if (!rep)
        return R::failure("the encoding's representation '" + enc->representation + "' is not part of the task");
    if (rep->kind == "symbols") {
        s.alphabet = rep->alphabet;
        if (static_cast<int>(s.levels.size()) < s.alphabet)
            return R::failure("an alphabet of " + std::to_string(s.alphabet) + " symbols needs as many declared levels (the support has " +
                              std::to_string(s.levels.size()) + ")");
    } else if (rep->kind == "real-scalar") {
        if (!rep->minimum || !rep->maximum || !(*rep->maximum > *rep->minimum))
            return R::failure("a material-state encoding of a scalar needs the representation's range");
        s.valueMin = *rep->minimum;
        s.valueMax = *rep->maximum;
    } else {
        return R::failure("a material-state encoding carries a real scalar or a symbol, not a " + rep->kind);
    }
    if (m->transition.kind == "first-order" && s.control == "electric-potential" && !(s.settlingTime > 0.0))
        return R::failure("the material follows its command with a first-order law: the encoding states when the state is read (settlingTime > 0)");
    return s;
}

namespace {

// The state of the element's cells for a control value, as a setting.
MaterialStateSetting settingFor(const MaterialSupport& s, const MaterialStateSetting* template_, double control, const std::string& revision,
                                bool allCells)
{
    MaterialStateSetting out;
    if (template_) {
        out.controls = template_->controls;
        out.shunt = template_->shunt;
    }
    out.region = s.region;
    if (!allCells)
        out.cells = s.cells;
    out.snapshot.clear();
    out.materialRevision = revision;
    if (s.control == "shunt-capacitance") {
        out.shunt = control > 0.0 ? MaterialShunt{"capacitance", control, 0.0} : MaterialShunt{"open", 0.0, 0.0};
        out.controls.clear();
    } else {
        out.controls[s.channel] = control;
    }
    return out;
}

// The configuration whose element cells carry `control`; the other cells keep the base's state.
Result<computing::Configuration> withControlImpl(const computing::Configuration& base, const MaterialSupport& s, const fpcm::Workspace& w, double control,
                                                 const std::string& id)
{
    using R = Result<computing::Configuration>;
    const fpcm::ProgrammableRegion* region = w.region(s.region);
    const fpcm::FieldResponsiveMaterial* m = region ? w.material(region->material) : nullptr;
    if (!m)
        return R::failure("the region '" + s.region + "' or its material is not defined");
    computing::Configuration c = base;
    c.identity.id = id;
    c.identity.revision = 1;
    c.identity.parentKey.clear();
    c.name = base.name + " (" + s.element + " at " + num(control) + ")";
    const bool allCells = static_cast<int>(s.cells.size()) == region->cellCount();
    const MaterialStateSetting* template_ = nullptr;
    for (const auto& x : base.materialStates)
        if (covers(x, s.region, s.cells.front()))
            template_ = &x;
    std::vector<MaterialStateSetting> kept;
    for (const auto& x : base.materialStates) {
        if (x.region != s.region) {
            kept.push_back(x);
            continue;
        }
        // Remove the element's cells from the base's settings of the region.
        std::vector<int> cells = x.cells;
        if (cells.empty())
            for (int i = 0; i < region->cellCount(); ++i)
                cells.push_back(i);
        cells.erase(std::remove_if(cells.begin(), cells.end(), [&](int i) { return std::find(s.cells.begin(), s.cells.end(), i) != s.cells.end(); }),
                    cells.end());
        if (cells.empty())
            continue;
        MaterialStateSetting y = x;
        y.cells = cells;
        kept.push_back(y);
    }
    kept.push_back(settingFor(s, template_, control, m->revision(), allCells));
    c.materialStates = kept;
    return c;
}

// The property of the element's first cell for a control value (the cells share one state).
Result<double> propertyAt(const MaterialEncodingSpec& s, const fpcm::Workspace& w, const computing::Configuration& base, double control)
{
    auto c = withControlImpl(base, s, w, control, base.identity.id);
    if (!c)
        return Result<double>::failure(c.message());
    auto cell = materialCell(w, c.value(), s.region, s.cells.front());
    if (!cell)
        return Result<double>::failure(cell.message());
    auto r = cellResponse(w, cell.value(), s.frequencyHz);
    if (!r)
        return Result<double>::failure(r.message());
    return propertyValue(r.value(), s.property, s.component);
}

// The control whose property is `target`, by bisection over the range (the property monotonic).
Result<double> controlForProperty(const MaterialEncodingSpec& s, const fpcm::Workspace& w, const computing::Configuration& base, double target)
{
    auto lo = propertyAt(s, w, base, s.minimum), hi = propertyAt(s, w, base, s.maximum);
    if (!lo || !hi)
        return Result<double>::failure(!lo ? lo.message() : hi.message());
    double a = s.minimum, b = s.maximum, pa = lo.value(), pb = hi.value();
    if (pa == pb)
        return Result<double>::failure("the property " + s.property + " does not change over the control's range: nothing is encoded in it");
    const double t = std::clamp((target - pa) / (pb - pa), 0.0, 1.0);
    if (t <= 0.0)
        return a;
    if (t >= 1.0)
        return b;
    for (int i = 0; i < 200 && (b - a) > 1e-12 * std::max(std::abs(s.maximum), 1e-30); ++i) {
        const double mid = 0.5 * (a + b);
        auto pm = propertyAt(s, w, base, mid);
        if (!pm)
            return Result<double>::failure(pm.message());
        if ((pm.value() - pa) / (pb - pa) < t)
            a = mid;
        else
            b = mid;
    }
    return 0.5 * (a + b);
}

struct Ends {
    double pMin = 0.0, pMax = 0.0;
};

Result<Ends> ends(const MaterialEncodingSpec& s, const fpcm::Workspace& w, const computing::Configuration& base)
{
    auto lo = propertyAt(s, w, base, s.minimum), hi = propertyAt(s, w, base, s.maximum);
    if (!lo || !hi)
        return Result<Ends>::failure(!lo ? lo.message() : hi.message());
    // Monotonic over the range: checked on a grid of the range's steps (at most 64 points).
    const int n = static_cast<int>(std::min(64.0, std::floor((s.maximum - s.minimum) / s.resolution) + 1.0));
    double previous = lo.value(), sign = 0.0;
    for (int i = 1; i < n; ++i) {
        auto p = propertyAt(s, w, base, s.minimum + (s.maximum - s.minimum) * i / (n - 1));
        if (!p)
            return Result<Ends>::failure(p.message());
        const double d = p.value() - previous;
        if (d != 0.0) {
            if (sign != 0.0 && (d > 0.0) != (sign > 0.0))
                return Result<Ends>::failure("the property " + s.property + " is not monotonic over the control's range: it cannot be decoded uniquely");
            sign = d;
        }
        previous = p.value();
    }
    return Ends{lo.value(), hi.value()};
}

const computing::InformationEncoding* encodingOf(const computing::PhysicalComputingDesign& d, const std::string& id)
{
    for (const auto& e : d.encodings)
        if (e.id == id)
            return &e;
    return nullptr;
}

// The value a readout decodes to (scalar) or the symbol (index) nearest in the readout's space.
Result<double> decodeWith(const MaterialEncodingSpec& s, const fpcm::Workspace& w, const computing::Configuration& base, const Ends& e, double measured)
{
    using R = Result<double>;
    if (s.alphabet > 0) {
        double best = 0.0, distance = 0.0;
        for (int k = 0; k < s.alphabet; ++k) {
            double ref = s.levels[static_cast<size_t>(k)];
            if (s.readout == "property") {
                auto p = propertyAt(s, w, base, ref);
                if (!p)
                    return R::failure(p.message());
                ref = p.value();
            }
            const double d = std::abs(measured - ref);
            if (k == 0 || d < distance) {
                best = k;
                distance = d;
            }
        }
        return best;
    }
    const double span = s.valueMax - s.valueMin;
    if (s.mapping == "property") {
        double p = measured;
        if (s.readout == "control") {
            auto q = propertyAt(s, w, base, std::clamp(measured, s.minimum, s.maximum));
            if (!q)
                return R::failure(q.message());
            p = q.value();
        }
        return s.valueMin + (p - e.pMin) / (e.pMax - e.pMin) * span;
    }
    double c = measured;
    if (s.readout == "property") {
        auto q = controlForProperty(s, w, base, measured);
        if (!q)
            return R::failure(q.message());
        c = q.value();
    }
    return s.valueMin + (c - s.minimum) / (s.maximum - s.minimum) * span;
}

}  // namespace

Result<computing::Configuration> withMaterialControl(const computing::Configuration& base, const MaterialSupport& support, const fpcm::Workspace& w,
                                                     double control, const std::string& id)
{
    if (control < support.minimum || control > support.maximum)
        return Result<computing::Configuration>::failure("the control " + num(control) + " is outside the support's range [" + num(support.minimum) + ", " +
                                                         num(support.maximum) + "]");
    return withControlImpl(base, support, w, control, id);
}

Result<MaterialEncodedValue> encodeMaterialState(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& w, const std::string& encodingId,
                                                 double value)
{
    using R = Result<MaterialEncodedValue>;
    const computing::InformationEncoding* e = encodingOf(design, encodingId);
    if (!e)
        return R::failure("the design has no encoding '" + encodingId + "'");
    auto spec = materialEncodingSpec(design, w, *e);
    if (!spec)
        return R::failure(spec.message());
    const MaterialEncodingSpec& s = spec.value();
    const computing::Configuration& base = *design.configuration(s.base);
    auto range = ends(s, w, base);
    if (!range)
        return R::failure(range.message());
    MaterialEncodedValue out;
    out.value = value;
    // value -> control
    if (s.alphabet > 0) {
        if (std::floor(value) != value || value < 0 || value >= s.alphabet)
            return R::failure("a symbol is an index below the alphabet size " + std::to_string(s.alphabet) + ", not " + num(value));
        out.control = s.levels[static_cast<size_t>(value)];
        out.quantized = out.control;  // a declared level is a state the hardware sets
    } else {
        if (value < s.valueMin || value > s.valueMax)
            return R::failure("the value " + num(value) + " is outside the representation's range [" + num(s.valueMin) + ", " + num(s.valueMax) + "]");
        const double t = (value - s.valueMin) / (s.valueMax - s.valueMin);
        if (s.mapping == "property") {
            auto c = controlForProperty(s, w, base, range.value().pMin + t * (range.value().pMax - range.value().pMin));
            if (!c)
                return R::failure(c.message());
            out.control = c.value();
        } else {
            out.control = s.minimum + t * (s.maximum - s.minimum);
        }
        out.quantized = s.quantize(out.control);
    }
    // commanded -> actual state
    const std::string id = s.base + "~" + s.encoding + "=" + num(value);
    auto configured = withControlImpl(base, s, w, out.quantized, id);
    if (!configured)
        return R::failure(configured.message());
    out.configuration = configured.value();
    const fpcm::FieldResponsiveMaterial& m = *w.material(w.region(s.region)->material);
    json state = {{"commanded", out.quantized}, {"law", m.transition.kind}};
    out.actual = out.quantized;
    if (s.control == "electric-potential" && m.transition.kind == "first-order") {
        auto k = fpcmPiezoConstants(m);
        if (!k)
            return R::failure(k.message());
        auto cell = materialCell(w, out.configuration, s.region, s.cells.front());
        if (!cell)
            return R::failure(cell.message());
        // The cell's free capacitance is the drive's load; the step starts from the base's state.
        FpcmDrive drive;
        drive.capacitance = k.value().eps33T * cell.value().area() / cell.value().thickness;
        auto before = materialCell(w, base, s.region, s.cells.front());
        double from = 0.0;
        if (before) {
            const auto ch = w.channel(s.channel);
            const auto it = ch ? before.value().controls.find(ch->input) : before.value().controls.end();
            if (it != before.value().controls.end())
                from = it->second;
        }
        auto tr = simulateTransition(m, drive, from, out.quantized, s.settlingTime);
        if (!tr)
            return R::failure(tr.message());
        out.actual = tr.value().samples.back().actual;
        state["from"] = from;
        state["readAfter"] = s.settlingTime;
        state["transition"] = tr.value().toJson(false);
    } else if (s.control == "shunt-capacitance") {
        state["fidelity"] = "quasi-static: a shunt switches at once (zero-voltage switching; its transient is not modelled)";
    } else {
        state["fidelity"] = "quasi-static: the material's transition law is instantaneous";
    }
    state["actual"] = out.actual;
    // actual state -> constitutive response
    auto actualCfg = withControlImpl(base, s, w, out.actual, id);
    if (!actualCfg)
        return R::failure(actualCfg.message());
    auto cell = materialCell(w, actualCfg.value(), s.region, s.cells.front());
    if (!cell)
        return R::failure(cell.message());
    auto response = cellResponse(w, cell.value(), s.frequencyHz);
    if (!response)
        return R::failure(response.message());
    auto property = propertyValue(response.value(), s.property, s.component);
    if (!property)
        return R::failure(property.message());
    out.property = property.value();
    auto decoded = decodeWith(s, w, base, range.value(), s.readout == "property" ? out.property : out.actual);
    if (!decoded)
        return R::failure(decoded.message());
    out.decoded = decoded.value();
    out.error = out.decoded - value;
    out.chain = {{"value", value},
                 {"setting", {{"control", s.control}, {"mapped", out.control}, {"quantized", out.quantized}, {"cell", cell.value().toJson()}}},
                 {"state", state},
                 {"constitutive", response.value().toJson()},
                 {"property", {{"id", s.property}, {"component", s.component}, {"value", out.property}}},
                 {"decoded", out.decoded}};
    return out;
}

Result<double> decodeMaterialState(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& w, const std::string& encodingId,
                                   double measured)
{
    using R = Result<double>;
    const computing::InformationEncoding* e = encodingOf(design, encodingId);
    if (!e)
        return R::failure("the design has no encoding '" + encodingId + "'");
    auto spec = materialEncodingSpec(design, w, *e);
    if (!spec)
        return R::failure(spec.message());
    const computing::Configuration& base = *design.configuration(spec.value().base);
    auto range = ends(spec.value(), w, base);
    if (!range)
        return R::failure(range.message());
    return decodeWith(spec.value(), w, base, range.value(), measured);
}

Result<json> materialStateRoundTrip(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& w, const std::string& encodingId,
                                    const std::vector<double>& values, const MaterialRoundTripOptions& o)
{
    using R = Result<json>;
    if (values.empty())
        return R::failure("a round trip needs values");
    if (o.samples < 10 || !(o.coverage > 0.0))
        return R::failure("a round trip needs at least 10 Monte Carlo samples and a positive coverage factor");
    const computing::InformationEncoding* e = encodingOf(design, encodingId);
    if (!e)
        return R::failure("the design has no encoding '" + encodingId + "'");
    auto spec = materialEncodingSpec(design, w, *e);
    if (!spec)
        return R::failure(spec.message());
    const MaterialEncodingSpec& s = spec.value();
    const computing::Configuration& base = *design.configuration(s.base);
    auto range = ends(s, w, base);
    if (!range)
        return R::failure(range.message());
    const fpcm::FieldResponsiveMaterial& m = *w.material(w.region(s.region)->material);
    json rows = json::array();
    double maxError = 0.0, maxUncertainty = 0.0, maxPropertyU = 0.0;
    for (double v : values) {
        auto enc = encodeMaterialState(design, w, encodingId, v);
        if (!enc)
            return R::failure(enc.message());
        const MaterialEncodedValue& x = enc.value();
        // The readout's standard uncertainty: the material's parameter spread through the
        // mechanism (property readout) and the measurement's relative uncertainty.
        double uMaterial = 0.0;
        if (s.readout == "property") {
            auto cell = materialCell(w, x.configuration, s.region, s.cells.front());
            if (!cell)
                return R::failure(cell.message());
            FpcmCellInput in = cellInput(cell.value(), s.frequencyHz);
            if (s.control == "shunt-capacitance")
                in.shunt = x.actual > 0.0 ? FpcmShunt{"capacitance", x.actual, 0.0} : FpcmShunt{"open", 0.0, 0.0};
            else if (const auto ch = w.channel(s.channel))
                in.controls[ch->input] = x.actual;
            auto spread = propagateUncertainty(m, in, s.property, s.component, o.samples, o.seed);
            if (!spread)
                return R::failure(spread.message());
            uMaterial = spread.value().standardDeviation;
        }
        const double readValue = s.readout == "property" ? x.property : x.actual;
        const double uMeasurement = s.readoutUncertainty * std::abs(readValue);
        const double uRead = std::hypot(uMaterial, uMeasurement);
        maxPropertyU = std::max(maxPropertyU, uRead);
        // Into the value: the decoder's local slope (a symbol: no slope; its margin is the levels').
        double uValue = 0.0;
        if (s.alphabet == 0 && uRead > 0.0) {
            auto up = decodeWith(s, w, base, range.value(), readValue + uRead), down = decodeWith(s, w, base, range.value(), readValue - uRead);
            if (!up || !down)
                return R::failure(!up ? up.message() : down.message());
            uValue = 0.5 * std::abs(up.value() - down.value());
        }
        maxError = std::max(maxError, std::abs(x.error));
        maxUncertainty = std::max(maxUncertainty, uValue);
        rows.push_back({{"value", v},
                        {"control", x.control},
                        {"quantized", x.quantized},
                        {"actual", x.actual},
                        {"property", x.property},
                        {"decoded", x.decoded},
                        {"error", x.error},
                        {"readoutUncertainty", {{"material", uMaterial}, {"measurement", uMeasurement}, {"combined", uRead}}},
                        {"uncertainty", uValue},
                        {"configuration", x.configuration.identity.id},
                        {"chain", x.chain}});
    }
    // The resolution: the levels the readout separates over the range (2 k u apart), and the step.
    const double readRange = s.readout == "property" ? std::abs(range.value().pMax - range.value().pMin) : (s.maximum - s.minimum);
    const int levels = maxPropertyU > 0.0 ? static_cast<int>(std::floor(readRange / (2.0 * o.coverage * maxPropertyU))) + 1
                                          : static_cast<int>(std::floor((s.maximum - s.minimum) / s.resolution)) + 1;
    const int steps = static_cast<int>(std::floor((s.maximum - s.minimum) / s.resolution + 1e-9)) + 1;
    const int usable = std::min(levels, steps);
    const double valueStep = s.alphabet > 0 ? 1.0 : (s.valueMax - s.valueMin) / std::max(usable - 1, 1);
    computing::ComputationRecord record;
    record.computation = computing::ComputationClass::ReducedOrder;
    record.label = computing::DataLabel::Simulated;
    record.producedBy = "coupling/ComputingMaterialState: coupling/FpcmMechanisms (" + m.mechanism + ", material point) and coupling/FpcmSwitching";
    record.modelFidelity = "reduced-order model";
    record.configurationKey = computing::configurationKey(design, base);
    record.designKey = computing::contentKey(design);
    record.omittedEffects = {"the solved electric field's fringing and the cells' mutual influence (a uniform field across each cell)",
                             "temperature, aging and drift of the material and of the shunt components",
                             "the shunt circuit's own losses and tolerances beyond the stated readout uncertainty"};
    record.assumptions = {"the element's cells share one state; the first cell is evaluated",
                          "the readout measures the stated quantity with the stated relative standard uncertainty"};
    return json{{"format", "resonant.material-state-round-trip"},
                {"decoder", {{"id", "material-state"}, {"version", 1}}},
                {"spec", s.toJson()},
                {"material", {{"id", m.id}, {"revision", m.revision()}, {"mechanism", m.mechanism}}},
                {"propertyRange", {range.value().pMin, range.value().pMax}},
                {"values", rows},
                {"maximumError", maxError},
                {"maximumUncertainty", maxUncertainty},
                {"resolution",
                 {{"readRange", readRange},
                  {"readoutUncertainty", maxPropertyU},
                  {"coverage", o.coverage},
                  {"levelsSeparated", levels},
                  {"controlSteps", steps},
                  {"levels", usable},
                  {"valueStep", valueStep}}},
                {"record", computing::toJson(record)}};
}

}  // namespace resonant::coupling
