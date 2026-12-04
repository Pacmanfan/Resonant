"""Physical computing through the automation API (REQ-CHAT-20261128-143, RES-PHC-006).

Against a real headless host: the catalog names the five computation classes and states what
runs; the catalog's example design validates, with its content keys and its layer map; a
design with a broken reference is a result listing its issue; a document of a later version is
refused; the MCP tools; the Studio's request kinds, its export and its guarded edits and experiments
(REQ-CHAT-20261128-170). Skipped when this build has no automation API.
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


@unittest.skipUnless(AVAILABLE, "this build has no automation API (protobuf) or the host was not given")
class PhysicalComputingApiTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from resonant_api import connect, load_contract

        cls.contract = load_contract()
        cls.dir = pathlib.Path(tempfile.mkdtemp(prefix="resonant-pc-"))
        projects = cls.dir / "projects"
        projects.mkdir()
        socket_path = cls.dir / "automation.sock"
        cls.host = subprocess.Popen([HOST, "--socket", str(socket_path), "--project-dir", str(projects)],
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        info = json.loads(cls.host.stdout.readline())
        token = pathlib.Path(info["tokenFile"]).read_text().strip()
        cls.api = connect(socket_path=info["socket"], token=token, client_name="computing-test", contract=cls.contract,
                          permissions=["read"])

    @classmethod
    def tearDownClass(cls):
        cls.api.close()
        cls.host.terminate()
        cls.host.wait(10)
        cls.host.stdout.close()
        cls.host.stderr.close()
        shutil.rmtree(cls.dir, ignore_errors=True)

    def catalog(self):
        from google.protobuf.json_format import MessageToDict

        return MessageToDict(self.api.PhysicalComputingService.DescribePhysicalComputing().catalog)

    def validate(self, design):
        from google.protobuf.json_format import MessageToDict

        return MessageToDict(self.api.PhysicalComputingService.ValidatePhysicalComputingDesign(design=design).result)

    def test_the_catalog_keeps_the_kinds_of_computation_apart(self):
        catalog = self.catalog()
        self.assertEqual({c["id"] for c in catalog["computationClasses"]},
                         {"physical", "simulated", "reduced-order", "digital", "hybrid"})
        self.assertIn("imported-experimental", [l["id"] for l in catalog["dataLabels"]])
        self.assertEqual(len(catalog["layers"]), 11)  # with the material layer (REQ-CHAT-20261128-163)
        backends = {b["id"]: b for b in catalog["sections"]["backends"]}
        self.assertIn("mechanical.lumped-network", backends)
        for section in catalog["sections"].values():
            for kind in section:
                self.assertIn(kind["status"], ("implemented", "specified"))
                self.assertTrue(kind["stage"].startswith("REQ-CHAT-"))

    def test_the_example_design_validates_with_its_keys_and_layers(self):
        example = self.catalog()["example"]
        result = self.validate(example)
        self.assertTrue(result["valid"], result.get("issues"))
        keys = result["keys"]
        self.assertEqual(len(keys["design"]), 16)
        self.assertNotEqual(keys["configurations"]["coupled"], keys["configurations"]["uncoupled"])
        mass = result["design"]["devices"][0]["network"]["nodes"][0]["parameters"]["mass"]
        self.assertEqual(mass, {"value": 0.1, "unit": "kg"})
        self.assertEqual([l["layer"] for l in result["layers"]][:3], ["representation", "operation", "network"])
        self.assertEqual(len(result["realizability"]["select"]), 2)
        # The same document validates to the same keys: a configuration's identity is reproducible.
        self.assertEqual(self.validate(example)["keys"], keys)

    def test_issues_are_listed_and_a_later_version_is_refused(self):
        from resonant_api import ApiError

        example = self.catalog()["example"]
        broken = json.loads(json.dumps(example))
        broken["devices"][0]["network"]["couplings"][0]["to"] = "nowhere"
        result = self.validate(broken)
        self.assertFalse(result["valid"])
        self.assertTrue(any("not a node of the device" in i["message"] for i in result["issues"]))
        later = dict(example, version=99)
        with self.assertRaises(ApiError) as raised:
            self.validate(later)
        self.assertIn("version 99", raised.exception.message)

    def test_a_request_runs_and_its_views_come_from_its_numbers(self):
        from google.protobuf.json_format import MessageToDict
        from resonant_api import ApiError

        service = self.api.PhysicalComputingService
        example = self.catalog()["example"]
        request = {"kind": "operation", "design": example, "operation": "select", "configuration": "coupled", "output": "out1"}
        result = MessageToDict(service.RunPhysicalComputing(spec=request).result)
        self.assertEqual(result["format"], "resonant.physical-computing-result")
        physical = result["result"]["physical"]
        self.assertEqual(physical["record"]["computation"], "reduced-order")
        self.assertEqual(result["result"]["reference"]["record"]["computation"], "digital")
        views = MessageToDict(service.GetPhysicalComputingViews(result=result).views)
        transfer = next(v for v in views["views"] if v["id"] == "transfer")
        sample = physical["outputs"][0]["transfer"][3]
        self.assertAlmostEqual(transfer["curves"][0]["y"][3], abs(complex(sample[1], sample[2])), places=12)
        self.assertEqual([s["stage"] for s in views["pipeline"]][0], "input")
        # A nonlinear request on a linear configuration is refused, not approximated.
        with self.assertRaises(ApiError):
            service.RunPhysicalComputing(spec={"kind": "characterize", "design": example, "configuration": "coupled"})

    def test_the_laboratory_side_is_reached_and_guarded(self):
        from resonant_api import ApiError

        service = self.api.PhysicalComputingService
        # A study that does not exist is refused; an acquisition changes the project, which a
        # read-only session may not do.
        with self.assertRaises(ApiError):
            service.GetPhysicalComputingExperiment(study_id="no-such-study")
        with self.assertRaises(ApiError):
            service.AcquirePhysicalComputingMeasurement(spec={"design": self.catalog()["example"], "configuration": "coupled", "excitation": "none"})

    def test_the_studios_requests_export_and_guarded_changes(self):
        # REQ-CHAT-20261128-170: the Studio's request kinds, an export, and the edits and experiments
        # that change the project (refused for a read-only session).
        from google.protobuf.json_format import MessageToDict
        from resonant_api import ApiError

        service = self.api.PhysicalComputingService
        example = self.catalog()["example"]
        ref = MessageToDict(service.RunPhysicalComputing(spec={"kind": "reference", "design": example, "operation": "select",
                                                               "frequencies": [100.0]}).result)
        self.assertEqual(ref["result"]["record"]["computation"], "digital")
        self.assertEqual(ref["result"]["record"]["label"], "reference")
        sample = ref["result"]["reference"]["bands"][0]["transfer"][0]
        self.assertAlmostEqual(abs(complex(sample[1], sample[2])), 1.0, places=12)
        transfer = MessageToDict(service.RunPhysicalComputing(spec={"kind": "transfer", "design": example, "configuration": "coupled",
                                                                    "frequencies": [50.0, 100.0, 150.0]}).result)
        self.assertEqual(transfer["result"]["format"], "resonant.transfer-relationship")
        self.assertEqual(len(transfer["result"]["real"]), 3)
        exported = service.ExportPhysicalComputingResult(spec={"result": transfer, "format": "csv"})
        self.assertEqual(exported.format, "csv")
        self.assertIn("view,curve,x,y", exported.content)
        document = json.loads(service.ExportPhysicalComputingResult(spec={"result": transfer, "format": "json"}).content)
        self.assertEqual(document["format"], "resonant.physical-computing-export")
        self.assertEqual(document["provenance"]["designKey"], transfer["designKey"])
        with self.assertRaises(ApiError):
            service.EditPhysicalComputingDesign(design_id="example-two-resonator-filter",
                                                edit={"op": "remove", "section": "encodings", "id": "amp-ab"})
        with self.assertRaises(ApiError):
            service.CreatePhysicalComputingExperiment(spec={"designId": "example-two-resonator-filter", "configuration": "coupled"})

    def test_the_mcp_tools_reach_the_service(self):
        from resonant_api import mcp

        self.assertEqual(mcp.TOOLS["describe_physical_computing"].method, "PhysicalComputingService.DescribePhysicalComputing")
        self.assertEqual(mcp.TOOLS["validate_physical_computing_design"].method, "PhysicalComputingService.ValidatePhysicalComputingDesign")
        self.assertEqual(mcp.TOOLS["run_physical_computing"].method, "PhysicalComputingService.RunPhysicalComputing")
        self.assertEqual(mcp.TOOLS["start_physical_computing_job"].level, "execute")
        self.assertEqual(mcp.TOOLS["set_physical_computing_design"].level, "modify")
        self.assertEqual(mcp.TOOLS["acquire_physical_computing_measurement"].level, "modify")
        self.assertEqual(mcp.TOOLS["get_physical_computing_experiment"].method, "PhysicalComputingService.GetPhysicalComputingExperiment")


if __name__ == "__main__":
    unittest.main()
