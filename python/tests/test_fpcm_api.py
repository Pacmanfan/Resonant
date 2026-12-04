"""Field-programmable materials through the automation API (REQ-CHAT-20261128-160, RES-FPCM-032).

Against a real headless host with the programmable-plate example open: the catalog with what is and
is not implemented, the workspace, evaluations that change nothing, an edit as an undoable change,
edits the core refuses (a channel beyond the material's hard limit, a mechanism without a model), a
long evaluation as a job with its result, the scene's datasets and a report. Skipped when this build
has no automation API. (The MCP tool rows are an open item of RES-FPCM-032.)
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
EXAMPLE = pathlib.Path(__file__).resolve().parents[2] / "examples" / "fpcm" / "programmable-plate.resonant"
WAVE = {"plate": {"length": 0.40, "width": 0.26, "regionX": 0.16, "regionY": 0.09, "youngsModulus": 7.0e10, "poissonRatio": 0.33,
                  "density": 2700.0, "thickness": 0.001, "lossFactor": 0.002, "elementsPerCell": 2, "border": 0.09, "borderLoss": 2.0},
        "source": {"kind": "line", "position": 0.10, "amplitude": 1.0},
        "targets": [{"id": "upper", "x0": 0.26, "y0": 0.13, "x1": 0.30, "y1": 0.17},
                    {"id": "lower", "x0": 0.26, "y0": 0.09, "x1": 0.30, "y1": 0.13}],
        "frequency": 5000.0}


@unittest.skipUnless(AVAILABLE, "this build has no automation API (protobuf) or the host was not given")
class FpcmApiTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from resonant_api import connect, load_contract

        cls.contract = load_contract()
        cls.dir = pathlib.Path(tempfile.mkdtemp(prefix="resonant-fpcm-"))
        projects = cls.dir / "projects"
        projects.mkdir()
        shutil.copy(EXAMPLE, projects / "plate.resonant")
        socket_path = cls.dir / "automation.sock"
        cls.host = subprocess.Popen([HOST, "--socket", str(socket_path), "--project-dir", str(projects), "--allow-files"],
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        info = json.loads(cls.host.stdout.readline())
        token = pathlib.Path(info["tokenFile"]).read_text().strip()
        cls.api = connect(socket_path=info["socket"], token=token, client_name="fpcm-test", contract=cls.contract,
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
        self.api.ProjectService.OpenProject(file_name="plate.resonant", discard_unsaved_changes=True)

    def evaluate(self, request):
        from google.protobuf.json_format import MessageToDict

        return MessageToDict(self.api.FieldProgrammableMaterialService.EvaluateFpcm(evaluation=request).result)

    def workspace(self):
        from google.protobuf.json_format import MessageToDict

        return MessageToDict(self.api.FieldProgrammableMaterialService.GetFpcmWorkspace().workspace)

    def test_the_catalog_and_evaluations_that_change_nothing(self):
        from google.protobuf.json_format import MessageToDict

        catalog = MessageToDict(self.api.FieldProgrammableMaterialService.GetFpcmCatalog().catalog)
        for op in ("mechanism", "respond", "field", "properties", "simulate", "inverseDesign", "transition", "uncertainty", "validation", "scene", "export"):
            self.assertIn(op, catalog["evaluations"])
        interfaces = [m for m in catalog["mechanisms"] if m["status"] == "interface"]
        self.assertTrue(interfaces)
        self.assertTrue(all(m["missing"] for m in interfaces))
        before = self.workspace()
        field = self.evaluate({"operation": "field", "region": "strip", "voltages": {"strip-0-0": 100.0, "strip-1-0": 100.0}})
        self.assertAlmostEqual(field["result"]["energy"]["supplied"] / field["result"]["energy"]["stored"], 1.0, places=5)
        scene = self.evaluate({"operation": "scene", "region": "strip", "voltages": {"strip-0-0": 100.0}})
        ids = {i["id"] for i in scene["result"]["items"]}
        self.assertTrue({"control/electrodes", "control/potential", "control/electric-field", "mechanics/strain"} <= ids)
        report = self.evaluate({"operation": "export", "evaluations": [{"operation": "describe"}, {"operation": "validation", "material": "pzt5a-patch"}]})
        self.assertEqual(report["result"]["format"], "resonant.fpcm-report")
        self.assertEqual(self.workspace(), before)

    def test_an_edit_is_undoable_and_the_core_refuses_what_it_must(self):
        from resonant_api import ApiError

        self.api.FieldProgrammableMaterialService.EditFpcm(edit={
            "operation": "saveState", "id": "all-open",
            "configuration": {"region": "lens", "frequency": 5000.0, "uniform": {"shunt": "open"}}})
        self.assertIn("all-open", [s["id"] for s in self.workspace()["history"]])
        self.api.ProjectService.Undo()
        self.assertNotIn("all-open", [s["id"] for s in self.workspace()["history"]])
        before = self.workspace()
        with self.assertRaises(ApiError):
            # Beyond the material's hard limit of 400 V.
            self.api.FieldProgrammableMaterialService.EditFpcm(edit={
                "operation": "setChannel", "item": {"id": "strip-0-0", "input": "voltage", "maximum": 1000.0}})
        with self.assertRaises(ApiError):
            # A threshold law has no switching model.
            material = [m for m in before["materials"] if m["id"] == "pzt5a-patch"][0]
            material = dict(material, mechanism="ferroelectric.domain-switching")
            self.evaluate({"operation": "respond", "material": "x", "workspace": dict(before, materials=[material])})
        self.assertEqual(self.workspace(), before)

    def test_a_long_evaluation_runs_as_a_job(self):
        from google.protobuf.json_format import MessageToDict

        request = dict(WAVE, operation="sweep", configuration={"snapshot": "upper-open", "frequency": 5000.0}, frequencies=[4500.0, 5000.0])
        job = MessageToDict(self.api.FieldProgrammableMaterialService.StartFpcmJob(evaluation=request).job)
        deadline = time.time() + 120
        while time.time() < deadline:
            state = MessageToDict(self.api.JobService.GetJob(job_id=job["jobId"]).job)
            if state["state"] in ("JOB_STATE_COMPLETED", "JOB_STATE_FAILED", "JOB_STATE_CANCELLED") and (
                    state["state"] != "JOB_STATE_COMPLETED" or state.get("results")):
                break
            time.sleep(0.2)
        self.assertEqual(state["state"], "JOB_STATE_COMPLETED", state)
        result = MessageToDict(self.api.FieldProgrammableMaterialService.GetFpcmResult(result_id=state["results"][-1]["id"]).result)
        self.assertEqual(len(result["result"]["frequencies"]), 2)


if __name__ == "__main__":
    unittest.main()
