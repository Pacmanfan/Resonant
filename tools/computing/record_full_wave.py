#!/usr/bin/env python3
"""Records full-wave runs of a design kept in an example project (REQ-CHAT-20261128-152, RES-PHC-050).

The recorded file is the application's own result of RunPhysicalComputing for a "full-wave"
request: computed by the FDTD solver of a headless automation host, nothing edited. A request
that names it ("recorded") uses it on a machine without a CUDA device and says so; with a device,
the run is computed. Run this on a machine with a CUDA device after the design changes (a
recorded run of another revision of the design is refused).

    python3 tools/computing/record_full_wave.py --host <resonant_automation_host> \
        --project examples/computing/rapn-1.resonant --design rapn-1 --configuration A \
        --out examples/computing/data/rapn-1-full-wave-A.json [--request '{"cellSize": 0.002, ...}']

Without --request, the full-wave request of the design and configuration in a demonstration's
sequence is used: Demo R's (demos/sequences/demo-r-computing-with-waves.json) unless --sequence
names another, such as Demo T's PAPN-1 runs (REQ-CHAT-20261130-008):

    python3 tools/computing/record_full_wave.py --host <resonant_automation_host> \
        --project examples/computing/papn-1.resonant --design papn-1 --configuration open \
        --sequence demos/sequences/demo-t-programmable-physical-computer.json \
        --out examples/computing/data/papn-1-full-wave-open.json
"""
import argparse
import json
import pathlib
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "python"))


def demo_request(sequence, design, configuration):
    seq = json.loads((ROOT / sequence).read_text())
    for step in seq["steps"]:
        params = step.get("params", {})
        r = params.get("request", {})
        if r.get("kind") == "full-wave" and r.get("configuration") == configuration and params.get("design", design) == design:
            r = dict(r)
            r.pop("recorded", None)
            return r
    sys.exit(f"{sequence} has no full-wave request of design {design}, configuration {configuration}")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--host", required=True, help="the resonant automation host binary")
    ap.add_argument("--project", required=True)
    ap.add_argument("--design", required=True)
    ap.add_argument("--configuration", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--request", default="", help="JSON fields of the full-wave request (default: the sequence's)")
    ap.add_argument("--sequence", default="demos/sequences/demo-r-computing-with-waves.json",
                    help="the demonstration sequence whose full-wave request is recorded (default: Demo R's)")
    a = ap.parse_args()
    from google.protobuf.json_format import MessageToDict
    from resonant_api import connect, load_contract

    request = json.loads(a.request) if a.request else demo_request(a.sequence, a.design, a.configuration)
    request.update({"kind": "full-wave", "configuration": a.configuration, "designId": a.design, "backend": "cuda"})
    work = pathlib.Path(tempfile.mkdtemp(prefix="resonant-record-"))
    try:
        projects = work / "projects"
        projects.mkdir()
        shutil.copy(ROOT / a.project, projects / "project.resonant")
        host = subprocess.Popen([a.host, "--socket", str(work / "automation.sock"), "--project-dir", str(projects), "--allow-files"],
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        try:
            info = json.loads(host.stdout.readline())
            token = pathlib.Path(info["tokenFile"]).read_text().strip()
            api = connect(socket_path=info["socket"], token=token, client_name="record-full-wave", contract=load_contract(),
                          permissions=["read", "modify", "files", "execute"])
            api.ProjectService.OpenProject(file_name="project.resonant", discard_unsaved_changes=True)
            # A fine grid runs for minutes: as a job, waited for, then its kept result (RunPhysicalComputing's result
            # with the job's id and the project's revision).
            job = api.PhysicalComputingService.StartPhysicalComputingJob(spec=request).job
            finished = api.wait_for_job(job.job_id, timeout_seconds=7200)
            if finished.HasField("error") and finished.error.message:
                sys.exit("the run failed: " + finished.error.message)
            document = api.PhysicalComputingService.GetPhysicalComputingResult(result_id=finished.results[0].id).document
            result = MessageToDict(document)
            for kept in ("jobId", "projectRevision"):
                result.pop(kept, None)
            api.close()
        finally:
            host.terminate()
            host.wait(30)
            host.stdout.close()
            host.stderr.close()
    finally:
        shutil.rmtree(work, ignore_errors=True)
    inner = result["result"]
    if not str(inner.get("grid", {}).get("backend", "")).startswith("CUDA"):
        sys.exit("the run did not use a CUDA device; nothing written")
    out = ROOT / a.out
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(result, separators=(",", ":")) + "\n")
    print(f"wrote {a.out}: {out.stat().st_size} bytes, {inner['grid']['backend']}, {inner['grid']['elapsedSeconds']:.1f} s")


if __name__ == "__main__":
    main()
