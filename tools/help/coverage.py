#!/usr/bin/env python3
"""Documentation coverage report (REQ-CHAT-20261126-010, RES-HELP-012):
for every major user-facing feature, its help topic and that topic's status,
screenshots, example projects, demonstrations and Python API, checked against
the files. Writes docs/help/DOCUMENTATION_COVERAGE.md.

    python3 tools/help/coverage.py [--help-dir build/debug/help] [--check]

--check fails when the report is out of date or a referenced topic, example,
demonstration or Python module does not exist, when a bundled demonstration is
missing from the Demo Studio topic's list of demonstrations (or its row links
to a page that does not exist, or hides that it is partial), and when a
capability of the demonstration coverage registry (demos/coverage.json) names
no help topic or one the help does not have (RES-HELP-012).
"""
import argparse
import json
import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "docs", "help", "DOCUMENTATION_COVERAGE.md")
DEMO_STUDIO_PAGE = os.path.join(ROOT, "help", "src", "ui", "demo-studio.md")

# feature, help topic, example projects (relative to examples/), demonstrations, Python API
FEATURES = [
    ("Projects, scene and selection", "concepts.scene", ["foundation/primitives.resonant"], ["demo-a-overview"], "resonant.project, resonant.scene"),
    ("Geometry", "concepts.geometry", ["foundation/primitives.resonant"], [], "resonant.geometry, resonant.scene.add_geometry"),
    ("Materials", "concepts.materials", ["foundation/primitives.resonant"], ["demo-c-passive-focusing"], "resonant.materials"),
    ("Acoustic arrays", "acoustics.arrays", ["acoustics/b-linear-array.resonant", "acoustics/c-focused-planar-array.resonant"], ["demo-b-acoustic-focusing"], "resonant.scene.add_array"),
    ("Acoustic focusing", "acoustics.focusing", ["acoustics/c-focused-planar-array.resonant"], ["demo-b-acoustic-focusing", "demo-h-python-automation"], "resonant.acoustics.focus"),
    ("Acoustic field simulation and analysis", "acoustics.field-analysis", ["acoustics/a-two-source-interference.resonant"], ["demo-a-overview", "demo-b-acoustic-focusing"], "resonant.acoustics.field, resonant.analysis"),
    ("Reflectors", "acoustics.reflectors", ["manipulators/a-parabolic-reflector.resonant", "manipulators/b-elliptical-reflector.resonant"], ["demo-c-passive-focusing"], "resonant.scene.add_reflector"),
    ("Acoustic lenses", "acoustics.lenses", ["manipulators/c-acoustic-lens.resonant"], ["demo-j-energy-focusing-metamaterial"], "-"),
    ("Acoustic waveguides and cavities", "acoustics.waveguides", ["advanced_acoustics/e-resonant-cavity.resonant"], ["demo-r-computing-with-waves"], "-"),
    ("Acoustic full-wave (FDTD)", "acoustics.fdtd", ["advanced_acoustics/b-reflection.resonant", "advanced_acoustics/f-passive-focusing.resonant"], [], "resonant.simulation.fdtd"),
    ("Mechanical modal analysis", "mechanics.modal", ["mechanics/a-vibrating-beam.resonant", "mechanics/b-vibrating-plate.resonant"], ["demo-d-mechanical-resonance"], "resonant.mechanics.modal"),
    ("Mechanical forced response", "mechanics.forced-response", ["mechanics/c-forced-resonance.resonant"], ["demo-d-mechanical-resonance"], "resonant.mechanics.harmonic"),
    ("Mechanical waves and transients", "mechanics.waves", ["mechanics/d-transient-vibration.resonant", "mechanics/e-wave-propagation.resonant"], ["demo-n-resonant-pendulum"], "-"),
    ("Antennas", "em.antennas", ["electromagnetics/a-half-wave-dipole.resonant", "electromagnetics/b-quarter-wave-monopole.resonant"], ["demo-e-rf-antennas"], "resonant.electromagnetics.antenna"),
    ("Radiation patterns", "em.patterns", ["electromagnetics/a-half-wave-dipole.resonant"], ["demo-e-rf-antennas"], "resonant.electromagnetics.pattern"),
    ("Antenna arrays and beamforming", "em.beamforming", ["electromagnetics/c-linear-array.resonant", "electromagnetics/d-phased-array-steering.resonant"], ["demo-e-rf-antennas"], "resonant.electromagnetics.steer, taper"),
    ("Transmission lines and waveguides", "em.transmission-lines", ["electromagnetics/f-rectangular-waveguide.resonant"], [], "-"),
    ("Electromagnetic full-wave (Yee)", "em.solvers", ["electromagnetics/g-full-wave-scattering.resonant"], [], "-"),
    ("Optimization Studio", "opt.studio", ["optimization/a-acoustic-focal-array.resonant", "optimization/f-sidelobe-reduction.resonant"], ["demo-f-inverse-design"], "resonant.optimization"),
    ("Functional structures", "opt.functional-structures", ["functional/a-microwave-cavity.resonant", "functional/c-acoustic-horn.resonant"], [],
     "resonant_api (FunctionalStructureService)"),
    ("Resonance engineering", "opt.functional-structures", ["resonance/a-helmholtz-resonator.resonant", "resonance/b-coupled-cantilevers.resonant"],
     ["demo-i-electric-bell", "demo-p-adaptive-resonator"],
     "resonant_api (FunctionalStructureService, ResonanceService)"),
    ("Metamaterials and effective properties", "opt.metamaterials", ["metamaterials/a-mass-in-mass-lattice.resonant", "metamaterials/e-layered-thermal.resonant",
                                                                     "metamaterials/f-energy-focusing-lens.resonant"], ["demo-j-energy-focusing-metamaterial"],
     "resonant_api (FunctionalStructureService.CreateEffectiveMaterial)"),
    ("Multiscale materials and lineage", "concepts.multiscale", ["multiscale/a-crystalline-argon.resonant", "multiscale/c-porous-composite.resonant"], [],
     "resonant_api (MultiscaleService)"),
    ("Energy, momentum and force accounting", "concepts.accounting", ["accounting/d-coupled-resonators.resonant", "accounting/e-microwave-absorption.resonant"], ["demo-m-energy-ledger"],
     "resonant_api (AccountingService)"),
    ("Functionally architected matter", "concepts.architected-matter", ["matter/b-energy-converter.resonant", "matter/c-thermal-barrier.resonant",
                                                                     "matter/k-architected-panel.resonant"], ["demo-k-architected-matter"],
     "resonant_api (MatterService)"),
    ("The Matter Fabricator Studio", "ui.matter-fabricator-studio", ["fabricator/vma-1.resonant", "fabricator/studio.resonant"],
     ["demo-w-vibrational-matter-fabricator"], "resonant_api (MatterFabricatorService)"),
    ("Experimental laboratory", "exp.laboratory", ["laboratory/a-resonator-frf.resonant", "laboratory/c-thermal-slab.resonant"],
     ["demo-l-experiment-to-model", "demo-g-experimental-correlation", "demo-k-architected-matter"], "resonant_api (LaboratoryService)"),
    ("Dynamic material state", "concepts.material-state", ["materialstate/c-plastic-bar.resonant", "materialstate/d-damage-resonance.resonant"], [],
     "resonant_api (MaterialStateService)"),
    ("Topology optimization", "opt.topology", [], [], "-"),
    ("Experiments and acquisition", "exp.acquisition", ["experiments/acoustic_experiments.resonant", "experiments/mechanical_experiments.resonant"], [], "resonant.experiments"),
    ("Measurement correlation", "exp.correlation", ["experiments/rf_experiments.resonant"], ["demo-g-experimental-correlation"], "resonant.measurements.compare"),
    ("Output safety", "exp.safety", ["experiments/acoustic_experiments.resonant"], [], "-"),
    ("Python API", "py.api", [], ["demo-h-python-automation"], "resonant (reference: ref.api)"),
    ("Python console", "py.console", [], ["demo-h-python-automation"], "resonant.app"),
    ("Script editor", "py.editor", [], [], "python/examples, python/templates"),
    ("Workflow automation", "py.workflows", [], [], "resonant.automation"),
    ("Plugins", "py.plugins", [], [], "resonant.plugins"),
    ("Help", "ui.help-window", [], ["demo-a-overview"], "-"),
    ("Demo Studio and presenter mode", "ui.demo-studio", [], ["demo-a-overview"], "-"),
    ("Adaptive resonant systems", "concepts.adaptive-systems", ["adaptive/ars-1.resonant", "mechanics/i-resonant-pendulum.resonant"],
     ["demo-p-adaptive-resonator", "demo-n-resonant-pendulum"],
     "resonant_api (AdaptiveSystemsService)"),
    ("Physical computing", "concepts.physical-computing", ["computing/rapn-1.resonant", "computing/papn-1.resonant", "computing/programmable-resonator.resonant", "computing/programmable-cavities.resonant"], ["demo-r-computing-with-waves", "demo-t-programmable-physical-computer"], "resonant_api (PhysicalComputingService)"),
    ("Programmable structures", "concepts.programmable-structures", ["programmable/waveguide-router.resonant", "programmable/pws-1.resonant"],
     ["demo-q-matter-that-reconfigures"], "resonant_api (ProgrammableStructureService)"),
    ("Distributed physical systems", "concepts.distributed-systems", ["distributed/cooperative-focusing.resonant", "distributed/can-1.resonant"], ["demo-u-cooperative-physical-network"],
     "resonant_api (DistributedSystemService)"),
    ("Field-programmable materials", "concepts.field-programmable-materials", ["fpcm/programmable-plate.resonant", "fpcm/epewl-1.resonant"], ["demo-s-material-that-changes-its-mind"],
     "resonant_api (FieldProgrammableMaterialService)"),
    ("Coupled physics (the coupled energy-matter engine)", "concepts.coupled-physics", ["multiphysics/a-microwave-heated-slab.resonant"],
     ["demo-l-experiment-to-model"], "resonant_api (MultiphysicsService)"),
    ("Computational optics (Sculpting Light)", "concepts.computational-optics",
     ["optics/" + n + ".json" for n in ("a-refractive-typography", "b-grayscale-caustics", "c-reflective-caustics", "d-angular-multiplexing",
                                        "e-chromatic-caustics", "f-focal-patterns", "g-volumetric-caustics", "h-beam-shaping")],
     ["demo-optics-" + n for n in ("a-refractive-typography", "b-grayscale-caustics", "c-reflective-caustics", "d-angular-multiplexing",
                                   "e-chromatic-caustics", "f-focal-patterns", "g-volumetric-caustics", "h-beam-shaping")],
     "resonant_api (OpticsService)"),
    ("The Living Wave Engine", "acoustics.living-wave-engine", ["living_wave_engine/lwe-1.resonant"], ["demo-v-living-wave-engine"], "-"),
    ("The Electric Bell and energy conversion chains", "ui.electric-bell-panel", ["conversion/electric-bell.resonant"], ["demo-i-electric-bell"],
     "resonant_api (ElectricBellService)"),
    ("The resonant energy harvester", "ui.energy-harvester-panel", ["conversion/energy-harvester.resonant"], ["demo-o-energy-harvester"],
     "resonant_api (EnergyHarvesterService)"),
    ("The visualization workspace and layers", "ui.visualization-workspace", ["visualization/linear-array-layers.vis.json"],
     ["demo-b-acoustic-focusing", "demo-j-energy-focusing-metamaterial"], "-"),
]


