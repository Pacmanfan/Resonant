// The unified scientific visualization data model (REQ-CHAT-20261128-012, RES-VIS-002..011,
// ADR-000248). Expected values are independent of the code under test: closed forms written
// out here (phase wrapping, the von Mises equivalent of uniaxial stress and pure shear, the
// Mohr circle of a rotated strain), invariants (eigenvalues, trace and von Mises unchanged by a
// rotation), exact reproduction of polynomials by the interpolation they are claimed to use,
// pointer identity for wrapped memory and bit-exact round trips.
#include "visualization/DatasetJson.h"
#include "visualization/DerivedQuantities.h"
#include "visualization/FieldSampling.h"
#include "visualization/FrameTransform.h"

#include <gtest/gtest.h>

#include <Eigen/Eigenvalues>
#include <Eigen/Geometry>

#include <cmath>
#include <cstring>
#include <limits>
#include <random>

using namespace resonant;
using namespace resonant::visualization;

namespace {

Metadata staticMetadata(const std::string& id, const std::string& unit)
{
    Metadata m;
    m.sourceSolver = "test.closed-form";
    m.sourceResult = "test";
    m.quantity = {id, id, unit};
    m.time.kind = TimeKind::Static;
    m.spacing = 0.1;
    m.computedPrecision = "double";
    m.provenance = Provenance::Synthetic;
    m.declareUnknown("uncertainty", "constructed values");
    return m;
}

std::shared_ptr<const Geometry> grid(int nu, int nv, int nw, const Vec3& size = Vec3(1, 1, 1))
{
    StructuredGrid g;
    g.axisU = Vec3(size.x(), 0, 0);
    g.axisV = Vec3(0, size.y(), 0);
    g.axisW = Vec3(0, 0, nw > 1 ? size.z() : 0.0);
    g.nu = nu;
    g.nv = nv;
    g.nw = nw;
    return std::make_shared<const Geometry>(Geometry::ofGrid(g));
}

// A real scalar dataset with the given values at the points of a geometry.
FieldDataset scalarField(std::shared_ptr<const Geometry> g, std::vector<double> values, const std::string& unit = "Pa")
{
    FieldDataset d;
    d.name = "scalar";
    d.metadata = staticMetadata("pressure", unit);
    d.geometry = std::move(g);
    d.frames.push_back({0.0, {ValueView::own(std::move(values))}});
    return d;
}

// Symmetric tensors (Voigt order xx yy zz xy yz zx) on a point set.
FieldDataset tensorField(const std::vector<Mat3>& tensors, const std::string& unit = "Pa", bool engineeringShear = false)
{
    auto points = std::make_shared<std::vector<Vec3>>();
    std::array<std::vector<double>, 6> c;
    const int ij[6][2] = {{0, 0}, {1, 1}, {2, 2}, {0, 1}, {1, 2}, {2, 0}};
    for (std::size_t t = 0; t < tensors.size(); ++t) {
        points->push_back(Vec3(static_cast<double>(t), 0, 0));
        for (int k = 0; k < 6; ++k)
            c[static_cast<std::size_t>(k)].push_back(tensors[t](ij[k][0], ij[k][1]) * ((engineeringShear && k >= 3) ? 2.0 : 1.0));
    }
    FieldDataset d;
    d.name = "tensor";
    d.metadata = staticMetadata(unit == "Pa" ? "stress" : "strain", unit);
    d.metadata.interpolation = Interpolation::Nearest;
    d.geometry = std::make_shared<const Geometry>(Geometry::ofPoints(points));
    d.layout = ComponentLayout::symmetricTensor({"xx", "yy", "zz", "xy", "yz", "zx"}, engineeringShear);
    FieldFrame frame;
    for (auto& v : c)
        frame.components.push_back(ValueView::own(std::move(v)));
    d.frames.push_back(std::move(frame));
    return d;
}

Mat3 randomSymmetric(std::mt19937& rng)
{
    std::uniform_real_distribution<double> u(-1.0, 1.0);
    Mat3 a;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            a(i, j) = u(rng) * 1e6;
    return 0.5 * (a + a.transpose());
}

Mat3 rotation(double angle, const Vec3& axis) { return Eigen::AngleAxisd(angle, axis.normalized()).toRotationMatrix(); }

}  // namespace

// --- value views -------------------------------------------------------------------------------

TEST(VisualizationModel, ViewsWrapForeignMemoryWithoutCopyingAndReadStridedMembers)
{
    struct Element {
        int layer;
        double stress[6];
        double vonMises;
    };
    auto elements = std::make_shared<std::vector<Element>>();
    for (int e = 0; e < 5; ++e)
        elements->push_back({e, {1.0 * e, 2.0 * e, 3.0 * e, 4.0 * e, 5.0 * e, 6.0 * e}, -1.0});
    const auto xy = ValueView::wrap(std::static_pointer_cast<const void>(elements), &elements->front().stress[3], elements->size(), sizeof(Element));
    EXPECT_FALSE(xy.copied());
    EXPECT_TRUE(xy.aliases(&(*elements)[0].stress[3]));
    for (std::size_t e = 0; e < 5; ++e)
        EXPECT_EQ(xy.real(e), 4.0 * static_cast<double>(e));
    // The view keeps the memory alive after the last other owner is gone.
    std::weak_ptr<std::vector<Element>> watch = elements;
    elements.reset();
    EXPECT_FALSE(watch.expired());
    EXPECT_EQ(xy.real(4), 16.0);

    // Interleaved complex single precision is read as complex double without changing the bits of its parts.
    auto phasors = std::make_shared<std::vector<std::complex<float>>>(std::vector<std::complex<float>>{{1.5f, -0.25f}, {0.1f, 0.2f}});
    const auto p = ValueView::wrap(std::static_pointer_cast<const void>(phasors), phasors->data(), phasors->size());
    EXPECT_EQ(p.type(), ScalarType::ComplexFloat32);
    EXPECT_EQ(p.value(1), std::complex<double>(0.1f, 0.2f));
    EXPECT_EQ(p.real(0), 1.5);
    // Owned storage says it is a copy.
    EXPECT_TRUE(ValueView::own(std::vector<double>{1.0}).copied());
}

