// The Optical Engineering workspace's views of a run and its design parameters (REQ-CHAT-20261206-007,
// RES-COPT-033): each of the six views built from the run's own scene, trace and design - the layout, the
// ray paths, the designed surface, the irradiance (on its plane and as a heat map), the volumes' energy
// density and the presentation picture - with values that agree with the run's own numbers; the design
// parameters read from a document and changed in it, the engine accepting the result; the views through
// OpticsService.
#include "coupling/OpticsOperations.h"
#include "coupling/OpticsVisualization.h"
#include "project/Project.h"
#include "services/Services.h"
#include "services/Session.h"
#include "visualization/DataGeometry.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <set>

using namespace resonant;
using nlohmann::json;
namespace vis = resonant::visualization;

namespace {

coupling::OpticsRun run(const json& request)
{
    coupling::OpticsInputs in;
    auto r = coupling::runOptics(request, in);
    EXPECT_TRUE(r) << r.message();
    return r ? r.take() : coupling::OpticsRun{};
}

const vis::Layer* layerFor(const coupling::OpticsView& v, const std::string& dataset)
{
    for (const auto& l : v.layers)
        if (l.dataset == dataset)
            return &l;
    return nullptr;
}

std::shared_ptr<const vis::FieldDataset> field(const coupling::OpticsView& v, const std::string& id)
{
    for (const auto& [i, d] : v.fields)
        if (i == id)
            return d;
    return nullptr;
}

double quantityNamed(const json& summary, const std::string& name)
{
    for (const json& q : summary["quantities"])
        if (q["name"] == name)
            return q["value"].get<double>();
    ADD_FAILURE() << "no quantity '" << name << "' in " << summary["quantities"].dump();
    return std::nan("");
}

double angleDegrees(const json& a, const json& b)
{
    const Vec3 u(a[0].get<double>(), a[1].get<double>(), a[2].get<double>()), w(b[0].get<double>(), b[1].get<double>(), b[2].get<double>());
    return std::acos(std::clamp(u.normalized().dot(w.normalized()), -1.0, 1.0)) * 180.0 / 3.14159265358979323846;
}

}  // namespace

