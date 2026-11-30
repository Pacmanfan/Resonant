#include "visualization/ParticleDataset.h"

#include <cmath>
#include <string>

namespace resonant::visualization {

const ParticleAttribute* ParticleDataset::attribute(std::string_view quantityId) const
{
    for (const ParticleAttribute& a : attributes)
        if (a.quantity.id == quantityId)
            return &a;
    return nullptr;
}

Vec3 ParticleDataset::position(std::size_t frame, std::size_t particle) const
{
    const ParticleFrame& f = frames[frame];
    return {f.position[0].real(particle), f.position[1].real(particle), f.position[2].real(particle)};
}

Status ParticleDataset::validate() const
{
    {
        bool known = false;
        for (std::string_view k : {"", "atom", "molecule", "grain", "parcel", "tracer"})
            known = known || representation == k;
        if (!known)
            return Status::failure("unknown particle representation '" + representation + "' (atom, molecule, grain, parcel, tracer)");
        if (!simulated && !representation.empty() && representation != "tracer")
            return Status::failure("visualization tracers are not " + representation + "s");
        if (simulated && representation == "tracer")
            return Status::failure("a simulated population is not made of visualization tracers");
    }
    const std::string what = "'" + name + "': ";
    const auto fail = [&](const std::string& m) { return Status::failure(what + m); };
    if (Status s = metadata.validate(); !s)
        return fail(s.message());
    if (frames.empty())
        return fail("a particle dataset needs at least one frame");
    if (!simulated && tracedField.empty())
        return fail("visualization tracers must name the field they follow");
    if (simulated && !tracedField.empty())
        return fail("simulated particles follow their own dynamics, not a traced field");
    if (metadata.time.kind == TimeKind::Harmonic)
        return fail("particle positions are instants, not phasors");
    if (metadata.time.kind == TimeKind::Static && frames.size() != 1)
        return fail("a static population has one frame");
    if (metadata.interpolation != Interpolation::None && metadata.interpolation != Interpolation::Nearest &&
        metadata.interpolation != Interpolation::Linear)
        return fail("particle positions are interpolated in time, if at all, linearly");
    if (metadata.interpolation == Interpolation::Linear && !persistentIdentity)
        return fail("positions can only be interpolated in time when every particle keeps its identity");
    for (std::size_t f = 0; f < frames.size(); ++f) {
        const ParticleFrame& frame = frames[f];
        if (f > 0 && !(frame.time > frames[f - 1].time))
            return fail("the frames' times must increase strictly");
        if (persistentIdentity && frame.count != frames.front().count)
            return fail("a population whose particles keep their identity has the same count in every frame");
        for (const ValueView& v : frame.position)
            if (v.size() != frame.count || v.complex())
                return fail("frame " + std::to_string(f) + ": every position component has one real value per particle");
    }
    for (const ParticleAttribute& a : attributes) {
        if (a.quantity.id.empty() || !unitIsValid(a.quantity.unit))
            return fail("the attribute '" + a.quantity.name + "' needs an id and a valid unit");
        if (Status s = a.layout.validate(); !s)
            return fail(a.quantity.name + ": " + s.message());
        if (a.frames.size() != 1 && a.frames.size() != frames.size())
            return fail("the attribute '" + a.quantity.name + "' has values for " + std::to_string(a.frames.size()) + " of " +
                        std::to_string(frames.size()) + " frames");
        if (a.constant() && !persistentIdentity)
            return fail("a constant attribute needs particles that keep their identity");
        for (std::size_t f = 0; f < a.frames.size(); ++f) {
            const std::size_t count = frames[f].count;
            if (a.frames[f].size() != static_cast<std::size_t>(a.layout.components()))
                return fail("the attribute '" + a.quantity.name + "' has the wrong number of components");
            for (const ValueView& v : a.frames[f])
                if (v.size() != count)
                    return fail("the attribute '" + a.quantity.name + "' has " + std::to_string(v.size()) + " values for " + std::to_string(count) +
                                " particles");
        }
        if (!a.categories.empty())
            for (const auto& frame : a.frames)
                for (std::size_t i = 0; i < frame[0].size(); ++i) {
                    const double v = frame[0].real(i);
                    if (v < 0.0 || v >= static_cast<double>(a.categories.size()) || v != std::floor(v))
                        return fail("the attribute '" + a.quantity.name + "' names a category that does not exist");
                }
    }
    return Status::success();
}

}  // namespace resonant::visualization