// --- metadata ----------------------------------------------------------------------------------

TEST(VisualizationModel, UnitsMustParseAndMissingFactsMustBeDeclared)
{
    for (const char* unit : {"Pa", "V/m", "A/m", "W/m^2", "Pa^2 s", "kg/m^3", "1", "rad", "dB", "FS", "W/(m K)"})
        EXPECT_TRUE(unitIsValid(unit)) << unit;
    for (const char* unit : {"", "parsec-ish", "Pa/", "furlong"})
        EXPECT_FALSE(unitIsValid(unit)) << unit;

    Metadata m = staticMetadata("pressure", "Pa");
    EXPECT_TRUE(m.validate()) << m.validate().message();
    m.quantity.unit = "bananas";
    EXPECT_FALSE(m.validate());
    m.quantity.unit = "Pa";
    // An uncertainty that is neither stated nor declared unknown is refused: nothing is left silently out.
    m.unknowns.clear();
    const Status missing = m.validate();
    ASSERT_FALSE(missing);
    EXPECT_NE(missing.message().find("uncertainty"), std::string::npos);
    m.uncertainty.push_back({UncertaintyCategory::Measurement, "calibration of the probe", 0.0, 0.02, std::nullopt});
    EXPECT_TRUE(m.validate()) << m.validate().message();
    // An uncertainty with no value, or a negative one, is not a statement.
    m.uncertainty.back().relative = 0.0;
    EXPECT_FALSE(m.validate());
    m.uncertainty.back().relative = -0.1;
    EXPECT_FALSE(m.validate());
    m.uncertainty.back().relative = 0.02;
    // Only the declarable facts may be unknown, and each needs its reason.
    m.unknowns.push_back({"quantity", "no idea"});
    EXPECT_FALSE(m.validate());
    m.unknowns.back() = {"source-result", ""};
    EXPECT_FALSE(m.validate());

    // A harmonic dataset states its frequency, its convention and the meaning of its magnitude.
    Metadata h = staticMetadata("pressure", "Pa");
    h.time.kind = TimeKind::Harmonic;
    EXPECT_FALSE(h.validate());
    h.time.frequencyHz = 40e3;
    EXPECT_FALSE(h.validate());
    h.time.phaseConvention = "e^{+j omega t}";
    EXPECT_FALSE(h.validate());
    h.time.amplitude = "peak";
    EXPECT_TRUE(h.validate()) << h.validate().message();
    // A series says what its times count from.
    Metadata s = staticMetadata("pressure", "Pa");
    s.time.kind = TimeKind::Series;
    EXPECT_FALSE(s.validate());
    s.time.origin = "the start of the run";
    EXPECT_TRUE(s.validate());
}

// --- geometry ----------------------------------------------------------------------------------

TEST(VisualizationModel, GridsUseTheSolversIndexConventionAndMeshesKeepTheirConnectivity)
{
    StructuredGrid g;
    g.origin = Vec3(1, 2, 3);
    g.axisU = Vec3(0.4, 0, 0);
    g.axisV = Vec3(0, 0.6, 0);
    g.axisW = Vec3(0, 0, 0.2);
    g.nu = 5;
    g.nv = 4;
    g.nw = 3;
    EXPECT_TRUE(g.validate());
    EXPECT_EQ(g.index(2, 1, 2), 2u + 5u * (1u + 4u * 2u));
    EXPECT_TRUE(g.point(4, 3, 2).isApprox(Vec3(1.4, 2.6, 3.2)));
    EXPECT_EQ(g.cellCount(), 4u * 3u * 2u);
    EXPECT_EQ(g.dimension(), 3);
    EXPECT_NEAR(g.maxSpacing(), 0.2, 1e-15);
    const Geometry geometry = Geometry::ofGrid(g);
    EXPECT_TRUE(geometry.position(g.index(3, 2, 1)).isApprox(g.point(3, 2, 1)));
    // A plane grid (one sample through) is two-dimensional and its unsampled axis may be zero.
    g.nw = 1;
    g.axisW = Vec3::Zero();
    EXPECT_TRUE(g.validate());
    EXPECT_EQ(Geometry::ofGrid(g).domainDimension(), 2);
    // Sampled axes along one line do not span a plane.
    g.axisV = Vec3(0.8, 0, 0);
    EXPECT_FALSE(g.validate());

    CellMesh mesh;
    mesh.points = std::make_shared<const std::vector<Vec3>>(std::vector<Vec3>{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}});
    mesh.addCell(CellType::Tetra, {0, 1, 2, 3});
    mesh.addCell(CellType::Triangle, {0, 1, 2});
    mesh.cellRegion = {0, 1};
    Geometry m = Geometry::ofMesh(mesh);
    m.regions = {{"core", "core", "steel"}, {"skin", "skin", "paint"}};
    EXPECT_TRUE(m.validate()) << m.validate().message();
    EXPECT_EQ(m.domainDimension(), 3);
    EXPECT_EQ(m.cellCount(), 2u);
    EXPECT_EQ(m.mesh.node(1, 2), 2u);
    m.mesh.cellRegion = {0, 2};  // names no region
    EXPECT_FALSE(m.validate());
    m.mesh.cellRegion = {0, 1};
    m.mesh.connectivity[3] = 7;  // a point that does not exist
    EXPECT_FALSE(m.validate());
    CellMesh wrong = mesh;
    wrong.addCell(CellType::Hexa, {0, 1, 2, 3});  // a hexahedron of four nodes
    EXPECT_FALSE(Geometry::ofMesh(wrong).validate());
}

// --- fields --------------------------------------------------------------------------------------