TEST(OpticsVisualization, EveryViewOfADesignShowsTheRunsOwnNumbers)
{
    const coupling::OpticsRun r = run({{"operation", "design"}, {"example", "a-refractive-typography"}, {"fidelity", "preview"}});
    ASSERT_TRUE(r.objects);
    const auto& objects = *r.objects;
    const auto* design = objects.causticDesign();
    ASSERT_NE(design, nullptr);

    // The layout: the elements, the target and the source as lines, the screen coloured by its irradiance; the ledger.
    auto engineering = coupling::opticsView(objects, "engineering", json::object(), nullptr, "t");
    ASSERT_TRUE(engineering) << engineering.message();
    const auto& e = engineering.value();
    ASSERT_TRUE(field(e, "t/irradiance/screen"));
    ASSERT_TRUE(field(e, "t/layout/elements"));
    ASSERT_TRUE(field(e, "t/layout/sources"));
    EXPECT_EQ(layerFor(e, "t/layout/elements")->technique, vis::Technique::Geometry);
    EXPECT_EQ(layerFor(e, "t/irradiance/screen")->technique, vis::Technique::ColorMap);
    EXPECT_TRUE(e.bounds.isValid());
    EXPECT_GE(e.bounds.size().z(), 0.4) << "the plate at z = 0 and the screen at 0.5 m are both inside";
    EXPECT_NEAR(quantityNamed(e.summary, "emitted power"), design->finalTrace.ledger.incident, 1e-12);
    EXPECT_NEAR(quantityNamed(e.summary, "power on the targets"), design->finalTrace.maps[0].total(), 1e-9);
    // Seen obliquely from the side the light reaches the screen (REQ-CHAT-20261206-009): the screen above the plate
    // faces down, so the eye is below it, on the side of the screen's up (+y) that keeps that up towards the top of
    // the picture (world Z up) - the word reads as designed, not mirrored or upside down.
    EXPECT_EQ(e.camera, "oblique");
    ASSERT_NEAR(e.eyeDirection.norm(), 1.0, 1e-12);
    EXPECT_NEAR(e.eyeDirection.dot(Vec3(0, 0, -1)), 0.5, 1e-9) << "60 degrees off the screen's normal, on its lit side";
    EXPECT_GT(e.eyeDirection.y(), 0.0);
    const Vec3 pictureUp = (Vec3::UnitZ() - e.eyeDirection.z() * e.eyeDirection).normalized();
    EXPECT_GT(Vec3(0, 1, 0).dot(pictureUp), 0.0) << "the screen's up towards the top of the picture";
    EXPECT_NE(e.eyeDirection.x(), 0.0) << "turned aside, so the element, the light and the screen are all in sight";

    // The rays: whole recorded rays as coloured lines, no more than asked.
    auto rays = coupling::opticsView(objects, "rays", {{"rays", 500}}, nullptr, "t");
    ASSERT_TRUE(rays) << rays.message();
    const auto lines = field(rays.value(), "t/rays");
    ASSERT_TRUE(lines);
    ASSERT_EQ(lines->geometry->kind, vis::GeometryKind::Mesh);
    const std::size_t drawn = lines->geometry->mesh.cellCount();
    EXPECT_GT(drawn, 0u);
    EXPECT_LE(drawn, 500u + 64u) << "every stride-th whole ray: about the number asked";
    EXPECT_EQ(lines->association, vis::Association::Cell);
    for (std::size_t c = 0; c < drawn; ++c)
        ASSERT_GE(lines->real(0, c), 0.0) << "power carried by a segment";
    EXPECT_EQ(layerFor(rays.value(), "t/rays")->technique, vis::Technique::ColorMap);
    EXPECT_EQ(lines->metadata.quantity.unit, "W") << "one wavelength: coloured by power";

    // The designed face: heights from its lowest point, the sag the design reports.
    auto surface = coupling::opticsView(objects, "surface", json::object(), nullptr, "t");
    ASSERT_TRUE(surface) << surface.message();
    std::shared_ptr<const vis::FieldDataset> heights;
    for (const auto& [id, d] : surface.value().fields)
        if (id.rfind("t/surface/", 0) == 0)
            heights = d;
    ASSERT_TRUE(heights);
    double lo = 1e9, hi = -1e9;
    for (std::size_t i = 0; i < heights->tupleCount(); ++i) {
        lo = std::min(lo, heights->real(0, i));
        hi = std::max(hi, heights->real(0, i));
    }
    EXPECT_NEAR(lo, 0.0, 1e-12);
    const double sag = design->surface.field.maxZ() - design->surface.field.minZ();
    EXPECT_NEAR(hi, 1e3 * sag, 1e-9);
    EXPECT_NEAR(quantityNamed(surface.value().summary, "sag (highest minus lowest)"), 1e3 * sag, 1e-9);
    EXPECT_GE(quantityNamed(surface.value().summary, "exaggeration"), 1.0);
    EXPECT_EQ(heights->geometry->mesh.cellCount(), std::size_t(design->surface.field.nx - 1) * (design->surface.field.ny - 1));

    // The irradiance: on the screen and as a heat map in its own frame (mm); its cells add up to the map's power.
    auto irradiance = coupling::opticsView(objects, "irradiance", json::object(), nullptr, "t");
    ASSERT_TRUE(irradiance) << irradiance.message();
    const auto& map = design->finalTrace.maps[0];
    const auto heat = irradiance.value().heatmap;
    ASSERT_TRUE(heat);
    EXPECT_NE(heat->metadata.frame.find(": x is "), std::string::npos) << "the heat map names its axes";
    ASSERT_EQ(heat->tupleCount(), map.cells());
    double power = 0;
    for (std::size_t i = 0; i < map.cells(); ++i)
        power += heat->real(0, i) * map.cellArea[i];
    EXPECT_NEAR(power, map.total(), 1e-9 * std::max(1.0, map.total()));
    EXPECT_EQ(heat->metadata.interpolation, vis::Interpolation::Nearest) << "each cell's value over the whole cell, so the map is drawn";
    // Seen from where the light arrives: the screen above the plate faces down towards it, so the eye is below it,
    // with the screen's up as the picture's up - the word reads as designed, not mirrored.
    EXPECT_EQ(irradiance.value().camera, "facing the target");
    EXPECT_NEAR(irradiance.value().eyeDirection.z(), -1.0, 1e-9);
    EXPECT_NEAR(irradiance.value().screenUp.norm(), 1.0, 1e-9);
    EXPECT_NEAR(irradiance.value().screenUp.dot(irradiance.value().eyeDirection), 0.0, 1e-9);
    EXPECT_TRUE(irradiance.value().summary.contains("cameraFrom"));
    EXPECT_NEAR(quantityNamed(irradiance.value().summary, "power on 'screen'"), map.total(), 1e-12);
    // Beside it, the distribution the design was made for (REQ-CHAT-20261206-009): the design's own target, in the
    // same frame and cells as the irradiance, relative (peak 1), and named as what was asked, not a result.
    const auto intended = irradiance.value().intendedHeatmap;
    ASSERT_TRUE(intended);
    ASSERT_EQ(intended->tupleCount(), std::size_t(design->target.nx) * design->target.ny);
    EXPECT_EQ(intended->tupleCount(), heat->tupleCount()) << "the target's grid is the irradiance's";
    double highest = 0;
    for (std::size_t i = 0; i < intended->tupleCount(); ++i) {
        EXPECT_EQ(intended->real(0, i), design->target.values[i]);
        highest = std::max(highest, intended->real(0, i));
    }
    EXPECT_NEAR(highest, 1.0, 1e-12);
    EXPECT_EQ(intended->metadata.frame, heat->metadata.frame);
    EXPECT_NE(intended->metadata.assumptions.front().find("not a result"), std::string::npos);
    EXPECT_TRUE(irradiance.value().summary.contains("intendedHeatmap"));
    EXPECT_EQ(coupling::opticsViewJson(irradiance.value(), false)["items"].back()["quantity"], "intended relative irradiance");

    // The trace before the design differs from the designed one.
    auto before = coupling::opticsView(objects, "irradiance", {{"case", "initial"}}, nullptr, "t");
    ASSERT_TRUE(before);
    EXPECT_NE(quantityNamed(before.value().summary, "peak irradiance on 'screen'"), quantityNamed(irradiance.value().summary, "peak irradiance on 'screen'"));

    // The presentation: a picture of the screen with dark and bright places, in the source's colour (550 nm: green).
    auto presentation = coupling::opticsView(objects, "presentation", json::object(), nullptr, "t");
    ASSERT_TRUE(presentation) << presentation.message();
    const auto& p = presentation.value().picture;
    ASSERT_EQ(p.width, map.nx);
    ASSERT_EQ(p.height, map.ny);
    ASSERT_EQ(p.rgb.size(), std::size_t(p.width) * p.height * 3);
    int brightest = 0, darkest = 255;
    long green = 0, red = 0;
    for (std::size_t i = 0; i < p.rgb.size(); i += 3) {
        brightest = std::max(brightest, int(p.rgb[i + 1]));
        darkest = std::min(darkest, int(p.rgb[i + 1]));
        green += p.rgb[i + 1];
        red += p.rgb[i];
    }
    EXPECT_GT(brightest, 200);
    EXPECT_LT(darkest, 40) << "the letters stand out of the dark";
    EXPECT_GT(green, red) << "550 nm light is shown green";
    bool display = false;
    for (const json& n : presentation.value().summary["notes"])
        display = display || n.get<std::string>().find("not a measurement") != std::string::npos;
    EXPECT_TRUE(display);
    EXPECT_TRUE(field(presentation.value(), "t/rays")) << "faint rays over the scene";

    // A design without volumes has no volumetric view; an unknown view or case is refused.
    auto volume = coupling::opticsView(objects, "volume", json::object(), nullptr, "t");
    ASSERT_FALSE(volume);
    EXPECT_NE(volume.message().find("no volume"), std::string::npos);
    EXPECT_FALSE(coupling::opticsView(objects, "hologram", json::object(), nullptr, "t"));
    EXPECT_FALSE(coupling::opticsView(objects, "rays", {{"case", "middle"}}, nullptr, "t"));

    // The automation form: the summary, the items with their presentation, the datasets in the engine's JSON form.
    const json j = coupling::opticsViewJson(irradiance.value(), true);
    ASSERT_FALSE(j["items"].empty());
    EXPECT_EQ(j["items"][0]["dataset"]["format"], "resonant.vis-dataset");
    const json pj = coupling::opticsViewJson(presentation.value(), false);
    EXPECT_EQ(pj["picture"]["width"], p.width);
    EXPECT_FALSE(pj["picture"]["data"].get<std::string>().empty());
    EXPECT_FALSE(pj["items"][0].contains("dataset"));
}

