"""Functionally architected matter through the automation API (REQ-CHAT-20261127-001, RES-FAM-019).

Against a real headless host with a copy of the energy-converter example open: the
architectures and their validation, an analysis refused with its reason and one that runs,
exploration and manufacturability that change nothing, an alternative compared side by
side, a stack added to the coupled engine, the layer table, and the MCP tools at their
levels. Skipped when this build has no automation API.
"""

import json
import os
import pathlib
import shutil
import subprocess
import tempfile
import unittest

HOST = os.environ.get("RESONANT_AUTOMATION_HOST", "")
DESCRIPTORS = os.environ.get("RESONANT_API_DESCRIPTORS", "")
AVAILABLE = bool(HOST and DESCRIPTORS and os.path.isfile(HOST) and os.path.isfile(DESCRIPTORS))
EXAMPLES = pathlib.Path(__file__).resolve().parents[2] / "examples" / "matter"


@unittest.skipUnless(AVAILABLE, "this build has no automation API (protobuf) or the host was not given")
class MatterApiTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from resonant_api import connect, load_contract

        cls.contract = load_contract()
        cls.dir = pathlib.Path(tempfile.mkdtemp(prefix="resonant-matter-"))
        projects = cls.dir / "projects"
        projects.mkdir()
        shutil.copy(EXAMPLES / "b-energy-converter.resonant", projects / "converter.resonant")
        socket_path = cls.dir / "automation.sock"
        cls.host = subprocess.Popen([HOST, "--socket", str(socket_path), "--no-discovery", "--project-dir", str(projects), "--allow-files"],
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        info = json.loads(cls.host.stdout.readline())
        token = pathlib.Path(info["tokenFile"]).read_text().strip()
        cls.api = connect(socket_path=info["socket"], token=token, client_name="matter-test", contract=cls.contract,
                          permissions=["read", "modify", "files"])
        cls.api.ProjectService.OpenProject(file_name="converter.resonant", discard_unsaved_changes=True)

    @classmethod
    def tearDownClass(cls):
        cls.api.close()
        cls.host.terminate()
        cls.host.wait(10)
        cls.host.stdout.close()
        cls.host.stderr.close()
        shutil.rmtree(cls.dir, ignore_errors=True)

    def test_architectures_analyses_and_alternatives(self):
        from google.protobuf import json_format
        from resonant_api import ApiError

        matter = self.api.MatterService
        listed = [json_format.MessageToDict(a) for a in matter.ListArchitectures().architectures]
        self.assertEqual({a["id"] for a in listed}, {"arch-bonded", "arch-film"})
        caps = json_format.MessageToDict(matter.GetMatterCapabilities().capabilities)
        self.assertIn("harvester", [a["id"] for a in caps["analyses"]])
        # The three-dimensional layered solid (REQ-CHAT-20261128-004): declared, and it refuses
        # what it cannot represent (the cohesive zones, the segmented electrode) with the reasons.
        self.assertIn("layered-solid", [a["id"] for a in caps["analyses"]])
        self.assertIn("layered-solid-thermal", [a["id"] for a in caps["analyses"]])
        solid = json_format.MessageToDict(matter.CheckStackCompatibility(architecture_id="arch-bonded", stack_id="st-beam", analysis="layered-solid").result)
        self.assertFalse(solid["compatible"])
        self.assertTrue(any("cohesive-zone" in i["message"] for i in solid["issues"]))
        with self.assertRaises(ApiError):
            matter.AnalyzeStack(architecture_id="arch-bonded", stack_id="st-beam", analysis="layered-solid")
        check = json_format.MessageToDict(matter.CheckStackCompatibility(architecture_id="arch-bonded", stack_id="st-beam", analysis="coupled-engine").result)
        self.assertFalse(check["compatible"])  # the segmented electrode is refused, with its reason
        with self.assertRaises(ApiError):
            matter.AnalyzeStack(architecture_id="arch-bonded", stack_id="st-beam", analysis="coupled-engine")
        harvested = json_format.MessageToDict(matter.AnalyzeStack(architecture_id="arch-bonded", stack_id="st-beam", analysis="harvester",
                                                                  options={"tipMass": 0.002}).result)
        self.assertGreater(harvested["metrics"]["power"], 0.0)
        self.assertEqual(harvested["result"]["balance"], "verified")
        made = json_format.MessageToDict(matter.CheckManufacturability(architecture_id="arch-film").result)
        self.assertEqual(made["status"], "infeasible")
        explored = json_format.MessageToDict(matter.ExploreArchitecture(architecture_id="arch-film").result)
        self.assertTrue(any("delamination" in f["statement"] for f in explored["findings"]))
        self.assertIn("Nothing was changed", explored["disclaimer"])
        mechanisms = json_format.MessageToDict(matter.ListMechanisms(from_domain="thermal", to_domain="electrical").result)
        self.assertFalse(any(m["implemented"] for m in mechanisms["direct"]))
        matter.DuplicateArchitecture(architecture_id="arch-bonded", new_id="arch-thick", name="Thicker substrate")
        doc = json_format.MessageToDict(matter.GetArchitecture(architecture_id="arch-thick").architecture)
        self.assertEqual(doc["parent"], "arch-bonded")
        compared = json_format.MessageToDict(matter.CompareArchitectures(spec={"architectures": ["arch-bonded", "arch-film"]}).result)
        self.assertIn("modes.f1", compared["metrics"])
        self.assertNotIn("score", compared)
        table = matter.ExportLayerTable(architecture_id="arch-bonded", stack_id="st-beam", format="csv").text
        self.assertIn("pzt.0,pzt,transduction", table)
        report = matter.GenerateArchitectureReport(architecture_id="arch-film", format="markdown").text
        self.assertIn("Manufacturing: infeasible", report)
        pathway = json_format.MessageToDict(matter.EvaluatePathway(architecture_id="arch-bonded", function_id="f-harvest").result)
        self.assertTrue(pathway["complete"])

    def test_the_material_view_and_cad_export(self):
        """REQ-CHAT-20261128-008: a stack's 3D view and CAD solids through the contract."""
        from google.protobuf import json_format
        from resonant_api import ApiError

        matter = self.api.MatterService
        caps = json_format.MessageToDict(matter.GetMatterCapabilities().capabilities)
        fields = {f["key"]: f for f in caps["viewFields"]}
        self.assertFalse(fields["magnetic.field"]["available"])
        self.assertEqual(caps["cadFormats"], ["step", "stl"])
        view = json_format.MessageToDict(matter.GetMaterialView(architecture_id="arch-bonded", stack_id="st-beam", field="property.density",
                                                                 options={"mesh": {"elementsU": 4, "elementsV": 1, "elementsThrough": 1}}).view)
        self.assertEqual(view["field"]["unit"], "kg/m^3")
        self.assertEqual(view["field"]["sampling"], "per element")
        self.assertEqual({r["id"] for r in view["regions"]}, {"substrate", "bond", "electrode-bottom", "pzt", "electrode-top", "encapsulation"})
        with self.assertRaises(ApiError) as e:
            matter.GetMaterialView(architecture_id="arch-bonded", stack_id="st-beam", field="magnetic.field")
        self.assertIn("unavailable", e.exception.message)
        step = matter.ExportArchitectureCad(architecture_id="arch-bonded", stack_id="st-beam", format="step",
                                            options={"mesh": {"elementsU": 2, "elementsV": 1, "elementsThrough": 1}})
        self.assertTrue(step.content.startswith("ISO-10303-21;"))
        self.assertEqual(step.file_extension, "stp")
        self.assertTrue(any("not carried" in n for n in step.notes))
        with self.assertRaises(ApiError):
            matter.ExportArchitectureCad(architecture_id="arch-bonded", stack_id="st-beam", format="iges")

    def test_elements_origins_and_a_derived_revision(self):
        """REQ-CHAT-20261128-095: features, the origin of every value, and a revision that leaves its source alone."""
        from google.protobuf import json_format
        from resonant_api import ApiError

        matter = self.api.MatterService
        caps = json_format.MessageToDict(matter.GetMatterCapabilities().capabilities)
        self.assertIn("void", [k["id"] for k in caps["featureKinds"]])
        self.assertIn("origins", caps["evaluations"])
        source = json_format.MessageToDict(matter.GetArchitecture(architecture_id="arch-film").architecture)
        origins = json_format.MessageToDict(matter.EvaluateArchitecture(architecture_id="arch-film", operation="origins").result)
        self.assertGreater(len(origins["values"]), 0)
        self.assertIn("byProvenance", origins)
        with self.assertRaises(ApiError):
            matter.EvaluateArchitecture(architecture_id="arch-film", operation="magic")
        # A calibrated revision needs its basis; with one it is a new record beside its source.
        changed = {k: v for k, v in source.items() if k not in ("revision", "issues")}
        changed["description"] = "calibrated against the modal test"
        with self.assertRaises(ApiError):
            matter.DeriveArchitectureRevision(architecture_id="arch-film", architecture=changed, new_id="arch-film-cal", reason="calibrated")
        derived = json_format.MessageToDict(matter.DeriveArchitectureRevision(
            architecture_id="arch-film", architecture=changed, new_id="arch-film-cal", reason="calibrated", basis="calibration cal-1",
            evidence=["dataset ds-1"]).result)
        self.assertEqual(derived["record"]["from"], "arch-film@" + source["revision"])
        self.assertEqual(derived["record"]["changes"], ["description changed"])
        again = json_format.MessageToDict(matter.GetArchitecture(architecture_id="arch-film").architecture)
        self.assertEqual(again["revision"], source["revision"])
        history = json_format.MessageToDict(matter.EvaluateArchitecture(architecture_id="arch-film", operation="history").result)
        self.assertEqual(history["derived"], ["arch-film-cal"])
        # The source cannot be replaced in place any more.
        with self.assertRaises(ApiError) as e:
            matter.SetArchitecture(architecture=changed)
        self.assertIn("new revision", e.exception.message)

    def test_mcp_tools_have_their_levels(self):
        from resonant_api.mcp import TOOLS

        self.assertEqual(TOOLS["analyze_stack"].level, "read")
        self.assertEqual(TOOLS["explore_architecture"].level, "read")
        self.assertEqual(TOOLS["set_architecture"].level, "modify")
        self.assertEqual(TOOLS["create_physical_system_from_stack"].level, "modify")
        for name in ("list_architectures", "analyze_stack", "list_mechanisms", "evaluate_pathway", "check_manufacturability"):
            self.contract.method(TOOLS[name].method)
