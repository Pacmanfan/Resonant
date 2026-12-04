"""Distributed physical systems through the automation API (REQ-CHAT-20261128-178, RES-DPS-037).

Against a real headless host with the cooperative-focusing example open: the catalog, the stored
system, evaluations that change nothing, an edit as an undoable change, edits the core refuses, a
reproducible study exported and replayed, the network operated (initialize, start for a stretch,
a fault and a change of the medium now, resume to the end, the record and the datasets) with its
simulated and wall-clock time apart, and the MCP tools at their levels. Skipped when this build has
no automation API.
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
EXAMPLE = pathlib.Path(__file__).resolve().parents[2] / "examples" / "distributed" / "cooperative-focusing.resonant"
SYSTEM = "cooperative-focusing"


@unittest.skipUnless(AVAILABLE, "this build has no automation API (protobuf) or the host was not given")
class DistributedApiTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from resonant_api import connect, load_contract

        cls.contract = load_contract()
        cls.dir = pathlib.Path(tempfile.mkdtemp(prefix="resonant-distributed-"))
        projects = cls.dir / "projects"
        projects.mkdir()
        shutil.copy(EXAMPLE, projects / "focusing.resonant")
        socket_path = cls.dir / "automation.sock"
        cls.host = subprocess.Popen([HOST, "--socket", str(socket_path), "--project-dir", str(projects), "--allow-files"],
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        info = json.loads(cls.host.stdout.readline())
        token = pathlib.Path(info["tokenFile"]).read_text().strip()
        cls.api = connect(socket_path=info["socket"], token=token, client_name="distributed-test", contract=cls.contract,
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
        self.api.ProjectService.OpenProject(file_name="focusing.resonant", discard_unsaved_changes=True)

    def evaluate(self, request):
        from google.protobuf.json_format import MessageToDict

        return MessageToDict(self.api.DistributedSystemService.EvaluateDistributed(evaluation=request).result)

    def operate(self, request):
        from google.protobuf.json_format import MessageToDict

        request = dict(request, system=SYSTEM)
        return MessageToDict(self.api.DistributedSystemService.OperateDistributedNetwork(operation=request).result)

    def system(self):
        from google.protobuf.json_format import MessageToDict

        listed = MessageToDict(self.api.DistributedSystemService.ListDistributedSystems().workspace)["systems"]
        return [s for s in listed if s["identity"]["id"] == SYSTEM][0]

    def test_the_catalog_and_evaluations_that_change_nothing(self):
        from google.protobuf.json_format import MessageToDict

        catalog = MessageToDict(self.api.DistributedSystemService.GetDistributedCatalog().catalog)
        for op in ("describe", "inspect", "analyze", "energy", "coordinate", "compareStrategies", "validation", "scene", "export", "replay"):
            self.assertIn(op, catalog["evaluations"])
        for action in ("initialize", "start", "pause", "step", "resume", "stop", "reset", "fault", "environment", "mode"):
            self.assertIn(action, catalog["operations"])
        self.assertTrue(catalog["limitations"])
        before = self.system()
        inspected = self.evaluate({"operation": "inspect", "system": SYSTEM, "node": "E1", "frequencyHz": 1000.0})
        self.assertEqual(inspected["result"]["controller"]["policy"]["law"]["id"], "phase-conjugation")
        analysis = self.evaluate({"operation": "analyze", "system": SYSTEM, "frequencyHz": 1000.0, "drive": "focused", "resilience": False})
        self.assertAlmostEqual(analysis["result"]["objectivePerformance"]["solved"]["efficiency"], 1.0, places=9)
        scene = self.evaluate({"operation": "scene", "system": SYSTEM, "frequencyHz": 1000.0, "drive": "focused"})
        ids = {i["id"] for i in scene["result"]["items"]}
        self.assertTrue({"network/coupling-delay", "network/channel-latency", "wave/pressure", "wave/intensity", "energy/coupling-power"} <= ids)
        units = {i["id"]: i["unit"] for i in scene["result"]["items"]}
        self.assertEqual(units["network/channel-latency"], "s")
        self.assertEqual(units["energy/coupling-power"], "W")
        self.assertEqual(self.system(), before)

    def test_a_study_exports_and_replays(self):
        study = self.evaluate({"operation": "export", "system": SYSTEM, "frequencyHz": 1000.0, "drive": "focused",
                               "options": {"frequencyHz": 1000.0, "epoch": 0.05, "duration": 0.5, "pilotPeriod": 0.25}})["result"]
        self.assertEqual(study["format"], "resonant.distributed-study")
        replay = self.evaluate({"operation": "replay", "study": study})
        self.assertTrue(replay["reproduced"], replay.get("where"))

    def test_an_edit_is_undoable_and_the_core_refuses_what_it_must(self):
        from resonant_api import ApiError

        self.api.DistributedSystemService.EditDistributedSystem(
            edit={"system": SYSTEM, "operation": "positionNode", "node": "R", "position": [1.0, 1.0, 0.0]})
        self.assertEqual([n["position"] for n in self.system()["nodes"] if n["identity"]["id"] == "R"][0], [1.0, 1.0, 0.0])
        self.api.ProjectService.Undo()
        self.assertEqual([n["position"] for n in self.system()["nodes"] if n["identity"]["id"] == "R"][0], [0.9, 1.2, 0.0])
        before = self.system()
        with self.assertRaises(ApiError):
            # The target is named by couplings, channels and the coordination.
            self.api.DistributedSystemService.EditDistributedSystem(edit={"system": SYSTEM, "operation": "removeNode", "id": "T"})
        with self.assertRaises(ApiError):
            # A coupling is physics: a free gain is not a parameter of any model.
            self.api.DistributedSystemService.EditDistributedSystem(edit={
                "system": SYSTEM, "operation": "addCoupling",
                "item": {"id": "gain", "mechanism": "acoustic-propagation", "model": "acoustic.freefield.point",
                         "from": {"node": "E1", "interface": "mouth"}, "to": {"node": "R", "interface": "mouth"},
                         "parameters": {"gain": {"value": 3.0, "unit": "1"}}}})
        self.assertEqual(self.system(), before)

    def test_the_network_is_operated_with_its_two_clocks_apart(self):
        from resonant_api import ApiError

        with self.assertRaises(ApiError):
            self.operate({"action": "step"})  # no operation is initialized yet: this is the only test that operates
        started = self.operate({"action": "initialize",
                                "options": {"frequencyHz": 1000.0, "epoch": 0.05, "duration": 1.0, "pilotPeriod": 0.5}})
        self.assertEqual(started["status"]["state"], "initialized")
        ran = self.operate({"action": "start", "until": 0.3})
        self.assertEqual(ran["status"]["state"], "paused")
        self.assertAlmostEqual(ran["status"]["simulatedTime"], 0.3, places=12)
        self.assertIn("wallClockSeconds", ran["status"])
        self.operate({"action": "fault", "fault": {"kind": "sensor-failure", "node": "E2", "duration": 0.2}})
        self.operate({"action": "environment", "properties": {"sound-speed": {"value": 340.0, "unit": "m/s"}}})
        with self.assertRaises(ApiError):
            self.operate({"action": "fault", "fault": {"kind": "solar-flare", "node": "E2"}})
        done = self.operate({"action": "resume", "toEnd": True})
        self.assertEqual(done["status"]["state"], "stopped")
        self.assertEqual(len(done["status"]["faultLog"]), 2)
        record = self.operate({"action": "record"})["result"]
        self.assertEqual(len(record["time"]), 20)
        scene = self.operate({"action": "scene", "wave": False})["result"]
        self.assertIn("control/efficiency", {i["id"] for i in scene["items"]})
        self.assertEqual(self.operate({"action": "reset"})["status"]["epochs"], 0)

    def test_mcp_offers_distributed_systems(self):
        from resonant_api.mcp import TOOLS

        for tool, level in (("get_distributed_catalog", "read"), ("list_distributed_systems", "read"), ("evaluate_distributed", "read"),
                            ("set_distributed_system", "modify"), ("delete_distributed_system", "modify"),
                            ("edit_distributed_system", "modify"), ("operate_distributed_network", "modify")):
            self.assertEqual(TOOLS[tool].level, level)
            self.contract.method(TOOLS[tool].method)


if __name__ == "__main__":
    unittest.main()
