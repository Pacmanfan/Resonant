#pragma once

// Density maps of particle populations (REQ-CHAT-20261128-013, RES-VIS-017, ADR-000253).
//
// The density in each cell of a grid is what the cell holds divided by its size: the number of
// particles (1/m^3), or the sum of an attribute - mass (kg/m^3), charge (C/m^3), energy
// (J/m^3). Each particle is counted in the one cell that contains it (nearest-grid-point
// assignment): the result is a histogram, constant over each cell, not a smoothed estimate.
//
// On a three-dimensional grid the cells are boxes. On a planar grid either the particles in a
// slab of stated thickness about the plane are counted (per volume) or, with no thickness,
// every particle is projected along the plane's normal (a column density, per area). Particles
// outside the grid are counted and reported, never pushed into the edge cells.

#include "foundation/Result.h"
#include "visualization/FieldDataset.h"
#include "visualization/ParticleDataset.h"

#include <optional>
#include <string>

namespace resonant::visualization {

struct DensityOptions {
    std::string weight;          // empty: count particles; otherwise the id of a scalar attribute summed per cell
    double slabThickness = 0.0;  // m, planar grids only: 0 projects every particle (column density)
};

// The density of frame `frame` of the population on the cells of `bins` (its samples are the
// cell corners: a grid of n points per axis has n - 1 cells along it).
Result<FieldDataset> particleDensity(const ParticleDataset& particles, std::size_t frame, const StructuredGrid& bins,
                                     const DensityOptions& options = {});

}  // namespace resonant::visualization