TEST(VisualizationModel, TensorsKeepTheirStorageOrderSymmetryAndShearConvention)
{
    // Stored in the order xx yy zz yz zx xy (not the mechanics order): the matrix is rebuilt from the labels.
    FieldDataset d;
    d.name = "strain";
    d.metadata = staticMetadata("strain", "1");
    d.metadata.interpolation = Interpolation::Nearest;
    d.geometry = std::make_shared<const Geometry>(Geometry::ofPoints(std::make_shared<const std::vector<Vec3>>(std::vector<Vec3>{Vec3::Zero()})));
    d.layout = ComponentLayout::symmetricTensor({"xx", "yy", "zz", "yz", "zx", "xy"}, true);
    // Tensor strain: e_xx 1, e_yy 2, e_zz 3, e_yz 0.4, e_zx 0.5, e_xy 0.6 -> engineering 0.8, 1.0, 1.2.
    FieldFrame f;
    for (double v : {1.0, 2.0, 3.0, 0.8, 1.0, 1.2})
        f.components.push_back(ValueView::own(std::vector<double>{v}));
    d.frames.push_back(f);
    ASSERT_TRUE(d.validate()) << d.validate().message();
    const Eigen::Matrix3d t = d.tensor(0, 0).real();
    EXPECT_DOUBLE_EQ(t(1, 2), 0.4);
    EXPECT_DOUBLE_EQ(t(2, 1), 0.4);
    EXPECT_DOUBLE_EQ(t(0, 2), 0.5);
    EXPECT_DOUBLE_EQ(t(0, 1), 0.6);
    EXPECT_DOUBLE_EQ(t(2, 2), 3.0);
    // A component keeps what is stored and says so.
    auto shear = component(d, "xy");
    ASSERT_TRUE(shear) << shear.message();
    EXPECT_DOUBLE_EQ(shear.value().real(0, 0), 1.2);
    EXPECT_NE(shear.value().metadata.quantity.name.find("engineering shear"), std::string::npos);
    // A tensor has no single magnitude: a named derivation must be chosen.
    EXPECT_FALSE(magnitude(d));
    // Layout errors are refused.
    ComponentLayout twice = ComponentLayout::symmetricTensor({"xx", "yy", "zz", "xy", "yx", "zx"});
    EXPECT_FALSE(twice.validate());
    ComponentLayout wrongCount = ComponentLayout::vector();
    wrongCount.labels.pop_back();
    EXPECT_FALSE(wrongCount.validate());
}

TEST(VisualizationModel, CellValuesAreNeverInterpolatedAndQuadraticElementsNeedTheirShapeFunctions)
{
    FieldDataset d = scalarField(grid(3, 3, 1), std::vector<double>(4, 1.0));
    d.association = Association::Cell;
    d.metadata.interpolation = Interpolation::Linear;
    const Status smoothed = d.validate();
    ASSERT_FALSE(smoothed);
    EXPECT_NE(smoothed.message().find("smooth"), std::string::npos);
    d.metadata.interpolation = Interpolation::CellConstant;
    EXPECT_TRUE(d.validate()) << d.validate().message();

    CellMesh mesh;
    auto points = std::make_shared<std::vector<Vec3>>(20, Vec3::Zero());
    for (int k = 0; k < 20; ++k)
        (*points)[static_cast<std::size_t>(k)] = Vec3(k, k % 3, k % 5);
    mesh.points = points;
    std::vector<std::uint32_t> nodes(20);
    for (std::uint32_t k = 0; k < 20; ++k)
        nodes[k] = k;
    mesh.addCell(CellType::Hexa20, nodes);
    FieldDataset q = scalarField(std::make_shared<const Geometry>(Geometry::ofMesh(mesh)), std::vector<double>(20, 0.0));
    q.metadata.interpolation = Interpolation::Linear;
    EXPECT_FALSE(q.validate());
    q.metadata.interpolation = Interpolation::ElementShape;
    EXPECT_TRUE(q.validate()) << q.validate().message();

    // Values must match the tuples; a static dataset has one frame; a harmonic one is complex.
    FieldDataset short_ = scalarField(grid(3, 3, 1), std::vector<double>(8, 0.0));
    EXPECT_FALSE(short_.validate());
    FieldDataset two = scalarField(grid(2, 2, 1), std::vector<double>(4, 0.0));
    two.frames.push_back(two.frames.front());
    EXPECT_FALSE(two.validate());
    FieldDataset harmonic = scalarField(grid(2, 2, 1), std::vector<double>(4, 0.0));
    harmonic.metadata.time = {TimeKind::Harmonic, 1000.0, "e^{+j omega t}", "peak", "", ""};
    EXPECT_FALSE(harmonic.validate());
    // Categories name every index used.
    FieldDataset material = scalarField(grid(2, 2, 1), {0, 1, 1, 2}, "1");
    material.metadata.interpolation = Interpolation::Nearest;
    material.categories = {"air", "steel"};
    EXPECT_FALSE(material.validate());
    material.categories.push_back("water");
    EXPECT_TRUE(material.validate()) << material.validate().message();
}

// --- derived quantities ---------------------------------------------------------------------------

