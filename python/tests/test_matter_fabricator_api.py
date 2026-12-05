"""The Matter Fabricator Studio through the automation API (REQ-CHAT-20261130-018, RES-VMF-052).

Against a real headless host with an empty project: the catalog of the four experiments,
a target design and an experiment stored as undoable changes and read back, the plate's
modes from the plate model, a small Chladni run by name that names its model and what it
does not calculate, refused requests, and the MCP tools at their levels. Skipped when this
build has no automation API.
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

# A small plate run: 300 grains for 4 s of simulated time (the defaults give 3000 grains for 20 s).
SMALL_PLATE = {"id": "small-plate", "name": "small plate", "kind": "chladni",
               "parameters": {"grains": {"count": 300}, "playback": {"duration": 4.0, "frames": 5, "gridPoints": 61}}}


@unittest.skipUnless(AVAILABLE, "this build has no automation API (protobuf) or the host was not given")
class MatterFabricatorApiTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from resonant_api import connect, load_contract

        cls.contract = load_contract()
        cls.dir = pathlib.Path(tempfile.mkdtemp(prefix="resonant-fabricator-"))
        projects = cls.dir / "projects"
        projects.mkdir()
        socket_path = cls.dir / "automation.sock"
        cls.host = subprocess.Popen([HOST, "--socket", str(socket_path), "--project-dir", str(projects), "--allow-files"],
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        info = json.loads(cls.host.stdout.readline())
        token = pathlib.Path(info["tokenFile"]).read_text().strip()
        cls.api = connect(socket_path=info["socket"], token=token, client_name="fabricator-test", contract=cls.contract,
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
        self.api.ProjectService.CreateProject(name="fabricator", discard_unsaved_changes=True)

    def workspace(self):
        from google.protobuf.json_format import MessageToDict

        return MessageToDict(self.api.MatterFabricatorService.GetMatterFabricatorWorkspace().workspace)

    def call(self, method, field, **request):
        from google.protobuf.json_format import MessageToDict

        return MessageToDict(getattr(getattr(self.api.MatterFabricatorService, method)(**request), field))

    def test_the_catalog_names_the_four_experiments(self):
        catalog = self.call("GetMatterFabricatorCatalog", "catalog")
        self.assertEqual([k["kind"] for k in catalog["kinds"]], ["chladni", "bowl", "sculptor", "assembly"])
        self.assertIn("bell bronze", catalog["materials"])
        self.assertIn("object", catalog["targetKinds"])

    def test_experiments_and_targets_are_kept_and_run_by_name(self):
        self.api.MatterFabricatorService.SetMatterTarget(target={"id": "pair", "kind": "object",
                                                                 "positions": [[-0.003, 0.0, 0.001], [0.003, 0.0, -0.001]]})
        self.api.MatterFabricatorService.SetMatterExperiment(experiment=SMALL_PLATE)
        w = self.workspace()
        self.assertEqual([e["id"] for e in w["experiments"]], ["small-plate"])
        self.assertEqual([t["id"] for t in w["targets"]], ["pair"])
        modes = self.call("GetMatterPlateModes", "modes", spec={"experiment": "small-plate", "count": 6})
        self.assertEqual(len(modes["frequencies"]), 6)
        self.assertEqual(modes["frequencies"], sorted(modes["frequencies"]))
        result = self.call("RunMatterExperiment", "result", spec={"experiment": "small-plate"})
        self.assertEqual(result["title"], "Chladni plate")
        self.assertIn("Kirchhoff", result["model"])
        self.assertTrue(result["notCalculated"])
        drive = next(q for q in result["quantities"] if q["name"] == "drive frequency")
        self.assertAlmostEqual(drive["value"], modes["frequencies"][4], places=6)
        self.api.MatterFabricatorService.DeleteMatterExperiment(experiment_id="small-plate")
        self.assertEqual(self.workspace().get("experiments", []), [])

    def test_a_request_the_model_cannot_answer_is_refused(self):
        from resonant_api import ApiError

        with self.assertRaises(ApiError):
            self.api.MatterFabricatorService.RunMatterExperiment(spec={"experiment": "no-such-experiment"})
        with self.assertRaises(ApiError):
            self.api.MatterFabricatorService.SetMatterTarget(target={"id": "one", "kind": "ring", "count": 1})
        with self.assertRaises(ApiError) as raised:
            self.api.MatterFabricatorService.RunMatterExperiment(
                spec={"inline": {"id": "x", "kind": "chladni", "parameters": {"material": "unobtainium"}}})
        self.assertIn("unobtainium", raised.exception.message)

    def test_mcp_offers_the_studio(self):
        from resonant_api.mcp import TOOLS

        for tool, level in (("get_matter_fabricator_catalog", "read"), ("get_matter_fabricator_workspace", "read"),
                            ("get_matter_plate_modes", "read"), ("run_matter_experiment", "read"),
                            ("set_matter_experiment", "modify"), ("delete_matter_experiment", "modify"),
                            ("set_matter_target", "modify"), ("delete_matter_target", "modify")):
            self.assertEqual(TOOLS[tool].level, level)
            self.contract.method(TOOLS[tool].method)


if __name__ == "__main__":
    unittest.main()