TEST(OpticsVisualization, ASpatialDesignShowsItsVolumeAndAMultiConditionDesignEachCondition)
{
    const coupling::OpticsRun g = run({{"operation", "design"}, {"example", "g-volumetric-caustics"}, {"fidelity", "preview"}});
    ASSERT_TRUE(g.objects && g.objects->spatial);
    auto volume = coupling::opticsView(*g.objects, "volume", json::object(), nullptr, "g");
    ASSERT_TRUE(volume) << volume.message();
    const auto& v = volume.value();
    ASSERT_FALSE(v.layers.empty());
    const vis::Layer* rendered = nullptr;
    for (const auto& l : v.layers)
        if (l.technique == vis::Technique::Volume)
            rendered = &l;
    ASSERT_NE(rendered, nullptr);
    const auto density = field(v, rendered->dataset);
    ASSERT_TRUE(density);
    EXPECT_TRUE(vis::volumeSource(*density)) << "a scalar on a three-dimensional grid: the volume layer draws it";
    // Its colour scale ends below the densest voxel (the 99th percentile of the lit ones), so the concentrations are
    // drawn bright, and the view says so (REQ-CHAT-20261206-009).
    EXPECT_FALSE(rendered->scale.automaticRange);
    double densest = 0;
    for (std::size_t c = 0; c < density->tupleCount(); ++c)
        densest = std::max(densest, density->real(0, c));
    EXPECT_GT(rendered->scale.maximum, 0.0);
    EXPECT_LT(rendered->scale.maximum, densest);
    EXPECT_NE(v.summary.dump().find("99th percentile"), std::string::npos);
    ASSERT_TRUE(v.summary.contains("peaks"));
    const auto& trace = g.objects->spatial->trace;
    ASSERT_FALSE(trace.volumes.empty());
    double energy = 0;
    for (const json& q : v.summary["quantities"])
        if (q["name"].get<std::string>().rfind("energy held in", 0) == 0)
            energy += q["value"].get<double>();
    double expected = 0;
    for (const auto& f : trace.volumes)
        expected += f.totalEnergy();
    EXPECT_NEAR(energy, expected, 1e-12 * std::max(1.0, expected));
    EXPECT_GT(expected, 0.0);

    const coupling::OpticsRun d = run({{"operation", "design"}, {"example", "d-angular-multiplexing"}, {"fidelity", "preview"}});
    ASSERT_TRUE(d.objects && d.objects->multiCondition);
    std::set<double> peaks;
    for (const auto& c : d.objects->multiCondition->conditions) {
        auto view = coupling::opticsView(*d.objects, "irradiance", {{"condition", c.id}}, nullptr, "d");
        ASSERT_TRUE(view) << view.message();
        EXPECT_NE(view.value().summary["case"].get<std::string>().find(c.id), std::string::npos);
        // Each condition beside its own picture (REQ-CHAT-20261206-009).
        ASSERT_TRUE(view.value().intendedHeatmap) << c.id;
        EXPECT_EQ(view.value().intendedHeatmap->real(0, 0), c.target.values[0]) << c.id;
        peaks.insert(quantityNamed(view.value().summary, "peak irradiance on 'screen'"));
    }
    EXPECT_EQ(peaks.size(), d.objects->multiCondition->conditions.size()) << "each condition its own picture";
    EXPECT_TRUE(coupling::opticsView(*d.objects, "engineering", {{"condition", 1}}, nullptr, "d"));
    EXPECT_FALSE(coupling::opticsView(*d.objects, "engineering", {{"condition", "noon"}}, nullptr, "d"));
}

