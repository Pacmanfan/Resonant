#pragma once

// Expressing a dataset in another coordinate frame (REQ-CHAT-20261128-012, RES-VIS-009,
// ADR-000248): a rigid transform x' = R x + t moves the positions, rotates vectors (v' = R v)
// and second-order tensors (T' = R T R^T) and leaves scalars alone. A strain stored with
// engineering shear is rotated as the tensor strain and stored back the same way. The new
// frame's name is recorded, with the transform in the derivation.

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "visualization/DataGeometry.h"
#include "visualization/FieldDataset.h"

#include <string>

namespace resonant::visualization {

struct RigidTransform {
    Mat3 rotation = Mat3::Identity();  // proper orthogonal: R^T R = I, det R = +1
    Vec3 translation = Vec3::Zero();
    Status validate() const;
};

inline Eigen::Vector3cd rotateVector(const Mat3& r, const Eigen::Vector3cd& v) { return r.cast<std::complex<double>>() * v; }
inline Eigen::Matrix3cd rotateTensor(const Mat3& r, const Eigen::Matrix3cd& t)
{
    const Eigen::Matrix3cd rc = r.cast<std::complex<double>>();
    return rc * t * rc.transpose();
}

// The geometry with its positions, axes and feature segments transformed; connectivity, regions
// and features are kept.
Result<Geometry> transformGeometry(const Geometry& geometry, const RigidTransform& transform);
// The dataset in the frame `targetFrame` (its geometry transformed, its components rotated).
Result<FieldDataset> transformDataset(const FieldDataset& source, const RigidTransform& transform, const std::string& targetFrame);

}  // namespace resonant::visualization
