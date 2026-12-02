#pragma once

// The three-node triangular Kirchhoff plate element (the discrete Kirchhoff
// triangle, DKT; Batoz, Bathe and Ho 1980), for plates of any outline
// (REQ-CHAT-20261129-004 stage 2, RES-VMF; ADR-000293).
//
// Node dofs as the rectangular plate element: w (along the model normal),
// theta1 = dw/dy (rotation about the first plane axis) and theta2 = -dw/dx
// (about the second), x and y along axis1 and axis2.
//
// Stiffness: the slopes (dw/dx, dw/dy) are quadratic over the six-node
// triangle (corners and edge midpoints) and are constrained to the Kirchhoff
// condition along the edges: at a corner they are the node's slopes; at an edge
// midpoint the tangential slope is that of the cubic Hermite deflection of the
// edge and the normal slope the mean of the corners'. The curvatures are the
// derivatives of those slopes (bending energy only; no transverse shear).
// The matrix is built numerically from this definition and integrated exactly
// (three-point rule: the integrand is quadratic). It passes the constant
// curvature patch test.
//
// Mass: translational only, as the rectangular element (thin plate, no rotary
// inertia), from a cubic deflection that matches w and both slopes at the
// corners and whose centroid value reproduces every quadratic (the reduced
// cubic: w_c = mean(w_i) + 1/6 sum grad w_i . (c - x_i)), integrated exactly
// (a collapsed Gauss rule exact to degree 7). The same cubic interpolates the
// deflection inside an element.

#include "mechanics/ElasticMaterial.h"

#include <Eigen/Dense>

#include <array>

namespace resonant::mechanics {

using PlaneTriangle = std::array<Eigen::Vector2d, 3>;  // corner positions in the plate's plane, counter-clockwise, m

double triangleSignedArea(const PlaneTriangle& p);

// Element stiffness and mass (9 x 9, dofs w, theta1, theta2 per corner).
void plateTriangleMatrices(const ElasticMaterial& material, double thickness, const PlaneTriangle& p, Eigen::MatrixXd& stiffness,
                           Eigen::MatrixXd& mass);

// Curvatures (w_xx, w_yy, 2 w_xy) at barycentric coordinates (l1, l2) of the
// second and third corner (the first is 1 - l1 - l2): rows act on the 9 dofs.
Eigen::Matrix<double, 3, 9> plateTriangleCurvature(const PlaneTriangle& p, double l1, double l2);

// The deflection interpolation (reduced cubic) at a point of the plane: w = N . dofs.
// Coefficients for one element, reused for many points.
struct PlateTriangleInterpolation {
    Eigen::Vector2d centroid = Eigen::Vector2d::Zero();
    double scale = 1.0;                 // m, the length the local monomials are divided by
    Eigen::Matrix<double, 10, 9> coefficients = Eigen::Matrix<double, 10, 9>::Zero();
    Eigen::Matrix<double, 1, 9> at(const Eigen::Vector2d& point) const;
};
PlateTriangleInterpolation plateTriangleInterpolation(const PlaneTriangle& p);

}  // namespace resonant::mechanics