TEST(OpticsVisualization, DesignParametersAreReadAndChangedAndTheEngineAcceptsThem)
{
    auto a = coupling::opticsExample("a-refractive-typography");
    ASSERT_TRUE(a) << a.message();
    const json p = coupling::opticsDesignParameters(a.value().document);
    EXPECT_EQ(p["material"], "pmma");
    EXPECT_EQ(p["materialKey"], "medium");
    EXPECT_NEAR(p["targetDistance"].get<double>(), 0.5, 1e-12);
    EXPECT_NEAR(p["targetTilt"].get<double>(), 0.0, 1e-9);
    EXPECT_NEAR(p["sourceTilt"].get<double>(), 0.0, 1e-9);
    EXPECT_NEAR(p["wavelength"].get<double>(), 550e-9, 1e-15);
    EXPECT_NEAR(p["elementThickness"].get<double>(), 0.005, 1e-12);
    EXPECT_EQ(p["fidelity"], "standard");

    auto changed = coupling::withOpticsDesignParameters(a.value().document, {{"targetDistance", 0.6}, {"targetTilt", 10.0}, {"sourceTilt", 5.0},
                                                                             {"material", "n-bk7"}, {"elementThickness", 0.006}, {"wavelength", 600e-9},
                                                                             {"fidelity", "preview"}, {"corrections", 1}, {"nodes", 65}});
    ASSERT_TRUE(changed) << changed.message();
    const json& doc = changed.value();
    const json q = coupling::opticsDesignParameters(doc);
    EXPECT_NEAR(q["targetDistance"].get<double>(), 0.6, 1e-12);
    EXPECT_NEAR(q["targetTilt"].get<double>(), 10.0, 1e-9);
    EXPECT_NEAR(q["sourceTilt"].get<double>(), 5.0, 1e-9);
    EXPECT_NEAR(angleDegrees(doc["target"]["surface"]["normal"], doc["target"]["surface"]["up"]), 90.0, 1e-9) << "the target's frame stays square";
    EXPECT_EQ(doc["element"]["medium"], "n-bk7");
    EXPECT_EQ(doc["settings"]["nodes"], 65);
    EXPECT_EQ(doc["settings"]["fidelity"], "preview");
    coupling::OpticsDocument d = a.value();
    d.document = doc;
    const Status valid = coupling::validateOpticsDocument(d, nullptr);
    EXPECT_TRUE(valid) << "the engine accepts the edited design: " << valid.message();
    // Back to the fidelity's own ray count.
    auto back = coupling::withOpticsDesignParameters(doc, {{"nodes", 0}});
    ASSERT_TRUE(back);
    EXPECT_FALSE(back.value()["settings"].contains("nodes"));

    EXPECT_FALSE(coupling::withOpticsDesignParameters(a.value().document, {{"elementWidth", -1.0}}));
    EXPECT_FALSE(coupling::withOpticsDesignParameters(a.value().document, {{"focus", 1.0}}));
    EXPECT_FALSE(coupling::withOpticsDesignParameters(a.value().document, {{"targetTilt", 95.0}}));
    EXPECT_FALSE(coupling::withOpticsDesignParameters(a.value().document, {{"fidelity", "ultra"}}));
    auto dDoc = coupling::opticsExample("d-angular-multiplexing");
    ASSERT_TRUE(dDoc);
    EXPECT_FALSE(coupling::withOpticsDesignParameters(dDoc.value().document, {{"sourcePower", 2.0}})) << "its conditions have their sources";
    auto gDoc = coupling::opticsExample("g-volumetric-caustics");
    ASSERT_TRUE(gDoc);
    EXPECT_FALSE(coupling::withOpticsDesignParameters(gDoc.value().document, {{"targetDistance", 0.3}})) << "its targets are its parts";
    auto cDoc = coupling::opticsExample("c-reflective-caustics");
    ASSERT_TRUE(cDoc);
    const json cp = coupling::opticsDesignParameters(cDoc.value().document);
    EXPECT_EQ(cp["materialKey"], "coating");
    EXPECT_NEAR(cp["sourceTilt"].get<double>(), 20.0, 1e-6) << "the sun 20 degrees off the mirror's normal";
    auto tilted = coupling::withOpticsDesignParameters(cDoc.value().document, {{"sourceTilt", 30.0}});
    ASSERT_TRUE(tilted);
    EXPECT_NEAR(coupling::opticsDesignParameters(tilted.value())["sourceTilt"].get<double>(), 30.0, 1e-9);
    EXPECT_LT(tilted.value()["source"]["direction"][1].get<double>(), 0.0) << "tilted further within the same plane of incidence";
}

