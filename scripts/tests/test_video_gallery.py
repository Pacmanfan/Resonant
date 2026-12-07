"""The demonstration video gallery (tools/demo/video_gallery.py; REQ-CHAT-20261206-011, RES-DEMO-015).

From a small recording folder (index.json, one recorded run and one that failed) and a
profile per demonstration: the local page plays the run's own MP4 with its package
thumbnail; the published page (--site) plays the video from the release URL and carries
the thumbnail and the subtitles, SubRip and WebVTT (times with full stops), in its own
folder; a demonstration that was not recorded is shown as such. A LumaForge Demo Studio
demonstration has no profile: its card comes from its definition (REQ-CHAT-20261207-003,
RES-LUMA-040).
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

    def add_lumaforge(self):
        """A recorded LumaForge demonstration: a definition (no profile) and a run without package files."""
        demo = self.repo / "examples" / "lumaforge-demos" / "rainbow-signature"
        demo.mkdir(parents=True)
        (demo / "demo.json").write_text(json.dumps({
            "id": "rainbow-signature", "letter": "A", "title": "Rainbow Signature",
            "objective": "White light split into colours by a grating.",
            "explanation": "A grating is a surface whose height repeats.",
            "limitations": ["Scalar thin-element model."]}))
        run = "runs/lumaforge-a-rainbow-signature-20261207T170000Z"
        (self.dist / run / "package").mkdir(parents=True)
        (self.dist / run / "narration.srt").write_text(SRT)
        (self.dist / run / "package" / "thumbnail.png").write_bytes(b"\x89PNG\r\n\x1a\n")
        (self.dist / run / "lumaforge-a-rainbow-signature.mp4").write_bytes(b"\0" * 64)
        index = json.loads((self.dist / "index.json").read_text())
        # Before the others in the index: the page puts LumaForge's after Resonant's.
        index["videos"].insert(0, {
            "id": "lumaforge-a-rainbow-signature", "name": "LumaForge A. Rainbow Signature", "status": "recorded",
            "run": run, "video": f"{run}/lumaforge-a-rainbow-signature.mp4", "seconds": 121.0, "bytes": 5200000,
            "recordedAt": "2026-12-07T17:02:00Z", "sha256": "0123456789abcdef" + "0" * 48})
        (self.dist / "index.json").write_text(json.dumps(index))

    def test_a_lumaforge_demonstration_has_a_card_from_its_definition(self):
        self.add_lumaforge()
        out = self.run_tool()
        self.assertIn("3 demonstrations, 2 recorded", out)
        page = (self.dist / "index.html").read_text()
        self.assertIn('id="lumaforge-a-rainbow-signature"', page)
        self.assertIn("White light split into colours by a grating.", page)
        self.assertIn("Scalar thin-element model.", page)
        self.assertIn('<span class="letter">LA</span>', page)
        self.assertIn(">Rainbow Signature</a></h2>", page)
        self.assertIn("Diffractive optics", page)
        self.assertIn("recorded by LumaForge from its Demo Studio", page)
        # It has a run record, not the package files of a Resonant recording, and no empty "For" line.
        self.assertIn("runs/lumaforge-a-rainbow-signature-20261207T170000Z/run-manifest.json", page)
        self.assertNotIn("lumaforge-a-rainbow-signature-20261207T170000Z/package/results.md", page)
        self.assertEqual(page.count('<p class="aud">'), 1)
        self.assertLess(page.index('id="demo-a-overview"'), page.index('id="lumaforge-a-rainbow-signature"'))

    def test_a_published_lumaforge_card_links_its_definition(self):
        self.add_lumaforge()
        site = pathlib.Path(self.tmp.name) / "site"
        base = "https://github.com/example/Resonant/releases/download/demo-videos-test"
        self.run_tool("--site", str(site), "--video-base", base, "--repo-url", "https://github.com/example/Resonant")
        page = (site / "index.html").read_text()
        self.assertIn(f"{base}/lumaforge-a-rainbow-signature.mp4", page)
        self.assertIn("https://github.com/example/Resonant/blob/master/examples/lumaforge-demos/rainbow-signature/demo.json", page)
        self.assertIn("https://github.com/example/Resonant/blob/master/demos/profiles/demo-a-overview.json", page)
        self.assertTrue((site / "thumbs" / "lumaforge-a-rainbow-signature.png").is_file())
        self.assertTrue((site / "subtitles" / "lumaforge-a-rainbow-signature.vtt").is_file())


if __name__ == "__main__":
    unittest.main()
