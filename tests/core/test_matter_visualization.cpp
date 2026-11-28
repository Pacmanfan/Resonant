// The 3D material view and CAD export of a stack (REQ-CHAT-20261128-008, RES-FAM-025, -026):
// closed region solids that enclose exactly the layers' volumes, layer boundaries and
// interfaces, fields with their units, ranges and sampling against analytic values (a bar
// in uniform tension: stress, strain, energy density; conduction between two temperatures;
// the electric field across a piezoelectric layer), the refusal of the magnetic field, and
// STEP / STL files whose structure and closedness are checked.
#include "MatterFixture.h"

#include "coupling/MatterVisualization.h"
#include "geometry/StepWriter.h"
#include "mechanics/PiezoelectricSolid.h"
#include "project/Project.h"
#include "services/Services.h"

#include <gtest/gtest.h>

#include <regex>
#include <set>

using namespace matter_test;
using namespace resonant;

namespace {

geometry::NamedSolid solidOf(const coupling::ViewSurface& s)
{
    return {s.id, s.label, s.positions, s.triangles};
}

const coupling::ViewSurface* region(const coupling::MatterView& v, const std::string& id)
{
    for (const auto& r : v.regions)
        if (r.id == id)
            return &r;
    return nullptr;
}

// The nickel layer of the graded step alone, as a bar on rollers pulled at its far end.
matter::Architecture bar(const Project& p)
{
    matter::Architecture a = architecture(p, "arch-step");
    matter::Stack& s = *a.stack("st-fgm");
    s.layers.resize(1);
    a.interfaces.clear();
    return a;
}

const json kBarOptions{{"mesh", {{"elementsU", 4}, {"elementsV", 2}, {"elementsThrough", 1}}},
                       {"supports", {{"symmetry", json::array({{{"axis", "x"}, {"value", 0.0}}, {{"axis", "y"}, {"value", 0.0}}, {{"axis", "z"}, {"value", 0.0}}})}}},
                       {"loads", {{"edgeForces", json::array({{{"edge", "u1"}, {"force", {1000.0, 0.0, 0.0}}}})}}}};

}  // namespace

TEST(MatterVisualization, RegionsAreClosedSolidsWithTheLayersVolumes)
{
    auto p = example("d-graded-metal-ceramic.resonant");
    const auto a = architecture(*p, "arch-step");
    auto v = coupling::buildMatterView(a, "st-fgm", p->materials, {}, {{"mesh", {{"elementsU", 4}, {"elementsV", 3}}}});
    ASSERT_TRUE(v) << v.message();
    ASSERT_EQ(v.value().regions.size(), 2u);
    const auto* nickel = region(v.value(), "nickel");
    const auto* alumina = region(v.value(), "alumina");
    ASSERT_TRUE(nickel && alumina);
    for (const auto* r : {nickel, alumina}) {
        std::string why;
        EXPECT_TRUE(geometry::isClosedSurface(solidOf(*r), &why)) << r->id << ": " << why;
        EXPECT_EQ(r->outer.size(), r->triangles.size());
    }
    // 0.1 m x 0.1 m, 1.333 mm and 0.667 mm: the planar facets enclose them exactly.
    EXPECT_NEAR(geometry::enclosedVolume(solidOf(*nickel)), 0.1 * 0.1 * 0.0013333333333333333, 1e-12);
    EXPECT_NEAR(geometry::enclosedVolume(solidOf(*alumina)), 0.1 * 0.1 * 0.0006666666666666666, 1e-12);
    EXPECT_EQ(nickel->material, "mat-fam-nickel");
    // The two meet on the outer surface (a layer boundary all round), and their declared interface is drawn.
    EXPECT_FALSE(v.value().layerBoundaries.empty());
    ASSERT_EQ(v.value().interfaces.size(), 1u);
    EXPECT_EQ(v.value().interfaces.front().id, "i-step");
    EXPECT_EQ(v.value().interfaces.front().mechanical, "perfect-bonding");
    EXPECT_FALSE(v.value().interfaces.front().outline.empty());
    EXPECT_FALSE(v.value().field);
    EXPECT_NEAR(v.value().size, 0.1, 1e-12);
}

