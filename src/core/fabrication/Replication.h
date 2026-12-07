#pragma once
// Replication: masters, molds and copies (REQ-CHAT-20261206-027, RES-OFAB-005, prompt §11.1 I and
// §11.4; docs/lumaforge/FABRICATION_ENGINEERING.md). Geometry only, independent of any physics:
// LumaForge's model simulates the copy's relief through the same forward model as the design
// (ideal against replicated).
//
// A replication chain is the sequence of steps from the part that is made to the copy that is
// used. It starts from a positive master (the made part has the optic's relief) or from a negative
// mold (the made part is the inverse, cast once). Each step takes a mold from the previous part
// (a negative: the relief inverted) or casts a part in the previous mold (a positive again): the
// kinds alternate, the first step after a master is a mold, the first after a negative mold a
// cast, and the last step is a cast (the copy has the optic's polarity). Each step is made in its
// material, with:
//   shrinkage       the linear shrinkage of the material on curing (a fraction; lateral, and in
//                   depth unless stated apart): every lateral dimension scales by 1 − s and every
//                   depth by 1 − s_depth;
//   rounding        the radius to which its corners round (the material does not fill or keep a
//                   sharper corner): modelled as a moving average of the heights over 2 r along
//                   each axis, a first-order model of a rounded profile;
//   resolution      the narrowest feature or gap it reproduces: a narrower run takes its
//                   neighbours' height (the high-frequency detail is lost);
//   rigid           a rigid material (epoxy, nickel, polyurethane once cured) needs draft on its
//                   walls to come out of the mold; a flexible one (silicone) does not.
// The chain also states the largest aspect ratio (depth over width) that demolds.
//
// The analysis returns each stage's relief and what changed, the copy, its lateral and depth
// scales and whether it is inverted, and warnings with locations: the features whose aspect ratio
// exceeds the demoldable one, the walls without draft in a rigid step, the runs lost to a step's
// resolution. For a periodic structure of period Λ the copy's period is Λ·L (L the lateral
// scale), so every diffraction angle obeys sin θ' = sin θ / L and the phase depth scales by the
// depth scale: stated analytically beside the simulation.
//
// precompensate makes the part to make for a copy that matches the design: the relief scaled by
// 1/L laterally and by the inverse depth scale, and inverted when the chain starts from a negative
// mold. It does not
// undo rounding or resolution loss, which no scaling recovers: that is stated.
//
// The built-in chains are generic, nominal orders of magnitude, labelled as such: silicone
// (PDMS) mold and polyurethane cast, silicone mold and UV-curing resin cast, epoxy mold and epoxy
// cast (rigid: draft needed), and a negative mold cast directly in silicone. A conventional
// silicone mold or casting resin does not reproduce every diffractive structure.
#include "fabrication/MicroRelief.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::fabrication {

struct ReplicationStep {
    std::string kind = "mold";      // mold (a negative taken from the previous part) | cast (a positive cast in the previous mold)
    std::string label, material;
    double shrinkage = 0.0;         // linear, lateral (fraction, 0 ≤ s < 0.5)
    double depthShrinkage = -1.0;   // along the depth (< 0: the lateral value)
    double roundingRadius = 0.0;    // [m]
    double resolution = 0.0;        // the narrowest feature or gap it reproduces [m] (0: not limited)
    bool rigid = false;
    std::string basis = "nominal";  // nominal | demonstrated
    std::string source;
};

struct ReplicationChain {
    std::string id, name, description;
    std::string start = "master";   // master (the made part is positive) | negative-mold (the made part is the mold)
    std::vector<ReplicationStep> steps;
    double maxAspectRatio = 0.0;    // the largest depth/width that demolds (0: not judged)
    double minDraft = 0.0;          // the draft a rigid step needs on its walls [rad]
    std::vector<std::string> limitations;
    nlohmann::json toJson() const;
};

Result<ReplicationChain> replicationChainFromJson(const nlohmann::json& j);
Status validateReplicationChain(const ReplicationChain& chain);
const std::vector<ReplicationChain>& replicationChains();
const ReplicationChain* findReplicationChain(const std::vector<ReplicationChain>& chains, const std::string& id);

struct ReplicationWarning {
    std::string id;       // aspect-ratio | draft | resolution | rounding-unresolved | positive-mold
    std::string message;
    bool located = false;
    double x = 0.0, y = 0.0;  // where (the relief's coordinates of the part it concerns) [m]
    std::size_t count = 0;    // how many places
};

struct ReplicationStage {
    std::string label;
    MicroRelief relief;
    bool inverted = false;    // the negative of the master
    std::vector<std::string> changes;
};

struct ReplicationResult {
    std::string chain;
    std::vector<ReplicationStage> stages;  // the part made, then each step
    MicroRelief copy;                      // the last stage's relief
    double lateralScale = 1.0, depthScale = 1.0;  // the copy against the part made
    bool inverted = false;                 // the copy is the negative of the part made
    std::vector<ReplicationWarning> warnings;
    std::vector<std::string> statements;   // the analytic consequences (period, angles, depth)
    // replicable | replicable-with-warnings (detail lost, walls without draft) | not-replicable (a
    // feature whose aspect ratio does not demold)
    std::string classification;
    std::string summary;
    nlohmann::json toJson(bool withReliefs = false) const;
};

// The chain applied to the part made, which has the polarity the chain starts from (a master
// positive, a negative mold inverted). `period` (> 0) and `wavelength` (> 0) add the analytic
// statement of a periodic structure's first order.
Result<ReplicationResult> replicate(const MicroRelief& made, const ReplicationChain& chain, double period = 0.0, double wavelength = 0.0);

// The part to make so that the chain's copy has `design`'s scale and polarity.
struct Precompensated {
    MicroRelief part;
    std::vector<std::string> statements;
};
Result<Precompensated> precompensate(const MicroRelief& design, const ReplicationChain& chain);

}  // namespace resonant::fabrication
