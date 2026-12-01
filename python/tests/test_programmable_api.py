"""Programmable structures through the automation API (REQ-CHAT-20261128-140, RES-PGM-040).

Against a real headless host with the waveguide example open: the catalog, the stored
structure, evaluations that change nothing, a configuration restored as an undoable change,
a transition performed only when it is feasible, a design edit the core refuses, and the MCP
tools at their levels. Skipped when this build has no automation API.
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
EXAMPLE = pathlib.Path(__file__).resolve().parents[2] / "examples" / "programmable" / "waveguide-router.resonant"


@unittest.skipUnless(AVAILABLE, "this build has no automation API (protobuf) or the host was not given")
class ProgrammableApiTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from resonant_api import connect, load_contract

        cls.contract = load_contract()
        cls.dir = pathlib.Path(tempfile.mkdtemp(prefix="resonant-programmable-"))
        projects = cls.dir / "projects"
        projects.mkdir()
        shutil.copy(EXAMPLE, projects / "router.resonant")
        socket_path = cls.dir / "automation.sock"
        cls.host = subprocess.Popen([HOST, "--socket", str(socket_path), "--project-dir", str(projects), "--allow-files"],
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        info = json.loads(cls.host.stdout.readline())
        token = pathlib.Path(info["tokenFile"]).read_text().strip()
        cls.api = connect(socket_path=info["socket"], token=token, client_name="programmable-test", contract=cls.contract,
                          permissions=["read", "modify", "files"])

    @classmethod
    def tearDownClass(cls):
        cls.api.close()
        cls.host.terminate()
        cls.host.wait(10)
        cls.host.stdout.close()
        cls.host.stderr.close()
        shutil.rmtree(cls.dir, ignore_errors=True)

    def setUp(self):
        self.api.ProjectService.OpenProject(file_name="router.resonant", discard_unsaved_changes=True)

    def evaluate(self, request):
        from google.protobuf.json_format import MessageToDict

        return MessageToDict(self.api.ProgrammableStructureService.EvaluateProgrammable(evaluation=request).result)

    def structure(self):
        from google.protobuf.json_format import MessageToDict

        listed = MessageToDict(self.api.ProgrammableStructureService.ListProgrammableStructures().workspace)["structures"]
        return [s for s in listed if s["id"] == "router"][0]

    def test_the_catalog_and_evaluations_that_change_nothing(self):
        from google.protobuf.json_format import MessageToDict

        catalog = MessageToDict(self.api.ProgrammableStructureService.GetProgrammableCatalog().catalog)
        for op in ("describe", "compare", "transition", "waveCompare", "ledger", "export", "scene"):
            self.assertIn(op, catalog["evaluations"])
        self.assertIn("dynamic", catalog["transitionFidelity"])
        before = self.structure()
        compared = self.evaluate({"operation": "compare", "structure": "router", "a": "direct", "b": "redirect"})
        categories = {d["category"] for d in compared["result"]["differences"]}
        self.assertIn("joint", categories)
        self.assertEqual(compared["result"]["unexplained"], [])
        transition = self.evaluate({"operation": "transition", "structure": "router", "from": "direct", "to": "redirect"})
        self.assertTrue(transition["result"]["feasible"])
        self.assertGreater(transition["result"]["plan"]["duration"], 0.0)
        self.assertEqual(self.structure(), before)

    def test_a_restore_is_undoable_and_a_transition_moves_only_when_feasible(self):
        self.api.ProgrammableStructureService.ConfigureProgrammableStructure(
            configuration={"structure": "router", "operation": "restore", "id": "redirect"})
        self.assertEqual(self.structure()["currentConfiguration"], "redirect")
        self.api.ProjectService.Undo()
        self.assertEqual(self.structure()["currentConfiguration"], "direct")
        self.api.ProgrammableStructureService.PerformProgrammableTransition(
            transition={"structure": "router", "from": "direct", "to": "attenuate"})
        self.assertEqual(self.structure()["currentConfiguration"], "attenuate")
        self.assertEqual(self.structure()["transitions"][-1]["fidelity"], "dynamic")

    def test_the_core_refuses_what_it_must(self):
        from resonant_api import ApiError

        before = self.structure()
        with self.assertRaises(ApiError):
            # A joint outside its limits is not a physical configuration.
            state = dict(before["current"])
            state["joints"] = dict(state["joints"])
            state["joints"]["through-gate-slide"] = 1.0
            self.api.ProgrammableStructureService.ConfigureProgrammableStructure(
                configuration={"structure": "router", "operation": "setState", "state": state})
        with self.assertRaises(ApiError):
            self.api.ProgrammableStructureService.EditProgrammableStructure(
                edit={"structure": "router", "operation": "remove", "id": "no-such-component"})
        self.assertEqual(self.structure(), before)

    def test_mcp_offers_programmable_structures(self):
        from resonant_api.mcp import TOOLS

        for tool, level in (("get_programmable_catalog", "read"), ("list_programmable_structures", "read"), ("evaluate_programmable", "read"),
                            ("set_programmable_structure", "modify"), ("delete_programmable_structure", "modify"),
                            ("edit_programmable_structure", "modify"), ("configure_programmable_structure", "modify"),
                            ("perform_programmable_transition", "modify")):
            self.assertEqual(TOOLS[tool].level, level)
            self.contract.method(TOOLS[tool].method)


if __name__ == "__main__":
    unittest.main()
