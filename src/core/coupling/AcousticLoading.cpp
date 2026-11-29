#include "coupling/AcousticLoading.h"

#include <cmath>
#include <limits>
#include <memory>
#include <numbers>

namespace resonant::coupling {

namespace {

constexpr double kPi = std::numbers::pi;

struct Quadrature {
    std::vector<Vec3> points;
    std::vector<double> shapeWeights;  // w phi dA, m^2
    std::vector<double> areaWeights;   // w dA, m^2
};

Quadrature quadrature(const ExposedFace& face, const FaceShape& shape, int along, int across)
{
    std::vector<double> xs, ws, xt, wt;
    gaussLegendre01(along, xs, ws);
    gaussLegendre01(across, xt, wt);
    Quadrature q;
    const double area = face.length * face.width;
    for (int i = 0; i < along; ++i) {
        const double phi = shape(xs[size_t(i)]);
        for (int j = 0; j < across; ++j) {
            const double w = ws[size_t(i)] * wt[size_t(j)] * area;
            q.points.push_back(face.point(xs[size_t(i)], xt[size_t(j)] - 0.5));
            q.shapeWeights.push_back(w * phi);
            q.areaWeights.push_back(w);
        }
    }
    return q;
}

}  // namespace

void gaussLegendre01(int n, std::vector<double>& nodes, std::vector<double>& weights)
{
    nodes.assign(size_t(n), 0.0);
    weights.assign(size_t(n), 0.0);
    for (int i = 0; i < n; ++i) {
        // Newton's iteration on P_n from the Chebyshev estimate of its i-th root.
        double x = std::cos(kPi * (i + 0.75) / (n + 0.5));
        double dp = 1.0;
        for (int it = 0; it < 100; ++it) {
            double p0 = 1.0, p1 = x;
            for (int k = 2; k <= n; ++k) {
                const double p2 = ((2.0 * k - 1.0) * x * p1 - (k - 1.0) * p0) / k;
                p0 = p1;
                p1 = p2;
            }
            if (n == 0)
                p1 = 1.0;
            dp = n * (x * p1 - p0) / (x * x - 1.0);
            const double dx = p1 / dp;
            x -= dx;
            if (std::abs(dx) < 1e-15)
                break;
        }
        nodes[size_t(i)] = 0.5 * (1.0 - x);  // ascending on 0..1
        weights[size_t(i)] = 1.0 / ((1.0 - x * x) * dp * dp);
    }
}

Status ExposedFace::validate() const
{
    if (!(length > 0.0) || !(width > 0.0) || !std::isfinite(length) || !std::isfinite(width))
        return Status::failure("the exposed face needs a positive length and width");
    if (!(axis.norm() > 0.0) || !(normal.norm() > 0.0))
        return Status::failure("the exposed face needs an axis and a normal");
    if (std::abs(axis.normalized().dot(normal.normalized())) > 1e-9)
        return Status::failure("the exposed face's normal must be perpendicular to its axis");
    if (mounting != "baffle" && mounting != "housing")
        return Status::failure("the face is mounted in a baffle or over a housing: a face open to the sound on both sides receives no net "
                               "first-order load");
    return Status::success();
}

Vec3 ExposedFace::point(double s, double t) const
{
    const Vec3 a = axis.normalized(), n = normal.normalized();
    return origin + a * (s * length) + n.cross(a) * (t * width);
}

Result<FaceLoad> faceLoad(const acoustics::Excitation& excitation, const acoustics::Medium& medium, double frequencyHz, const ExposedFace& face,
                          const FaceShape& shape, int pointsAlong, int pointsAcross)
{
    using R = Result<FaceLoad>;
    if (Status s = excitation.validate(); !s)
        return R::failure(s.message());
    if (Status s = medium.validate(); !s)
        return R::failure(s.message());
    if (Status s = face.validate(); !s)
        return R::failure(s.message());
    if (!(frequencyHz > 0.0))
        return R::failure("the load needs a positive frequency");
    if (pointsAlong < 2 || pointsAcross < 1 || pointsAlong > 256 || pointsAcross > 64)
        return R::failure("the face is integrated with 2 to 256 points along and 1 to 64 across");
    const Vec3 n = face.normal.normalized();
    if (excitation.model != acoustics::Excitation::Model::PlaneWave) {
        if (!((excitation.position - face.centre()).dot(n) > 0.0))
            return R::failure("the source must lie in front of the exposed face");
    } else if (!(excitation.direction.normalized().dot(n) < 0.0)) {
        return R::failure("the plane wave must travel towards the exposed face");
    }
    const Quadrature q = quadrature(face, shape, pointsAlong, pointsAcross);
    const double gamma = face.blockedFactor();
    FaceLoad out;
    out.points = int(q.points.size());
    out.centrePressure = acoustics::excitationPressure(excitation, medium, frequencyHz, face.centre());
    out.blockedPressure = gamma * out.centrePressure;
    Complex force = 0.0, net = 0.0;
    double deviation = 0.0;
    for (size_t i = 0; i < q.points.size(); ++i) {
        const Complex p = acoustics::excitationPressure(excitation, medium, frequencyHz, q.points[i]);
        force -= gamma * p * q.shapeWeights[i];
        net -= gamma * p * q.areaWeights[i];
        out.shapeArea += q.shapeWeights[i];
        deviation = std::max(deviation, std::abs(p - out.centrePressure));
    }
    out.generalizedForce = force;
    out.netForce = net;
    out.uniformGeneralizedForce = -out.blockedPressure * out.shapeArea;
    out.nonUniformity = std::abs(out.centrePressure) > 0.0 ? deviation / std::abs(out.centrePressure) : 0.0;
    out.incidentIntensity = -acoustics::excitationIntensity(excitation, medium, frequencyHz, face.centre()).dot(n);
    out.incidentPower = out.incidentIntensity * face.length * face.width;
    out.assumptions = {
        gamma == 2.0 ? "the face is flush in a large rigid baffle: the blocked pressure is twice the incident pressure (exact for an infinite baffle)"
                     : "the face covers a sealed housing small against the wavelength: the blocked pressure is the incident pressure",
        "the incident field is that of the prescribed source in a free field; the structure's own radiation is accounted for separately",
        "the generalized force integrates the pressure's amplitude and phase over the face (" + std::to_string(out.points) + " Gauss points)"};
    return out;
}

Result<FaceLoadSignal> FaceLoadSignal::create(const acoustics::Excitation& excitation, const acoustics::Medium& medium, const ExposedFace& face,
                                              const FaceShape& shape, int pointsAlong, int pointsAcross)
{
    using R = Result<FaceLoadSignal>;
    if (Status s = face.validate(); !s)
        return R::failure(s.message());
    if (pointsAlong < 2 || pointsAcross < 1 || pointsAlong > 256 || pointsAcross > 64)
        return R::failure("the face is integrated with 2 to 256 points along and 1 to 64 across");
    auto signal = acoustics::ExcitationSignal::create(excitation, medium);
    if (!signal.ok())
        return R::failure(signal.message());
    FaceLoadSignal out;
    out.signal_ = std::make_shared<acoustics::ExcitationSignal>(signal.take());
    const Quadrature q = quadrature(face, shape, pointsAlong, pointsAcross);
    out.points_ = q.points;
    out.centre_ = face.centre();
    const double gamma = face.blockedFactor();
    out.firstArrival_ = std::numeric_limits<double>::infinity();
    out.lastArrival_ = -std::numeric_limits<double>::infinity();
    for (size_t i = 0; i < q.points.size(); ++i) {
        out.weights_.push_back(-gamma * q.shapeWeights[i]);
        const double d = out.signal_->delay(q.points[i]);
        out.firstArrival_ = std::min(out.firstArrival_, d);
        out.lastArrival_ = std::max(out.lastArrival_, d);
    }
    return out;
}

double FaceLoadSignal::force(double t) const
{
    double f = 0.0;
    for (size_t i = 0; i < points_.size(); ++i)
        f += weights_[i] * signal_->pressure(points_[i], t);
    return f;
}

double FaceLoadSignal::centrePressure(double t) const
{
    return signal_->pressure(centre_, t);
}

Result<FaceRadiation> faceRadiation(const acoustics::Medium& medium, double frequencyHz, const ExposedFace& face, double shapeArea)
{
    using R = Result<FaceRadiation>;
    if (Status s = medium.validate(); !s)
        return R::failure(s.message());
    if (Status s = face.validate(); !s)
        return R::failure(s.message());
    if (!(frequencyHz > 0.0))
        return R::failure("the radiation needs a positive frequency");
    const double k = 2.0 * kPi * frequencyHz / medium.soundSpeed;
    FaceRadiation out;
    out.compactness = k * face.length;
    if (out.compactness > 1.0)
        return R::failure("the face is not short against the wavelength (k L = " + std::to_string(out.compactness) +
                          " > 1): the simple-source radiation resistance does not hold");
    const bool baffle = face.mounting == "baffle";
    out.resistance = medium.impedance() * k * k * shapeArea * shapeArea / ((baffle ? 2.0 : 4.0) * kPi);
    // A rigid piston in a baffle carries the mass 8 rho a^3 / 3 on its face; here a
    // piston of the face's area moving with the mean shape velocity, referred to the
    // coordinate by the square of that mean. An estimate of size, not a model.
    const double area = face.length * face.width;
    const double radius = std::sqrt(area / kPi);
    const double mean = shapeArea / area;
    out.addedMassEstimate = 8.0 * medium.density * radius * radius * radius / 3.0 * mean * mean * (baffle ? 1.0 : 0.5);
    out.assumptions = {baffle ? "the face radiates as a simple source into the half space in front of the baffle: R = rho c k^2 S^2 / (2 pi)"
                              : "the face on its small housing radiates as a simple source into all space: R = rho c k^2 S^2 / (4 pi)",
                       "the fluid's reactive loading (added mass) is estimated from an equal-area piston and not applied",
                       "the face is short against the wavelength (k L = " + std::to_string(out.compactness) + ")"};
    return out;
}

}  // namespace resonant::coupling
