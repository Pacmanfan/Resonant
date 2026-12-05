#!/usr/bin/env python3
"""Benchmarks of Demo Studio's demonstrations (REQ-CHAT-20261128-056, RES-DEMO-020).

Runs the application's demonstrations in the configurations below, each once, under a virtual
display when there is no display, and reads what each run recorded about itself (its run manifest:
the steps' durations, the recording's diagnostics, the encoder's time) together with the peak
memory of the process (its maximum resident set size, from the operating system). Prints a
Markdown report with the machine it ran on; nothing here judges a number - the measurements are
what this machine did once, and differ from machine to machine and run to run.

    python3 tools/demo/benchmark_demonstrations.py --resonant build/debug/src/main/resonant \\
        --output tmp/benchmarks [--only unattended,layers] > report.md

Configurations:
  interactive  the step-to-step response a presenter waits for after Next (each step's duration),
               from an unattended run of demonstration B
  unattended   demonstration D run unattended from a clean state, start to end
  layers       demonstration B (field layers, wavefronts, a comparison) recorded at 10 frames per
               second on the frame clock: drawing time per frame with several visualization layers
  high-res     demonstration D recorded with the high-resolution profile (3840 x 2160), at 5 frames per second
               and the encoder's veryfast effort
  long         demonstration N recorded with the preview profile (its narrated length)
"""
from __future__ import annotations

import argparse
import json
import os
import platform
import shutil
import statistics
import subprocess
import sys
import time
from pathlib import Path

CONFIGURATIONS = {
    "interactive": {"demo": "demo-b-acoustic-focusing", "args": []},
    "unattended": {"demo": "demo-d-mechanical-resonance", "args": []},
    "layers": {"demo": "demo-b-acoustic-focusing", "args": ["--demo-frames", "10", "--demo-clock", "frames"]},
    # 4K on the frame clock; at 5 frames per second and the encoder's "veryfast" effort, so one run stays within minutes.
    "high-res": {"demo": "demo-d-mechanical-resonance",
                 "args": ["--demo-video", "--recording-profile", "high-resolution", "--demo-frames", "5", "--demo-preset", "veryfast", "--demo-voice", "off"]},
    "long": {"demo": "demo-n-resonant-pendulum", "args": ["--demo-video", "--recording-profile", "preview", "--demo-voice", "off"]},
}


def machine() -> dict:
    """The machine the benchmarks ran on, from the operating system."""
    cpu = "unknown"
    try:
        for line in Path("/proc/cpuinfo").read_text().splitlines():
            if line.startswith("model name"):
                cpu = line.split(":", 1)[1].strip()
                break
    except OSError:
        pass
    memory_gb = 0.0
    try:
        for line in Path("/proc/meminfo").read_text().splitlines():
            if line.startswith("MemTotal:"):
                memory_gb = int(line.split()[1]) / 1024.0 / 1024.0
    except OSError:
        pass
    load = os.getloadavg()[0] if hasattr(os, "getloadavg") else 0.0
    return {"cpu": cpu, "cores": os.cpu_count(), "memoryGB": round(memory_gb, 1), "system": f"{platform.system()} {platform.release()}",
            "python": platform.python_version(), "loadAtStart": round(load, 1)}


