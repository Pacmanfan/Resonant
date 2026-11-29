"""The Electric Bell through the automation API (REQ-CHAT-20261128-069, RES-BELL-031).

Against a real headless host with the bell example open: the catalog, the project's
systems, an evaluation by name that names its fidelity, a change by parameter path that
the next evaluation reflects, a system stored as an undoable change, a kept revision that
is never overwritten, a refused request, and the MCP tools at their levels. Skipped when
this build has no automation API.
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
EXAMPLE = pathlib.Path(__file__).resolve().parents[2] / "examples" / "conversion" / "electric-bell.resonant"


@unittest.skipUnless(AVAILABLE, "this build has no automation API (protobuf) or the host was not given")
class ElectricBellApiTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from resonant_api import connect, load_contract

        cls.contract = load_contract()
        cls.dir = pathlib.Path(tempfile.mkdtemp(prefix="resonant-bell-"))
        projects = cls.dir / "projects"
        projects.mkdir()
        shutil.copy(EXAMPLE, projects / "bell.resonant")
        socket_path = cls.dir / "automation.sock"
        cls.host = subprocess.Popen([HOST, "--socket", str(socket_path), "--project-dir", str(projects), "--allow-files"],
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        info = json.loads(cls.host.stdout.readline())
        token = pathlib.Path(info["tokenFile"]).read_text().strip()
        cls.api = connect(socket_path=info["socket"], token=token, client_name="bell-test", contract=cls.contract,
                          permissions=["read", "modify", "files"])
        cls.api.ProjectService.OpenProject(file_name="bell.resonant", discard_unsaved_changes=True)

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

        return MessageToDict(self.api.ElectricBellService.EvaluateElectricBell(evaluation=request).result)

    def systems(self):
        from google.protobuf.json_format import MessageToDict

        return MessageToDict(self.api.ElectricBellService.ListElectricBellSystems().workspace)

    def test_the_catalog_and_the_projects_systems(self):
        from google.protobuf.json_format import MessageToDict

        catalog = MessageToDict(self.api.ElectricBellService.GetElectricBellCatalog().catalog)
        operations = [o["id"] for o in catalog["operations"]]
        for op in ("harmonic", "transient", "ledger", "validate", "sweep", "spatial", "scene"):
            self.assertIn(op, operations)
        self.assertIn("reference", catalog)
        ids = [s["id"] for s in self.systems()["systems"]]
        self.assertIn("electric-bell-reference", ids)

    def test_an_evaluation_names_its_fidelity_and_a_change_is_reflected(self):
        steady = self.evaluate({"operation": "harmonic", "system": "electric-bell-reference"})
        self.assertEqual(steady["fidelity"], "reduced-order")
        power = steady["result"]["electrical"]["averagePower"]["value"]
        self.assertGreater(power, 0.0)
        self.assertTrue(steady["result"]["verified"])
        efficiency = [r for r in steady["result"]["ratios"] if r["id"] == "conversion-efficiency"][0]
        self.assertTrue(efficiency["denominator"])
        changed = self.evaluate({"operation": "harmonic", "system": "electric-bell-reference", "changes": {"circuit.resistance": 9000.0}})
        self.assertNotAlmostEqual(changed["result"]["electrical"]["averagePower"]["value"] / power, 1.0, places=3)
        self.assertEqual(changed["definition"]["circuit"]["resistance"], 9000.0)
        # Evaluations change nothing: the stored system keeps its load.
        stored = [s for s in self.systems()["systems"] if s["id"] == "electric-bell-reference"][0]
        self.assertEqual(stored["circuit"]["resistance"], 36000.0)

    def test_a_system_is_stored_and_a_revision_is_kept_once(self):
        from resonant_api import ApiError

        definition = self.evaluate({"operation": "describe", "system": "electric-bell-reference",
                                    "changes": {"circuit.resistance": 18000.0}})["definition"]
        definition["id"] = "bell-half-load"
        self.api.ElectricBellService.SetElectricBellSystem(system=definition)
        self.assertIn("bell-half-load", [s["id"] for s in self.systems()["systems"]])
        self.api.ElectricBellService.KeepElectricBellRevision(revision={"id": "rev-a", "label": "half load", "system": "bell-half-load"})
        with self.assertRaises(ApiError):
            self.api.ElectricBellService.KeepElectricBellRevision(revision={"id": "rev-a", "system": "bell-half-load"})
        self.assertIn("rev-a", [r["id"] for r in self.systems()["revisions"]])
        self.api.ElectricBellService.DeleteElectricBellSystem(system_id="bell-half-load")
        self.assertNotIn("bell-half-load", [s["id"] for s in self.systems()["systems"]])

    def test_a_request_the_model_cannot_answer_is_refused(self):
        from resonant_api import ApiError

        with self.assertRaises(ApiError):
            self.evaluate({"operation": "harmonic", "system": "no-such-bell"})
        with self.assertRaises(ApiError) as raised:
            self.evaluate({"operation": "harmonic", "system": "electric-bell-reference", "fidelity": "fully coupled spatial multiphysics"})
        self.assertTrue(raised.exception.message)

    def test_mcp_offers_the_bell(self):
        from resonant_api.mcp import TOOLS

        for tool, level in (("get_electric_bell_catalog", "read"), ("list_electric_bell_systems", "read"), ("evaluate_electric_bell", "read"),
                            ("set_electric_bell_system", "modify"), ("delete_electric_bell_system", "modify"),
                            ("keep_electric_bell_revision", "modify")):
            self.assertEqual(TOOLS[tool].level, level)
            self.contract.method(TOOLS[tool].method)


if __name__ == "__main__":
    unittest.main()