TEST(MatterVisualization, AGradedLayerShowsTheModelsSublayersAndSaysSo)
{
    auto p = example("d-graded-metal-ceramic.resonant");
    const auto a = architecture(*p, "arch-fgm");
    auto v = coupling::buildMatterView(a, "st-fgm", p->materials, "property.density", {{"mesh", {{"elementsU", 2}, {"elementsV", 2}}}, {"sublayers", 4}});
    ASSERT_TRUE(v) << v.message();
    ASSERT_TRUE(v.value().field);
    const auto& f = *v.value().field;
    EXPECT_EQ(f.unit, "kg/m^3");
    EXPECT_EQ(f.sampling, "per element");
    std::set<long> distinct;
    for (double x : f.values)
        distinct.insert(std::lround(x));
    EXPECT_EQ(distinct.size(), 4u) << "one density per sublayer: the model's steps, not a smooth gradient";
    EXPECT_LT(f.minimum, f.maximum);
    bool said = false;
    for (const auto& n : v.value().notes)
        said = said || n.find("sublayers") != std::string::npos;
    EXPECT_TRUE(said);
}

TEST(MatterVisualization, ABarInTensionShowsItsAnalyticStressStrainAndEnergy)
{
    auto p = example("d-graded-metal-ceramic.resonant");
    const auto a = bar(*p);
    const double area = 0.1 * 0.0013333333333333333, sigma = 1000.0 / area;
    const auto* nickel = p->materials.find(Id("mat-fam-nickel"));
    ASSERT_NE(nickel, nullptr);
    auto stress = coupling::buildMatterView(a, "st-fgm", p->materials, "stress.vonMises", kBarOptions);
    ASSERT_TRUE(stress) << stress.message();
    EXPECT_EQ(stress.value().field->unit, "Pa");
    EXPECT_NEAR(stress.value().field->minimum, sigma, 1e-6 * sigma);
    EXPECT_NEAR(stress.value().field->maximum, sigma, 1e-6 * sigma);
    auto energy = coupling::buildMatterView(a, "st-fgm", p->materials, "energy.strainDensity", kBarOptions);
    ASSERT_TRUE(energy) << energy.message();
    auto strain = coupling::buildMatterView(a, "st-fgm", p->materials, "strain.equivalent", kBarOptions);
    ASSERT_TRUE(strain) << strain.message();
    // E and nu as the body uses them: from the energy density sigma^2 / 2E, then the strain.
    const double e = sigma * sigma / (2.0 * energy.value().field->maximum);
    EXPECT_NEAR(energy.value().field->minimum, energy.value().field->maximum, 1e-6 * energy.value().field->maximum);
    EXPECT_GT(e, 1e11);  // nickel, about 200 GPa
    EXPECT_LT(e, 3e11);
    // Uniaxial stress: the equivalent strain is 2 (1 + nu) / 3 sigma / E, between sigma/E (nu = 0.5) and 2/3 sigma/E (nu = 0).
    const double eq = strain.value().field->maximum;
    EXPECT_GT(eq, 2.0 / 3.0 * sigma / e);
    EXPECT_LT(eq, sigma / e);
    auto disp = coupling::buildMatterView(a, "st-fgm", p->materials, "displacement.magnitude", kBarOptions);
    ASSERT_TRUE(disp) << disp.message();
    EXPECT_EQ(disp.value().field->sampling, "per node");
    EXPECT_NEAR(disp.value().field->minimum, 0.0, 1e-15);
    // A static field without a load is refused with what it needs.
    auto unloaded = coupling::buildMatterView(a, "st-fgm", p->materials, "stress.vonMises", json::object());
    ASSERT_FALSE(unloaded);
    EXPECT_NE(unloaded.message().find("options.loads"), std::string::npos) << unloaded.message();
}

TEST(MatterVisualization, TheTemperatureIsTheSolversNodalValuesBetweenItsBoundaries)
{
    auto p = example("d-graded-metal-ceramic.resonant");
    const auto a = architecture(*p, "arch-step");
    auto v = coupling::buildMatterView(a, "st-fgm", p->materials, "temperature",
                                       {{"mesh", {{"elementsU", 2}, {"elementsV", 2}}}, {"thermal", {{"innerTemperature", 400.0}, {"outerTemperature", 300.0}}}});
    ASSERT_TRUE(v) << v.message();
    const auto& f = *v.value().field;
    EXPECT_EQ(f.unit, "K");
    EXPECT_EQ(f.sampling, "per node");
    EXPECT_NEAR(f.minimum, 300.0, 1e-9);
    EXPECT_NEAR(f.maximum, 400.0, 1e-9);
    for (double t : f.values) {
        EXPECT_GE(t, 300.0 - 1e-9);
        EXPECT_LE(t, 400.0 + 1e-9);
    }
}

