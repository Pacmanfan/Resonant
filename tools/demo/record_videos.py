#!/usr/bin/env python3
"""Record every bundled demonstration as a video (REQ-CHAT-20261205-002, RES-DEMO-020).

Runs each demonstration with a recording profile and its presentation package, several at a time,
each under its own virtual display, and keeps what a viewer needs: the video, the package and the
run manifest. The frames are removed once the application has checked the video (they are about
9 MB a second of picture). Writes an index of the recordings into the output folder.

    python3 tools/demo/record_videos.py --resonant build/debug/src/main/resonant \\
        --output dist/demo-videos [--jobs 3] [--only demo-a-overview,demo-i-electric-bell] \\
        [--profile standard] [--keep-frames] [--plan]

The catalog is Resonant's demonstrations (demos/profiles) followed by LumaForge's Demo Studio
demonstrations (examples/lumaforge-demos; REQ-CHAT-20261207-003, RES-LUMA-040), which LumaForge
records itself (--lumaforge <application>, `lumaforge --record-demo`): ids lumaforge-<letter>-<id>.

A demonstration counts as recorded only when its run log has the application's own check of the
video ("video checked: ..."); anything else is listed as failed with the log's last error. The
index (index.json and INDEX.md) lists every demonstration of the catalog: recorded, failed, or
recorded earlier (a demonstration not named with --only keeps its earlier row). --reindex writes the
index from the run folders already there, from each run manifest's check of its video.
"""
from __future__ import annotations

import argparse
import concurrent.futures
import datetime
import hashlib
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PROFILES = ROOT / "demos" / "profiles"
LUMAFORGE_DEMOS = ROOT / "examples" / "lumaforge-demos"
CHECKED = re.compile(r"^video checked: (.*)$", re.MULTILINE)
DURATION = re.compile(r"([0-9.]+) s\b")


def lumaforge_catalog(demos: Path = LUMAFORGE_DEMOS) -> list[dict]:
    """LumaForge's Demo Studio demonstrations, in their catalogue's order. A video's id and name are
    the ones LumaForge gives it (demoVideoId, demoVideoName): "lumaforge-a-rainbow-signature",
    "LumaForge A. Rainbow Signature"; `demo` is the id LumaForge records it by."""
    listing = demos / "catalog.json"
    if not listing.is_file():
        return []
    out = []
    for entry in json.loads(listing.read_text(encoding="utf-8")).get("demos", []):
        d = json.loads((demos / entry["id"] / "demo.json").read_text(encoding="utf-8"))
        out.append({"id": f"lumaforge-{d['letter'].lower()}-{d['id']}", "name": f"LumaForge {d['letter']}. {d['title']}",
                    "application": "lumaforge", "demo": d["id"]})
    return out


def catalog(profiles: Path = PROFILES, lumaforge: Path | None = LUMAFORGE_DEMOS) -> list[dict]:
    """The bundled demonstrations, in the catalog's order: id and name. Resonant's first, then
    LumaForge's (each of those with the application that records it)."""
    out = []
    for f in sorted(profiles.glob("*.json")):
        d = json.loads(f.read_text(encoding="utf-8"))
        out.append({"id": d["id"], "name": d["name"]})
    return out + (lumaforge_catalog(lumaforge) if lumaforge is not None else [])


def display_taken(n: int) -> bool:
    """An X server holds display n (its lock file or its socket exists)."""
    return os.path.exists(f"/tmp/.X{n}-lock") or os.path.exists(f"/tmp/.X11-unix/X{n}")


def free_displays(count: int, first: int = 300, taken=None) -> list[int]:
    """Display numbers no X server holds (no lock file, no socket), from `first` up."""
    if taken is None:
        taken = display_taken
    out, n = [], first
    while len(out) < count and n < first + 1000:
        if not taken(n):
            out.append(n)
        n += 1
    if len(out) < count:
        raise RuntimeError(f"no {count} free X display numbers from {first}")
    return out