def demo_letter(demo_id):
    """A demonstration's short name: "B" for demo-b-acoustic-focusing, "Optics A" for
    demo-optics-a-refractive-typography (a series: Sculpting Light)."""
    parts = demo_id.split("-")
    if len(parts) > 2 and parts[1] == "optics" and len(parts[2]) == 1:
        return "Optics " + parts[2].upper()
    return parts[1].upper()


def demo_studio_problems(demos, text=None):
    """Every bundled demonstration is a row of the Demo Studio topic's list:
    its full name first (with "(partial)" when it is partial) and a link to an
    existing page last. ``text`` stands in for the page's text (links are
    still resolved next to the page)."""
    problems = []
    if text is None:
        try:
            with open(DEMO_STUDIO_PAGE, encoding="utf-8") as f:
                text = f.read()
        except OSError:
            return ["the Demo Studio topic (help/src/ui/demo-studio.md) is missing"]
    rows = {}
    # A row is a lettered demonstration ("K. ...", "Optics A. ...") or one named in full (the flagship
    # presentation, "Sculpting Light: Eight Optical Experiments", REQ-CHAT-20261206-009).
    names = {d["name"] for d in demos.values()}
    for line in text.splitlines():
        cells = [c.strip() for c in line.strip().strip("|").split("|")] if line.startswith("| ") else []
        if len(cells) >= 3 and (re.match(r"^(?:Optics )?[A-Z]\. ", cells[0]) or cells[0].replace(" (partial)", "") in names):
            rows[cells[0].replace(" (partial)", "")] = (cells[0], cells[-1])
    for d in sorted(demos.values(), key=lambda p: p["id"]):
        row = rows.get(d["name"])
        if not row:
            problems.append(f"{d['id']}: not listed in the Demo Studio topic's list of demonstrations")
            continue
        if (d.get("status") == "partial") != row[0].endswith("(partial)"):
            problems.append(f"{d['id']}: the Demo Studio topic's list does not say whether it is partial as its profile does")
        link = re.search(r"\]\(([^)#]+)", row[1])
        if not link or not os.path.isfile(os.path.normpath(os.path.join(os.path.dirname(DEMO_STUDIO_PAGE), link.group(1)))):
            problems.append(f"{d['id']}: its row in the Demo Studio topic links to no existing page")
    return problems