TEST(OpticsService, AViewOfAKeptResultAndItsAutomationForm)
{
    services::OwnedProjectHost host(Project::createNew("optics"));
    services::Session session(host);
    auto& svc = session.services().optics;
    const services::CallContext c;
    auto r = svc.evaluate(c, {{"operation", "forward"}, {"example", "h-beam-shaping"}, {"fidelity", "preview"}, {"rays", 20000}});
    ASSERT_TRUE(r) << r.error().message;
    const std::string id = r.value()["resultId"];
    for (const char* view : {"engineering", "rays", "irradiance", "presentation"}) {
        auto v = svc.view(c, id, view, json::object());
        ASSERT_TRUE(v) << view << ": " << v.error().message;
        EXPECT_EQ(v.value()->view, view);
        EXPECT_FALSE(v.value()->fields.empty());
    }
    EXPECT_FALSE(svc.view(c, id, "surface", json::object())) << "a flat plate has no designed surface";
    EXPECT_FALSE(svc.view(c, id, "irradiance", json::object()).value()->intendedHeatmap) << "a forward simulation was asked for nothing";
    EXPECT_FALSE(svc.view(c, "no-such-result", "rays", json::object()));
    auto j = svc.viewJson(c, id, "irradiance", json::object(), true);
    ASSERT_TRUE(j) << j.error().message;
    EXPECT_EQ(j.value()["view"], "irradiance");
    EXPECT_TRUE(j.value()["items"][0].contains("dataset"));
    services::CallContext none;
    none.permissions = 0;
    EXPECT_FALSE(svc.view(none, id, "rays", json::object())) << "reading needs the read permission";
}