def run(resonant: str, config: str, output: Path) -> dict:
    spec = CONFIGURATIONS[config]
    folder = output / config
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    command = [resonant, "--run-demo", spec["demo"], "--demo-output", str(folder), *spec["args"]]
    if not os.environ.get("DISPLAY") and shutil.which("xvfb-run"):
        command = ["xvfb-run", "-a", "-s", "-screen 0 1600x1000x24", *command]
    start = time.monotonic()
    process = subprocess.Popen(command, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    _, status, usage = os.wait4(process.pid, 0)
    wall = time.monotonic() - start
    manifests = sorted(folder.glob("*/run-manifest.json"))
    result = {"configuration": config, "demonstration": spec["demo"], "exit": os.waitstatus_to_exitcode(status), "wallSeconds": round(wall, 1),
              "peakMemoryMB": round(usage.ru_maxrss / 1024.0, 0)}
    if not manifests:
        result["problem"] = "no run manifest was written"
        return result
    m = json.loads(manifests[-1].read_text())
    result["status"] = m.get("status")
    steps = [s.get("seconds", 0.0) for s in m.get("steps", [])]
    if steps:
        result["stepSecondsMedian"] = round(statistics.median(steps), 3)
        result["stepSecondsMax"] = round(max(steps), 2)
        result["slowestStep"] = max(m["steps"], key=lambda s: s.get("seconds", 0.0)).get("id")
    diagnostics = m.get("recording", {}).get("diagnostics", {})
    if diagnostics.get("frames"):
        result["frames"] = diagnostics["frames"]
        result["renderMsMean"] = round(diagnostics.get("renderMillisecondsMean", 0.0), 1)
        result["renderMsMax"] = round(diagnostics.get("renderMillisecondsMax", 0.0), 1)
        mean = diagnostics.get("renderMillisecondsMean", 0.0)
        result["renderFramesPerSecond"] = round(1000.0 / mean, 1) if mean > 0 else None
        result["frameMB"] = round(diagnostics.get("frameBytes", 0) / 1e6, 1)
    video = m.get("video", {})
    if video.get("status") == "written":
        size = video.get("size", [0, 0])
        result["video"] = f"{size[0]} x {size[1]}, {video.get('fps')} fps, {round(video.get('seconds', 0.0), 1)} s"
        encode = diagnostics.get("encodeSeconds")
        if encode:
            result["encodeSeconds"] = round(encode, 1)
            result["encodeSpeed"] = round(video.get("seconds", 0.0) / encode, 2)  # seconds of video per second of encoding
        result["videoChecked"] = video.get("validated", {}).get("ok")
    elif video:
        result["video"] = "not written: " + str(video.get("reason", video.get("status")))
    return result


def report(host: dict, results: list[dict]) -> str:
    lines = ["# Demonstration benchmarks", "",
             f"Machine: {host['cpu']}, {host['cores']} logical cores, {host['memoryGB']} GB; {host['system']}; "
             f"load average {host['loadAtStart']} when the benchmarks began. Each configuration ran once.", "",
             "| Configuration | Demonstration | Status | Wall s | Peak memory MB | Step s (median / max, slowest) | Frames | Drawing ms (mean / max) | "
             "Frames drawn per s | Video | Encoding s (video s per s) |",
             "|---|---|---|---|---|---|---|---|---|---|---|"]
    for r in results:
        steps = f"{r.get('stepSecondsMedian', '-')} / {r.get('stepSecondsMax', '-')} ({r.get('slowestStep', '-')})"
        drawing = f"{r['renderMsMean']} / {r['renderMsMax']}" if "renderMsMean" in r else "-"
        encode = f"{r['encodeSeconds']} ({r['encodeSpeed']})" if "encodeSeconds" in r else "-"
        lines.append(f"| {r['configuration']} | {r['demonstration']} | {r.get('status', r.get('problem'))} | {r['wallSeconds']} | "
                     f"{r['peakMemoryMB']:.0f} | {steps} | {r.get('frames', '-')} | {drawing} | {r.get('renderFramesPerSecond', '-')} | "
                     f"{r.get('video', '-')} | {encode} |")
    return "\n".join(lines) + "\n"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--resonant", required=True, help="the application to run")
    parser.add_argument("--output", required=True, help="a folder for the runs (each configuration in its own)")
    parser.add_argument("--only", default="", help="comma-separated configurations (default: all)")
    parser.add_argument("--json", action="store_true", help="print the measurements as JSON instead of Markdown")
    args = parser.parse_args()
    chosen = [c for c in args.only.split(",") if c] or list(CONFIGURATIONS)
    unknown = [c for c in chosen if c not in CONFIGURATIONS]
    if unknown:
        parser.error("unknown configuration(s): " + ", ".join(unknown))
    host = machine()
    results = [run(args.resonant, c, Path(args.output)) for c in chosen]
    print(json.dumps({"machine": host, "results": results}, indent=1) if args.json else report(host, results))
    return 0 if all(r.get("exit") == 0 for r in results) else 1


if __name__ == "__main__":
    sys.exit(main())