def command(resonant: str, demo: str, output: Path, profile: str, display: int | None, nice: int = 0) -> list[str]:
    """The command that records one demonstration (under xvfb-run when a display number is given; at a
    lower priority with `nice`, so the machine stays usable while it records)."""
    run = [resonant, "--run-demo", demo, "--demo-video", "--recording-profile", profile, "--demo-package",
           "--demo-output", str(output / "runs")]
    if nice:
        run = ["nice", "-n", str(nice), *run]
    if display is None:
        return run
    return ["xvfb-run", "-n", str(display), "-s", "-screen 0 1920x1200x24", *run]


def lumaforge_command(lumaforge: str, demo: str, output: Path, profile: str, display: int | None, nice: int = 0) -> list[str]:
    """The command that records one LumaForge demonstration (`demo` is its Demo Studio id). The voice
    is the configured one, as for Resonant's recordings (RESONANT_NARRATION_COMMAND)."""
    run = [lumaforge, "--record-demo", demo, "--recording-profile", profile, "--demo-voice", "auto",
           "--demo-output", str(output / "runs")]
    if nice:
        run = ["nice", "-n", str(nice), *run]
    if display is None:
        return run
    return ["xvfb-run", "-n", str(display), "-s", "-screen 0 1920x1200x24", *run]


def command_for(application: str, demo: dict, output: Path, profile: str, display: int | None, nice: int = 0) -> list[str]:
    """The recording command of a catalog entry, by the application that records it."""
    if demo.get("application") == "lumaforge":
        return lumaforge_command(application, demo["demo"], output, profile, display, nice)
    return command(application, demo["id"], output, profile, display, nice)


def outcome(log: str) -> dict:
    """What a run's log says: recorded (with the application's check of the video) or failed (and why)."""
    checked = CHECKED.findall(log)
    if checked:
        line = checked[-1].strip()
        seconds = DURATION.search(line)
        return {"status": "recorded", "check": line, "seconds": float(seconds.group(1)) if seconds else None}
    reasons = [l for l in log.splitlines()
               if l.startswith(("demo: failed", "video: not written", "LUMAFORGE RECORDING FAILED")) or "[error]" in l]
    return {"status": "failed", "reason": reasons[-1].strip() if reasons else "no video was checked (see the log)"}


def newest_run(runs: Path, demo: str, since: float) -> Path | None:
    """The run folder this recording wrote: the newest `<demo>-<stamp>` made after it started."""
    found = [p for p in runs.glob(f"{demo}-*") if p.is_dir() and p.stat().st_mtime >= since - 1]
    return max(found, key=lambda p: p.stat().st_mtime) if found else None


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def record(application: str, demo: dict, output: Path, profile: str, display: int | None, keep_frames: bool, nice: int = 0) -> dict:
    """Records one demonstration with the application that records it (Resonant, or LumaForge for a
    Demo Studio demonstration) and returns its row of the index."""
    logs = output / "logs"
    logs.mkdir(parents=True, exist_ok=True)
    started = time.time()
    with open(logs / f"{demo['id']}.log", "w", encoding="utf-8") as log:
        rc = subprocess.run(command_for(application, demo, output, profile, display, nice), stdout=log, stderr=subprocess.STDOUT,
                            cwd=ROOT).returncode
    text = (logs / f"{demo['id']}.log").read_text(encoding="utf-8", errors="replace")
    row = {"id": demo["id"], "name": demo["name"], "profile": profile, "exitCode": rc,
           "recordedAt": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
           "wallSeconds": round(time.time() - started, 1), **outcome(text)}
    run = newest_run(output / "runs", demo["id"], started)
    if run is not None:
        row["run"] = str(run.relative_to(output))
        video = run / f"{demo['id']}.mp4"
        if row["status"] == "recorded" and video.is_file():
            row.update({"video": str(video.relative_to(output)), "bytes": video.stat().st_size, "sha256": sha256(video)})
            if (run / "package").is_dir():
                row["package"] = str((run / "package").relative_to(output))
        if row["status"] == "recorded" and not video.is_file():
            row.update({"status": "failed", "reason": "the log says the video was checked, but the run folder has none"})
        if row["status"] == "recorded" and not keep_frames:
            shutil.rmtree(run / "frames", ignore_errors=True)
    return row


