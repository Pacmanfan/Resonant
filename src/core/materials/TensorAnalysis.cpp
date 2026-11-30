#include "materials/TensorAnalysis.h"

#include "materials/MaterialField.h"

#include <Eigen/Eigenvalues>

#include <cmath>
#include <cstdio>

namespace resonant::materials {

namespace {

std::string number(double v)
{
    char buffer[40];
    std::snprintf(buffer, sizeof buffer, "%.4g", v);
    return buffer;
}

std::string direction(const Eigen::Vector3d& v)
{
    return "(" + number(v.x()) + ", " + number(v.y()) + ", " + number(v.z()) + ")";
}

Eigen::Matrix3d rotationAbout(int axis, double angle)
{
    const double c = std::cos(angle), s = std::sin(angle);
    Eigen::Matrix3d q = Eigen::Matrix3d::Identity();
    const int a = (axis + 1) % 3, b = (axis + 2) % 3;
    q(a, a) = c;
    q(a, b) = -s;
    q(b, a) = s;
    q(b, b) = c;
    return q;
}

Eigen::Matrix3d mirror(int axis)
{
    Eigen::Matrix3d q = Eigen::Matrix3d::Identity();
    q(axis, axis) = -1.0;
    return q;
}

}  // namespace

Result<Principal> principalDirections(const Eigen::Matrix3d& tensor, double tolerance)
{
    using R = Result<Principal>;
    if (!tensor.allFinite())
        return R::failure("a tensor with a component that is not finite");
    const double scale = tensor.norm();
    if ((tensor - tensor.transpose()).norm() > tolerance * std::max(scale, 1e-300))
        return R::failure("the tensor is not symmetric: it has no orthogonal principal directions");
    Eigen::SelfAdjointEigenSolver<Eigen::Matrix3d> solver(0.5 * (tensor + tensor.transpose()));
    if (solver.info() != Eigen::Success)
        return R::failure("the principal directions could not be computed");
    Principal out;
    out.values = solver.eigenvalues();
    out.directions = solver.eigenvectors();
    if (out.directions.determinant() < 0.0)
        out.directions.col(2) *= -1.0;
    const double eps = 1e3 * tolerance * std::max(scale, 1e-300);
    const bool low = std::abs(out.values[1] - out.values[0]) <= eps, high = std::abs(out.values[2] - out.values[1]) <= eps;
    if (low && high) {
        out.distinct = 1;
        out.symmetry = "isotropic";
    } else if (low || high) {
        out.distinct = 2;
        out.symmetry = "transversely-isotropic";
        out.axis = low ? 2 : 0;
    } else {
        out.distinct = 3;
        out.symmetry = "orthotropic";
    }
    return out;
}

Eigen::Matrix3d rotateSymmetric(const Eigen::Matrix3d& tensor, const Eigen::Matrix3d& q)
{
    return q * tensor * q.transpose();
}

Eigen::Matrix<double, 6, 6> rotateStiffness(const Eigen::Matrix<double, 6, 6>& c, const Eigen::Matrix3d& q)
{
    const Eigen::Matrix<double, 6, 6> m = bondMatrix(q);
    return m * c * m.transpose();
}

StiffnessSymmetry classifyStiffness(const Eigen::Matrix<double, 6, 6>& c, double tolerance)
{
    const double scale = std::max(c.norm(), 1e-300);
    auto invariant = [&](const Eigen::Matrix3d& q) { return (rotateStiffness(c, q) - c).norm() <= tolerance * scale; };
    static const char* names[3] = {"x", "y", "z"};
    StiffnessSymmetry out;
    bool mirrors[3], quarter[3], any[3];
    int mirrorCount = 0, quarterCount = 0, anyCount = 0;
    for (int a = 0; a < 3; ++a) {
        mirrors[a] = invariant(mirror(a));
        quarter[a] = invariant(rotationAbout(a, std::acos(-1.0) / 2.0));
        any[a] = invariant(rotationAbout(a, 0.7)) && invariant(rotationAbout(a, 1.9));
        mirrorCount += mirrors[a];
        quarterCount += quarter[a];
        anyCount += any[a];
        if (mirrors[a])
            out.elements.push_back(std::string("mirror plane normal to ") + names[a]);
        if (any[a])
            out.elements.push_back(std::string("any rotation about ") + names[a]);
        else if (quarter[a])
            out.elements.push_back(std::string("rotation by 90 degrees about ") + names[a]);
    }
    auto only = [](const bool flags[3]) {
        for (int a = 0; a < 3; ++a)
            if (flags[a])
                return a;
        return -1;
    };
    if (anyCount >= 2) {
        out.symmetry = "isotropic";
        out.independent = 2;
    } else if (quarterCount == 3) {
        out.symmetry = "cubic";
        out.independent = 3;
    } else if (anyCount == 1) {
        out.symmetry = "transversely-isotropic";
        out.axis = only(any);
        out.independent = 5;
    } else if (quarterCount == 1 && mirrorCount == 3) {
        out.symmetry = "tetragonal";
        out.axis = only(quarter);
        out.independent = 6;
    } else if (mirrorCount == 3) {
        out.symmetry = "orthotropic";
        out.independent = 9;
    } else if (mirrorCount == 1) {
        out.symmetry = "monoclinic";
        out.axis = only(mirrors);
        out.independent = 13;
    } else {
        out.symmetry = "triclinic";
        out.independent = 21;
    }
    out.note = out.symmetry == "isotropic"
                   ? "the same in every direction"
                   : "classified in the tensor's own basis: a symmetry whose axes are turned away from the basis is not searched for";
    return out;
}

TensorCheck checkSymmetricTensor(const Eigen::Matrix3d& tensor, const std::string& what, double tolerance)
{
    TensorCheck out;
    if (!tensor.allFinite()) {
        out.valid = false;
        out.numerical = "the " + what + " has a component that is not finite";
        out.physical = "it is not a number a model can use";
        return out;
    }
    const double scale = std::max(tensor.norm(), 1e-300);
    const double asymmetry = (tensor - tensor.transpose()).norm();
    if (asymmetry > tolerance * scale) {
        out.valid = false;
        out.numerical = "the " + what + " is not symmetric (|T - T^T| = " + number(asymmetry) + ")";
        out.physical = "a transport or polarization tensor without symmetry breaks the reciprocal relations of a passive material at rest";
        return out;
    }
    Eigen::SelfAdjointEigenSolver<Eigen::Matrix3d> solver(tensor);
    if (solver.eigenvalues()[0] <= 0.0) {
        Eigen::Vector3d v = solver.eigenvectors().col(0);
        Eigen::Index largest = 0;
        v.cwiseAbs().maxCoeff(&largest);
        if (v[largest] < 0.0)
            v = -v;
        out.valid = false;
        out.numerical = "the " + what + " has the principal value " + number(solver.eigenvalues()[0]) + " along " + direction(v);
        out.physical = "along that direction the flux would run up its gradient, or the stored field energy would be negative: it is not positive definite";
    }
    return out;
}

TensorCheck checkStiffness(const Eigen::Matrix<double, 6, 6>& c, double tolerance)
{
    TensorCheck out;
    if (!c.allFinite()) {
        out.valid = false;
        out.numerical = "the stiffness has a component that is not finite";
        out.physical = "it is not a number a model can use";
        return out;
    }
    const double scale = std::max(c.norm(), 1e-300);
    const double asymmetry = (c - c.transpose()).norm();
    if (asymmetry > tolerance * scale) {
        out.valid = false;
        out.numerical = "the stiffness is not symmetric (|C - C^T| = " + number(asymmetry) + " Pa)";
        out.physical = "without the major symmetry there is no strain-energy function: work could be extracted around a closed strain cycle";
        return out;
    }
    Eigen::SelfAdjointEigenSolver<Eigen::Matrix<double, 6, 6>> solver(c);
    if (solver.eigenvalues()[0] <= 0.0) {
        Eigen::Matrix<double, 6, 1> mode = solver.eigenvectors().col(0);
        Eigen::Index largest = 0;
        mode.cwiseAbs().maxCoeff(&largest);
        if (mode[largest] < 0.0)
            mode = -mode;  // a mode has no sign: its largest component is written positive
        std::string strain = "(";
        for (int k = 0; k < 6; ++k)
            strain += (k ? ", " : "") + number(mode[k]);
        strain += ")";
        out.valid = false;
        out.numerical = "the stiffness has the eigenvalue " + number(solver.eigenvalues()[0]) + " Pa for the strain mode " + strain + " (xx yy zz xy yz zx)";
        out.physical = "that strain would store no or negative energy, so the material would deform without resistance: it is not positive definite";
    }
    return out;
}

TensorCheck checkInPlaneConstants(double E1, double E2, double G12, double nu12)
{
    TensorCheck out;
    auto fail = [&](const std::string& numerical, const std::string& physical) {
        out.valid = false;
        out.numerical = numerical;
        out.physical = physical;
        return out;
    };
    if (!(E1 > 0.0) || !(E2 > 0.0) || !(G12 > 0.0))
        return fail("a modulus is not positive (E1 = " + number(E1) + ", E2 = " + number(E2) + ", G12 = " + number(G12) + " Pa)",
                    "a modulus that is not positive stores no or negative strain energy");
    if (!(nu12 * nu12 < E1 / E2))
        return fail("nu12 = " + number(nu12) + " with E1 / E2 = " + number(E1 / E2) + ": 1 - nu12 nu21 = " + number(1.0 - nu12 * nu12 * E2 / E1),
                    "the plane-stress stiffness is not positive definite (|nu12| must stay below sqrt(E1 / E2)): some in-plane strain would store negative energy");
    return out;
}

}  // namespace resonant::materials
