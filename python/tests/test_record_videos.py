"""tools/demo/record_videos.py: every demonstration recorded, the application's check required, an index
written (REQ-CHAT-20261205-002, RES-DEMO-020)."""
import importlib.util
import json
import os
import stat
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TOOL = ROOT / "tools" / "demo" / "record_videos.py"
spec = importlib.util.spec_from_file_location("record_videos", TOOL)
rv = importlib.util.module_from_spec(spec)
spec.loader.exec_module(rv)

# A stand-in for the application: it writes the run folder a recording writes and prints what the
# application prints - the check of the video, or a failure - as RESONANT_FAKE says.
FAKE = r'''#!/usr/bin/env python3
import os, sys, time
args = sys.argv[1:]
demo = args[args.index("--run-demo") + 1]
out = args[args.index("--demo-output") + 1]
run = os.path.join(out, demo + "-20261206T000000Z")
os.makedirs(os.path.join(run, "frames"), exist_ok=True)
os.makedirs(os.path.join(run, "package"), exist_ok=True)
open(os.path.join(run, "frames", "frame-000000.png"), "wb").write(b"frame")
import json
def manifest(status, video):
    json.dump({"status": status, "finishedUtc": "2026-12-06T00:01:00Z", "applicationVersion": "0.1.0",
               "message": "" if status == "completed" else "the run exceeded its time budget of 600 s", "video": video},
              open(os.path.join(run, "run-manifest.json"), "w"))
if demo in os.environ.get("RESONANT_FAKE_FAIL", "").split(","):
    manifest("failed", {"status": "not written"})
    print("2026-12-06 00:00:00.000 [error] demo: the run exceeded its time budget")
    print("demo: failed (the run exceeded its time budget of 600 s); manifest " + run + "/run-manifest.json")
    sys.exit(1)
open(os.path.join(run, demo + ".mp4"), "wb").write(b"video of " + demo.encode())
manifest("completed", {"file": demo + ".mp4", "validated": {"ok": True, "by": "ffprobe", "codec": "h264", "size": [1920, 1080],
                                                          "fps": 30.0, "seconds": 49.6, "audio": "aac"}})
print("video checked: h264 1920 x 1080, 30 fps, 49.60 s, sound aac")
'''