TEST(OpticsService, EachKeptScenesLatestDesignStaysViewableAfterManyRuns)
{
    // The session keeps its latest kKeptRuns runs in full, and each kept scene's latest design however many runs
    // followed (REQ-CHAT-20261206-009: the flagship shows its eight designs again at its end).
    services::OwnedProjectHost host(Project::createNew("optics"));
    services::Session session(host);
    auto& svc = session.services().optics;
    const services::CallContext c;
    ASSERT_TRUE(svc.setScene(c, "A", {{"example", "a-refractive-typography"}}));
    auto design = svc.evaluate(c, {{"operation", "design"}, {"scene", "A"}, {"fidelity", "preview"}});
    ASSERT_TRUE(design) << design.error().message;
    const std::string kept = design.value()["resultId"];
    std::string forward;
    for (std::size_t k = 0; k <= services::OpticsService::kKeptRuns; ++k) {
        auto r = svc.evaluate(c, {{"operation", "forward"}, {"example", "h-beam-shaping"}, {"fidelity", "preview"}, {"rays", 2000}});
        ASSERT_TRUE(r) << r.error().message;
        if (k == 0)
            forward = r.value()["resultId"];
    }
    EXPECT_TRUE(svc.view(c, kept, "irradiance", json::object())) << "the scene's latest design is still kept in full";
    auto older = svc.view(c, forward, "irradiance", json::object());
    ASSERT_FALSE(older) << "a run older than the latest ones, of no scene, keeps its document only";
    EXPECT_NE(older.error().message.find("each kept scene's latest design"), std::string::npos) << older.error().message;
}

