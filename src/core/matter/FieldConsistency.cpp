#include "matter/FieldConsistency.h"

#include "foundation/Dimensions.h"
#include "materials/TensorAnalysis.h"
#include "matter/PropertyResolution.h"

#include <cmath>

namespace resonant::matter {

using nlohmann::json;

namespace {

json vectorJson(const Eigen::Vector3d& v)
{
    return json::array({v.x(), v.y(), v.z()});
}

json matrixJson(const Eigen::MatrixXd& m)
{
    json rows = json::array();
    for (Eigen::Index i = 0; i < m.rows(); ++i) {
        json row = json::array();
        for (Eigen::Index j = 0; j < m.cols(); ++j)
            row.push_back(m(i, j));
        rows.push_back(row);
    }
    return rows;
}

Eigen::Matrix3d rotationOf(const Orientation& o)
{
    const auto r = o.rotation();
    Eigen::Matrix3d q;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            q(i, j) = r[static_cast<size_t>(i)][static_cast<size_t>(j)];
    return q;
}

json principalJson(const materials::Principal& p)
{
    return {{"values", vectorJson(p.values)},
            {"directions", json::array({vectorJson(p.directions.col(0)), vectorJson(p.directions.col(1)), vectorJson(p.directions.col(2))})},
            {"symmetry", p.symmetry},
            {"axis", p.axis}};
}

// The unit a field's property is in: the library's for "domain.key", and those of the keys defined here.
std::string propertyUnit(const std::string& property)
{
    if (property == kOrientationAngle)
        return "rad";
    if (property == kPorosity || property.rfind("fraction:", 0) == 0)
        return "1";
    return unitOf(property);
}

}  // namespace

double orientationAngleAt(const Architecture& a, const std::string& region, double s)
{
    const PropertyField* f = a.field(region, kOrientationAngle);
    return f ? f->at(s) : 0.0;
}

void validateFieldConsistency(const Architecture& a, std::vector<Issue>& out)
{
    auto error = [&](const std::string& code, const std::string& element, const std::string& message) { out.push_back({"error", code, element, message}); };
    for (const auto& f : a.fields) {
        if (Status status = f.validate(); !status)
            error("invalid-field", f.id, status.message());
        // The unit: of the dimension of the property it grades.
        const std::string expected = propertyUnit(f.property);
        if (!f.unit.empty() && !expected.empty()) {
            const auto given = parseUnit(f.unit), wanted = parseUnit(expected);
            if (!given)
                error("unit-not-understood", f.id, "the unit '" + f.unit + "' of the field '" + f.id + "' is not a unit: " + given.message());
            else if (wanted && !(given.value().dimension == wanted.value().dimension))
                error("unit-mismatch", f.id,
                      "the field '" + f.id + "' gives " + f.property + " in '" + f.unit + "' (" + given.value().dimension.toString() + "), but the property is in '" +
                          expected + "' (" + wanted.value().dimension.toString() + ")");
            else if (wanted && std::abs(given.value().factor - wanted.value().factor) > 1e-12 * std::abs(wanted.value().factor))
                error("unit-not-si", f.id, "the field '" + f.id + "' is in '" + f.unit + "': fields hold SI values, in '" + expected + "'");
        }
        if (f.property == kOrientationAngle && f.axis != "stack")
            error("orientation-field-axis", f.id, "the orientation field '" + f.id + "' varies through the thickness of its layer (axis stack), not along '" + f.axis + "'");
    }
    for (const auto& r : a.regions) {
        if (r.orientation) {
            const Orientation& o = *r.orientation;
            if (!std::isfinite(o.phi1) || !std::isfinite(o.Phi) || !std::isfinite(o.phi2))
                error("invalid-orientation", r.id, "the orientation of '" + r.id + "' has an angle that is not finite");
        }
        if (auto it = r.anisotropic.find("elastic"); it != r.anisotropic.end()) {
            const AnisotropicSet& set = it->second;
            const SourcedValue *e1 = set.value("E1"), *e2 = set.value("E2"), *g = set.value("G12"), *nu = set.value("nu12");
            if (e1 && e2 && g && nu) {
                const auto check = materials::checkInPlaneConstants(e1->value, e2->value, g->value, nu->value);
                if (!check.valid)
                    error("unstable-elastic-set", r.id, "the elastic set of '" + r.id + "' is not a stable material: " + check.message());
            }
        }
        if (auto it = r.anisotropic.find("thermal"); it != r.anisotropic.end()) {
            for (const char* key : {"k1", "k2", "k3"})
                if (const SourcedValue* k = it->second.value(key); k && !(k->value > 0.0))
                    error("unstable-conductivity", r.id,
                          "the principal conductivity " + std::string(key) + " of '" + r.id + "' is " + std::to_string(k->value) +
                              " W/(m K): heat would flow up the temperature gradient along that axis (the second law)");
        }
    }
}

json anisotropyReport(const Architecture& a, const json& options)
{
    const std::string only = options.value("region", std::string());
    std::vector<Vec3> points;
    const json given = options.value("points", json::array());
    for (const json& p : given)
        if (p.is_array() && p.size() == 3 && p[0].is_number() && p[1].is_number() && p[2].is_number())
            points.emplace_back(p[0].get<double>(), p[1].get<double>(), p[2].get<double>());
    if (points.empty())
        points.emplace_back(0.0, 0.0, 0.0);
    json regions = json::array();
    for (const auto& r : a.regions) {
        if (!only.empty() && r.id != only)
            continue;
        json row{{"region", r.id}};
        Eigen::Matrix3d q = Eigen::Matrix3d::Identity();
        if (r.orientation) {
            q = rotationOf(*r.orientation);
            row["orientation"] = {{"phi1", r.orientation->phi1},
                                  {"Phi", r.orientation->Phi},
                                  {"phi2", r.orientation->phi2},
                                  {"frame", r.orientation->frame},
                                  {"inPlane", r.orientation->inPlane()},
                                  {"axes", json::array({vectorJson(q.col(0)), vectorJson(q.col(1)), vectorJson(q.col(2))})}};
        } else {
            row["orientation"] = nullptr;
        }
        if (const PropertyField* f = a.field(r.id, kOrientationAngle))
            row["orientationField"] = {{"field", f->id}, {"from", f->at(0.0)}, {"to", f->at(1.0)}, {"unit", "rad"}};
        json sets = json::object();
        if (auto it = r.anisotropic.find("thermal"); it != r.anisotropic.end()) {
            const SourcedValue *k1 = it->second.value("k1"), *k2 = it->second.value("k2"), *k3 = it->second.value("k3");
            if (k1 && k2 && k3) {
                Eigen::Matrix3d local = Eigen::Vector3d(k1->value, k2->value, k3->value).asDiagonal();
                const Eigen::Matrix3d tensor = materials::rotateSymmetric(local, q);
                json entry{{"unit", "W/(m K)"}, {"tensor", matrixJson(tensor)}, {"frame", "the stack's"}};
                const auto check = materials::checkSymmetricTensor(tensor, "thermal conductivity");
                entry["valid"] = check.valid;
                if (!check.valid)
                    entry["reason"] = check.message();
                if (auto principal = materials::principalDirections(tensor); principal)
                    entry["principal"] = principalJson(principal.value());
                sets["thermal"] = entry;
            }
        }
        if (auto it = r.anisotropic.find("elastic"); it != r.anisotropic.end()) {
            const SourcedValue *e1 = it->second.value("E1"), *e2 = it->second.value("E2"), *g = it->second.value("G12"), *nu = it->second.value("nu12");
            if (e1 && e2 && g && nu) {
                const auto check = materials::checkInPlaneConstants(e1->value, e2->value, g->value, nu->value);
                json entry{{"E1", e1->value}, {"E2", e2->value}, {"G12", g->value}, {"nu12", nu->value}, {"valid", check.valid},
                           {"symmetry", std::abs(e1->value - e2->value) <= 1e-9 * e1->value &&
                                                std::abs(g->value - e1->value / (2.0 * (1.0 + nu->value))) <= 1e-9 * e1->value
                                            ? "isotropic in the plane"
                                            : "orthotropic in the plane"},
                           {"principalDirection", vectorJson(q.col(0))}};
                if (!check.valid)
                    entry["reason"] = check.message();
                sets["elastic"] = entry;
            }
        }
        row["sets"] = sets;
        json fields = json::array();
        for (const auto& f : a.materialFields) {
            if (f.region != r.id)
                continue;
            json samples = json::array();
            for (const Vec3& point : points) {
                json sample{{"at", vectorJson(point)}};
                auto tensor = f.tensorAt(point);
                if (!tensor) {
                    sample["error"] = tensor.message();
                    samples.push_back(sample);
                    continue;
                }
                if (f.rank == materials::FieldRank::Symmetric3) {
                    const Eigen::Matrix3d t = tensor.value();
                    const auto check = materials::checkSymmetricTensor(t, f.property);
                    sample["valid"] = check.valid;
                    if (!check.valid)
                        sample["reason"] = check.message();
                    if (auto principal = materials::principalDirections(t); principal)
                        sample["principal"] = principalJson(principal.value());
                } else if (f.rank == materials::FieldRank::Stiffness6) {
                    const Eigen::Matrix<double, 6, 6> c = tensor.value();
                    const auto check = materials::checkStiffness(c);
                    sample["valid"] = check.valid;
                    if (!check.valid)
                        sample["reason"] = check.message();
                    const auto symmetry = materials::classifyStiffness(c);
                    sample["symmetry"] = {{"class", symmetry.symmetry}, {"axis", symmetry.axis}, {"elements", symmetry.elements},
                                          {"independentConstants", symmetry.independent}, {"note", symmetry.note}};
                } else if (f.rank == materials::FieldRank::Scalar) {
                    sample["value"] = tensor.value()(0, 0);
                }
                samples.push_back(sample);
            }
            fields.push_back({{"field", f.id}, {"property", f.property}, {"rank", std::string(materials::toString(f.rank))}, {"unit", f.unit},
                              {"frame", f.frame.describe()}, {"samples", samples}});
        }
        row["fields"] = fields;
        regions.push_back(row);
    }
    return {{"architecture", a.id},
            {"regions", regions},
            {"note", "Tensors are in the object's (stack's) frame. A symmetry is the one the tensor shows in that frame; "
                     "symmetry axes turned away from it are not searched for."}};
}

}  // namespace resonant::matter
