"""The video recorder's choice of X displays (tools/demo/record_videos.py, REQ-CHAT-20261206-011).

A long recording shares the machine with test runs that start and stop their own X servers. The
recorder chooses a free display when each recording starts and, if the X server still fails to start,
records again on another one.
"""
import importlib.util
import json
import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

REPO = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("record_videos", REPO / "tools" / "demo" / "record_videos.py")
record_videos = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(record_videos)


class Displays(unittest.TestCase):
    def test_free_displays_skip_the_taken_ones(self):
        self.assertEqual(record_videos.free_displays(3, first=300, taken=lambda n: n in (300, 302)), [301, 303, 304])

    def test_a_recording_whose_x_server_did_not_start_is_recorded_again_on_another_display(self):
        out = Path(tempfile.mkdtemp(prefix="record-videos-test-", dir=REPO / "tmp" if (REPO / "tmp").is_dir() else None))
        self.addCleanup(lambda: shutil.rmtree(out, ignore_errors=True))
        demo = record_videos.catalog()[0]
        used, taken = [], {300}

        def fake_record(resonant, d, output, profile, display, keep_frames, nice=0):
            used.append(display)
            (output / "logs").mkdir(parents=True, exist_ok=True)
            first = len(used) == 1
            (output / "logs" / f"{d['id']}.log").write_text("xvfb-run: error: Xvfb failed to start\n" if first else "video checked\n")
            taken.add(display)  # another program takes the number meanwhile
            return {"id": d["id"], "name": d["name"], "status": "failed" if first else "recorded", "recordedAt": "now",
                    "wallSeconds": 0.0, "reason": "no video was checked (see the log)" if first else ""}

        with mock.patch.object(record_videos, "record", fake_record), \
                mock.patch.object(record_videos, "display_taken", lambda n: n in taken), \
                mock.patch.object(record_videos.time, "sleep", lambda s: None), \
                mock.patch.object(sys, "argv", ["record_videos.py", "--resonant", sys.executable, "--output", str(out),
                                                "--only", demo["id"], "--jobs", "1"]):
            rc = record_videos.main()
        self.assertEqual(rc, 0)
        self.assertEqual(len(used), 2)
        self.assertNotIn(300, used)            # held by another X server from the start
        self.assertNotEqual(used[0], used[1])  # the second attempt is on another display
        index = json.loads((out / "index.json").read_text())["videos"]
        self.assertEqual(next(r for r in index if r["id"] == demo["id"])["status"], "recorded")


if __name__ == "__main__":
    unittest.main()