class RecordVideos(unittest.TestCase):
    def test_the_catalog_is_every_bundled_demonstration(self):
        demos = rv.catalog()
        ids = [d["id"] for d in demos]
        self.assertEqual(len(ids), len(list((ROOT / "demos" / "profiles").glob("*.json"))))
        self.assertGreaterEqual(len(ids), 23)
        self.assertEqual(ids, sorted(ids))
        self.assertIn("demo-i-electric-bell", ids)
        self.assertTrue(all(d["name"] for d in demos))

    def test_displays_another_server_holds_are_skipped(self):
        held = {300, 301, 303}
        self.assertEqual(rv.free_displays(3, 300, taken=lambda n: n in held), [302, 304, 305])
        with self.assertRaises(RuntimeError):
            rv.free_displays(2, 300, taken=lambda n: True)

    def test_the_command_records_with_the_profile_and_the_package(self):
        cmd = rv.command("/x/resonant", "demo-c-passive-focusing", Path("/out"), "standard", 307, nice=10)
        self.assertEqual(cmd[:3], ["xvfb-run", "-n", "307"])
        self.assertEqual(cmd[5:8], ["nice", "-n", "10"])
        for part in (["--run-demo", "demo-c-passive-focusing"], ["--recording-profile", "standard"], ["--demo-output", "/out/runs"]):
            i = cmd.index(part[0])
            self.assertEqual(cmd[i:i + 2], part)
        self.assertIn("--demo-video", cmd)
        self.assertIn("--demo-package", cmd)
        self.assertEqual(rv.command("/x/resonant", "d", Path("/out"), "preview", None)[0], "/x/resonant")

    def test_only_the_applications_check_counts_as_recorded(self):
        ok = rv.outcome("recording: frame 10 of 20\nvideo checked: h264 1920 x 1080, 30 fps, 198.97 s, sound aac\n")
        self.assertEqual(ok["status"], "recorded")
        self.assertAlmostEqual(ok["seconds"], 198.97)
        failed = rv.outcome("x [error] demo: the run exceeded its time budget\nvideo: not written - the run did not complete (failed)\n")
        self.assertEqual(failed["status"], "failed")
        self.assertIn("not written", failed["reason"])
        self.assertEqual(rv.outcome("")["status"], "failed")
        # An exit code of 0 alone is not a recording: no check, no video.
        self.assertEqual(rv.outcome("finished\n")["status"], "failed")

    def test_a_run_records_keeps_the_video_removes_the_frames_and_writes_the_index(self):
        with tempfile.TemporaryDirectory(prefix="record videos ") as tmp:
            fake = Path(tmp) / "resonant"
            fake.write_text(FAKE)
            fake.chmod(fake.stat().st_mode | stat.S_IXUSR)
            out = Path(tmp) / "videos"
            env = dict(os.environ, RESONANT_FAKE_FAIL="demo-l-experiment-to-model")
            only = "demo-c-passive-focusing,demo-l-experiment-to-model"
            r = subprocess.run([sys.executable, str(TOOL), "--resonant", str(fake), "--output", str(out), "--only", only,
                                "--display", "current", "--nice", "0"], capture_output=True, text=True, env=env, timeout=120)
            self.assertEqual(r.returncode, 1, r.stdout + r.stderr)  # one failed
            index = json.loads((out / "index.json").read_text())["videos"]
            rows = {row["id"]: row for row in index}
            self.assertEqual(len(index), len(rv.catalog()))
            c = rows["demo-c-passive-focusing"]
            self.assertEqual(c["status"], "recorded")
            self.assertEqual(c["seconds"], 49.6)
            run = out / c["run"]
            self.assertTrue((out / c["video"]).is_file())
            self.assertFalse((run / "frames").exists(), "the frames of a checked recording are removed")
            self.assertEqual(c["sha256"], rv.sha256(out / c["video"]))
            self.assertEqual(c["package"], c["run"] + "/package")
            failed = rows["demo-l-experiment-to-model"]
            self.assertEqual(failed["status"], "failed")
            self.assertIn("time budget", failed["reason"])
            self.assertTrue((out / failed["run"] / "frames").is_dir(), "a failed run keeps its frames")
            self.assertEqual(rows["demo-a-overview"]["status"], "not recorded")
            text = (out / "INDEX.md").read_text()
            self.assertIn("1 of %d recorded" % len(index), text)
            self.assertIn("| C. Passive acoustic focusing | recorded | 49.6 s |", text)
            # Recording one more keeps the earlier rows.
            env["RESONANT_FAKE_FAIL"] = ""
            r = subprocess.run([sys.executable, str(TOOL), "--resonant", str(fake), "--output", str(out), "--only", "demo-l-experiment-to-model",
                                "--display", "current", "--nice", "0"], capture_output=True, text=True, env=env, timeout=120)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            rows = {row["id"]: row for row in json.loads((out / "index.json").read_text())["videos"]}
            self.assertEqual(rows["demo-c-passive-focusing"]["status"], "recorded")
            self.assertEqual(rows["demo-l-experiment-to-model"]["status"], "recorded")
            # The index again from the run folders alone: the manifests' checks give the same rows.
            (out / "index.json").unlink()
            r = subprocess.run([sys.executable, str(TOOL), "--reindex", "--output", str(out)], capture_output=True, text=True, timeout=120)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            again = {row["id"]: row for row in json.loads((out / "index.json").read_text())["videos"]}
            for demo in ("demo-c-passive-focusing", "demo-l-experiment-to-model"):
                self.assertEqual(again[demo]["status"], "recorded")
                self.assertEqual(again[demo]["sha256"], rows[demo]["sha256"])
                self.assertEqual(again[demo]["video"], rows[demo]["video"])
            self.assertEqual(again["demo-a-overview"]["status"], "not recorded")

    def test_reindex_takes_the_newest_checked_run_and_names_a_failure(self):
        with tempfile.TemporaryDirectory(prefix="record videos ") as tmp:
            out = Path(tmp)
            def run(stamp, status, ok):
                folder = out / "runs" / f"demo-w-vibrational-matter-fabricator-{stamp}"
                folder.mkdir(parents=True)
                video = {"status": "not written"}
                if ok:
                    (folder / "demo-w-vibrational-matter-fabricator.mp4").write_bytes(stamp.encode())
                    video = {"file": "demo-w-vibrational-matter-fabricator.mp4",
                             "validated": {"ok": True, "codec": "h264", "size": [1920, 1080], "fps": 30.0, "seconds": 300.0, "audio": "aac"}}
                (folder / "run-manifest.json").write_text(json.dumps({"status": status, "message": "the run exceeded its time budget of 900 s",
                                                                       "finishedUtc": stamp, "video": video}))
            run("20261206T035005Z", "failed", False)
            rows = rv.from_runs(out, rv.catalog())
            self.assertEqual(rows["demo-w-vibrational-matter-fabricator"]["status"], "failed")
            self.assertIn("time budget", rows["demo-w-vibrational-matter-fabricator"]["reason"])
            run("20261206T060000Z", "completed", True)
            run("20261206T070000Z", "failed", False)  # a later failed take does not hide the checked one
            w = rv.from_runs(out, rv.catalog())["demo-w-vibrational-matter-fabricator"]
            self.assertEqual(w["status"], "recorded")
            self.assertEqual(w["run"], "runs/demo-w-vibrational-matter-fabricator-20261206T060000Z")
            self.assertEqual(w["seconds"], 300.0)
            self.assertNotIn("demo-a-overview", rv.from_runs(out, rv.catalog()))

    def test_an_unknown_demonstration_and_a_missing_application_are_refused(self):
        r = subprocess.run([sys.executable, str(TOOL), "--only", "demo-zz", "--plan"], capture_output=True, text=True, timeout=60)
        self.assertEqual(r.returncode, 2)
        self.assertIn("no such demonstration: demo-zz", r.stderr)
        r = subprocess.run([sys.executable, str(TOOL), "--resonant", "/no/such/resonant", "--only", "demo-a-overview", "--display", "current"],
                           capture_output=True, text=True, timeout=60)
        self.assertEqual(r.returncode, 2)
        self.assertIn("is not a built application", r.stderr)


if __name__ == "__main__":
    unittest.main()
