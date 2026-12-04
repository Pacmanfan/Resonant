#pragma once

// Streamlines, pathlines, streaklines, animated tracers and line integral convolution
// (REQ-CHAT-20261128-017, RES-VIS-030..034, ADR-000260).
//
// - A streamline is a curve tangent to the vector field at one instant: dx/ds = v(x) / |v(x)|,
//   integrated in arc length s (metres) forward, backward or both ways from a seed, by the
//   classical fourth-order Runge-Kutta method at a fixed step or by the Dormand-Prince 5(4)
//   pair with the step adapted to a position tolerance. Along it the time of flight
//   tau = integral ds / |v| is recorded: for a velocity field in steady flow it is the time a
//   massless tracer needs, otherwise it is only a parameter (and is named so).
// - A pathline is the path of a massless particle in a time-dependent velocity field:
//   dx/dt = v(x, t), the field read between frames linearly in time. It needs a time series of
//   a velocity (unit m/s); a streamline of one frame is never presented as a pathline.
// - A streakline is the set of particles released from one point at successive times, seen at
//   one instant (dye from a nozzle); it needs the same time series.
// - Animated tracers move along streamlines by their time of flight (steady flow) and are a
//   tracer population (visualization::ParticleDataset with simulated = false).
// - LIC convolves a white-noise texture along the streamlines of a planar field; animated LIC
//   shifts a periodic kernel along them. The texture has no unit and says what it is.
//
// The field is read through the data model's sampling (visualization::sampleAt), so the
// dataset's interpolation and mask are honoured: a line ends where the data has no value.

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "visualization/FieldDataset.h"
#include "visualization/ParticleDataset.h"

#include <string>
#include <string_view>
#include <vector>

namespace resonant::visualization {

enum class FlowDirection { Forward, Backward, Both };
enum class Integrator { RungeKutta4, DormandPrince45 };
enum class Termination { None, LeftDomain, NoValue, Stagnation, MaximumLength, MaximumSteps, MaximumTime, StepTooSmall, PointBudget };
std::string_view toString(Termination t);

struct FlowOptions {
    FlowDirection direction = FlowDirection::Both;
    Integrator integrator = Integrator::DormandPrince45;
    double step = 0.0;          // m (streamlines) or s (pathlines): the fixed step, or the first one; 0: a quarter of the spacing (or of a frame interval)
    double tolerance = 1e-4;    // Dormand-Prince: the position error per step allowed, as a fraction of the spacing
    double maximumLength = 0.0; // m, per direction; 0: ten times the dataset's extent
    int maximumSteps = 20000;   // per direction
    double minimumSpeed = 0.0;  // a line stops where |v| falls below this (stagnation); 0: where it is exactly zero
    // Streamlines: the whole set's points at most, over every line and both directions (0: no
    // budget). The seeds share it evenly: a line ends at its share (Termination::PointBudget), and
    // when the seeds are more than the budget can give lines of kMinimumPointsPerLine, every n-th
    // seed is traced. The work is then bounded by the budget whatever the field's size, and the set
    // says what was left out (REQ-CHAT-20261203-003).
    std::size_t maximumPoints = 0;
};

// The fewest points a line of a budgeted set is given (else fewer seeds are traced).
inline constexpr std::size_t kMinimumPointsPerLine = 16;

struct FlowLine {
    Vec3 seed = Vec3::Zero();
    std::vector<Vec3> points;       // from the backward end to the forward end
    std::vector<double> parameter;  // streamline: arc length from the seed (m, negative backward); pathline: time (s)
    std::vector<double> timeOfFlight;  // streamline: tau from the seed (s per unit of 1 / |v|), pathline: the time again
    std::vector<double> speed;      // |v| at each point
    std::size_t seedIndex = 0;      // the seed's index in points
    Termination forwardEnd = Termination::None, backwardEnd = Termination::None;
    double length() const;
};

struct FlowLineSet {
    std::vector<FlowLine> lines;
    std::string kind;  // "streamline", "pathline", "streakline"
    std::string unit;  // the field's
    std::vector<std::string> notes;
    // Streamlines under a point budget (FlowOptions::maximumPoints): the seeds given, the seeds
    // traced (every n-th when the budget is short of them), the lines cut at their share, and the
    // statement of what was left out (empty when nothing was; it is in the notes too).
    std::size_t seeds = 0, traced = 0, cut = 0;
    std::string budgetNotice;
    bool truncated() const { return traced < seeds || cut > 0; }
    std::size_t pointCount() const;
};

// Seeds: the points of a grid; the centroids of the cells of one region of a mesh (or every
// stride-th of them).
std::vector<Vec3> seedGrid(const StructuredGrid& grid);
Result<std::vector<Vec3>> seedRegion(const Geometry& geometry, int region, int stride = 1);
// Seeds over a whole dataset (a streamline layer's): every stride-th sample along each axis of a
// grid, every stride-th point of other geometries, with the stride raised until there are at most
// `maximum` seeds (0: no limit). The seeds are never listed before the stride is known, so a dataset
// of any size costs only the seeds kept (REQ-CHAT-20261203-003).
struct Seeding {
    std::vector<Vec3> seeds;
    int stride = 1;              // the stride used
    std::size_t requested = 0;   // the seeds the stride asked for would have given
    std::string notice;          // non-empty when the stride was raised to keep within the maximum
};
Seeding seedsAcross(const Geometry& geometry, int stride, std::size_t maximum);

Result<FlowLineSet> streamlines(const FieldDataset& field, std::size_t frame, const std::vector<Vec3>& seeds, const FlowOptions& options = {});
// Pathlines from seeds released at time `start` (s), integrated forward to `end`.
Result<FlowLineSet> pathlines(const FieldDataset& velocity, const std::vector<Vec3>& seeds, double start, double end, const FlowOptions& options = {});
// The streakline of each seed at time `at`: particles released every `interval` seconds from
// `start` until `at`. Each line holds the particles from the oldest to the newest release.
Result<FlowLineSet> streaklines(const FieldDataset& velocity, const std::vector<Vec3>& seeds, double start, double at, double interval,
                                const FlowOptions& options = {});

// Tracers on streamlines: `perLine` tracers per line, spread evenly in time of flight, moved
// by `speed` x the time of flight per second of animation, `frames` frames of `period` seconds.
Result<ParticleDataset> streamlineTracers(const FlowLineSet& lines, const std::string& field, int perLine, int frames, double period);

struct LicOptions {
    int width = 256, height = 256;  // output texels over the planar grid's extent
    double kernelLength = 0.0;      // m, half-length of the convolution; 0: a twentieth of the extent
    std::uint64_t seed = 1;         // of the noise
    double phase = 0.0;             // animated LIC: the kernel's phase in [0, 1) along the line
    bool periodicKernel = false;    // a Hann-windowed periodic kernel (animated LIC) instead of a box
    double contrast = 1.0;          // the result stretched about 0.5 by this factor (clamped to 0..1)
};
// LIC of a planar vector field: a real, dimensionless dataset on a width x height grid over the
// same plane; texels where the field has no value are masked.
Result<FieldDataset> lineIntegralConvolution(const FieldDataset& field, std::size_t frame, const LicOptions& options = {});

}  // namespace resonant::visualization