TEST(VisualizationModel, PhaseIsWrappedToTheHalfOpenIntervalAndUnwrapsAlongAPath)
{
    EXPECT_DOUBLE_EQ(wrapPhase(-kPi), kPi);
    EXPECT_DOUBLE_EQ(wrapPhase(kPi), kPi);
    EXPECT_NEAR(wrapPhase(3.0 * kPi), kPi, 1e-12);
    EXPECT_NEAR(wrapPhase(-3.0 * kPi), kPi, 1e-12);
    EXPECT_NEAR(wrapPhase(2.0 * kPi + 0.25), 0.25, 1e-12);
    EXPECT_NEAR(wrapPhase(-2.0 * kPi - 0.25), -0.25, 1e-12);
    // std::arg(-1 - 0i) is -pi: the derived phase is +pi, one representation for one phase.
    auto points = std::make_shared<const std::vector<Vec3>>(std::vector<Vec3>{{0, 0, 0}, {1, 0, 0}, {2, 0, 0}});
    FieldDataset p;
    p.name = "phasors";
    p.metadata = staticMetadata("acoustic_pressure", "Pa");
    p.metadata.interpolation = Interpolation::Nearest;
    p.metadata.time = {TimeKind::Harmonic, 1000.0, "e^{+j omega t}", "peak", "", ""};
    p.geometry = std::make_shared<const Geometry>(Geometry::ofPoints(points));
    p.complex = true;
    p.frames.push_back({0.0, {ValueView::own(std::vector<std::complex<double>>{{-1.0, -0.0}, {0.0, 0.0}, {0.0, 2.0}})}});
    ASSERT_TRUE(p.validate()) << p.validate().message();
    auto phi = phase(p);
    ASSERT_TRUE(phi) << phi.message();
    EXPECT_DOUBLE_EQ(phi.value().real(0, 0), kPi);
    EXPECT_FALSE(phi.value().valid(1));  // zero amplitude has no phase
    EXPECT_DOUBLE_EQ(phi.value().real(0, 2), kPi / 2);
    EXPECT_EQ(phi.value().metadata.quantity.unit, "rad");
    EXPECT_EQ(phi.value().metadata.time.kind, TimeKind::Static);
    EXPECT_NE(phi.value().metadata.time.meaning.find("1000 Hz"), std::string::npos);
    // A real dataset has a sign, not a phase.
    EXPECT_FALSE(phase(scalarField(grid(2, 2, 1), std::vector<double>(4, -1.0))));

    // A phase ramp of 1.3 rad per sample, wrapped, is recovered along the path.
    std::vector<double> truth, wrapped;
    for (int i = 0; i < 40; ++i) {
        truth.push_back(0.2 - 1.3 * i);
        wrapped.push_back(wrapPhase(truth.back()));
    }
    const std::vector<double> unwrapped = unwrapPhase(wrapped);
    for (std::size_t i = 0; i < truth.size(); ++i)
        EXPECT_NEAR(unwrapped[i], truth[i], 1e-12);
}

TEST(VisualizationModel, ComplexDerivationsFollowTheStatedConvention)
{
    auto points = std::make_shared<const std::vector<Vec3>>(std::vector<Vec3>{{0, 0, 0}, {1, 0, 0}});
    FieldDataset e;
    e.name = "E";
    e.metadata = staticMetadata("electric_field", "V/m");
    e.metadata.interpolation = Interpolation::Nearest;
    e.metadata.time = {TimeKind::Harmonic, 2.4e9, "e^{+j omega t}", "peak", "", ""};
    e.geometry = std::make_shared<const Geometry>(Geometry::ofPoints(points));
    e.layout = ComponentLayout::vector();
    e.complex = true;
    // Circular polarization: E = (1, -j, 0) at the first point, (3, 4j, 0) at the second.
    e.frames.push_back({0.0,
                        {ValueView::own(std::vector<std::complex<float>>{{1, 0}, {3, 0}}), ValueView::own(std::vector<std::complex<float>>{{0, -1}, {0, 4}}),
                         ValueView::own(std::vector<std::complex<float>>{{0, 0}, {0, 0}})}});
    ASSERT_TRUE(e.validate()) << e.validate().message();
    // The phasor norm is sqrt(|Ex|^2 + |Ey|^2): sqrt 2 and 5, though the instantaneous magnitude of
    // the first is 1 at every instant (circular) - the derivation says which it is.
    auto norm = magnitude(e);
    ASSERT_TRUE(norm) << norm.message();
    EXPECT_NEAR(norm.value().real(0, 0), std::sqrt(2.0), 1e-6);
    EXPECT_NEAR(norm.value().real(0, 1), 5.0, 1e-6);
    EXPECT_NE(norm.value().metadata.derivation.back().find("not the largest instantaneous"), std::string::npos);
    // Single precision stays single.
    EXPECT_EQ(norm.value().frames[0].components[0].type(), ScalarType::Float32);
    // Re{E e^{j phi}} at phi = pi/2: (Re{j}, Re{-j * j}, 0) = (0, 1, 0) at the first point; magnitude 1 at every phi.
    for (double phi : {0.0, 0.7, kPi / 2, 2.0}) {
        auto x = instantaneous(e, phi);
        ASSERT_TRUE(x) << x.message();
        const Vec3 v = x.value().vector(0, 0).real();
        EXPECT_NEAR(v.x(), std::cos(phi), 1e-6);
        EXPECT_NEAR(v.y(), std::sin(phi), 1e-6);
        EXPECT_NEAR(v.norm(), 1.0, 1e-6);
        EXPECT_EQ(x.value().layout.rank, 1);
    }
    // Another convention is not silently reinterpreted.
    FieldDataset other = e;
    other.metadata.time.phaseConvention = "e^{-i omega t}";
    EXPECT_FALSE(instantaneous(other, 0.3));
    // Real and imaginary parts keep the rank.
    auto im = imaginaryPart(e);
    ASSERT_TRUE(im);
    EXPECT_DOUBLE_EQ(im.value().vector(0, 1).real().y(), 4.0);
}

TEST(VisualizationModel, VonMisesOfUniaxialStressAndPureShearAndOnlyForAStress)
{
    const double s = 250e6, tau = 80e6;
    Mat3 uniaxial = Mat3::Zero(), shear = Mat3::Zero(), hydrostatic = Mat3::Identity() * -1e5;
    uniaxial(0, 0) = s;
    shear(0, 1) = shear(1, 0) = tau;
    auto vm = vonMises(tensorField({uniaxial, shear, hydrostatic}));
    ASSERT_TRUE(vm) << vm.message();
    EXPECT_NEAR(vm.value().real(0, 0), s, 1e-6 * s);
    EXPECT_NEAR(vm.value().real(0, 1), std::sqrt(3.0) * tau, 1e-6 * tau);
    EXPECT_NEAR(vm.value().real(0, 2), 0.0, 1e-9);
    EXPECT_EQ(vm.value().metadata.provenance, Provenance::Derived);
    EXPECT_NE(vm.value().metadata.quantity.name.find("von Mises"), std::string::npos);
    // The derivation names the source and the operation; uncertainty is declared, not carried silently.
    ASSERT_GE(vm.value().metadata.derivation.size(), 2u);
    EXPECT_NE(vm.value().metadata.derivation.front().find("synthetic dataset 'tensor'"), std::string::npos);
    EXPECT_TRUE(vm.value().metadata.declaredUnknown("uncertainty"));
    EXPECT_TRUE(vm.value().validate()) << vm.value().validate().message();
    // A strain has no von Mises stress.
    EXPECT_FALSE(vonMises(tensorField({uniaxial * 1e-9}, "1")));
}