TEST(MatterVisualization, TheElectricFieldAcrossAPiezoelectricLayerAndTheMagneticFieldRefused)
{
    auto p = example("b-energy-converter.resonant");
    matter::Architecture a = architecture(*p, "arch-bonded");
    matter::Stack& s = *a.stack("st-beam");
    std::vector<matter::Layer> two;
    for (const auto& l : s.layers)
        if (l.region == "substrate" || l.region == "pzt")
            two.push_back(l);
    s.layers = two;
    matter::Interface in;
    in.id = "i-substrate-pzt";
    in.regions = {"substrate", "pzt"};
    in.models = {{"perfect", {}}};
    a.interfaces = {in};
    const auto k = mechanics::PiezoelectricConstants::pzt5a();
    materials::MaterialField c, e, eps;
    c.id = "c";
    c.region = e.region = eps.region = "pzt";
    c.property = "mechanical.stiffness";
    c.rank = materials::FieldRank::Stiffness6;
    c.profile = e.profile = eps.profile = "constant";
    for (int i = 0; i < 6; ++i)
        for (int j = i; j < 6; ++j)
            c.value0.push_back(k.cE(i, j));
    e.id = "e";
    e.property = "piezoelectric.e";
    e.rank = materials::FieldRank::Coupling36;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 6; ++j)
            e.value0.push_back(k.e(i, j));
    eps.id = "eps";
    eps.property = "electromagnetic.permittivity";
    eps.rank = materials::FieldRank::Symmetric3;
    eps.value0 = {k.epsS(0, 0), k.epsS(1, 1), k.epsS(2, 2), 0.0, 0.0, 0.0};
    a.materialFields = {c, e, eps};
    auto v = coupling::buildMatterView(a, "st-beam", p->materials, "electric.field",
                                       {{"mesh", {{"elementsU", 8}, {"elementsV", 2}, {"elementsThrough", 2}}}, {"voltage", 10.0}});
    ASSERT_TRUE(v) << v.message();
    const auto& f = *v.value().field;
    EXPECT_EQ(f.unit, "V/m");
    // 10 V across 0.2 mm of PZT: 5e4 V/m, nearly uniform through the thin layer.
    const double expected = 10.0 / 2e-4;
    EXPECT_NEAR(f.minimum, expected, 0.05 * expected);
    EXPECT_NEAR(f.maximum, expected, 0.05 * expected);
    // The magnetic field: no solver here represents it for a stack.
    auto magnetic = coupling::buildMatterView(a, "st-beam", p->materials, "magnetic.field", json::object());
    ASSERT_FALSE(magnetic);
    EXPECT_NE(magnetic.message().find("unavailable"), std::string::npos) << magnetic.message();
    EXPECT_FALSE(coupling::buildMatterView(a, "st-beam", p->materials, "colour.of.the.sky", json::object()));
}

TEST(MatterVisualization, StepAndStlCarryClosedNamedSolids)
{
    // A unit cube, two triangles per face.
    geometry::NamedSolid cube{"cube", "a unit cube", {}, {}};
    for (int k = 0; k < 8; ++k)
        cube.positions.emplace_back(k & 1, (k >> 1) & 1, (k >> 2) & 1);
    cube.triangles = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
    std::string why;
    ASSERT_TRUE(geometry::isClosedSurface(cube, &why)) << why;
    EXPECT_NEAR(geometry::enclosedVolume(cube), 1.0, 1e-15);
    geometry::StepHeader h;
    h.fileName = "cube.stp";
    auto step = geometry::writeStepSolids({cube}, h);
    ASSERT_TRUE(step) << step.message();
    const std::string& text = step.value();
    EXPECT_EQ(text.rfind("ISO-10303-21;", 0), 0u);
    EXPECT_NE(text.find("FILE_SCHEMA(('AUTOMOTIVE_DESIGN { 1 0 10303 214 1 1 1 1 }'))"), std::string::npos);
    EXPECT_NE(text.find("SI_UNIT($,.METRE.)"), std::string::npos);
    // Every entity referred to is defined; every face is a planar triangle of the one closed shell.
    std::set<int> defined, referred;
    const std::regex def(R"(^#(\d+)=)"), ref(R"(#(\d+))");
    std::istringstream lines(text);
    std::string line;
    int faces = 0, planes = 0, loops = 0, shells = 0, breps = 0;
    while (std::getline(lines, line)) {
        std::smatch m;
        if (!std::regex_search(line, m, def))
            continue;
        defined.insert(std::stoi(m[1]));
        const std::string body = line.substr(static_cast<size_t>(m[0].length()));
        for (auto it = std::sregex_iterator(body.begin(), body.end(), ref); it != std::sregex_iterator(); ++it)
            referred.insert(std::stoi((*it)[1]));
        faces += body.rfind("FACE_SURFACE(", 0) == 0;
        planes += body.rfind("PLANE(", 0) == 0;
        loops += body.rfind("POLY_LOOP(", 0) == 0;
        shells += body.rfind("CLOSED_SHELL(", 0) == 0;
        breps += body.rfind("FACETED_BREP(", 0) == 0;
    }
    for (int r : referred)
        EXPECT_TRUE(defined.count(r)) << "#" << r << " is referred to but not defined";
    EXPECT_EQ(faces, 12);
    EXPECT_EQ(planes, 12);
    EXPECT_EQ(loops, 12);
    EXPECT_EQ(shells, 1);
    EXPECT_EQ(breps, 1);
    EXPECT_NE(text.find("PRODUCT('cube','cube','a unit cube'"), std::string::npos);
    auto stl = geometry::writeStlSolids({cube});
    ASSERT_TRUE(stl);
    EXPECT_EQ(stl.value().rfind("solid cube\n", 0), 0u);
    EXPECT_NE(stl.value().find("endsolid cube"), std::string::npos);
    // An open surface is not closed; a degenerate triangle is refused.
    geometry::NamedSolid open = cube;
    open.triangles.pop_back();
    EXPECT_FALSE(geometry::isClosedSurface(open));
    geometry::NamedSolid flat = cube;
    flat.triangles.push_back({0, 1, 1});
    EXPECT_FALSE(geometry::writeStepSolids({flat}, h));
}