def registry_problems(topic_ids, capabilities=None):
    """Every capability of the demonstration coverage registry names a help
    topic the help has. ``capabilities`` stands in for the registry's."""
    if capabilities is None:
        with open(os.path.join(ROOT, "demos", "coverage.json"), encoding="utf-8") as f:
            capabilities = json.load(f).get("capabilities", [])
    problems = []
    for c in capabilities:
        topic = c.get("helpTopic") or ""
        if not topic:
            problems.append(f"coverage registry: {c.get('id')} names no help topic")
        elif topic not in topic_ids:
            problems.append(f"coverage registry: {c.get('id')} names the help topic '{topic}', which does not exist")
    return problems


def generate(help_dir):
    with open(os.path.join(help_dir, "index.json"), encoding="utf-8") as f:
        index = json.load(f)
    topics = {t["id"]: t for t in index["topics"]}
    demos = {}
    for name in os.listdir(os.path.join(ROOT, "demos", "profiles")):
        with open(os.path.join(ROOT, "demos", "profiles", name), encoding="utf-8") as f:
            p = json.load(f)
            demos[p["id"]] = p
    problems = []
    rows = []
    covered = {"topic": 0, "screenshot": 0, "example": 0, "demo": 0, "python": 0}
    for feature, topic_id, examples, demo_ids, python in FEATURES:
        t = topics.get(topic_id)
        if not t:
            problems.append(f"{feature}: no help topic '{topic_id}'")
        for e in examples:
            if not os.path.exists(os.path.join(ROOT, "examples", e)):
                problems.append(f"{feature}: no example '{e}'")
        for d in demo_ids:
            if d not in demos:
                problems.append(f"{feature}: no demonstration '{d}'")
        for module in re.findall(r"resonant\.([a-z_]+)", python):
            if not os.path.exists(os.path.join(ROOT, "python", "resonant", module + ".py")):
                problems.append(f"{feature}: no Python module 'resonant.{module}'")
        shots = t["screenshots"] if t else []
        status = t["status"] if t else "missing"
        demo_text = ", ".join(f"{demo_letter(d)}{' (partial)' if demos.get(d, {}).get('status') == 'partial' else ''}" for d in demo_ids) or "-"
        rows.append(f"| {feature} | `{topic_id}` | {status} | {', '.join(shots) or '-'} | {', '.join(examples) or '-'} | {demo_text} | {python} |")
        covered["topic"] += bool(t)
        covered["screenshot"] += bool(shots)
        covered["example"] += bool(examples)
        covered["demo"] += bool(demo_ids)
        covered["python"] += python != "-"
    problems += demo_studio_problems(demos)
    problems += registry_problems(set(topics))
    n = len(FEATURES)
    limitations = [t for t in index["topics"] if t["status"] != "available"]
    no_shot = [f for f, t, _e, _d, _p in FEATURES if not (topics.get(t) or {}).get("screenshots")]
    no_demo = [f for f, _t, _e, d, _p in FEATURES if not d]
    lines = [
        "# Documentation coverage",
        "",
        "Generated by `tools/help/coverage.py` from the built help (`index.json`), the",
        "screenshot manifest, `demos/profiles/` and the Python package; `python/tests`",
        "fails when this report is out of date. A major user-facing feature is not complete",
        "without a help topic (RES-HELP-012).",
        "",
        f"**{n} features.** Help topic: {covered['topic']}/{n}. Illustrated with a screenshot: {covered['screenshot']}/{n}. "
        f"Example project: {covered['example']}/{n}. Demonstration: {covered['demo']}/{n}. Python API: {covered['python']}/{n}.",
        f"Help: {len(index['topics'])} topics in {len(index['categories'])} categories.",
        "",
        "| Feature | Help topic | Status | Screenshots | Example projects | Demos | Python API |",
        "|---|---|---|---|---|---|---|",
    ] + rows + [
        "",
        "## Topics that are not fully available",
        "",
        "Their pages say what exists and what does not.",
        "",
        "| Topic | Status |",
        "|---|---|",
    ] + [f"| `{t['id']}` ({t['title']}) | {t['status']} |" for t in limitations] + [
        "",
        "## Gaps",
        "",
        f"Without a screenshot ({len(no_shot)}), documented in text and, where a demonstration exists,",
        "shown by it: " + (", ".join(no_shot) or "none") + ".",
        "",
        f"Without a demonstration ({len(no_demo)}): " + (", ".join(no_demo) or "none") + ". Live acquisition",
        "is never demonstrated: every bundled experiment drives outputs, which a demonstration never",
        "authorizes.",
        "",
    ]
    return "\n".join(lines), problems


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--help-dir", default=os.environ.get("RESONANT_HELP_DIR", os.path.join(ROOT, "build", "debug", "help")))
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()
    text, problems = generate(args.help_dir)
    for p in problems:
        print("coverage:", p, file=sys.stderr)
    if args.check:
        current = open(OUT, encoding="utf-8").read() if os.path.exists(OUT) else ""
        if current != text:
            print("docs/help/DOCUMENTATION_COVERAGE.md is out of date: run tools/help/coverage.py", file=sys.stderr)
            return 1
        return 1 if problems else 0
    with open(OUT, "w", encoding="utf-8") as f:
        f.write(text)
    print("wrote", os.path.relpath(OUT, ROOT), f"({len(problems)} problems)")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
