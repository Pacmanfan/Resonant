// The catalog of physical computing (REQ-CHAT-20261128-143, RES-PHC-003, RES-PHC-006,
// ADR-000259). Each kind names its parameters with SI units and ranges and its status; the
// stage that executes a specified kind is named, so the catalog never claims more than the
// application does.
#include "computing/ComputingCatalog.h"

#include "computing/PhysicalComputing.h"
#include "foundation/Dimensions.h"
#include "metastructure/Fidelity.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace resonant::computing {

using nlohmann::json;

namespace {

constexpr const char* kStage2 = "REQ-CHAT-20261128-144";   // encoding and readout
constexpr const char* kStage3 = "REQ-CHAT-20261128-145";   // linear physical processing
constexpr const char* kStage4 = "REQ-CHAT-20261128-146";   // programmable topologies
constexpr const char* kStage5 = "REQ-CHAT-20261128-147";   // benchmarking and reliability
constexpr const char* kStage6 = "REQ-CHAT-20261128-148";   // nonlinear physical computing
constexpr const char* kStage8 = "REQ-CHAT-20261128-150";   // RAPN-1
constexpr const char* kStage9 = "REQ-CHAT-20261128-151";   // laboratory
// Prompt 37, programmable wave-field computing (REQ-CHAT-20261128-163..172).
constexpr const char* kP37Stage3 = "REQ-CHAT-20261128-165";  // linear processing: programmed networks
constexpr const char* kP37Stage2 = "REQ-CHAT-20261128-164";  // material-state encoding

ParameterSpec q(std::string name, std::string unit, std::string meaning, bool required = false, std::optional<double> lo = std::nullopt,
                std::optional<double> hi = std::nullopt)
{
    ParameterSpec p;
    p.name = std::move(name);
    p.unit = std::move(unit);
    p.meaning = std::move(meaning);
    p.required = required;
    p.minimum = lo;
    p.maximum = hi;
    return p;
}
ParameterSpec typed(std::string name, std::string type, std::string meaning, bool required = false, std::vector<std::string> choices = {})
{
    ParameterSpec p;
    p.name = std::move(name);
    p.type = std::move(type);
    p.unit = "";
    p.meaning = std::move(meaning);
    p.required = required;
    p.choices = std::move(choices);
    return p;
}
ParameterSpec list(std::string name, std::string unit, std::string meaning, bool required = false)
{
    ParameterSpec p = q(std::move(name), std::move(unit), std::move(meaning), required);
    p.type = "list";
    return p;
}
KindSpec kind(std::string id, std::string title, std::string description, std::vector<ParameterSpec> parameters, std::string stage,
              json extra = json::object())
{
    KindSpec k;
    k.id = std::move(id);
    k.title = std::move(title);
    k.description = std::move(description);
    k.parameters = std::move(parameters);
    k.stage = std::move(stage);
    k.extra = std::move(extra);
    return k;
}

std::vector<KindSpec> representations()
{
    return {
        kind("real-scalar", "Real scalar", "one real value with a range and a unit", {}, kStage2),
        kind("real-vector", "Real vector", "a fixed number of real values (the inputs of a weighted combination)", {}, kStage2),
        kind("complex-vector", "Complex vector", "complex amplitudes: magnitude and phase of each component (phasor information)", {}, kStage2),
        kind("signal", "Sampled signal", "a real waveform sampled at a stated rate", {}, kStage2),
        kind("symbols", "Symbol sequence", "a sequence of symbols from a finite alphabet", {}, kStage2),
        kind("spectrum", "Spectrum", "amplitudes (and phases) at stated frequencies or in stated bands", {}, kStage2),
    };
}

std::vector<KindSpec> operations()
{
    const std::vector<std::string> filterTypes = {"band-pass", "band-stop", "low-pass", "high-pass"};
    return {
        kind("weighted-combination", "Weighted combination", "y = sum_i w_i x_i with complex weights: realized physically by superposition of coherent waves",
             {list("weights", "1", "the weight of each input (real; complex weights are written as weightsReal and weightsImaginary)"),
              list("weightsReal", "1", "real parts of complex weights"), list("weightsImaginary", "1", "imaginary parts of complex weights")},
             kStage3, {{"inputs", "two or more"}, {"outputs", 1}, {"references", {"analytical", "digital"}}}),
        kind("interference-combination", "Interference combination",
             "the coherent sum of inputs at one frequency; its intensity is computed from the combined field |sum U_i|^2, never from sum |U_i|^2",
             {q("frequency", "Hz", "the common frequency", true, 0.0)}, kStage3,
             {{"inputs", "two or more"}, {"outputs", 1}, {"references", {"analytical", "digital"}}}),
        kind("cancellation", "Cancellation", "suppression of one input by another of equal amplitude and opposite phase at the output",
             {q("frequency", "Hz", "the frequency suppressed", true, 0.0)}, kStage3,
             {{"inputs", 2}, {"outputs", 1}, {"references", {"analytical", "digital"}}}),
        kind("linear-transform", "Linear transform", "y(w) = H(w) x(w) for a linear time-invariant system at stated frequencies",
             {list("frequencies", "Hz", "where the transform is evaluated", true)}, kStage3,
             {{"inputs", "one or more"}, {"outputs", "one or more"}, {"references", {"digital"}}}),
        kind("frequency-selective-filter", "Frequency-selective filter", "passes a band and attenuates the rest: pass band, stop band, bandwidth, phase",
             {typed("filterType", "string", "the response type", true, filterTypes), q("centerFrequency", "Hz", "centre (band filters) or edge", true, 0.0),
              q("bandwidth", "Hz", "the -3 dB width (band filters)", false, 0.0)},
             kStage3, {{"inputs", 1}, {"outputs", 1}, {"references", {"analytical", "digital"}}}),
        kind("band-separation", "Multi-band separation", "routes frequency components to separate outputs",
             {list("bandCenters", "Hz", "the band centres, one per output", true), q("bandwidth", "Hz", "the width of each band", false, 0.0)}, kStage3,
             {{"inputs", 1}, {"outputs", "one per band"}, {"references", {"digital"}}}),
        kind("correlation", "Correlation", "the cross-correlation of two signals; physical only where a configuration and a measurement produce it",
             {q("maximumLag", "s", "the largest lag", false, 0.0)}, kStage3, {{"inputs", 2}, {"outputs", 1}, {"references", {"digital"}}}),
        kind("delay", "Delay", "a propagation delay of a signal", {q("delay", "s", "the delay", true, 0.0)}, kStage3,
             {{"inputs", 1}, {"outputs", 1}, {"references", {"analytical", "digital"}}}),
        kind("phase-shift", "Phase shift", "a phase shift at a frequency", {q("frequency", "Hz", "the frequency", true, 0.0), q("phase", "rad", "the shift", true)},
             kStage3, {{"inputs", 1}, {"outputs", 1}, {"references", {"analytical", "digital"}}}),
        kind("convolution", "Convolution",
             "y = h * x; physical only with a stated input encoding, impulse response, output measurement and valid operating range",
             {list("kernel", "1", "the impulse response of a digital convolution (samples)"), q("sampleRate", "Hz", "of the kernel and the signal", false, 0.0)},
             kStage3, {{"inputs", 1}, {"outputs", 1}, {"references", {"digital"}}}),
        kind("feature-extraction", "Frequency-response feature extraction",
             "measurable features of a physical response (resonance amplitudes, peak frequencies, phase relations, channel ratios, decay constants, "
             "modal participation, band energies); the underlying measurements are kept",
             {list("features", "1", "not used: features are named in featureNames"),
              typed("featureNames", "object", "the features asked for (a list of names of the catalog's feature set)")},
             kStage3, {{"inputs", "one or more"}, {"outputs", "one per feature"}, {"references", {"digital"}}}),
        kind("threshold", "Threshold", "an output that switches when the input passes a level: realized by a nonlinear (bistable) element",
             {q("level", "@input", "the switching level, in the input's unit", false)}, kStage6,
             {{"inputs", 1}, {"outputs", 1}, {"references", {"digital"}}}),
        kind("hysteretic-memory", "Hysteretic memory", "the state of a bistable system remembers the last input beyond a threshold",
             {q("level", "@input", "the set and reset level (+level sets, -level resets), in the input's unit", false)}, kStage6,
             {{"inputs", 1}, {"outputs", 1}, {"references", {"digital"}}}),
    };
}

std::vector<KindSpec> nodes()
{
    return {
        kind("mass-resonator", "Mass-spring resonator", "a mass on its own spring to the ground with its damping (one coordinate)",
             {q("mass", "kg", "the mass", true, 0.0), q("stiffness", "N/m", "the spring to the ground", true, 0.0),
              q("damping", "N s/m", "the damper to the ground", false, 0.0)},
             kStage3, {{"domain", "mechanical"}}),
        kind("mass", "Mass", "a mass without a spring of its own", {q("mass", "kg", "the mass", true, 0.0)}, kStage3, {{"domain", "mechanical"}}),
        kind("helmholtz-resonator", "Helmholtz resonator",
             "a cylindrical cavity with a circular neck (the lumped model of manipulators::HelmholtzSpec: inertance, compliance, radiation and viscous losses)",
             {q("cavityRadius", "m", "", true, 0.0), q("cavityLength", "m", "", true, 0.0), q("neckRadius", "m", "", true, 0.0),
              q("neckLength", "m", "", true, 0.0), typed("flanged", "boolean", "the mouth in a baffle"),
              typed("opening", "string", "where the neck opens", false, {"outside", "closed"})},
             kStage3, {{"domain", "acoustic"}}),
        kind("acoustic-cavity", "Acoustic cavity", "a closed volume small compared with the wavelength (a compliance V / rho c^2)",
             {q("volume", "m^3", "", true, 0.0)}, kStage3, {{"domain", "acoustic"}}),
        kind("source-point", "Acoustic point source", "a monopole in a free field at a position",
             {list("position", "m", "x, y, z", true)}, kStage3, {{"domain", "acoustic"}}),
        kind("field-point", "Field point", "a receiver position in a field", {list("position", "m", "x, y, z", true)}, kStage3, {{"domain", "acoustic"}}),
    };
}

std::vector<KindSpec> couplings()
{
    return {
        kind("spring", "Spring", "a linear spring between two coordinates (or to the ground)", {q("stiffness", "N/m", "", true, 0.0)}, kStage3,
             {{"domain", "mechanical"}, {"physical", true}}),
        kind("damper", "Damper", "a linear damper between two coordinates (or to the ground)",
             {q("damping", "N s/m", "", true, 0.0), typed("mechanism", "string", "the loss mechanism it models")}, kStage3,
             {{"domain", "mechanical"}, {"physical", true}}),
        kind("acoustic-neck", "Acoustic neck", "a short tube joining two cavities: an inertance with its viscous resistance",
             {q("radius", "m", "", true, 0.0), q("length", "m", "", true, 0.0)}, kStage3, {{"domain", "acoustic"}, {"physical", true}}),
        kind("acoustic-path", "Free-field path", "the propagation from a source point to a field point in the medium (the free-field Green's function)",
             {}, kStage3, {{"domain", "acoustic"}, {"physical", true}}),
        kind("abstract", "Abstract connectivity", "a relation of the graph only: no element is built from it and no wave travels along it", {}, kStage4,
             {{"domain", "any"}, {"physical", false}}),
        kind("acoustic-piston", "Resonant piston",
             "a rigid piston of radius a and mass m on a suspension of stiffness k (and damping c) in the wall between two cavities, or between a "
             "cavity and the outside: it moves volume like a neck, with the acoustic inertance m / (pi a^2)^2 plus the fluid's mass on its faces "
             "(the end corrections of an orifice of its radius), its own acoustic stiffness k / (pi a^2)^2 and the resistance c / (pi a^2)^2; a "
             "resonant coupling path whose band moves with k (Prompt 37)",
             {q("radius", "m", "", true, 0.0), q("mass", "kg", "the piston's", true, 0.0), q("stiffness", "N/m", "the suspension's", true, 0.0),
              q("damping", "N s/m", "the suspension's loss", false, 0.0)},
             kP37Stage3, {{"domain", "acoustic"}, {"physical", true}}),
        kind("polynomial-spring", "Polynomial spring",
             "a nonlinear spring f = k1 x + k2 x^2 + k3 x^3 + k5 x^5 between two coordinates or to the ground (oscillators' polynomial-stiffness element); "
             "k1 may be negative (a snap-through element: two wells when k3 > 0)",
             {q("linear", "N/m", "k1"), q("quadratic", "N/m^2", "k2"), q("cubic", "N/m^3", "k3"), q("quintic", "N/m^5", "k5")}, kStage6,
             {{"domain", "mechanical"}, {"physical", true}}),
    };
}

// How the constitutive response of a programmable region's cells becomes one parameter of a
// node or coupling (REQ-CHAT-20261128-163, RES-PHC-054). "property" is the constitutive property
// the geometry needs a mechanism to change; "targets" the node and coupling parameters it can set.
std::vector<KindSpec> programmableGeometries()
{
    return {
        kind("axial-strip", "Axially loaded strips",
             "each cell of the element is a strip of the programmable layer - the cell's length and width, the region's thickness - loaded "
             "along its length (the 31 mode): k = sum over the cells of Y_eff w t / L, with Y_eff the cell's effective in-plane modulus from "
             "its mechanism (complex with a resistive shunt: the loss factor), in parallel with a stated passive stiffness; quasi-static "
             "(below the strips' own longitudinal resonance)",
             {typed("axis", "string", "the strips' length direction in the region's frame (default x)", false, {"x", "y"}),
              q("passiveStiffness", "N/m", "a passive stiffness in parallel (a frame, a substrate), stated", false, 0.0)},
             kP37Stage3,
             {{"property", "mechanical.stiffness"},
              {"targets", json::array({{{"kind", "spring"}, {"parameter", "stiffness"}},
                                       {{"kind", "mass-resonator"}, {"parameter", "stiffness"}},
                                       {{"kind", "acoustic-piston"}, {"parameter", "stiffness"}}})}}),
    };
}

std::vector<KindSpec> quantities()
{
    return {
        kind("force", "Force", "a force applied to a mechanical coordinate", {}, kStage3, {{"unit", "N"}, {"input", true}, {"output", false}}),
        kind("displacement", "Displacement", "a mechanical coordinate's displacement", {}, kStage3, {{"unit", "m"}, {"input", false}, {"output", true}}),
        kind("velocity", "Velocity", "a mechanical coordinate's velocity", {}, kStage3, {{"unit", "m/s"}, {"input", false}, {"output", true}}),
        kind("volume-velocity", "Volume velocity", "an acoustic source strength or a neck's volume flow", {}, kStage3,
             {{"unit", "m^3/s"}, {"input", true}, {"output", true}}),
        kind("pressure", "Acoustic pressure", "the pressure in a cavity or at a field point (a driving pressure at an opening)", {}, kStage3,
             {{"unit", "Pa"}, {"input", true}, {"output", true}}),
    };
}

std::vector<KindSpec> encodings()
{
    return {
        kind("amplitude", "Amplitude encoding", "a value is the amplitude of a wave relative to a reference amplitude",
             {q("referenceAmplitude", "@channel", "the amplitude of a full-scale value, in the channel's unit", true, 0.0),
              q("dynamicRange", "dB", "the ratio of the full scale to the smallest resolvable amplitude", false, 0.0),
              typed("signed", "boolean", "a negative value is carried by a phase of pi"), q("carrierFrequency", "Hz", "the carrier", false, 0.0)},
             kStage2),
        kind("phase", "Phase encoding", "a value is the phase of a wave relative to a phase reference",
             {q("carrierFrequency", "Hz", "the carrier", true, 0.0), q("referencePhase", "rad", "the phase of the range's minimum"),
              q("phaseRange", "rad", "the phase span of the value range (below 2 pi; default pi)", false, 0.0, 6.283185307179586),
              q("amplitude", "@channel", "the carrier's amplitude, in the channel's unit", true, 0.0)},
             kStage2),
        kind("frequency", "Frequency encoding", "a symbol is a frequency (a band) out of a set",
             {list("frequencies", "Hz", "the frequency of each symbol", true), q("toneDuration", "s", "how long each tone lasts", true, 0.0),
              q("amplitude", "@channel", "the tones' amplitude, in the channel's unit", true, 0.0)},
             kStage2),
        kind("time", "Time-domain encoding", "a symbol is a pulse in a time slot (or an arrival time)",
             {q("slotDuration", "s", "the slot", true, 0.0), q("pulseDuration", "s", "the pulse (Hann-windowed)", true, 0.0),
              q("carrierFrequency", "Hz", "of the pulse", true, 0.0), q("amplitude", "@channel", "the pulse's peak amplitude, in the channel's unit", true, 0.0)},
             kStage2),
        kind("spatial", "Spatial encoding", "a symbol is the channel (place) that is excited",
             {q("carrierFrequency", "Hz", "of the excitation", true, 0.0), q("amplitude", "@channel", "of the excitation, in the channel's unit", true, 0.0)},
             kStage2),
        kind("multichannel", "Multi-channel encoding", "a vector carried by several channels, each with its own encoding",
             {typed("components", "object", "channel id -> encoding id")}, kStage2),
        kind("material-state", "Material-state encoding",
             "a value or symbol is carried by a commanded material state of a programmable element's cells (a shunt capacitance, a channel's "
             "voltage) within the range and at the step the device declares, and read back from the constitutive property of the actual "
             "state or from the actual control (Prompt 37)",
             {typed("base", "string", "the configuration whose material state the encoded one modifies", true),
              typed("mapping", "string", "the value is linear in the control, or in the constitutive property (default control)", false,
                    {"control", "property"}),
              typed("readout", "string", "decode from the measured property or from the actual control (default property)", false,
                    {"property", "control"}),
              typed("property", "string", "the constitutive property read (default mechanical.stiffness)"),
              typed("component", "integer", "its component (stiffness: 0 the real modulus, 1 the loss factor)"),
              q("frequency", "Hz", "where the property is evaluated (a resistive shunt depends on it)", false, 0.0),
              q("settlingTime", "s", "the state is read this long after the command", false, 0.0),
              q("readoutUncertainty", "1", "the relative standard uncertainty of the measured property or control", false, 0.0, 1.0)},
             kP37Stage2, {{"carrier", "programmable element"}}),
    };
}

std::vector<KindSpec> excitations()
{
    return {
        kind("harmonic", "Harmonic", "a steady sinusoid per channel",
             {q("frequency", "Hz", "", true, 0.0), list("amplitudes", "@channel", "per channel, in the channel's unit"), list("phases", "rad", "per channel")}, kStage2),
        kind("multitone", "Multitone", "a sum of sinusoids", {list("frequencies", "Hz", "", true), list("amplitudes", "@channel", "per tone, in the channel's unit")}, kStage2),
        kind("pulse", "Tone burst", "a windowed carrier", {q("carrierFrequency", "Hz", "", true, 0.0), q("duration", "s", "", true, 0.0)}, kStage2),
        kind("sequence", "Pulse sequence", "pulses in time slots", {q("slotDuration", "s", "", true, 0.0)}, kStage2),
        kind("sweep", "Sweep", "a linear frequency sweep",
             {q("startFrequency", "Hz", "", true, 0.0), q("stopFrequency", "Hz", "", true, 0.0), q("duration", "s", "", true, 0.0),
              q("amplitude", "@channel", "peak, in the channel's unit", true, 0.0)},
             kStage2),
        kind("noise", "Band-limited noise", "seeded random excitation in a band",
             {q("rms", "@channel", "in the channel's unit", true, 0.0), q("lowFrequency", "Hz", "", false, 0.0), q("highFrequency", "Hz", "", false, 0.0),
              typed("seed", "integer", "the random seed")},
             kStage2),
    };
}

std::vector<KindSpec> sensors()
{
    return {
        kind("ideal", "Ideal sensor", "reads the physical quantity exactly: allowed for model studies and always labelled as an idealization", {}, kStage2),
        kind("linear", "Linear sensor", "sensitivity, offset, noise, bandwidth, range, quantization, phase and timing uncertainty, latency",
             {q("sensitivity", "1", "the gain of the reading (1 = exact), dimensionless", false, 0.0), q("offset", "@channel", "in the quantity's unit"),
              q("noiseRms", "@channel", "in the quantity's unit", false, 0.0), q("bandwidth", "Hz", "the -3 dB bandwidth", false, 0.0),
              q("range", "@channel", "the full scale, in the quantity's unit", false, 0.0), typed("bits", "integer", "the quantizer's resolution"),
              q("phaseUncertainty", "rad", "standard uncertainty of the phase reference", false, 0.0),
              q("timingUncertainty", "s", "standard uncertainty of the sampling instants", false, 0.0), q("latency", "s", "", false, 0.0)},
             kStage2),
    };
}

std::vector<KindSpec> decodings()
{
    return {
        kind("amplitude", "Amplitude decoding", "the value from the measured amplitude (and its sign from the phase)", {}, kStage2),
        kind("phase", "Phase decoding", "the value from the measured phase relative to the reference", {}, kStage2),
        kind("frequency-band", "Frequency decoding", "the symbol whose frequency carries the most energy", {}, kStage2),
        kind("time-slot", "Time-slot decoding", "the symbol from the slot holding the pulse energy", {}, kStage2),
        kind("peak-frequency", "Peak frequency", "the frequency of a response maximum", {}, kStage3),
        kind("spectral-features", "Spectral features", "the features of a measured spectrum", {}, kStage3),
        kind("threshold", "Threshold decision", "a binary decision against a level", {}, kStage6),
    };
}

std::vector<KindSpec> noiseKinds()
{
    return {
        kind("sensor", "Sensor noise", "additive noise of a sensor", {q("rms", "@target", "in the target's unit", true, 0.0)}, kStage2),
        kind("excitation", "Excitation noise", "noise added to the drive", {q("rms", "@target", "in the target's unit", true, 0.0)}, kStage2),
        kind("quantization", "Quantization", "a uniform quantizer", {typed("bits", "integer", "", true), q("range", "@target", "the full scale, in the target's unit", true, 0.0)}, kStage2),
        kind("phase", "Phase noise", "random phase of the reference", {q("rms", "rad", "", true, 0.0)}, kStage2),
        kind("timing", "Timing jitter", "random sampling instants", {q("rms", "s", "", true, 0.0)}, kStage2),
        kind("environment", "Environmental variation", "a parameter's drift with an environmental condition", {q("rate", "1", "per unit of the condition")},
             kStage5),
        kind("component", "Component tolerance", "a manufacturing spread of a parameter", {q("relativeSpread", "1", "", true, 0.0)}, kStage5),
    };
}

std::vector<KindSpec> uncertaintyMethods()
{
    return {
        kind("monte-carlo", "Monte Carlo", "seeded samples of the uncertain parameters propagated through the model", {}, kStage5),
        kind("linear", "Linear propagation", "first-order sensitivities times the standard uncertainties", {}, kStage5),
    };
}

std::vector<KindSpec> referenceMethods()
{
    return {
        kind("analytical", "Analytical reference", "a closed form of the operation or of the physical model", {}, kStage3),
        kind("digital", "Digital numerical reference", "the operation computed by a conventional numerical routine from the encoded inputs", {}, kStage3),
        kind("simulated", "Simulated physical output", "the output of a solver of the physical system", {}, kStage3),
        kind("experimental", "Experimental physical output", "the output measured on hardware", {}, kStage9),
    };
}

std::vector<KindSpec> metrics()
{
    auto m = [](std::string id, std::string title, std::string def, std::string unit = "1") {
        return kind(std::move(id), std::move(title), std::move(def), {}, kStage5, {{"unit", std::move(unit)}});
    };
    return {
        m("absolute-error", "Absolute error", "max |y - y_ref|", "output unit"),
        m("relative-error", "Relative error", "max |y - y_ref| / max |y_ref|"),
        m("rms-error", "RMS error", "sqrt(mean |y - y_ref|^2)", "output unit"),
        m("relative-rms", "Relative RMS error", "sqrt(sum |y - y_ref|^2 / sum |y_ref|^2)"),
        m("normalized-error", "Normalized error", "|y - y_ref| / U, U the expanded uncertainty"),
        m("phase-error", "Phase error", "arg(y / y_ref)", "rad"),
        m("amplitude-error", "Amplitude error", "|y| / |y_ref| - 1"),
        m("correlation", "Correlation coefficient", "Pearson correlation of y and y_ref"),
        m("snr", "Signal-to-noise ratio", "10 log10(signal power / noise power)", "dB"),
        m("repeatability", "Repeatability", "standard deviation of repeated outputs", "output unit"),
        m("robustness", "Robustness to parameter variation", "the error over a stated parameter spread"),
        m("sensitivity", "Sensitivity to input perturbations", "d error / d perturbation"),
        m("latency", "Latency", "time from the input to a decoded output", "s"),
        m("throughput", "Throughput", "decoded outputs per second", "1/s"),
        m("energy", "Energy per operation", "inside the stated system boundary", "J"),
        m("size", "Physical size", "the device's largest dimension", "m"),
        m("hardware-complexity", "Hardware complexity", "components, channels, converters, counted"),
        m("calibration-burden", "Calibration burden", "measurements and time a calibration needs"),
        m("readout-overhead", "Readout overhead", "sensing, digitization and decoding counted against the operation"),
        m("reconfiguration-overhead", "Reconfiguration overhead", "actuator work, settling time and measurement time of a configuration change"),
    };
}

std::vector<KindSpec> boundaryComponents()
{
    auto b = [](std::string id, std::string def) { return kind(std::move(id), "", std::move(def), {}, kStage5); };
    return {
        b("excitation", "the sources that drive the network (amplifiers, transducers)"),
        b("actuation", "actuators that set or change the configuration"),
        b("sensing", "sensors and their conditioning"),
        b("digitization", "analogue-to-digital conversion"),
        b("control", "controllers and sequencing"),
        b("electronics", "supporting electronics (clocks, power supplies)"),
        b("computation", "digital computation (decoding, the digital remainder of a hybrid, a digital reference)"),
        b("reconfiguration", "the energy of configuration changes"),
    };
}

std::vector<KindSpec> backends()
{
    return {
        kind("mechanical.lumped-network", "Lumped mechanical network",
             "oscillators::Network: M q'' + C q' + K q = B u; (-w^2 M + j w C + K) Q = B U by oscillators::drivenResponse, transients by "
             "oscillators::integrate with the energy ledger",
             {}, kStage3,
             {{"domain", "mechanical"}, {"modelFidelity", metastructure::toString(metastructure::Fidelity::ReducedOrder)}, {"nodes", {"mass-resonator", "mass"}}, {"couplings", {"spring", "damper"}},
              {"inputs", {"force"}}, {"outputs", {"displacement", "velocity"}},
              {"operations", {"weighted-combination", "cancellation", "linear-transform", "frequency-selective-filter", "band-separation",
                              "feature-extraction", "phase-shift", "convolution", "correlation"}},
              {"solver", "oscillators::transferMatrix, oscillators::harmonicBalance, oscillators::integrate, oscillators::naturalModes"}}),
        kind("mechanical.nonlinear-network", "Nonlinear lumped network",
             "oscillators::NonlinearNetwork with polynomial springs, integrated by Runge-Kutta 4; its stable states by dynamics::findEquilibrium; "
             "driven by force pulses, read as the state it settles in", {}, kStage6,
             {{"domain", "mechanical"}, {"modelFidelity", metastructure::toString(metastructure::Fidelity::ReducedOrder)},
              {"nodes", {"mass-resonator", "mass"}}, {"couplings", {"spring", "damper", "polynomial-spring"}}, {"inputs", {"force"}},
              {"outputs", {"displacement", "velocity"}}, {"operations", {"threshold", "hysteretic-memory"}},
              {"solver", "oscillators::integrate (nonlinear), dynamics::findEquilibrium, the largest Lyapunov exponent"}}),
        kind("acoustic.helmholtz-network", "Helmholtz-resonator network",
             "Helmholtz resonators and cavities joined by necks as a lumped acoustic network (inertances, compliances, radiation and viscous resistances "
             "evaluated at each frequency; the elements of manipulators::HelmholtzSpec, the generalization of manipulators::coupledHelmholtz), solved "
             "by the lumped-network solver; driven by a pressure at an open mouth, read as cavity pressures",
             {}, kStage3,
             {{"domain", "acoustic"}, {"modelFidelity", metastructure::toString(metastructure::Fidelity::ReducedOrder)}, {"nodes", {"helmholtz-resonator", "acoustic-cavity"}},
              {"couplings", {"acoustic-neck", "acoustic-piston"}}, {"inputs", {"pressure"}}, {"outputs", {"pressure"}},
              {"operations", {"weighted-combination", "cancellation", "linear-transform", "frequency-selective-filter", "band-separation",
                              "feature-extraction", "phase-shift", "convolution", "correlation"}},
              {"solver", "manipulators Helmholtz elements, oscillators::transferMatrix, oscillators::integrate"}}),
        kind("acoustic.free-field", "Free-field superposition",
             "point sources in a homogeneous medium superposed at one frequency (acoustics::FieldEvaluator with the free-field model)", {}, kStage3,
             {{"domain", "acoustic"}, {"modelFidelity", metastructure::toString(metastructure::Fidelity::FrequencyDomainSpatial)}, {"nodes", {"source-point", "field-point"}},
              {"couplings", {"acoustic-path"}}, {"inputs", {"volume-velocity"}}, {"outputs", {"pressure"}},
              {"operations", {"interference-combination", "cancellation", "weighted-combination", "linear-transform", "delay", "phase-shift"}},
              {"solver", "acoustics::propagationMatrix (free-field model)"}}),
        kind("acoustic.fdtd", "Full-wave acoustic FDTD",
             "the staggered-grid acoustic FDTD solver (fdtd::run) on a three-dimensional grid around the sources and points of a free-field device: "
             "the field in space and time, with the harmonic amplitude at the points; an independent check of the free-field model",
             {}, kStage3,
             {{"domain", "acoustic"}, {"modelFidelity", metastructure::toString(metastructure::Fidelity::TransientSpatial)}, {"nodes", {"source-point", "field-point"}},
              {"couplings", {"acoustic-path"}}, {"inputs", {"volume-velocity"}}, {"outputs", {"pressure"}},
              {"operations", {"interference-combination", "cancellation", "weighted-combination", "linear-transform", "delay", "phase-shift"}},
              {"solver", "fdtd::run"}}),
    };
}

// The kinds a stage executes, with the independent reference each is verified against.
void implement(std::vector<KindSpec>& kinds, const std::string& id, const std::string& stage, const std::string& reference)
{
    for (KindSpec& k : kinds)
        if (k.id == id) {
            k.status = "implemented";
            k.stage = stage;
            k.reference = reference;
            return;
        }
}

std::map<CatalogSection, std::vector<KindSpec>> implemented(std::map<CatalogSection, std::vector<KindSpec>> t)
{
    // REQ-CHAT-20261128-144: encodings, decodings, sensors and the representations they carry.
    const std::string roundTrip = "round trip decode(encode(v)) = v; the decoded uncertainty against the deviation over seeded noise";
    const std::string symbolRate = "the symbol error rate against noncoherent orthogonal M-ary detection (Proakis, Digital Communications, eq. 4.5-43)";
    for (const char* id : {"real-scalar", "real-vector", "symbols"})
        implement(t[CatalogSection::Representation], id, kStage2, "carried by the implemented encodings: " + roundTrip);
    implement(t[CatalogSection::Encoding], "amplitude", kStage2, roundTrip);
    implement(t[CatalogSection::Encoding], "phase", kStage2, roundTrip + "; a known delay and a reference offset taken out");
    implement(t[CatalogSection::Encoding], "frequency", kStage2, symbolRate);
    implement(t[CatalogSection::Encoding], "time", kStage2, symbolRate + " with a known delay");
    implement(t[CatalogSection::Encoding], "spatial", kStage2, "round trip of the excited channel");
    implement(t[CatalogSection::Encoding], "multichannel", kStage2, "round trip of each component through its own encoding");
    // REQ-CHAT-20261128-165: programmed networks.
    implement(t[CatalogSection::ProgrammableGeometry], "axial-strip", kP37Stage3,
              "k = Y_eff w t / L per strip against the shunted layer's closed forms (short: Y^E, open: Y^E / (1 - k31^2)); the programmed "
              "network's resonance against sqrt(k / m)");
    implement(t[CatalogSection::Coupling], "acoustic-piston", kP37Stage3,
              "a piston path between two cavities against the closed-form three-coordinate network and the power balance");
    // REQ-CHAT-20261128-164: material-state encoding through the material model.
    implement(t[CatalogSection::Encoding], "material-state", kP37Stage2,
              "round trip decode(property(actual(encode(v)))) = v within the control's step and the settling residual; the decoded uncertainty "
              "against the Monte Carlo spread of the material's parameters (coupling/FpcmSwitching) and the stated readout uncertainty");
    implement(t[CatalogSection::Decoding], "amplitude", kStage2, roundTrip);
    implement(t[CatalogSection::Decoding], "phase", kStage2, roundTrip);
    implement(t[CatalogSection::Decoding], "frequency-band", kStage2, symbolRate);
    implement(t[CatalogSection::Decoding], "time-slot", kStage2, symbolRate);
    implement(t[CatalogSection::Sensor], "ideal", kStage2, "reads the physical signal exactly (labelled an idealization)");
    implement(t[CatalogSection::Sensor], "linear", kStage2,
              "the discrete first-order low-pass at its closed form, quantization to the LSB, the noise, jitter and phase-reference deviations against "
              "their stated values, calibration recovering the gain and phase");
    // REQ-CHAT-20261128-145: linear physical processing on the lumped and field backends.
    implement(t[CatalogSection::Backend], "mechanical.lumped-network", kStage3,
              "the transfer matrix against the closed forms of one and two coupled resonators, reciprocity, and the transient integrator against the "
              "phasor solution");
    implement(t[CatalogSection::Backend], "acoustic.helmholtz-network", kStage3,
              "one resonator against analyzeHelmholtz (frequency, Q); two against manipulators::coupledHelmholtz; the power balance");
    implement(t[CatalogSection::Backend], "acoustic.free-field", kStage3, "the closed-form monopole superposition j w rho Q e^{-jkr} / 4 pi r");
    implement(t[CatalogSection::Backend], "acoustic.fdtd", kStage3, "the full-wave field against the free-field closed form at the same points");
    for (const char* id : {"mass-resonator", "mass", "helmholtz-resonator", "acoustic-cavity", "source-point", "field-point"})
        implement(t[CatalogSection::Node], id, kStage3, "built by its backend; see the backend's reference");
    for (const char* id : {"spring", "damper", "acoustic-neck", "acoustic-path"})
        implement(t[CatalogSection::Coupling], id, kStage3, "built by its backend; see the backend's reference");
    implement(t[CatalogSection::Coupling], "abstract", kStage3, "accepted and never built into a model");
    for (const char* id : {"force", "displacement", "velocity", "volume-velocity", "pressure"})
        implement(t[CatalogSection::ChannelQuantity], id, kStage3, "the inputs and outputs of the backends");
    implement(t[CatalogSection::Representation], "signal", kStage3, "the sampled inputs of filters and convolutions");
    const std::string combination = "the decoded combination against sum w_i v_i; the intensity of the combined field against the closed-form superposition";
    implement(t[CatalogSection::Operation], "weighted-combination", kStage3, combination);
    implement(t[CatalogSection::Operation], "interference-combination", kStage3, combination + "; the FDTD against the free field");
    implement(t[CatalogSection::Operation], "cancellation", kStage3, "the suppression at a half-wavelength path difference against the closed form");
    implement(t[CatalogSection::Operation], "linear-transform", kStage3, "the realized matrix against the same matrix applied numerically");
    implement(t[CatalogSection::Operation], "frequency-selective-filter", kStage3,
              "a single resonator's mobility against the second-order band-pass; the time response against the harmonic prediction");
    implement(t[CatalogSection::Operation], "band-separation", kStage3, "the separation matrix of a resonator array against the resonators' closed forms");
    implement(t[CatalogSection::Operation], "delay", kStage3, "the group delay r / c of a free-field path");
    implement(t[CatalogSection::Operation], "phase-shift", kStage3, "the phase of a resonator at a frequency against its closed form");
    implement(t[CatalogSection::Operation], "convolution", kStage3, "the time response against the digital convolution with the network's impulse response");
    implement(t[CatalogSection::Operation], "correlation", kStage3, "digital analysis of physical outputs (hybrid): the peak lag of two outputs");
    implement(t[CatalogSection::Operation], "feature-extraction", kStage3, "the response's peaks against the model's eigenvalues");
    implement(t[CatalogSection::Decoding], "peak-frequency", kStage3, "the response's peaks against the model's eigenvalues");
    implement(t[CatalogSection::Decoding], "spectral-features", kStage3, "the features of feature extraction");
    for (const char* id : {"analytical", "digital", "simulated"})
        implement(t[CatalogSection::ReferenceMethod], id, kStage3, "the references of the operations");
    // REQ-CHAT-20261128-147: the benchmark, noise, precision and capacity.
    for (const KindSpec& k : std::vector<KindSpec>(t[CatalogSection::Metric]))
        implement(t[CatalogSection::Metric], k.id, kStage5, "computed by the benchmark from the runs (see its tests)");
    implement(t[CatalogSection::Noise], "sensor", kStage5, "added in quadrature to the readout's sensor; the repeatability against sqrt(2/N) sigma");
    implement(t[CatalogSection::Noise], "excitation", kStage5, "the input SNR and its deviation propagated through the realized transfer");
    implement(t[CatalogSection::Noise], "quantization", kStage5, "the readout's quantizer (2 range / 2^bits)");
    implement(t[CatalogSection::Noise], "phase", kStage5, "added to the sensor's phase-reference uncertainty");
    implement(t[CatalogSection::Noise], "timing", kStage5, "added to the sensor's sampling jitter");
    implement(t[CatalogSection::Noise], "environment", kStage5, "the centre's drift f0 (sqrt(1 + rate span / 2) - sqrt(1 - rate span / 2)) of a resonator");
    implement(t[CatalogSection::Noise], "component", kStage5, "joins the Monte Carlo: the centre's deviation against the closed form");
    implement(t[CatalogSection::Uncertainty], "monte-carlo", kStage5, "seeded samples; the deviation against the closed form of f0 = sqrt(k/m) / 2 pi");
    implement(t[CatalogSection::Uncertainty], "linear", kStage5, "sensitivities times the parameters' deviations against the closed form");
    for (const char* id : {"excitation", "actuation", "sensing", "digitization", "control", "electronics", "computation", "reconfiguration"})
        implement(t[CatalogSection::BoundaryComponent], id, kStage5, "counted only with a stated figure and its source");
    // REQ-CHAT-20261128-148: nonlinear physical computing.
    implement(t[CatalogSection::Backend], "mechanical.nonlinear-network", kStage6,
              "the double well's static switching force 2|k1|/3 sqrt(|k1|/3k3) approached by the slow loop; its wells' eigenvalues; a chaotic and a "
              "periodic Duffing-Holmes response told apart by the Lyapunov exponent");
    implement(t[CatalogSection::Coupling], "polynomial-spring", kStage6, "built by the nonlinear backend; see its reference");
    implement(t[CatalogSection::Operation], "threshold", kStage6, "the realized threshold against the decisions of a digital threshold");
    implement(t[CatalogSection::Operation], "hysteretic-memory", kStage6, "the states after a pulse sequence against a digital set-reset register");
    implement(t[CatalogSection::Decoding], "threshold", kStage6, "the nearest stable state");
    const std::string drive = "the signal against its formula (amplitude, frequency, rms and band); the drive of a laboratory acquisition";
    for (const char* id : {"harmonic", "multitone", "sweep", "noise"})
        implement(t[CatalogSection::Excitation], id, kStage9, drive);
    return t;
}

const std::map<CatalogSection, std::vector<KindSpec>>& table()
{
    static const std::map<CatalogSection, std::vector<KindSpec>> t = implemented({
        {CatalogSection::Representation, representations()}, {CatalogSection::Operation, operations()},
        {CatalogSection::Node, nodes()},
        {CatalogSection::Coupling, couplings()},
        {CatalogSection::ChannelQuantity, quantities()},
        {CatalogSection::Encoding, encodings()},
        {CatalogSection::Excitation, excitations()},
        {CatalogSection::Sensor, sensors()},
        {CatalogSection::Decoding, decodings()},
        {CatalogSection::Noise, noiseKinds()},
        {CatalogSection::Uncertainty, uncertaintyMethods()},
        {CatalogSection::ReferenceMethod, referenceMethods()},
        {CatalogSection::Metric, metrics()},
        {CatalogSection::BoundaryComponent, boundaryComponents()},
        {CatalogSection::Backend, backends()},
        {CatalogSection::ProgrammableGeometry, programmableGeometries()},
    });
    return t;
}

json toJson(const ParameterSpec& p)
{
    json j = {{"name", p.name}, {"type", p.type}, {"required", p.required}, {"meaning", p.meaning}};
    if (p.type == "quantity" || p.type == "list")
        j["unit"] = p.unit;
    if (p.minimum)
        j["minimum"] = *p.minimum;
    if (p.maximum)
        j["maximum"] = *p.maximum;
    if (!p.choices.empty())
        j["choices"] = p.choices;
    return j;
}

json toJson(const KindSpec& k)
{
    json params = json::array();
    for (const auto& p : k.parameters)
        params.push_back(toJson(p));
    json j = {{"id", k.id}, {"title", k.title}, {"description", k.description}, {"parameters", params}, {"status", k.status}, {"stage", k.stage}};
    if (!k.reference.empty())
        j["reference"] = k.reference;
    for (const auto& [key, value] : k.extra.items())
        j[key] = value;
    return j;
}

// A number, or {"value": number | [numbers], "unit": text}, converted to `unit`.
Result<json> quantityIn(const json& v, ParameterSpec p, std::string_view where, bool isList, const std::map<std::string, std::string>& context)
{
    using R = Result<json>;
    const std::string name = std::string(where) + "." + p.name;
    // A placeholder unit ("@channel": the unit of the channel's quantity) is resolved from the context.
    if (!p.unit.empty() && p.unit[0] == '@') {
        auto it = context.find(p.unit);
        if (it != context.end())
            p.unit = it->second;
    }
    const bool placeholder = !p.unit.empty() && p.unit[0] == '@';
    json value;
    std::string unit = p.unit;
    if (v.is_object()) {
        for (const auto& [key, ignored] : v.items())
            if (key != "value" && key != "unit")
                return R::failure(name + ": a quantity has a value and a unit, not '" + key + "'");
        if (!v.contains("value"))
            return R::failure(name + ": the quantity has no value");
        value = v["value"];
        unit = v.value("unit", p.unit);
    } else {
        value = v;
    }
    auto convert = [&](const json& x) -> Result<double> {
        if (!x.is_number())
            return Result<double>::failure(name + ": a number is expected");
        const double d = x.get<double>();
        if (!std::isfinite(d))
            return Result<double>::failure(name + ": the value is not finite");
        if (unit == p.unit)
            return d;
        if (placeholder)
            return Result<double>::failure(name + ": the unit '" + unit + "' cannot be checked here: its quantity is " + p.unit.substr(1) +
                                           "'s, which is not known in this place; write the number in that unit");
        auto c = convertUnit(d, unit, p.unit);
        if (!c)
            return Result<double>::failure(name + ": the unit '" + unit + "' is not a unit of " + p.unit + " (" + c.message() + ")");
        return c.value();
    };
    auto inRange = [&](double d) -> Status {
        if (p.minimum && d < *p.minimum)
            return Status::failure(name + " = " + std::to_string(d) + " " + p.unit + " is below its minimum " + std::to_string(*p.minimum));
        if (p.maximum && d > *p.maximum)
            return Status::failure(name + " = " + std::to_string(d) + " " + p.unit + " is above its maximum " + std::to_string(*p.maximum));
        return Status::success();
    };
    if (isList) {
        if (!value.is_array())
            return R::failure(name + ": a list of numbers is expected");
        json out = json::array();
        for (const json& x : value) {
            auto c = convert(x);
            if (!c)
                return R::failure(c.message());
            if (Status s = inRange(c.value()); !s)
                return R::failure(s.message());
            out.push_back(c.value());
        }
        return json{{"value", out}, {"unit", p.unit}};
    }
    auto c = convert(value);
    if (!c)
        return R::failure(c.message());
    if (Status s = inRange(c.value()); !s)
        return R::failure(s.message());
    return json{{"value", c.value()}, {"unit", p.unit}};
}

}  // namespace

