#pragma once

// A population of particles (REQ-CHAT-20261128-012, RES-VIS-007, ADR-000248): positions at
// one or more instants, and attributes - velocity, acceleration, mass, charge, energy,
// temperature, material, type or any other - each a quantity with its unit and layout.
//
// A population is either simulated (atoms of a molecular-dynamics run, the particles of a
// particle solver: their motion is physics) or a set of visualization tracers (points carried
// along a field to show it: their motion is the field's, they have none of their own). The
// flag is part of the data and every display states it.

#include "foundation/Result.h"
#include "visualization/DataMetadata.h"
#include "visualization/FieldDataset.h"
#include "visualization/ValueBuffer.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::visualization {

struct ParticleFrame {
    double time = 0.0;  // s
    std::size_t count = 0;
    std::array<ValueView, 3> position;  // x, y, z in the dataset's frame, m
};

struct ParticleAttribute {
    QuantityInfo quantity;
    ComponentLayout layout = ComponentLayout::scalar();
    // Per frame, one view per component; a single entry when the attribute does not change
    // (mass, species).
    std::vector<std::vector<ValueView>> frames;
    std::vector<std::string> categories;  // the name of each index of a categorical attribute (species)
    bool constant() const { return frames.size() == 1; }
};

struct ParticleDataset {
    std::string id, name;
    Metadata metadata;  // the population's provenance and time; its quantity is the position
    bool simulated = true;  // false: visualization tracers
    std::string tracedField;  // tracers: the field they follow
    // True when particle i is the same particle in every frame (needed for trails).
    bool persistentIdentity = true;
    // What one particle stands for (REQ-CHAT-20261128-021, RES-VIS-051): "atom" (an atomistic
    // representation), "molecule", "grain", "parcel" (a computational parcel of matter),
    // "tracer"; empty when not stated. Tracers are "tracer" or empty.
    std::string representation;
    std::vector<ParticleFrame> frames;
    std::vector<ParticleAttribute> attributes;

    const ParticleAttribute* attribute(std::string_view quantityId) const;
    Vec3 position(std::size_t frame, std::size_t particle) const;
    Status validate() const;
};

}  // namespace resonant::visualization
