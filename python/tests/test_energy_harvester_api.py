"""The energy harvester through the automation API (REQ-CHAT-20261128-119, RES-REH-034).

Against a real headless host with a new project: the catalog with its operations and presentation styles, REH-1
stored from the catalog as an undoable change, an evaluation by name that names its revision, fidelity and
configuration, a change by parameter path the next evaluation reflects while the stored device keeps its value, the
state at a phase, a revision kept once, a refused request, and the MCP tools at their levels. Skipped when this build
has no automation API.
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
class EnergyHarvesterApiTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from resonant_api import connect, load_contract

        cls.contract = load_contract()
        cls.dir = pathlib.Path(tempfile.mkdtemp(prefix="resonant-harvester-"))
        projects = cls.dir / "projects"
        projects.mkdir()
        socket_path = cls.dir / "automation.sock"
        cls.host = subprocess.Popen([HOST, "--socket", str(socket_path), "--project-dir", str(projects), "--allow-files"],
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        info = json.loads(cls.host.stdout.readline())
        token = pathlib.Path(info["tokenFile"]).read_text().strip()
        cls.api = connect(socket_path=info["socket"], token=token, client_name="harvester-test", contract=cls.contract,
                          permissions=["read", "modify", "files"])
        cls.api.ProjectService.CreateProject(name="harvester", discard_unsaved_changes=True)
        from google.protobuf.json_format import MessageToDict

        catalog = MessageToDict(cls.api.EnergyHarvesterService.GetEnergyHarvesterCatalog().catalog)
        cls.api.EnergyHarvesterService.SetEnergyHarvester(device=catalog["reference"])

    @classmethod
    def tearDownClass(cls):
        cls.api.close()
        cls.host.terminate()
        cls.host.wait(10)
        cls.host.stdout.close()
        cls.host.stderr.close()
        shutil.rmtree(cls.dir, ignore_errors=True)

    def evaluate(self, request):
        from google.protobuf.json_format import MessageToDict

        return MessageToDict(self.api.EnergyHarvesterService.EvaluateEnergyHarvester(evaluation=request).result)

    def workspace(self):
        from google.protobuf.json_format import MessageToDict

        return MessageToDict(self.api.EnergyHarvesterService.ListEnergyHarvesters().workspace)

    def test_the_catalog_and_the_projects_devices(self):
        from google.protobuf.json_format import MessageToDict

        catalog = MessageToDict(self.api.EnergyHarvesterService.GetEnergyHarvesterCatalog().catalog)
        operations = [o["id"] for o in catalog["operations"]]
        for op in ("describe", "harmonic", "transient", "frequency-response", "band", "diagnostics", "compare", "scene", "state"):
            self.assertIn(op, operations)
        self.assertEqual(sorted(s["id"] for s in catalog["presentationStyles"]), ["analytical", "cinematic", "engineering", "material-science"])
        self.assertIn("reh-1", [d["id"] for d in self.workspace()["devices"]])

    def test_an_evaluation_names_its_revision_and_configuration_and_a_change_is_reflected(self):
        steady = self.evaluate({"operation": "harmonic", "device": "reh-1", "frequencyHz": 212.0})
        self.assertEqual(steady["device"], "reh-1")
        self.assertEqual(steady["revision"], "1")
        self.assertEqual(steady["configuration"]["frequencyHz"], 212.0)
        self.assertTrue(steady["fidelity"])
        self.assertTrue(steady["result"]["verified"])
        power = steady["result"]["powers"]["loadPower"]["value"]
        self.assertGreater(power, 0.0)
        changed = self.evaluate({"operation": "harmonic", "device": "reh-1", "frequencyHz": 212.0, "changes": {"circuit.resistance": 9000.0}})
        self.assertNotAlmostEqual(changed["result"]["powers"]["loadPower"]["value"] / power, 1.0, places=3)
        self.assertEqual(changed["definition"]["system"]["circuit"]["resistance"], 9000.0)
        stored = [d for d in self.workspace()["devices"] if d["id"] == "reh-1"][0]
        self.assertNotEqual(stored["system"]["circuit"]["resistance"], 9000.0)
        state = self.evaluate({"operation": "state", "device": "reh-1", "frequencyHz": 212.0, "phaseDeg": 45.0})
        domains = {v["domain"] for v in state["result"]["values"]}
        self.assertTrue({"acoustic", "mechanical", "electrical"} <= domains)

    def test_a_revision_is_kept_once(self):
        from resonant_api import ApiError

        self.api.EnergyHarvesterService.KeepEnergyHarvesterRevision(revision={"id": "reh-1-a", "label": "as stored", "device": "reh-1"})
        with self.assertRaises(ApiError):
            self.api.EnergyHarvesterService.KeepEnergyHarvesterRevision(revision={"id": "reh-1-a", "device": "reh-1"})
        self.assertIn("reh-1-a", [r["id"] for r in self.workspace()["revisions"]])

    def test_a_request_the_model_cannot_answer_is_refused(self):
        from resonant_api import ApiError

        with self.assertRaises(ApiError):
            self.evaluate({"operation": "harmonic", "device": "no-such-harvester"})
        with self.assertRaises(ApiError) as raised:
            self.evaluate({"operation": "scene", "device": "reh-1", "style": "psychedelic"})
        self.assertTrue(raised.exception.message)

    def test_mcp_offers_the_harvester(self):
        from resonant_api.mcp import TOOLS

        for tool, level in (("get_energy_harvester_catalog", "read"), ("list_energy_harvesters", "read"), ("evaluate_energy_harvester", "read"),
                            ("set_energy_harvester", "modify"), ("delete_energy_harvester", "modify"),
                            ("keep_energy_harvester_revision", "modify")):
            self.assertEqual(TOOLS[tool].level, level)
            self.contract.method(TOOLS[tool].method)


if __name__ == "__main__":
    unittest.main()