std::string_view toString(CatalogSection s)
{
    switch (s) {
    case CatalogSection::Representation: return "representations";
    case CatalogSection::Operation: return "operations";
    case CatalogSection::Node: return "nodes";
    case CatalogSection::Coupling: return "couplings";
    case CatalogSection::ChannelQuantity: return "channelQuantities";
    case CatalogSection::Encoding: return "encodings";
    case CatalogSection::Excitation: return "excitations";
    case CatalogSection::Sensor: return "sensors";
    case CatalogSection::Decoding: return "decodings";
    case CatalogSection::Noise: return "noise";
    case CatalogSection::Uncertainty: return "uncertainty";
    case CatalogSection::ReferenceMethod: return "referenceMethods";
    case CatalogSection::Metric: return "metrics";
    case CatalogSection::BoundaryComponent: return "boundaryComponents";
    case CatalogSection::Backend: return "backends";
    case CatalogSection::ProgrammableGeometry: return "programmableGeometries";
    }
    return "";
}

const std::vector<CatalogSection>& allCatalogSections()
{
    static const std::vector<CatalogSection> v = [] {
        std::vector<CatalogSection> out;
        for (const auto& [s, ignored] : table())
            out.push_back(s);
        return out;
    }();
    return v;
}

const std::vector<KindSpec>& kinds(CatalogSection section) { return table().at(section); }

