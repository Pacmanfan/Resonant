"""Adaptive-system studies through the automation API (REQ-CHAT-20261128-123, RES-ADS-006).

Against a real headless host: the catalog; a pendulum released from a large
angle, whose period is compared with the exact elliptic-integral period (not
the small-angle one); a result that runs again from its own study; a refused
study; the MCP tools. Skipped when this build has no automation API.
"""

import json
import math
import os
import pathlib
import shutil
import subprocess
import tempfile
import unittest

HOST = os.environ.get("RESONANT_AUTOMATION_HOST", "")
DESCRIPTORS = os.environ.get("RESONANT_API_DESCRIPTORS", "")
AVAILABLE = bool(HOST and DESCRIPTORS and os.path.isfile(HOST) and os.path.isfile(DESCRIPTORS))


def elliptic_k(m):
    """Complete elliptic integral of the first kind by the arithmetic-geometric mean."""
    a, b = 1.0, math.sqrt(1.0 - m)
    for _ in range(40):
        a, b = 0.5 * (a + b), math.sqrt(a * b)
    return math.pi / (2.0 * a)


def downward_crossing_period(time, x):
    crossings = []
    for i in range(1, len(x)):
        if x[i - 1] > 0.0 >= x[i]:
            crossings.append(time[i - 1] + (time[i] - time[i - 1]) * x[i - 1] / (x[i - 1] - x[i]))
    return (crossings[-1] - crossings[0]) / (len(crossings) - 1)


