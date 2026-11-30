#include "matter/ScaleSeparation.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace resonant::matter {

using nlohmann::json;

namespace {

std::string number(double v)
{
    char buffer[40];
    std::snprintf(buffer, sizeof buffer, "%.3g", v);
    return buffer;
}

// A ratio that must be large: satisfied at or above `good`, violated below `bad`.
ScaleCriterion large(const std::string& id, const std::string& title, double value, double good, double bad, const std::string& what,
                     const std::string& whenGood, const std::string& whenMarginal, const std::string& whenBad)
{
    ScaleCriterion c;
    c.id = id;
    c.title = title;
    c.value = value;
    c.satisfied = good;
    c.violated = bad;
    if (value >= good) {
        c.status = "satisfied";
        c.message = what + " = " + number(value) + " (at least " + number(good) + "): " + whenGood;
    } else if (value >= bad) {
        c.status = "marginal";
        c.message = what + " = " + number(value) + " (between " + number(bad) + " and " + number(good) + "): " + whenMarginal;
    } else {
        c.status = "violated";
        c.message = what + " = " + number(value) + " (below " + number(bad) + "): " + whenBad;
    }
    return c;
}

ScaleCriterion missing(const std::string& id, const std::string& title, const std::string& what)
{
    ScaleCriterion c;
    c.id = id;
    c.title = title;
    c.status = "not-assessed";
    c.message = what;
    return c;
}

}  // namespace

json ScaleCriterion::toJson() const
{
    return {{"id", id}, {"title", title}, {"value", value ? json(*value) : json(nullptr)}, {"satisfiedFrom", satisfied}, {"violatedBelow", violated},
            {"status", status}, {"message", message}};
}

json ScaleAssessment::toJson() const
{
    json list = json::array();
    for (const auto& c : criteria)
        list.push_back(c.toJson());
    return {{"criteria", list}, {"verdict", verdict}, {"notes", notes},
            {"thresholds", "conventions stated with each criterion: they mark where the assumptions of local homogenization begin to fail, not exact limits"}};
}

const ScaleCriterion* ScaleAssessment::criterion(const std::string& id) const
{
    for (const auto& c : criteria)
        if (c.id == id)
            return &c;
    return nullptr;
}

double surfaceCellShare(const std::vector<int>& cellsAcross)
{
    double all = 1.0, inner = 1.0;
    for (int n : cellsAcross) {
        if (n < 1)
            return 1.0;
        all *= n;
        inner *= std::max(n - 2, 0);
    }
    return cellsAcross.empty() ? 0.0 : 1.0 - inner / all;
}

