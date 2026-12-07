"""The optical engine through the automation API (REQ-CHAT-20261206-006, RES-COPT-032).

Against a real headless host with an empty project: the catalog and its eight Sculpting Light
configurations; a scene kept from an example, edited member by member (its source, its target
distribution) and run by name; a forward simulation with its irradiance map; an inverse design as a
job whose progress is read through JobService, its result with its geometry, a sensitivity sweep and
an export of the element as STL; refused requests; and the MCP tools at their levels. Skipped when
this build has no automation API.
"""

import json
import os
import pathlib
import shutil
import subprocess
import tempfile
import time
import unittest

HOST = os.environ.get("RESONANT_AUTOMATION_HOST", "")
DESCRIPTORS = os.environ.get("RESONANT_API_DESCRIPTORS", "")
AVAILABLE = bool(HOST and DESCRIPTORS and os.path.isfile(HOST) and os.path.isfile(DESCRIPTORS))
EXAMPLES = ["a-refractive-typography", "b-grayscale-caustics", "c-reflective-caustics", "d-angular-multiplexing",
            "e-chromatic-caustics", "f-focal-patterns", "g-volumetric-caustics", "h-beam-shaping"]


@unittest.skipUnless(AVAILABLE, "this build has no automation API (protobuf) or the host was not given")
class OpticsApiTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from resonant_api import connect, load_contract

        cls.contract = load_contract()
        cls.dir = pathlib.Path(tempfile.mkdtemp(prefix="resonant-optics-"))
        projects = cls.dir / "projects"
        projects.mkdir()
        socket_path = cls.dir / "automation.sock"
        cls.host = subprocess.Popen([HOST, "--socket", str(socket_path), "--project-dir", str(projects), "--allow-files"],
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        info = json.loads(cls.host.stdout.readline())
        token = pathlib.Path(info["tokenFile"]).read_text().strip()
        cls.api = connect(socket_path=info["socket"], token=token, client_name="optics-test", contract=cls.contract,
                          permissions=["read", "modify", "execute", "files"])

    @classmethod
    def tearDownClass(cls):
        cls.api.close()
        cls.host.terminate()
        cls.host.wait(10)
        cls.host.stdout.close()
        cls.host.stderr.close()
        shutil.rmtree(cls.dir, ignore_errors=True)

    def setUp(self):
        self.api.ProjectService.CreateProject(name="optics", discard_unsaved_changes=True)

    def call(self, method, field, **request):
        from google.protobuf.json_format import MessageToDict

        return MessageToDict(getattr(getattr(self.api.OpticsService, method)(**request), field))

    def wait(self, job_id, timeout=300):
        from google.protobuf.json_format import MessageToDict

        deadline = time.time() + timeout
        seen = []
        while time.time() < deadline:
            state = MessageToDict(self.api.JobService.GetJob(job_id=job_id).job)
            seen.append(state.get("progressFraction", 0.0))
            if state["state"] in ("JOB_STATE_COMPLETED", "JOB_STATE_FAILED", "JOB_STATE_CANCELLED") and (
                    state["state"] != "JOB_STATE_COMPLETED" or state.get("results")):
                return state, seen
            time.sleep(0.05)
        self.fail(f"job {job_id} did not end in {timeout} s")

    def test_the_catalog_offers_the_eight_configurations(self):
        catalog = self.call("GetOpticsCatalog", "catalog")
        self.assertEqual(sorted(e["id"] for e in catalog["examples"]), EXAMPLES)
        self.assertEqual({o["id"] for o in catalog["operations"]},
                         {"validate", "forward", "design", "analysis", "sensitivity", "compare"})
        self.assertIn("pmma", [m["id"] for m in catalog["materials"]])
        self.assertIn("laser", catalog["sources"])

    def test_a_scene_is_kept_edited_and_run_by_name(self):
        self.api.OpticsService.SetOpticsScene(name="beam", source={"example": "h-beam-shaping"})
        scenes = self.call("ListOpticsScenes", "scenes")["scenes"]
        self.assertEqual([(s["name"], s["kind"]) for s in scenes], [("beam", "caustic-design")])
        document = self.call("GetOpticsScene", "scene", name="beam")["document"]
        # The source and the target distribution, one member at a time.
        source = dict(document["source"], power=0.5)
        self.api.OpticsService.SetOpticsScenePart(name="beam", part="source", value=source)
        self.api.OpticsService.SetOpticsScenePart(name="beam", part="distribution",
                                                  value={"kind": "shapes", "shapes": [{"type": "disc", "center": [0, 0], "radius": 0.03}]})
        document = self.call("GetOpticsScene", "scene", name="beam")["document"]
        self.assertEqual(document["source"]["power"], 0.5)
        self.assertEqual(document["distribution"]["kind"], "shapes")
        forward = self.call("EvaluateOptics", "result", evaluation={"operation": "forward", "scene": "beam", "fidelity": "preview",
                                                                  "rays": 20000, "include": ["maps"]})
        self.assertTrue(forward["resultId"])
        values = forward["maps"][0]["values"]
        self.assertEqual(len(values), forward["maps"][0]["nx"] * forward["maps"][0]["ny"])
        self.assertLess(sum(values), 0.5 + 1e-9)
        self.assertGreater(sum(values), 0.25)
        self.api.OpticsService.DeleteOpticsScene(name="beam")
        self.assertEqual(self.call("ListOpticsScenes", "scenes").get("scenes", []), [])

    def test_a_design_runs_as_a_job_and_is_swept_and_exported(self):
        from google.protobuf.json_format import MessageToDict

        job = MessageToDict(self.api.OpticsService.StartOpticsJob(
            evaluation={"operation": "design", "example": "h-beam-shaping", "fidelity": "preview"}).job)
        state, progress = self.wait(job["jobId"])
        self.assertEqual(state["state"], "JOB_STATE_COMPLETED", state)
        self.assertEqual(progress, sorted(progress), "progress only rises")
        result_id = state["results"][-1]["id"]
        result = self.call("GetOpticsResult", "result", result_id=result_id, include=["geometry"])
        self.assertEqual(result["format"], "resonant.optics-result")
        geometry = result["geometry"]
        self.assertEqual(len(geometry["heights"]), geometry["nx"] * geometry["ny"])
        self.assertGreater(result["analysis"]["beam"]["uniformity"], result["analysis"]["before"]["uniformity"])
        self.assertNotIn("values", result["maps"][0], "the maps' values only when asked for")
        sweep = self.call("EvaluateOptics", "result", evaluation={"operation": "sensitivity", "result": result_id,
                                                                "parameter": "direction", "values": [0.0, 1.0],
                                                                "sweepRays": 20000})
        self.assertEqual(len(sweep["sensitivity"]["points"]), 2)
        folder = self.dir / "export"
        exported = self.call("ExportOpticsResult", "exported", result_id=result_id, folder=str(folder), formats=["stl", "csv"])
        self.assertIn("element.stl", exported["files"])
        self.assertGreater((folder / "element.stl").stat().st_size, 84)

    def test_the_workspace_views_of_a_design_come_from_its_run(self):
        from resonant_api import ApiError

        result = self.call("EvaluateOptics", "result", evaluation={"operation": "design", "example": "a-refractive-typography",
                                                                  "fidelity": "preview"})
        result_id = result["resultId"]
        views = {}
        for view in ("engineering", "rays", "surface", "irradiance", "presentation"):
            views[view] = self.call("GetOpticsView", "view", result_id=result_id, view=view)
            self.assertEqual(views[view]["view"], view)
            self.assertTrue(views[view]["quantities"], f"the {view} view states its numbers")
        irradiance = views["irradiance"]
        self.assertEqual(irradiance["camera"], "facing the target", "seen from where the light arrives, not mirrored")
        self.assertEqual(len(irradiance["cameraFrom"]), 3)
        screen = {q["name"]: q["value"] for q in irradiance["quantities"]}
        self.assertGreater(screen["power on 'screen'"], 0.0)
        picture = views["presentation"]["picture"]
        self.assertGreater(picture["width"], 0)
        self.assertGreater(picture["height"], 0)
        self.assertTrue(picture["data"])
        initial = self.call("GetOpticsView", "view", result_id=result_id, view="irradiance", options={"case": "initial"})
        self.assertEqual(initial["shows"]["case"], "initial")
        with_data = self.call("GetOpticsView", "view", result_id=result_id, view="irradiance", datasets=True)
        self.assertTrue(any(item.get("dataset") for item in with_data["items"]), "the datasets in the visualization engine's form")
        # Beside the irradiance, the distribution the design was made for (REQ-CHAT-20261206-009).
        intended = [item for item in with_data["items"] if item["quantity"] == "intended relative irradiance"]
        self.assertEqual(len(intended), 1)
        self.assertEqual(intended[0]["unit"], "1")
        self.assertIn("intendedHeatmap", irradiance)
        with self.assertRaises(ApiError):
            self.api.OpticsService.GetOpticsView(result_id=result_id, view="volume")  # this run traced no volume
        with self.assertRaises(ApiError):
            self.api.OpticsService.GetOpticsView(result_id=result_id, view="hologram")

    def test_requests_the_engine_cannot_answer_are_refused(self):
        from resonant_api import ApiError

        with self.assertRaises(ApiError):
            self.api.OpticsService.EvaluateOptics(evaluation={"operation": "design", "example": "no-such-example"})
        with self.assertRaises(ApiError):
            self.api.OpticsService.SetOpticsScene(name="x", source={"document": {"format": "resonant.caustic-design"}})
        with self.assertRaises(ApiError):
            self.api.OpticsService.GetOpticsResult(result_id="no-such-result")
        with self.assertRaises(ApiError) as raised:
            self.api.OpticsService.EvaluateOptics(evaluation={"operation": "forward", "example": "h-beam-shaping", "fidelity": "ultra"})
        self.assertIn("ultra", raised.exception.message)

    def test_mcp_offers_the_engine(self):
        from resonant_api.mcp import TOOLS

        for tool, level in (("get_optics_catalog", "read"), ("list_optics_scenes", "read"), ("get_optics_scene", "read"),
                            ("set_optics_scene", "modify"), ("set_optics_scene_part", "modify"),
                            ("delete_optics_scene", "modify"), ("evaluate_optics", "read"),
                            ("start_optics_job", "execute"), ("get_optics_result", "read"),
                            ("export_optics_result", "files"), ("get_optics_view", "read")):
            self.assertEqual(TOOLS[tool].level, level)
            self.contract.method(TOOLS[tool].method)


if __name__ == "__main__":
    unittest.main()
