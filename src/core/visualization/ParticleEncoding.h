#pragma once

// What a particle display shows (REQ-CHAT-20261128-016, RES-VIS-026..029, ADR-000257): the
// particles of one instant of a population with their encodings - colour by any scalar
// attribute (or the magnitude of a vector one, or the species), size by an attribute, opacity
// by the local number density, a direction from a vector attribute (velocity) - and the trails
// of the instants before it; the inspection of one particle with every attribute and unit;
// picking the particle nearest a ray.
//
// Time: a population is shown at a recorded frame, or between two frames by linear
// interpolation only when its metadata allows it (linear interpolation and particles that
// keep their identity); otherwise the frame at or before the time is shown and the time
// shown is the frame's, stated. Reverse playback reads earlier frames: recorded data allows
// it. A limit on the number of particles keeps every n-th one and says so; nothing else is
// dropped or invented.

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "visualization/ParticleDataset.h"

#include <optional>
#include <string>
#include <vector>

namespace resonant::visualization {

struct ParticleEncoding {
    std::string color;         // attribute id ("speed" of a vector attribute: its magnitude); empty: one colour
    std::string size;          // attribute id for the size; empty: every particle `radius`
    double radius = 0.0;       // m, the radius of every particle (0: a hundredth of the population's extent)
    double sizeScale = 0.0;    // m of radius per unit of the size attribute (0: the largest is 2 x radius)
    bool opacityByDensity = false;  // opacity falls with the number of neighbours within 4 radii
    std::string direction;     // a vector attribute (velocity): orientation of directional glyphs
    int trailFrames = 0;       // trails over this many earlier frames (needs persistent identity)
    std::size_t maximumParticles = 0;  // 0: all; otherwise every n-th particle so that at most this many are shown
};

struct ParticleView {
    double time = 0.0;          // the instant shown
    bool interpolated = false;  // between two recorded frames
    std::size_t frame = 0;      // the frame at or before it
    std::vector<std::size_t> indices;  // the particles shown (in the dataset)
    std::vector<Vec3> positions;
    std::vector<double> colorValues, radii, opacities;
    std::vector<Vec3> directions;  // unit, empty when no direction attribute
    std::vector<std::vector<Vec3>> trails;  // per particle shown, oldest first, ending at its position
    std::string colorUnit, sizeUnit;
    std::vector<std::string> categories;  // a species colouring
    std::vector<std::string> notes;
};

// The population at time `time` (s) with the encodings.
Result<ParticleView> particleView(const ParticleDataset& particles, double time, const ParticleEncoding& encoding = {});

struct AttributeReading {
    std::string id, name, unit;
    std::vector<double> values;   // one per component
    std::vector<std::string> labels;
    std::string category;         // a categorical attribute's name
};

struct ParticleInspection {
    std::size_t index = 0;
    double time = 0.0;
    Vec3 position = Vec3::Zero();
    bool simulated = true;
    std::vector<AttributeReading> attributes;
};

// Every attribute of one particle at a recorded frame.
Result<ParticleInspection> inspectParticle(const ParticleDataset& particles, std::size_t frame, std::size_t index);
// The shown particle nearest a ray within `tolerance` (m) of it, front first; nothing when none is.
std::optional<std::size_t> pickParticle(const ParticleView& view, const Vec3& origin, const Vec3& direction, double tolerance);

}  // namespace resonant::visualization