def from_runs(output: Path, demos: list[dict], profile: str = "") -> dict[str, dict]:
    """The rows the run folders give: per demonstration its newest run whose manifest has a video the
    application checked (ffprobe, `video.validated.ok`), else its newest run as failed with why."""
    rows = {}
    for d in demos:
        runs = sorted((p for p in (output / "runs").glob(f"{d['id']}-*") if (p / "run-manifest.json").is_file()), key=lambda p: p.name)
        failed = None
        for run in reversed(runs):
            m = json.loads((run / "run-manifest.json").read_text(encoding="utf-8"))
            video = m.get("video") or {}
            checked = (video.get("validated") or {})
            path = run / str(video.get("file", ""))
            if m.get("status") == "completed" and checked.get("ok") and video.get("file") and path.is_file():
                row = {"id": d["id"], "name": d["name"], "status": "recorded", "profile": m.get("recordingProfile", profile),
                       "recordedAt": m.get("finishedUtc", ""), "seconds": round(float(checked.get("seconds", 0.0)), 2),
                       "check": f"{checked.get('codec')} {checked.get('size', ['?', '?'])[0]} x {checked.get('size', ['?', '?'])[1]}, "
                                f"{checked.get('fps')} fps, {checked.get('seconds', 0.0):.2f} s, sound {checked.get('audio')}",
                       "run": str(run.relative_to(output)), "video": str(path.relative_to(output)), "bytes": path.stat().st_size,
                       "sha256": sha256(path), "applicationVersion": m.get("applicationVersion", "")}
                if (run / "package").is_dir():
                    row["package"] = str((run / "package").relative_to(output))
                rows[d["id"]] = row
                break
            if failed is None:
                failed = {"id": d["id"], "name": d["name"], "status": "failed", "run": str(run.relative_to(output)),
                          "recordedAt": m.get("finishedUtc", ""), "reason": m.get("message") or f"the run ended {m.get('status')} without a checked video"}
        else:
            if failed is not None:
                rows[d["id"]] = failed
    return rows


