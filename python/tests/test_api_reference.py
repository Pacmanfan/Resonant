"""The help's API reference (help/src/reference/api.md) matches the package (RES-HELP-011)."""
import os
import subprocess
import sys
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))


class ApiReference(unittest.TestCase):
    def test_the_generated_reference_is_current(self):
        r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "help", "generate_api_reference.py"), "--check"],
                           capture_output=True, text=True, env=dict(os.environ))
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)


    def test_the_documentation_coverage_report_is_current(self):
        help_dir = os.environ.get("RESONANT_HELP_DIR", os.path.join(ROOT, "build", "debug", "help"))
        if not os.path.exists(os.path.join(help_dir, "index.json")):
            self.skipTest(f"the help is not built in {help_dir}")
        r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "help", "coverage.py"), "--check", "--help-dir", help_dir],
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)

    def test_the_coverage_check_finds_a_demonstration_the_help_does_not_list(self):
        # RES-HELP-012 as amended by REQ-CHAT-20261205-001: every bundled
        # demonstration is a row of the Demo Studio topic, linked to a page,
        # and every registry capability names a help topic the help has.
        import importlib.util
        import json
        spec = importlib.util.spec_from_file_location("coverage", os.path.join(ROOT, "tools", "help", "coverage.py"))
        coverage = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(coverage)
        demos = {}
        for name in os.listdir(os.path.join(ROOT, "demos", "profiles")):
            with open(os.path.join(ROOT, "demos", "profiles", name), encoding="utf-8") as f:
                profile = json.load(f)
                demos[profile["id"]] = profile
        self.assertEqual(len(demos), 32)
        self.assertEqual(coverage.demo_studio_problems(demos), [])
        with open(coverage.DEMO_STUDIO_PAGE, encoding="utf-8") as f:
            page = f.read()
        changed = "\n".join(l for l in page.splitlines() if not l.startswith("| W. ") and not l.startswith("| Sculpting Light: "))
        changed = changed.replace("(../acoustics/reflectors.md)", "(../acoustics/no-such-page.md)")
        changed = changed.replace("| G. Experimental correlation (partial) |", "| G. Experimental correlation |")
        self.assertEqual(coverage.demo_studio_problems(demos, changed), [
            "demo-c-passive-focusing: its row in the Demo Studio topic links to no existing page",
            "demo-g-experimental-correlation: the Demo Studio topic's list does not say whether it is partial as its profile does",
            "demo-optics-flagship: not listed in the Demo Studio topic's list of demonstrations",
            "demo-w-vibrational-matter-fabricator: not listed in the Demo Studio topic's list of demonstrations",
        ])
        self.assertEqual(coverage.registry_problems({"ui.demo-studio"}, [
            {"id": "named", "helpTopic": "ui.demo-studio"},
            {"id": "unnamed", "helpTopic": ""},
            {"id": "unknown", "helpTopic": "no.such-topic"},
        ]), ["coverage registry: unnamed names no help topic",
             "coverage registry: unknown names the help topic 'no.such-topic', which does not exist"])


if __name__ == "__main__":
    unittest.main()