TEST(VisualizationModel, PrincipalValuesTraceAndVonMisesAreInvariantUnderARotation)
{
    std::mt19937 rng(7);
    std::vector<Mat3> tensors;
    for (int i = 0; i < 12; ++i)
        tensors.push_back(randomSymmetric(rng));
    const FieldDataset d = tensorField(tensors);
    RigidTransform x;
    x.rotation = rotation(0.83, Vec3(1, -2, 0.5));
    x.translation = Vec3(0.3, -1, 2);
    auto turned = transformDataset(d, x, "turned");
    ASSERT_TRUE(turned) << turned.message();
    EXPECT_EQ(turned.value().metadata.frame, "turned");
    for (int k = 0; k < 3; ++k) {
        auto a = principalValue(d, k), b = principalValue(turned.value(), k);
        ASSERT_TRUE(a && b);
        for (std::size_t t = 0; t < tensors.size(); ++t) {
            // Independent: the eigenvalues of the original tensor by the characteristic polynomial's real roots, via Eigen's generic solver.
            Eigen::EigenSolver<Mat3> generic(tensors[t]);
            std::vector<double> roots;
            for (int r = 0; r < 3; ++r)
                roots.push_back(generic.eigenvalues()(r).real());
            std::sort(roots.rbegin(), roots.rend());
            EXPECT_NEAR(a.value().real(0, t), roots[static_cast<std::size_t>(k)], 1e-6);
            EXPECT_NEAR(b.value().real(0, t), roots[static_cast<std::size_t>(k)], 1e-6);
        }
    }
    auto ta = trace(d), tb = trace(turned.value()), va = vonMises(d), vb = vonMises(turned.value());
    ASSERT_TRUE(ta && tb && va && vb);
    for (std::size_t t = 0; t < tensors.size(); ++t) {
        EXPECT_NEAR(ta.value().real(0, t), tensors[t].trace(), 1e-6);
        EXPECT_NEAR(tb.value().real(0, t), tensors[t].trace(), 1e-6);
        EXPECT_NEAR(vb.value().real(0, t), va.value().real(0, t), 1e-6);
    }
    // The principal direction turns with the frame (up to its arbitrary sign) and is a unit axis.
    auto da = principalDirection(d, 0), db = principalDirection(turned.value(), 0);
    ASSERT_TRUE(da && db);
    for (std::size_t t = 0; t < tensors.size(); ++t) {
        const Vec3 a = da.value().vector(0, t).real(), b = db.value().vector(0, t).real();
        EXPECT_NEAR(a.norm(), 1.0, 1e-12);
        EXPECT_NEAR(std::abs((x.rotation * a).dot(b)), 1.0, 1e-9);
        EXPECT_NEAR((tensors[t] * a - principalValue(d, 0).value().real(0, t) * a).norm(), 0.0, 1e-3);
    }
    // The positions moved with the transform.
    EXPECT_TRUE(turned.value().geometry->position(1).isApprox(x.rotation * Vec3(1, 0, 0) + x.translation));
    // Repeated principal values have no unique direction: masked, not invented.
    auto iso = principalDirection(tensorField({Mat3::Identity() * 5.0}), 0);
    ASSERT_TRUE(iso);
    EXPECT_FALSE(iso.value().valid(0));
    // A reflection is not a change of frame.
    RigidTransform mirror;
    mirror.rotation = Mat3::Identity();
    mirror.rotation(2, 2) = -1.0;
    EXPECT_FALSE(transformDataset(d, mirror, "mirrored"));
}

TEST(VisualizationModel, AnEngineeringShearStrainRotatesAsTheTensorStrain)
{
    // Pure shear gamma_xy = 2e (tensor e_xy = e): turned by 45 degrees about z it is e_xx = e, e_yy = -e, no shear
    // (Mohr's circle).
    const double e = 1e-3;
    Mat3 strain = Mat3::Zero();
    strain(0, 1) = strain(1, 0) = e;
    const FieldDataset d = tensorField({strain}, "1", true);
    ASSERT_TRUE(d.validate()) << d.validate().message();
    RigidTransform x;
    x.rotation = rotation(-kPi / 4, Vec3::UnitZ());  // components in axes turned by +45 degrees
    auto turned = transformDataset(d, x, "45deg");
    ASSERT_TRUE(turned) << turned.message();
    const Eigen::Matrix3d t = turned.value().tensor(0, 0).real();
    EXPECT_NEAR(std::abs(t(0, 0)), e, 1e-12);
    EXPECT_NEAR(t(1, 1), -t(0, 0), 1e-12);
    EXPECT_NEAR(t(0, 1), 0.0, 1e-12);
    // Stored back with engineering shear: turned by 90 degrees the tensor shear is -e, stored as -2e.
    RigidTransform quarter;
    quarter.rotation = rotation(kPi / 2, Vec3::UnitZ());
    auto q = transformDataset(d, quarter, "90deg");
    ASSERT_TRUE(q);
    EXPECT_NEAR(q.value().real(0, 0, 3), -2.0 * e, 1e-12);
}