@unittest.skipUnless(AVAILABLE, "this build has no automation API (protobuf) or the host was not given")
class AdaptiveApiTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from resonant_api import connect, load_contract

        cls.contract = load_contract()
        cls.dir = pathlib.Path(tempfile.mkdtemp(prefix="resonant-ad-"))
        projects = cls.dir / "projects"
        projects.mkdir()
        socket_path = cls.dir / "automation.sock"
        cls.host = subprocess.Popen([HOST, "--socket", str(socket_path), "--project-dir", str(projects)],
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        info = json.loads(cls.host.stdout.readline())
        token = pathlib.Path(info["tokenFile"]).read_text().strip()
        cls.api = connect(socket_path=info["socket"], token=token, client_name="adaptive-test", contract=cls.contract,
                          permissions=["read"])
        # Storing a study changes the project: a second session with the modify permission.
        cls.writer = connect(socket_path=info["socket"], token=token, client_name="adaptive-writer", contract=cls.contract,
                             permissions=["read", "modify"])

    @classmethod
    def tearDownClass(cls):
        cls.writer.close()
        cls.api.close()
        cls.host.terminate()
        cls.host.wait(10)
        cls.host.stdout.close()
        cls.host.stderr.close()
        shutil.rmtree(cls.dir, ignore_errors=True)

    def run_study(self, study):
        from google.protobuf.json_format import MessageToDict

        return MessageToDict(self.api.AdaptiveSystemsService.RunAdaptiveStudy(study=study).result)

    def test_the_catalog_lists_kinds_components_and_limits(self):
        from google.protobuf.json_format import MessageToDict

        catalog = MessageToDict(self.api.AdaptiveSystemsService.DescribeAdaptiveSystems().catalog)
        self.assertIn("nonlinear-transient", [k["id"] for k in catalog["studyKinds"]])
        kinds = {c["kind"]: c for c in catalog["nonlinearComponents"]}
        self.assertEqual(kinds["pendulum"]["definition"], "f = m g L sin(x), x the angle from the hanging position")
        self.assertEqual(kinds["quadratic-drag"]["nature"], "dissipative")
        self.assertTrue(catalog["notImplemented"])

    def test_a_pendulum_swings_with_its_exact_period(self):
        length, gravity, theta0 = 0.6, 9.80665, 2.2
        exact = 4.0 * math.sqrt(length / gravity) * elliptic_k(math.sin(theta0 / 2.0) ** 2)
        small_angle = 2.0 * math.pi * math.sqrt(length / gravity)
        study = {"kind": "nonlinear-transient",
                 "model": {"type": "pendulum", "mass": 0.2, "length": length},
                 "initial": {"displacement": [theta0]},
                 "duration": 12.0 * exact, "samples": 4800}
        result = self.run_study(study)
        period = downward_crossing_period(result["series"]["time"], result["series"]["displacement"]["theta"])
        self.assertAlmostEqual(period / exact, 1.0, places=4)
        self.assertGreater(period / small_angle, 1.3)  # far from the linearization
        self.assertEqual(result["units"]["displacement"], "rad")
        self.assertLess(result["metrics"]["energyResidual"], 1e-6)
        self.assertEqual(result["study"]["model"]["elements"][0]["parameters"]["gravity"], gravity)
        # The result runs again from its own study.
        again = self.run_study(result["study"])
        self.assertEqual(again["series"]["displacement"], result["series"]["displacement"])

    def test_an_invalid_study_is_refused_with_the_reason(self):
        from resonant_api import ApiError

        with self.assertRaises(ApiError) as raised:
            self.run_study({"kind": "nonlinear-transient", "model": {"type": "duffing", "mass": 0.0}, "duration": 1.0})
        self.assertIn("positive mass", raised.exception.message)
        with self.assertRaises(ApiError):
            self.run_study({"kind": "perpetual-motion"})

    def test_a_study_is_kept_in_the_project_and_a_result_has_views(self):
        from google.protobuf.json_format import MessageToDict
        from resonant_api import ApiError

        service = self.api.AdaptiveSystemsService
        catalog = MessageToDict(service.DescribeAdaptiveSystems().catalog)
        example = next(k["example"] for k in catalog["studyKinds"] if k["id"] == "nonlinear-frequency-sweep")
        # Reading rights do not store.
        with self.assertRaises(ApiError) as denied:
            service.SetAdaptiveStudy(study=dict(example, id="sweep-1"))
        self.assertIn("PERMISSION_DENIED", str(denied.exception))
        service = self.writer.AdaptiveSystemsService
        # The catalog's example runs as it is, and its result offers views built from its numbers.
        result = MessageToDict(service.RunAdaptiveStudy(study=example).result)
        views = {v["id"]: v for v in (MessageToDict(v) for v in service.GetAdaptiveViews(result=result).views)}
        up = next(c for c in views["response"]["curves"] if c["label"] == "sweep up")
        self.assertEqual(up["y"], result["curves"]["up"]["amplitude"])
        self.assertTrue(any(c["style"] == "dashed" and c["label"] == "branch (unstable)" for c in views["response"]["curves"]))
        with self.assertRaises(ApiError):
            service.GetAdaptiveViews(result={"kind": "nonlinear-frequency-sweep"})
        # Kept in the project, listed, replaced by id, deleted.
        with self.assertRaises(ApiError) as raised:
            service.SetAdaptiveStudy(study=example)
        self.assertIn("needs an id", raised.exception.message)
        stored = dict(example, id="sweep-1")
        service.SetAdaptiveStudy(study=stored)
        service.SetAdaptiveStudy(study=dict(stored, name="Renamed"))
        listed = [MessageToDict(s) for s in service.ListAdaptiveStudies().studies]
        self.assertEqual([(s["id"], s["name"]) for s in listed], [("sweep-1", "Renamed")])
        service.DeleteAdaptiveStudy(study_id="sweep-1")
        self.assertEqual(len(service.ListAdaptiveStudies().studies), 0)
        with self.assertRaises(ApiError):
            service.DeleteAdaptiveStudy(study_id="sweep-1")

    def test_mcp_offers_the_studies_for_reading(self):
        from resonant_api.mcp import TOOLS

        for tool in ("set_adaptive_study", "delete_adaptive_study"):
            self.assertEqual(TOOLS[tool].level, "modify")
            self.contract.method(TOOLS[tool].method)
        for tool in ("describe_adaptive_systems", "run_adaptive_study", "list_adaptive_studies", "get_adaptive_views"):
            self.assertEqual(TOOLS[tool].level, "read")
            self.contract.method(TOOLS[tool].method)


if __name__ == "__main__":
    unittest.main()