const KindSpec* findKind(CatalogSection section, std::string_view id)
{
    for (const KindSpec& k : kinds(section))
        if (k.id == id)
            return &k;
    return nullptr;
}

Result<json> normalizeParameters(const KindSpec& kind, const json& parameters, std::string_view where,
                                 const std::map<std::string, std::string>& units)
{
    using R = Result<json>;
    if (parameters.is_null())
        return normalizeParameters(kind, json::object(), where, units);
    if (!parameters.is_object())
        return R::failure(std::string(where) + ": parameters are an object");
    json out = json::object();
    for (const auto& [name, value] : parameters.items()) {
        const ParameterSpec* spec = nullptr;
        for (const auto& p : kind.parameters)
            if (p.name == name)
                spec = &p;
        if (!spec)
            return R::failure(std::string(where) + ": '" + name + "' is not a parameter of " + kind.id);
        const std::string full = std::string(where) + "." + name;
        if (spec->type == "quantity" || spec->type == "list") {
            auto v = quantityIn(value, *spec, where, spec->type == "list", units);
            if (!v)
                return R::failure(v.message());
            out[name] = v.take();
        } else if (spec->type == "integer") {
            const bool integral = value.is_number_integer() || (value.is_number_float() && std::floor(value.get<double>()) == value.get<double>());
            if (!integral)
                return R::failure(full + ": an integer is expected");
            out[name] = value.is_number_integer() ? value : json(static_cast<long long>(value.get<double>()));
        } else if (spec->type == "boolean") {
            if (!value.is_boolean())
                return R::failure(full + ": true or false is expected");
            out[name] = value;
        } else if (spec->type == "string") {
            if (!value.is_string())
                return R::failure(full + ": a text is expected");
            if (!spec->choices.empty() && std::find(spec->choices.begin(), spec->choices.end(), value.get<std::string>()) == spec->choices.end())
                return R::failure(full + ": '" + value.get<std::string>() + "' is not one of its choices");
            out[name] = value;
        } else {
            out[name] = value;
        }
    }
    for (const auto& p : kind.parameters)
        if (p.required && !out.contains(p.name))
            return R::failure(std::string(where) + ": the parameter '" + p.name + "' of " + kind.id + " is required");
    return out;
}

json catalogJson()
{
    json sections = json::object();
    for (CatalogSection s : allCatalogSections()) {
        json list = json::array();
        for (const KindSpec& k : kinds(s))
            list.push_back(toJson(k));
        sections[std::string(toString(s))] = list;
    }
    json classes = json::array();
    for (ComputationClass c : allComputationClasses())
        classes.push_back({{"id", toString(c)}, {"meaning", meaningOf(c)}});
    json labels = json::array();
    for (DataLabel l : allDataLabels())
        labels.push_back({{"id", toString(l)}, {"meaning", meaningOf(l)}});
    json layers = json::array();
    for (Layer l : allLayers())
        layers.push_back({{"id", toString(l)}, {"meaning", meaningOf(l)}});
    return {{"format", "resonant.physical-computing-catalog"},
            {"designFormat", kDesignFormat},
            {"designVersion", kDesignVersion},
            {"computationClasses", classes},
            {"dataLabels", labels},
            {"layers", layers},
            {"sections", sections},
            {"statusMeaning",
             {{"implemented", "the application executes it"},
              {"specified", "the data model accepts it; the request named in 'stage' executes it; until then a request to execute it is refused"}}}};
}

}  // namespace resonant::computing