TEST(VisualizationModel, LevelsUseTheirReferenceAndMaskWhatHasNoLevel)
{
    FieldDataset p = scalarField(grid(2, 2, 1), {20e-6 * 10.0, 0.0, -20e-6 * 1000.0, 20e-6});
    auto spl = decibels(p, 20e-6, LevelKind::RootPower);
    ASSERT_TRUE(spl) << spl.message();
    EXPECT_NEAR(spl.value().real(0, 0), 20.0, 1e-9);
    EXPECT_FALSE(spl.value().valid(1));  // zero: no level, not -infinity and not clamped
    EXPECT_NEAR(spl.value().real(0, 2), 60.0, 1e-9);
    EXPECT_NEAR(spl.value().real(0, 3), 0.0, 1e-9);
    EXPECT_EQ(spl.value().metadata.quantity.unit, "dB");
    EXPECT_NE(spl.value().metadata.derivation.back().find("20 log10"), std::string::npos);
    EXPECT_NE(spl.value().metadata.derivation.back().find("2e-05 Pa"), std::string::npos);
    FieldDataset w = scalarField(grid(2, 2, 1), {1e-3, 1e-12, 0.0, 1.0}, "W/m^2");
    auto level = decibels(w, 1e-12, LevelKind::Power);
    ASSERT_TRUE(level);
    EXPECT_NEAR(level.value().real(0, 0), 90.0, 1e-9);
    EXPECT_NEAR(level.value().real(0, 1), 0.0, 1e-9);
    EXPECT_FALSE(level.value().valid(2));
    EXPECT_FALSE(decibels(p, 0.0, LevelKind::RootPower));
    EXPECT_FALSE(decibels(spl.value(), 1.0, LevelKind::RootPower));  // a level of a level
}

// --- sampling ------------------------------------------------------------------------------------

TEST(VisualizationModel, GridSamplingHonoursTheInterpolationAndTheMask)
{
    // f = 2 + 3x - y + 0.5z on a 4 x 3 x 3 grid: trilinear interpolation reproduces it exactly.
    const auto g = grid(4, 3, 3, Vec3(0.3, 0.2, 0.4));
    std::vector<double> values(g->pointCount());
    for (std::size_t i = 0; i < values.size(); ++i) {
        const Vec3 x = g->position(i);
        values[i] = 2.0 + 3.0 * x.x() - x.y() + 0.5 * x.z();
    }
    FieldDataset d = scalarField(g, values);
    const Vec3 p(0.137, 0.091, 0.283);
    auto linear = sampleAt(d, 0, p);
    ASSERT_TRUE(linear) << linear.message();
    ASSERT_TRUE(linear.value().valid) << linear.value().reason;
    EXPECT_NEAR(linear.value().values[0].real(), 2.0 + 3.0 * p.x() - p.y() + 0.5 * p.z(), 1e-12);
    EXPECT_EQ(linear.value().weights.size(), 8u);
    // Nearest: the value of the nearest sample (0.1, 0.1, 0.2 of the 0.1 / 0.1 / 0.2 spacing).
    d.metadata.interpolation = Interpolation::Nearest;
    auto nearest = sampleAt(d, 0, p);
    ASSERT_TRUE(nearest && nearest.value().valid);
    EXPECT_NEAR(nearest.value().values[0].real(), 2.0 + 3.0 * 0.1 - 0.1 + 0.5 * 0.2, 1e-12);
    // None: only at the samples.
    d.metadata.interpolation = Interpolation::None;
    EXPECT_FALSE(sampleAt(d, 0, p).value().valid);
    auto at = sampleAt(d, 0, g->position(g->grid.index(2, 1, 2)));
    ASSERT_TRUE(at && at.value().valid);
    EXPECT_DOUBLE_EQ(at.value().values[0].real(), values[g->grid.index(2, 1, 2)]);
    // Outside the box.
    EXPECT_FALSE(sampleAt(d, 0, Vec3(0.31, 0.1, 0.1)).value().inside);

    // A masked corner makes the interpolated value unavailable, it is not blended in.
    d.metadata.interpolation = Interpolation::Linear;
    std::vector<std::uint8_t> nearSource(g->pointCount(), 0);
    nearSource[g->grid.index(1, 0, 1)] = 1;
    d.mask = Mask{ValueView::own(nearSource), false, "inside a source"};
    auto masked = sampleAt(d, 0, Vec3(0.11, 0.01, 0.21));
    ASSERT_TRUE(masked);
    EXPECT_TRUE(masked.value().inside);
    EXPECT_FALSE(masked.value().valid);
    EXPECT_NE(masked.value().reason.find("inside a source"), std::string::npos);

    // Cell values are read as the cell's value with no blending across the face.
    FieldDataset cells = scalarField(grid(3, 2, 1, Vec3(2, 1, 1)), {10.0, 20.0});
    cells.association = Association::Cell;
    cells.metadata.interpolation = Interpolation::CellConstant;
    ASSERT_TRUE(cells.validate()) << cells.validate().message();
    EXPECT_DOUBLE_EQ(sampleAt(cells, 0, Vec3(0.999, 0.5, 0)).value().values[0].real(), 10.0);
    EXPECT_DOUBLE_EQ(sampleAt(cells, 0, Vec3(1.001, 0.5, 0)).value().values[0].real(), 20.0);
    // A plane grid: a point off its plane is not on it.
    auto off = sampleAt(cells, 0, Vec3(0.5, 0.5, 0.01));
    ASSERT_TRUE(off);
    EXPECT_FALSE(off.value().inside);
}

