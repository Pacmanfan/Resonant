"""The demonstration video gallery (tools/demo/video_gallery.py; REQ-CHAT-20261206-011, RES-DEMO-015).

From a small recording folder (index.json, one recorded run and one that failed) and a
profile per demonstration: the local page plays the run's own MP4 with its package
thumbnail; the published page (--site) plays the video from the release URL and carries
the thumbnail and the subtitles, SubRip and WebVTT (times with full stops), in its own
folder; a demonstration that was not recorded is shown as such.
"""

import json
import pathlib
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
TOOL = ROOT / "tools" / "demo" / "video_gallery.py"
SRT = "1\n00:00:01,000 --> 00:00:03,500\nThe first line.\n\n2\n00:00:04,000 --> 00:00:06,250\nThe second line.\n"


class VideoGalleryTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(prefix="resonant-gallery-")
        base = pathlib.Path(self.tmp.name)
        self.repo, self.dist = base / "repo", base / "dist"
        (self.repo / "demos" / "profiles").mkdir(parents=True)
        for demo, desc in (("demo-a-overview", "An overview."), ("demo-b-acoustic-focusing", "Focusing.")):
            (self.repo / "demos" / "profiles" / f"{demo}.json").write_text(
                json.dumps({"domain": "acoustic", "description": desc, "audience": "everyone"}))
        run = "runs/demo-a-overview-20261206T181022Z"
        (self.dist / run / "package").mkdir(parents=True)
        (self.dist / run / "narration.srt").write_text(SRT)
        (self.dist / run / "package" / "thumbnail.png").write_bytes(b"\x89PNG\r\n\x1a\n")
        (self.dist / run / "demo-a-overview.mp4").write_bytes(b"\0" * 64)
        videos = [{"id": "demo-a-overview", "name": "A. Resonant overview", "status": "recorded", "run": run,
                   "video": f"{run}/demo-a-overview.mp4", "seconds": 86.4, "bytes": 6600000,
                   "recordedAt": "2026-12-06T18:23:12Z", "sha256": "98eefabf45e9c845" + "0" * 48},
                  {"id": "demo-b-acoustic-focusing", "name": "B. Acoustic focusing", "status": "failed"}]
        (self.dist / "index.json").write_text(json.dumps({"videos": videos}))

    def tearDown(self):
        self.tmp.cleanup()

    def run_tool(self, *extra):
        r = subprocess.run([sys.executable, str(TOOL), str(self.repo), str(self.dist), *extra],
                           capture_output=True, text=True, timeout=60)
        self.assertEqual(r.returncode, 0, r.stderr)
        return r.stdout

    def test_the_local_page_plays_the_runs_own_files(self):
        out = self.run_tool("--voice", "A synthesized voice")
        self.assertIn("2 demonstrations, 1 recorded", out)
        page = (self.dist / "index.html").read_text()
        self.assertIn("runs/demo-a-overview-20261206T181022Z/demo-a-overview.mp4", page)
        self.assertIn("runs/demo-a-overview-20261206T181022Z/package/thumbnail.png", page)
        self.assertIn("A synthesized voice", page)
        self.assertIn("An overview.", page)
        self.assertIn('class="card missing"', page)

    def test_the_published_page_plays_the_release_and_carries_its_subtitles(self):
        site = pathlib.Path(self.tmp.name) / "site"
        base = "https://github.com/example/Resonant/releases/download/demo-videos-test"
        self.run_tool("--site", str(site), "--video-base", base, "--repo-url", "https://github.com/example/Resonant")
        page = (site / "index.html").read_text()
        self.assertIn(f"{base}/demo-a-overview.mp4", page)
        self.assertNotIn("runs/demo-a-overview", page, "nothing of the local recording folder")
        self.assertIn('data-track="subtitles/demo-a-overview.vtt"', page)
        self.assertTrue((site / "thumbs" / "demo-a-overview.png").is_file())
        self.assertEqual((site / "subtitles" / "demo-a-overview.srt").read_text(), SRT)
        vtt = (site / "subtitles" / "demo-a-overview.vtt").read_text()
        self.assertTrue(vtt.startswith("WEBVTT\n\n"))
        self.assertIn("00:00:01.000 --> 00:00:03.500", vtt)
        self.assertNotIn("00:00:01,000", vtt)
        self.assertFalse((self.dist / "index.html").exists(), "the local page is not written")


if __name__ == "__main__":
    unittest.main()