ScaleAssessment assessScaleSeparation(const ScaleInputs& in)
{
    ScaleAssessment out;
    if (!(in.cellSize > 0.0)) {
        out.verdict = "not-assessed";
        out.notes.push_back("the cell size is not known: nothing can be assessed");
        return out;
    }
    const double a = in.cellSize;
    // The wavelength against the cell.
    const bool dynamic = in.frequency && *in.frequency > 0.0;
    if (!dynamic) {
        ScaleCriterion c;
        c.id = "wavelength";
        c.title = "Wavelength over cell size";
        c.status = "satisfied";
        c.message = "static or no excitation frequency stated: the wavelength is unbounded";
        out.criteria.push_back(c);
    } else if (!in.waveSpeed || !(*in.waveSpeed > 0.0)) {
        out.criteria.push_back(missing("wavelength", "Wavelength over cell size",
                                       "an excitation frequency is stated but no wave speed of the homogenized medium: the wavelength is not known"));
    } else {
        const double lambda = *in.waveSpeed / *in.frequency;
        out.criteria.push_back(large("wavelength", "Wavelength over cell size", lambda / a, 10.0, 4.0, "lambda / a",
                                     "the cell sees a nearly uniform field: quasi-static effective properties apply",
                                     "dispersion begins: quasi-static effective properties are an approximation whose error grows as (a / lambda)^2",
                                     "the wave resolves the cell (the first Bragg condition is lambda = 2a): a local effective property does not describe it; "
                                     "the periodic structure must be analyzed as such"));
    }
    // The cells across the component.
    if (in.componentSize && *in.componentSize > 0.0) {
        const double cells = *in.componentSize / a;
        ScaleCriterion c = large("component", "Cells across the component", cells, 10.0, 4.0, "L / a",
                                 "the boundary layers (about one cell at each surface) are a small share of the component",
                                 "the cells at the surfaces are a noticeable share: the infinite-medium property overstates or understates the finite structure",
                                 "there are too few cells for a representative interior: the finite structure must be resolved, not homogenized");
        const int n = std::max(1, static_cast<int>(std::floor(cells + 1e-9)));
        c.message += "; with " + std::to_string(n) + " cells across one dimension, " + number(100.0 * surfaceCellShare({n})) + " % of them are at a surface";
        out.criteria.push_back(c);
    } else {
        out.criteria.push_back(missing("component", "Cells across the component", "the size of the component the cells fill is not known"));
    }
    // The first resonance of the cell.
    if (dynamic) {
        if (in.firstResonance && *in.firstResonance > 0.0) {
            const double ratio = *in.frequency / *in.firstResonance;
            ScaleCriterion c;
            c.id = "resonance";
            c.title = "Excitation over the cell's first resonance";
            c.value = ratio;
            c.satisfied = 0.3;
            c.violated = 0.7;
            if (ratio <= 0.3) {
                c.status = "satisfied";
                c.message = "f / f_res = " + number(ratio) + " (at most 0.3): far below the resonance, the cell responds quasi-statically";
            } else if (ratio <= 0.7) {
                c.status = "marginal";
                c.message = "f / f_res = " + number(ratio) + " (between 0.3 and 0.7): the response is amplified by the resonance; static effective properties underestimate it";
            } else {
                c.status = "violated";
                c.message = "f / f_res = " + number(ratio) + " (above 0.7): at or near a resonance of the cell the effective properties depend on frequency and "
                            "may change sign; classical local homogenization does not apply";
            }
            out.criteria.push_back(c);
        } else {
            out.criteria.push_back(missing("resonance", "Excitation over the cell's first resonance",
                                           "the first resonance of the cell is not known: whether the excitation is near it cannot be said"));
        }
    }
    // The grading.
    if (in.gradingLength && *in.gradingLength > 0.0)
        out.criteria.push_back(large("grading", "Grading length over cell size", *in.gradingLength / a, 10.0, 3.0, "L_g / a",
                                     "neighbouring cells are nearly alike: a local effective property is defined",
                                     "the cells change noticeably from one to the next: the local property is an approximation",
                                     "the properties change over a single cell: there is no periodic cell to homogenize"));
    // The contrast and the anisotropy: what they imply, not a validity limit of their own.
    if (in.contrast && *in.contrast >= 1.0) {
        ScaleCriterion c;
        c.id = "contrast";
        c.title = "Contrast of the phases";
        c.value = *in.contrast;
        c.satisfied = 100.0;
        c.status = *in.contrast <= 100.0 ? "satisfied" : "marginal";
        c.message = "contrast " + number(*in.contrast) +
                    (*in.contrast <= 100.0 ? ": the bounds on the effective property are moderately far apart"
                                           : ": the effective property is set by connectivity (which phase percolates), boundary layers are thicker, and the "
                                             "result is sensitive to the geometry's resolution");
        out.criteria.push_back(c);
    }
    if (in.anisotropy && *in.anisotropy >= 1.0) {
        ScaleCriterion c;
        c.id = "anisotropy";
        c.title = "Anisotropy of the effective property";
        c.value = *in.anisotropy;
        c.status = "information";
        c.message = *in.anisotropy <= 1.05 ? "nearly isotropic: a scalar describes it within 5 %"
                                           : "principal values differ by a factor of " + number(*in.anisotropy) + ": a scalar would discard that; the tensor and its orientation must be kept";
        out.criteria.push_back(c);
    }
    if (in.periodic) {
        ScaleCriterion c;
        c.id = "periodicity";
        c.title = "Periodicity of the structure";
        c.status = *in.periodic ? "satisfied" : "marginal";
        c.message = *in.periodic ? "the structure is the periodic one the cell stands for"
                                 : "the structure is not strictly periodic (defects, stochastic variation or grading): the periodic cell's property is that of an "
                                   "idealization, and localized modes and local weak spots are not in it";
        out.criteria.push_back(c);
    }
    // The verdict: the worst assessed criterion; not assessed when the key ones are missing.
    bool violated = false, marginal = false, unknown = false;
    for (const auto& c : out.criteria) {
        violated = violated || c.status == "violated";
        marginal = marginal || c.status == "marginal";
        unknown = unknown || c.status == "not-assessed";
    }
    out.verdict = violated ? "invalid" : unknown ? "not-assessed" : marginal ? "marginal" : "valid";
    if (unknown && !violated)
        out.notes.push_back("the validity is not established: the criteria marked not-assessed need their inputs");
    out.notes.push_back("an infinite periodic model does not predict every finite manufactured structure: boundary layers, a finite number of cells, surface "
                        "effects, defects and localized modes are outside it");
    return out;
}

}  // namespace resonant::matter