TEST(VisualizationModel, MeshSamplingUsesTheCellsShapeFunctions)
{
    // A distorted tetrahedron with a linear field: barycentric interpolation is exact.
    CellMesh tet;
    tet.points = std::make_shared<const std::vector<Vec3>>(std::vector<Vec3>{{0, 0, 0}, {2, 0.1, 0}, {0.2, 1.5, 0.1}, {0.1, 0.3, 1.2}});
    tet.addCell(CellType::Tetra, {0, 1, 2, 3});
    const auto f = [](const Vec3& x) { return 1.0 - 2.0 * x.x() + 0.5 * x.y() + 4.0 * x.z(); };
    std::vector<double> v;
    for (const Vec3& x : *tet.points)
        v.push_back(f(x));
    FieldDataset d = scalarField(std::make_shared<const Geometry>(Geometry::ofMesh(tet)), v);
    const Vec3 inside(0.5, 0.4, 0.3);
    auto s = sampleAt(d, 0, inside);
    ASSERT_TRUE(s && s.value().valid) << (s ? s.value().reason : s.message());
    EXPECT_NEAR(s.value().values[0].real(), f(inside), 1e-12);
    EXPECT_FALSE(sampleAt(d, 0, Vec3(2, 2, 2)).value().inside);

    // A 20-node hexahedron with curved (mid-edge displaced) geometry and a complete quadratic field:
    // the serendipity shape functions reproduce it exactly at the physical point of any natural point.
    CellMesh hex;
    auto points = std::make_shared<std::vector<Vec3>>();
    const int xi[20][3] = {{-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1}, {-1, -1, 1}, {1, -1, 1}, {1, 1, 1}, {-1, 1, 1}, {0, -1, -1}, {1, 0, -1},
                           {0, 1, -1},   {-1, 0, -1}, {0, -1, 1}, {1, 0, 1},   {0, 1, 1},   {-1, 0, 1},  {-1, -1, 0}, {1, -1, 0}, {1, 1, 0},  {-1, 1, 0}};
    const auto map = [](double a, double b, double c) { return Vec3(1.0 + 0.5 * a + 0.05 * b * b, 2.0 + 0.4 * b, 0.3 * c + 0.02 * a * a); };
    for (const auto& n : xi)
        points->push_back(map(n[0], n[1], n[2]));
    hex.points = points;
    std::vector<std::uint32_t> nodes(20);
    for (std::uint32_t k = 0; k < 20; ++k)
        nodes[k] = k;
    hex.addCell(CellType::Hexa20, nodes);
    // The field as a quadratic in the natural coordinates (what the element represents exactly).
    const auto g = [](double a, double b, double c) { return 3.0 + a - 2.0 * b + 0.5 * c + a * b - 0.7 * b * c + 0.3 * a * a - c * c; };
    std::vector<double> nodal;
    for (const auto& n : xi)
        nodal.push_back(g(n[0], n[1], n[2]));
    FieldDataset q = scalarField(std::make_shared<const Geometry>(Geometry::ofMesh(hex)), nodal);
    q.metadata.interpolation = Interpolation::ElementShape;
    ASSERT_TRUE(q.validate()) << q.validate().message();
    for (const Vec3& n : {Vec3(0.3, -0.6, 0.2), Vec3(-0.9, 0.9, -0.5), Vec3(0, 0, 0)}) {
        const Vec3 physical = map(n.x(), n.y(), n.z());
        auto r = sampleAt(q, 0, physical);
        ASSERT_TRUE(r && r.value().valid) << (r ? r.value().reason : r.message());
        EXPECT_NEAR(r.value().values[0].real(), g(n.x(), n.y(), n.z()), 1e-9);
    }
    // Cell data on the same element: the cell's value anywhere inside.
    FieldDataset c = scalarField(std::make_shared<const Geometry>(Geometry::ofMesh(hex)), {42.0});
    c.association = Association::Cell;
    c.metadata.interpolation = Interpolation::CellConstant;
    auto cv = sampleAt(c, 0, map(0.5, 0.5, 0.5));
    ASSERT_TRUE(cv && cv.value().valid);
    EXPECT_DOUBLE_EQ(cv.value().values[0].real(), 42.0);
    EXPECT_EQ(cv.value().cell, 0u);
}

TEST(VisualizationModel, AxisDatasetsHaveValuesOnlyWhereTheyWereSampled)
{
    SampledAxis axis;
    axis.quantity = {"frequency", "frequency", "Hz"};
    axis.count = 4;
    axis.values = ValueView::own(std::vector<double>{100, 200, 400, 800});
    FieldDataset d = scalarField(std::make_shared<const Geometry>(Geometry::ofAxis(axis)), {1, 2, 3, 4});
    d.metadata.interpolation = Interpolation::None;
    ASSERT_TRUE(d.validate()) << d.validate().message();
    EXPECT_DOUBLE_EQ(sampleAxisAt(d, 0, 400).value().values[0].real(), 3.0);
    const auto between = sampleAxisAt(d, 0, 300).value();
    EXPECT_TRUE(between.inside);
    EXPECT_FALSE(between.valid);
    EXPECT_FALSE(sampleAxisAt(d, 0, 900).value().inside);
    d.metadata.interpolation = Interpolation::Linear;
    EXPECT_DOUBLE_EQ(sampleAxisAt(d, 0, 300).value().values[0].real(), 2.5);
    // A decreasing axis is not an axis.
    axis.values = ValueView::own(std::vector<double>{100, 200, 150, 800});
    EXPECT_FALSE(Geometry::ofAxis(axis).validate());
}

// --- particles -----------------------------------------------------------------------------------

TEST(VisualizationModel, ParticlesSayWhetherTheyAreSimulatedOrTracers)
{
    ParticleDataset p;
    p.name = "tracers";
    p.metadata = staticMetadata("position", "m");
    p.metadata.interpolation = Interpolation::None;
    p.simulated = false;
    ParticleFrame f;
    f.count = 2;
    for (int k = 0; k < 3; ++k)
        f.position[static_cast<std::size_t>(k)] = ValueView::own(std::vector<double>{0.0, 1.0});
    p.frames.push_back(f);
    EXPECT_FALSE(p.validate());  // tracers must name what they trace
    p.tracedField = "acoustic intensity";
    EXPECT_TRUE(p.validate()) << p.validate().message();
    // An attribute with the wrong count, or a unit that is not one, is refused.
    ParticleAttribute charge;
    charge.quantity = {"charge", "charge", "C"};
    charge.frames.push_back({ValueView::own(std::vector<double>{1e-19})});
    p.attributes.push_back(charge);
    EXPECT_FALSE(p.validate());
    p.attributes.back().frames.back() = {ValueView::own(std::vector<double>{1e-19, -1e-19})};
    EXPECT_TRUE(p.validate()) << p.validate().message();
    p.attributes.back().quantity.unit = "coulombish";
    EXPECT_FALSE(p.validate());
}

// --- JSON ----------------------------------------------------------------------------------------