def write_index(output: Path, rows: dict[str, dict], demos: list[dict]) -> None:
    ordered = [rows[d["id"]] if d["id"] in rows else {"id": d["id"], "name": d["name"], "status": "not recorded"} for d in demos]
    (output / "index.json").write_text(json.dumps({"videos": ordered}, indent=1) + "\n", encoding="utf-8")
    lines = ["# Demonstration videos", "",
             f"{sum(r['status'] == 'recorded' for r in ordered)} of {len(ordered)} recorded "
             "(`tools/demo/record_videos.py`; each check is the application's own: ffprobe's, in the run's log and manifest).", "",
             "| Demonstration | Status | Length | Size | Video | Recorded (UTC) |", "|---|---|---|---|---|---|"]
    for r in ordered:
        length = f"{r['seconds']:.1f} s" if r.get("seconds") else ""
        size = f"{r['bytes'] / 1e6:.1f} MB" if r.get("bytes") else ""
        status = r["status"] if r["status"] != "failed" else f"failed: {r.get('reason', '')}"
        lines.append(f"| {r['name']} | {status} | {length} | {size} | {r.get('video', '')} | {r.get('recordedAt', '')} |")
    (output / "INDEX.md").write_text("\n".join(lines) + "\n", encoding="utf-8")


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--resonant", default=str(ROOT / "build" / "debug" / "src" / "main" / "resonant"))
    ap.add_argument("--lumaforge", default=str(ROOT / "build" / "debug" / "src" / "lumaforge" / "main" / "lumaforge"),
                    help="the LumaForge application, which records the lumaforge-* demonstrations")
    ap.add_argument("--output", default=str(ROOT / "dist" / "demo-videos"))
    ap.add_argument("--profile", default="standard", help="the recording profile (resonant --recording-profile list)")
    ap.add_argument("--jobs", type=int, default=3, help="demonstrations recorded at once")
    ap.add_argument("--only", default="", help="comma-separated demonstration ids (default: every one)")
    ap.add_argument("--keep-frames", action="store_true", help="keep each run's frames/ (about 9 MB a second)")
    ap.add_argument("--display", choices=("xvfb", "current"), default="xvfb",
                    help="record under virtual displays (the default) or on the current one (then one at a time)")
    ap.add_argument("--nice", type=int, default=10, help="the recordings' scheduling priority (nice), 0 for none")
    ap.add_argument("--plan", action="store_true", help="print the commands and record nothing")
    ap.add_argument("--reindex", action="store_true",
                    help="write the index from the run folders already in the output folder (their manifests' checks) and record nothing")
    args = ap.parse_args(argv)

    demos = catalog()
    wanted = [d for d in demos if not args.only or d["id"] in args.only.split(",")]
    unknown = sorted(set(filter(None, args.only.split(","))) - {d["id"] for d in demos})
    if unknown:
        print(f"record_videos: no such demonstration: {', '.join(unknown)}", file=sys.stderr)
        return 2
    output = Path(args.output).resolve()
    if args.reindex:
        output.mkdir(parents=True, exist_ok=True)
        rows = from_runs(output, demos, args.profile)
        write_index(output, rows, demos)
        print(f"indexed {sum(r['status'] == 'recorded' for r in rows.values())} recorded of {len(demos)}; {output / 'INDEX.md'}")
        return 0
    jobs = 1 if args.display == "current" else max(1, args.jobs)
    displays = [None] * jobs if args.display == "current" else free_displays(jobs)
    def application(demo: dict) -> str:
        return args.lumaforge if demo.get("application") == "lumaforge" else args.resonant

    if args.plan:
        for k, d in enumerate(wanted):
            print(shlex.join(command_for(application(d), d, output, args.profile, displays[k % jobs], args.nice)))
        return 0
    # Only the applications this run needs have to be built.
    for needed in dict.fromkeys(application(d) for d in wanted):
        if not Path(needed).is_file():
            print(f"record_videos: {needed} is not a built application", file=sys.stderr)
            return 2
    output.mkdir(parents=True, exist_ok=True)
    previous = {}
    if (output / "index.json").is_file():
        previous = {r["id"]: r for r in json.loads((output / "index.json").read_text(encoding="utf-8"))["videos"]
                    if r.get("status") != "not recorded"}
    rows, lock = dict(previous), threading.Lock()
    in_use: set[int] = set()

    def one(demo: dict) -> dict:
        # A display is chosen when each recording starts, not once for the whole run: other programs
        # (test runs) start and stop X servers meanwhile, and one may have taken a number this run used
        # before. If the X server still fails to start (another program took the number at the same
        # moment), the recording is started again on another display (REQ-CHAT-20261206-011).
        for attempt in range(3):
            with lock:
                display = None if args.display == "current" else \
                    free_displays(1, taken=lambda n: n in in_use or display_taken(n))[0]
                if display is not None:
                    in_use.add(display)
            try:
                row = record(application(demo), demo, output, args.profile, display, args.keep_frames, args.nice)
            finally:
                with lock:
                    in_use.discard(display)
            log = (output / "logs" / f"{demo['id']}.log").read_text(encoding="utf-8", errors="replace")
            if row["status"] == "recorded" or "Xvfb failed to start" not in log:
                break
            print(f"{demo['id']}: the X server on display {display} did not start; trying another", flush=True)
            time.sleep(2)
        with lock:
            rows[demo["id"]] = row
            write_index(output, rows, demos)
            print(f"{row['recordedAt']} {demo['id']}: {row['status']} "
                  f"{row.get('check', row.get('reason', ''))} ({row['wallSeconds']:.0f} s)", flush=True)
        return row

    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
        results = list(pool.map(one, wanted))
    write_index(output, rows, demos)
    failed = [r["id"] for r in results if r["status"] != "recorded"]
    print(f"recorded {len(results) - len(failed)} of {len(results)}; index {output / 'INDEX.md'}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
