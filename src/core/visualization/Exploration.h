#pragma once

// Interactive scientific exploration (REQ-CHAT-20261128-025, RES-VIS-065..070, ADR-000268): the
// machinery behind probes, profiles, linked views, comparisons, the timeline and measurement
// tools - all Qt-free, so the application, Python and Demo Studio use the same code.
//
// - A universal probe reads every dataset given at one position (and time): coordinates, units,
//   scalar values, vector and tensor components, magnitude and phase of complex values, the time
//   read, the stated uncertainty and the data source - or why a dataset has no value there.
// - A profile samples one dataset along a polyline at a step (straight lines and arbitrary paths;
//   a surface path is a polyline on the surface).
// - Time: a series is read at the frame at or before a time, or linearly between the two frames
//   around it when asked - a reconstruction, stated; a harmonic dataset at a time is its
//   instantaneous value Re{X e^{j omega t}}.
// - Linked views share one state (time, frequency, selection, probe position) and are told of
//   every change; the timeline drives the time with play, pause, stop, reverse, steps, scrubbing,
//   speed, loop and bookmarks, deterministically from the advance it is given.
// - Comparisons: the difference of two datasets (B read on A's samples by B's interpolation).
// - Measurements: distance, angle, polygon area, the volume enclosed by a closed triangle mesh,
//   and line, surface and volume integrals of a field where they are defined.

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "visualization/FieldDataset.h"

#include <functional>
#include <map>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace resonant::visualization {

enum class TimeReading { FrameAtOrBefore, LinearBetweenFrames };

struct ProbeReading {
    std::string dataset, quantity, unit, source, provenance, frame;
    bool valid = false;
    std::string reason;
    std::vector<std::string> labels;          // component labels
    std::vector<std::complex<double>> values; // one per component
    std::vector<double> magnitude, phase;     // of complex components (phase in rad, wrapped)
    double time = 0.0;                        // the instant read
    bool timeInterpolated = false;
    std::vector<std::string> uncertainty;     // what the dataset states, by category
};

struct Probe {
    Vec3 position = Vec3::Zero();
    double time = 0.0;
    std::vector<ProbeReading> readings;
};

Probe probe(const std::vector<const FieldDataset*>& datasets, const Vec3& position, double time = 0.0,
            TimeReading reading = TimeReading::FrameAtOrBefore);

struct Profile {
    std::vector<Vec3> points;
    std::vector<double> distance;                       // m along the path
    std::vector<std::vector<std::complex<double>>> values;  // per point, per component (empty: no value)
    std::string unit;
    std::size_t withoutValue = 0;
};
Result<Profile> profileAlong(const FieldDataset& dataset, const std::vector<Vec3>& path, double step, double time = 0.0,
                             TimeReading reading = TimeReading::FrameAtOrBefore);

// The values of one component at a time (frame index or interpolated frames).
Result<FieldDataset> atTime(const FieldDataset& dataset, double time, TimeReading reading);

class LinkedState {
public:
    using Listener = std::function<void(const std::string& what)>;
    int listen(Listener listener);
    void forget(int id);
    void setTime(double t);
    void setFrequency(double hz);
    void setSelection(const std::string& id);
    void setProbe(const Vec3& position);
    double time() const { return time_; }
    double frequency() const { return frequency_; }
    const std::string& selection() const { return selection_; }
    const std::optional<Vec3>& probePosition() const { return probe_; }

private:
    void notify(const std::string& what);
    double time_ = 0.0, frequency_ = 0.0;
    std::string selection_;
    std::optional<Vec3> probe_;
    std::map<int, Listener> listeners_;
    int next_ = 1;
};

class Timeline {
public:
    Timeline(double start, double end);
    void play() { playing_ = true; }
    void pause() { playing_ = false; }
    void stop();
    void setReverse(bool reverse) { reverse_ = reverse; }
    void setSpeed(double speed);  // simulated seconds per second of playback
    void setLoop(bool loop) { loop_ = loop; }
    void scrub(double t);
    // Steps to the next / previous of `frames` (recorded instants), or by `dt` without frames.
    void stepForward(const std::vector<double>& frames, double dt = 0.0);
    void stepBackward(const std::vector<double>& frames, double dt = 0.0);
    // Advances by `wall` seconds of playback when playing; returns the new time.
    double advance(double wall);
    void bookmark(const std::string& name);
    Result<double> jumpTo(const std::string& bookmark);
    double time() const { return time_; }
    bool playing() const { return playing_; }
    const std::map<std::string, double>& bookmarks() const { return bookmarks_; }

private:
    double start_, end_, time_, speed_ = 1.0;
    bool playing_ = false, reverse_ = false, loop_ = false;
    std::map<std::string, double> bookmarks_;
};

// a - b with b read on a's samples (by b's interpolation); masked where b has no value there.
Result<FieldDataset> difference(const FieldDataset& a, const FieldDataset& b);

double distance(const Vec3& a, const Vec3& b);
double angle(const Vec3& a, const Vec3& vertex, const Vec3& b);  // rad
Result<double> polygonArea(const std::vector<Vec3>& planarPolygon);
Result<double> enclosedVolume(const std::vector<Vec3>& points, const std::vector<std::array<std::uint32_t, 3>>& closedTriangles);
// The integral of F . dl along a polyline (vector field) or of f dl (scalar), by the data's interpolation.
Result<double> lineIntegral(const FieldDataset& field, std::size_t frame, const std::vector<Vec3>& path, double step);
// The flux of a vector field through a triangle surface (oriented by its triangles).
Result<double> surfaceIntegral(const FieldDataset& field, std::size_t frame, const std::vector<Vec3>& points,
                               const std::vector<std::array<std::uint32_t, 3>>& triangles);
// The integral of a scalar over its geometry's cells (a grid's boxes, a mesh's solids).
Result<double> volumeIntegral(const FieldDataset& field, std::size_t frame);

}  // namespace resonant::visualization
