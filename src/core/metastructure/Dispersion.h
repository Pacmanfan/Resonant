#pragma once

// Dispersion of periodic structures as data (RES-META-019..021): paths
// through reciprocal space, band structures on them, and the gaps between
// bands. Shared by every wave domain; the frequencies come from the domain's
// own Bloch solver (acoustics/BlochAcoustics.h for fluids). No physics here.
//
// Bloch-Floquet: in a structure invariant under the lattice translations a,
// a wave of the linear, time-invariant equations can be written as
//
//     u(x + a) = u(x) exp(i k . a)
//
// with the Bloch wavevector k. Frequencies are periodic in k with the
// reciprocal lattice, so k is taken along a path in the first Brillouin
// zone. This holds for the infinitely repeated cell; a finite structure only
// approaches it away from its ends.
#include "metastructure/WaveLattice.h"

#include <utility>

namespace resonant::metastructure {

struct ReciprocalNode {
    std::string label;             // "G" (Gamma), "X", "M", "K", ...
    Vec3 reduced = Vec3::Zero();   // coordinates in the reciprocal basis: k = r1 b1 + r2 b2 + r3 b3
};

struct ReciprocalPath {
    std::vector<ReciprocalNode> nodes;
    int pointsPerSegment = 24;     // sample points per segment, not counting the segment's start

    size_t pointCount() const { return nodes.size() < 2 ? nodes.size() : (nodes.size() - 1) * static_cast<size_t>(pointsPerSegment) + 1; }
    // The sample points as wavevectors (1/m), the distance along the path (1/m), and the index of each node.
    std::vector<Vec3> wavevectors(const Lattice& lattice) const;
    std::vector<double> distances(const Lattice& lattice) const;
    std::vector<size_t> nodeIndices() const;
    // Which segment a sample point lies on (the last point belongs to the last segment).
    size_t segmentOf(size_t point) const;
    Status validate(const Lattice& lattice) const;
    nlohmann::json toJson() const;
    static Result<ReciprocalPath> fromJson(const nlohmann::json& value);
};

// The usual path along the edge of the irreducible Brillouin zone:
//   chain        G - X                      (X = b1/2)
//   square       G - X - M - G              (X = b1/2, M = (b1 + b2)/2)
//   rectangular  G - X - S - Y - G          (S = (b1 + b2)/2, Y = b2/2)
//   triangular,
//   hexagonal    G - M - K - G              (M = b1/2, K = (2 b1 + b2)/3: the translations enclose 60 degrees,
//                                            so b1 and b2 enclose 120 and |K| = 4 pi / (3 a))
//   cubic        G - X - M - G - R - X      (R = (b1 + b2 + b3)/2)
//   custom       G - A - C - B - G          (A = b1/2, C = (b1 + b2)/2, B = b2/2): a path, not known to bound the irreducible zone
ReciprocalPath highSymmetryPath(const Lattice& lattice, int pointsPerSegment = 24);
// True when the path is known to run along the whole edge of the irreducible zone of the lattice kind
// (so that band extrema of a cell with the lattice's full symmetry are expected on it).
bool pathBoundsIrreducibleZone(const Lattice& lattice, const ReciprocalPath& path);

struct BandStructure {
    Lattice lattice;
    ReciprocalPath path;
    std::vector<std::vector<double>> frequencies;  // [band][point], Hz, ascending in band at every point
    std::string method;        // the solver and its discretization
    std::string fidelity;      // metastructure/Fidelity.h
    // Convergence: the largest relative change of a reported frequency against a coarser discretization
    // (negative: not computed), and what was compared.
    double convergence = -1.0;
    std::string convergenceBasis;
    std::vector<std::string> assumptions, warnings;

    size_t bandCount() const { return frequencies.size(); }
    size_t pointCount() const { return frequencies.empty() ? 0 : frequencies.front().size(); }
    nlohmann::json toJson() const;
};

struct BandGap {
    int lowerBand = 0;          // the gap lies between this band and the next (0-based)
    double lowerEdge = 0.0;     // Hz: the highest frequency of the lower band
    double upperEdge = 0.0;     // Hz: the lowest frequency of the upper band
    size_t lowerEdgePoint = 0;  // path points where the edges occur
    size_t upperEdgePoint = 0;
    std::string lowerEdgeLabel, upperEdgeLabel;  // the node label when an edge lies on a node, else "between A and B"
    // "complete on the path": no band on any sampled point of the whole path; "directional": only on the named segment.
    std::string extent;
    std::string segment;        // directional: "G-X"
    double width() const { return upperEdge - lowerEdge; }
    double centre() const { return 0.5 * (upperEdge + lowerEdge); }
    double relativeWidth() const { return centre() > 0.0 ? width() / centre() : 0.0; }
    nlohmann::json toJson() const;
};

// Gaps over the whole sampled path: intervals with no band at any sampled wavevector. A gap narrower than
// `minimumRelativeWidth` of its centre is not reported. "Complete" here means complete on the sampled path;
// whether the path suffices is the caller's statement (pathBoundsIrreducibleZone, or a zone scan).
std::vector<BandGap> findBandGaps(const BandStructure& bands, double minimumRelativeWidth = 1e-3);
// Gaps along one segment of the path only (waves travelling in that direction).
std::vector<BandGap> findDirectionalGaps(const BandStructure& bands, size_t segment, double minimumRelativeWidth = 1e-3);
// Directional gaps that are not part of a gap of the whole path.
std::vector<BandGap> partialGaps(const BandStructure& bands, double minimumRelativeWidth = 1e-3);

// Wavevectors on a uniform grid over the whole Brillouin zone (n per reciprocal direction), for checking a
// gap away from the path.
std::vector<Vec3> zoneGrid(const Lattice& lattice, int perDirection);

}  // namespace resonant::metastructure