TEST(VisualizationModel, DatasetsRoundTripThroughJsonBitForBit)
{
    // A harmonic complex single-precision field on a grid with a mask, per-sample uncertainty, unknowns and a derivation.
    const auto g = grid(3, 2, 2, Vec3(0.3, 0.1, 0.05));
    FieldDataset d;
    d.id = "f1";
    d.name = "pressure";
    d.metadata = staticMetadata("acoustic_pressure", "Pa");
    d.metadata.time = {TimeKind::Harmonic, 40000.0, "e^{+j omega t}", "peak", "", ""};
    d.metadata.unknowns.clear();
    d.metadata.uncertainty.push_back({UncertaintyCategory::Numerical, "discretization", 0.0, 0.01, std::nullopt});
    d.metadata.uncertainty.push_back({UncertaintyCategory::Measurement, "per sample", 0.0, 0.0, ValueView::own(std::vector<double>(12, 0.5))});
    d.metadata.sourceResult.clear();
    d.metadata.declareUnknown("source-result", "constructed for the test");
    d.metadata.assumptions = {"free field"};
    d.metadata.derivation = {"source: computed dataset 'x'", "magnitude"};
    d.geometry = g;
    d.complex = true;
    std::vector<std::complex<float>> values;
    for (int i = 0; i < 12; ++i)
        values.push_back({0.1f * static_cast<float>(i) + 1e-7f, -1.0f / static_cast<float>(i + 3)});
    values[5] = {std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()};
    d.frames.push_back({0.0, {ValueView::own(values)}});
    std::vector<std::uint8_t> mask(12, 0);
    mask[5] = 1;
    d.mask = Mask{ValueView::own(mask), false, "near a source"};
    ASSERT_TRUE(d.validate()) << d.validate().message();
    const std::string text = toJson(d).dump();
    auto back = fieldDatasetFromJson(nlohmann::json::parse(text));
    ASSERT_TRUE(back) << back.message();
    const FieldDataset& r = back.value();
    EXPECT_EQ(r.frames[0].components[0].type(), ScalarType::ComplexFloat32);
    for (std::size_t i = 0; i < 12; ++i) {
        const auto* a = static_cast<const std::complex<float>*>(d.frames[0].components[0].address(i));
        const auto* b = static_cast<const std::complex<float>*>(r.frames[0].components[0].address(i));
        EXPECT_EQ(std::memcmp(a, b, sizeof(std::complex<float>)) == 0 || (std::isnan(a->imag()) && std::isnan(b->imag()) && a->real() == b->real()), true)
            << i;
        EXPECT_EQ(r.valid(i), d.valid(i));
    }
    EXPECT_EQ(r.metadata.time.phaseConvention, "e^{+j omega t}");
    EXPECT_EQ(r.metadata.uncertainty.size(), 2u);
    EXPECT_EQ(r.metadata.uncertainty[1].perSample->real(7), 0.5);
    EXPECT_EQ(r.metadata.unknowns.size(), 1u);
    EXPECT_EQ(r.metadata.derivation, d.metadata.derivation);
    EXPECT_TRUE(r.geometry->grid.point(2, 1, 1).isApprox(g->grid.point(2, 1, 1)));
    EXPECT_EQ(toJson(r).dump(), text);  // the second trip writes the same document

    // A mesh with regions and features, and a cell tensor field.
    CellMesh mesh;
    mesh.points = std::make_shared<const std::vector<Vec3>>(std::vector<Vec3>{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}});
    mesh.addCell(CellType::Tetra, {0, 1, 2, 3});
    mesh.cellRegion = {0};
    Geometry mg = Geometry::ofMesh(mesh);
    mg.regions = {{"r", "region", "steel"}};
    mg.features = {{FeatureKind::Interface, "i1", "bond", "perfect", {{Vec3(0, 0, 0), Vec3(1, 0, 0)}}}};
    FieldDataset t;
    t.name = "stress";
    t.metadata = staticMetadata("stress", "Pa");
    t.metadata.interpolation = Interpolation::CellConstant;
    t.geometry = std::make_shared<const Geometry>(mg);
    t.association = Association::Cell;
    t.layout = ComponentLayout::symmetricTensor({"xx", "yy", "zz", "xy", "yz", "zx"});
    FieldFrame tf;
    for (int k = 0; k < 6; ++k)
        tf.components.push_back(ValueView::own(std::vector<double>{0.1 + k / 3.0}));
    t.frames.push_back(tf);
    auto tb = fieldDatasetFromJson(toJson(t));
    ASSERT_TRUE(tb) << tb.message();
    EXPECT_EQ(tb.value().geometry->mesh.connectivity, mesh.connectivity);
    EXPECT_EQ(tb.value().geometry->features[0].label, "bond");
    EXPECT_EQ(tb.value().real(0, 0, 4), 0.1 + 4 / 3.0);
    EXPECT_TRUE(tb.value().layout.symmetric);

    // Particles.
    ParticleDataset p;
    p.name = "atoms";
    p.metadata = staticMetadata("position", "m");
    p.metadata.interpolation = Interpolation::None;
    p.metadata.time.kind = TimeKind::Series;
    p.metadata.time.origin = "start";
    for (int k = 0; k < 2; ++k) {
        ParticleFrame f;
        f.time = k * 1e-12;
        f.count = 2;
        for (int a = 0; a < 3; ++a)
            f.position[static_cast<std::size_t>(a)] = ValueView::own(std::vector<double>{0.1 * a + k, 0.2 * a - k});
        p.frames.push_back(f);
    }
    ParticleAttribute species;
    species.quantity = {"species", "species", "1"};
    species.categories = {"Ar", "Kr"};
    species.frames.push_back({ValueView::own(std::vector<std::int32_t>{1, 0})});
    p.attributes.push_back(species);
    ASSERT_TRUE(p.validate()) << p.validate().message();
    auto pb = particleDatasetFromJson(toJson(p));
    ASSERT_TRUE(pb) << pb.message();
    EXPECT_EQ(pb.value().position(1, 1), p.position(1, 1));
    EXPECT_EQ(pb.value().attributes[0].categories[1], "Kr");
    EXPECT_EQ(pb.value().attributes[0].frames[0][0].type(), ScalarType::Int32);

    // A newer format version is refused with the reason, not guessed at.
    nlohmann::json future = toJson(d);
    future["version"] = kDatasetFormatVersion + 1;
    auto refused = fieldDatasetFromJson(future);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("not supported"), std::string::npos);
}