TEST(MatterVisualization, TheServiceExportsTheStacksRegionsAsSolids)
{
    auto p = example("d-graded-metal-ceramic.resonant");
    services::OwnedProjectHost host(std::move(p));
    services::Session session(host);
    host.setSession(&session);
    const services::CallContext c;
    auto step = session.services().matter.exportCad(c, "arch-step", "st-fgm", "step", {{"mesh", {{"elementsU", 3}, {"elementsV", 2}}}});
    ASSERT_TRUE(step) << step.error().message;
    EXPECT_EQ(step.value().fileExtension, "stp");
    EXPECT_NE(step.value().content.find("PRODUCT('nickel'"), std::string::npos);
    EXPECT_NE(step.value().content.find("PRODUCT('alumina'"), std::string::npos);
    bool notCarried = false;
    for (const auto& n : step.value().notes)
        notCarried = notCarried || n.find("not carried") != std::string::npos;
    EXPECT_TRUE(notCarried) << "what does not survive the export is stated";
    auto stl = session.services().matter.exportCad(c, "arch-step", "st-fgm", "stl", json::object());
    ASSERT_TRUE(stl);
    EXPECT_NE(stl.value().content.find("solid nickel"), std::string::npos);
    EXPECT_FALSE(session.services().matter.exportCad(c, "arch-step", "st-fgm", "iges", json::object()));
    auto view = session.services().matter.materialView(c, "arch-step", "st-fgm", "property.density", json::object());
    ASSERT_TRUE(view) << view.error().message;
    EXPECT_EQ(view.value()["field"]["unit"], "kg/m^3");
    EXPECT_EQ(view.value()["regions"].size(), 2u);
}

TEST(MatterVisualization, AViewDrawsInterfacesTheSolidCannotRepresentAndSaysSo)
{
    // The bonded energy converter has cohesive-zone interfaces: drawn (and exported), with a
    // note; a mechanical solve of it is still refused.
    auto p = example("b-energy-converter.resonant");
    const auto a = architecture(*p, "arch-bonded");
    const json options{{"mesh", {{"elementsU", 4}, {"elementsV", 1}, {"elementsThrough", 1}}}};
    auto v = coupling::buildMatterView(a, "st-beam", p->materials, {}, options);
    ASSERT_TRUE(v) << v.message();
    EXPECT_EQ(v.value().regions.size(), 6u);
    bool cohesive = false;
    for (const auto& i : v.value().interfaces)
        cohesive = cohesive || i.mechanical.find("cohesive-zone (not represented") != std::string::npos;
    EXPECT_TRUE(cohesive);
    bool noted = false;
    for (const auto& n : v.value().notes)
        noted = noted || n.find("does not represent it") != std::string::npos;
    EXPECT_TRUE(noted);
    for (const auto& r : v.value().regions) {
        std::string why;
        EXPECT_TRUE(geometry::isClosedSurface(solidOf(r), &why)) << r.id << ": " << why;
    }
    json loaded = options;
    loaded["loads"] = {{"edgeForces", json::array({{{"edge", "u1"}, {"force", {0.0, 0.0, -1.0}}}})}};
    EXPECT_FALSE(coupling::buildMatterView(a, "st-beam", p->materials, "stress.vonMises", loaded));
}