TEST(OpticsService, ASceneReplacedByAnEditedDocumentKeepsItsOrigin)
{
    // The workspace applies design parameters by keeping the whole edited document under the scene's name (one step):
    // the scene keeps the configuration it came from, so its original can be restored.
    services::OwnedProjectHost host(Project::createNew("optics"));
    services::Session session(host);
    auto& svc = session.services().optics;
    const services::CallContext c;
    ASSERT_TRUE(svc.setScene(c, "A", {{"example", "a-refractive-typography"}}));
    auto kept = svc.scene(c, "A");
    ASSERT_TRUE(kept);
    EXPECT_EQ(kept.value()["origin"], "example:a-refractive-typography");
    auto edited = coupling::withOpticsDesignParameters(kept.value()["document"], {{"targetDistance", 0.6}});
    ASSERT_TRUE(edited) << edited.message();
    ASSERT_TRUE(svc.setScene(c, "A", {{"document", edited.value()}, {"baseDirectory", kept.value()["baseDirectory"]}}));
    EXPECT_EQ(svc.scene(c, "A").value()["origin"], "example:a-refractive-typography");
    EXPECT_NEAR(coupling::opticsDesignParameters(svc.scene(c, "A").value()["document"])["targetDistance"].get<double>(), 0.6, 1e-9);
    // A new name made from a document is a document.
    ASSERT_TRUE(svc.setScene(c, "B", {{"document", edited.value()}, {"baseDirectory", kept.value()["baseDirectory"]}}));
    EXPECT_EQ(svc.scene(c, "B").value()["origin"], "document");
}

TEST(OpticsService, ASceneKeptFromAnExampleFindsItsFilesInThisInstallation)
{
    // A project kept elsewhere (or the bundled examples/optics/sculpting-light.resonant) names another machine's
    // folder, or none: a scene kept from an example reads its picture from this installation's examples.
    auto p = Project::createNew("optics");
    auto document = coupling::opticsExample("b-grayscale-caustics", "portrait");
    ASSERT_TRUE(document) << document.message();
    p->extensions["optics"] = {{"format", "resonant.optics-workspace"}, {"version", 1},
                              {"scenes", {{"elsewhere", {{"document", document.value().document}, {"baseDirectory", "/no/such/machine/examples/optics"},
                                                         {"origin", "example:b-grayscale-caustics"}}},
                                          {"bundled", {{"document", document.value().document}, {"baseDirectory", ""},
                                                       {"origin", "example:b-grayscale-caustics"}}},
                                          {"a document", {{"document", document.value().document}, {"baseDirectory", ""},
                                                          {"origin", "document"}}}}}};
    services::OwnedProjectHost host(std::move(p));
    services::Session session(host);
    auto& svc = session.services().optics;
    const services::CallContext c;
    for (const char* name : {"elsewhere", "bundled"}) {
        auto kept = svc.scene(c, name);
        ASSERT_TRUE(kept) << name;
        EXPECT_EQ(kept.value()["baseDirectory"], document.value().baseDirectory) << name;
        auto valid = svc.evaluate(c, {{"operation", "validate"}, {"scene", name}});
        ASSERT_TRUE(valid) << name << ": " << valid.error().message;
        EXPECT_TRUE(valid.value()["valid"].get<bool>()) << name << ": " << valid.value().dump();
    }
    // A document of the user's own keeps its folder as it is: there is no example to look in.
    EXPECT_EQ(svc.scene(c, "a document").value()["baseDirectory"], "");
}
