#!/usr/bin/env python3
"""Evidence records (evidence/VER-NNNNNN-*.md, evidence/evidence.txt; ADR-000199).

    python3 scripts/evidence.py create --work WORK-000123 --status pass|fail|blocked|pre-existing
                                       --command "python3 scripts/run_tests.py --tier t2 --request ..."
                                       --result "t2 PASS, 12 cases" [--test-run RUN_ID ...]
    python3 scripts/evidence.py attach-run VER-000045 RUN_ID
    python3 scripts/evidence.py show VER-000045
    python3 scripts/evidence.py redact-runs --check | --request <request file>
    python3 scripts/evidence.py check-paths

``create`` allocates the VER id, writes the record with the fields the
completion gate requires (Status, Requirements, Work, Command, Result,
Test-Run), adds the evidence.txt row, links the id from the work record's
``**Evidence:**`` header and copies each test run's record into
``evidence/VER-NNNNNN/run-<run id>.json`` — build trees are local and
disposable, evidence is committed, so another agent can verify the run
(CI_CD_ROADMAP BLD-02). Every file is registered in the request's claim
before it is written. The caller must own the claim of the request the work
record links.

The copy is made portable (REQ-DEVOPS-048, ADR-000284): the run record in the
build tree keeps the absolute paths of this machine (its build tree, the
command lines of its test programs, the logs of its jobs), but committed
evidence carries no machine paths. Every path inside a worktree of this clone
(this checkout, the main worktree, the linked ones) becomes repository-relative
and the rest of the user's home directory ``~``. ``redact-runs`` applies the
same to copies already in evidence/ (``--check`` lists them, exit 1, and
changes nothing). ``check-paths`` applies the same rules to every file of
evidence/ that git would commit (tracked, or new and not ignored): it lists the
files that carry a machine path and exits 1. The static tier runs it on every
run (``audits/evidence_paths``; REQ-CHAT-20261202-004, ADR-000325).
"""
from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
from datetime import datetime
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import agent_process as proc  # noqa: E402
import devsys_config as cfgmod  # noqa: E402
import devsys_records as records  # noqa: E402
import work as worktool  # noqa: E402

TEMPLATE = """# {ver_id}: {title}

**Status:** {status}
**Requirements:** {requirements}
**Work:** {work_id}
**Command:** `{command}`
**Result:** {result}
{runs}
## Environment

- revision: {head}
- recorded: {now} by {agent}

## Notes

{notes}
"""


def _run_record(root: Path, run_id: str) -> Path:
    import run_tests
    path = run_tests.find_run_record(run_id, root)
    if path is None:
        raise proc.ProcessError(proc.NOT_FOUND, f"no run record for {run_id} (build tree test-results/runs/ or evidence/*/run-{run_id}.json)")
    return path


def machine_prefixes(root: Path) -> list[tuple[str, str]]:
    """(absolute path, replacement) pairs that make a run record portable,
    longest first: every worktree of this clone (this checkout, the main
    worktree, the linked ones) becomes repository-relative (``""``), and the
    user's home directory ``~``. A path is matched as a whole path, so the
    main worktree ``/x/Repo`` never cuts a sibling ``/x/Repo-worktrees``."""
    trees = {proc.checkout_root(root), proc.main_checkout(root)}
    out = subprocess.run(["git", "worktree", "list", "--porcelain"], cwd=str(root), capture_output=True, text=True)
    if out.returncode == 0:
        trees.update(Path(line[len("worktree "):]) for line in out.stdout.splitlines()
                     if line.startswith("worktree "))
    pairs = {}
    for tree in trees:
        for form in (Path(tree), Path(tree).resolve()):
            if str(form) not in ("", "/", "."):
                pairs[str(form)] = ""
    home = os.path.expanduser("~")
    if home and home not in ("/", "~"):
        for form in (Path(home), Path(home).resolve()):
            pairs.setdefault(str(form), "~")
    return sorted(pairs.items(), key=lambda kv: (-len(kv[0]), kv[0]))


def _portable_text(text: str, prefixes: list[tuple[str, str]]) -> str:
    for prefix, repl in prefixes:
        if prefix not in text:
            continue
        whole = r"(?<![\w.~/-])" + re.escape(prefix)
        # "<prefix>/rest" -> "rest" (repository-relative) or "~/rest"; the
        # prefix alone -> "." or "~".
        text = re.sub(whole + "/", (repl + "/") if repl else "", text)
        text = re.sub(whole + r"(?![\w.-])", repl or ".", text)
    return text


def portable(value, prefixes: list[tuple[str, str]]):
    """``value`` (a run record or any part of it) without machine paths."""
    if isinstance(value, dict):
        return {portable(k, prefixes): portable(v, prefixes) for k, v in value.items()}
    if isinstance(value, list):
        return [portable(v, prefixes) for v in value]
    if isinstance(value, str):
        return _portable_text(value, prefixes)
    return value


def _portable_json(path: Path, prefixes: list[tuple[str, str]]) -> str | None:
    """The portable text of the run record at ``path`` (written as
    scripts/run_tests.py writes it), or None when it is not JSON."""
    try:
        record = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None
    return json.dumps(portable(record, prefixes), indent=1)


def attach_run(root: Path, request: str, agent_id: str, ver_id: str, run_id: str) -> Path:
    src = _run_record(root, run_id)
    dst = cfgmod.path(root, "evidence") / ver_id / f"run-{run_id}.json"
    worktool.ensure_owned(root, request, agent_id, [proc.rel(root, dst)])
    dst.parent.mkdir(parents=True, exist_ok=True)
    text = _portable_json(src, machine_prefixes(root))
    if text is not None:
        if not dst.is_file() or dst.read_text(encoding="utf-8") != text:
            proc.atomic_write_text(dst, text)
    elif src.resolve() != dst.resolve():
        shutil.copyfile(src, dst)
    return dst


def run_copies_with_machine_paths(root: Path) -> list[tuple[Path, str]]:
    """(copy, its portable text) for every evidence/*/run-*.json that still
    carries a path of this machine."""
    prefixes = machine_prefixes(root)
    out = []
    for path in sorted(cfgmod.path(root, "evidence").glob("*/run-*.json")):
        text = _portable_json(path, prefixes)
        if text is not None and text != path.read_text(encoding="utf-8"):
            out.append((path, text))
    return out


def evidence_files_with_machine_paths(root: Path) -> list[Path]:
    """Every file of evidence/ that git would commit (tracked, or new and not
    ignored) and that carries a path of this machine by the rules of
    ``portable``: a run record copy compared as the portable copy would be
    written, any other text file as text (REQ-CHAT-20261202-004, ADR-000325)."""
    evidence = cfgmod.path(root, "evidence")
    top = proc.checkout_root(root)
    listed = subprocess.run(["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard", "--",
                             str(evidence)], cwd=str(top), capture_output=True)
    if listed.returncode != 0:
        return []
    prefixes = machine_prefixes(root)
    out = []
    for name in sorted(set(filter(None, listed.stdout.decode("utf-8", "replace").split("\0")))):
        path = top / name
        try:
            text = path.read_text(encoding="utf-8")
        except (OSError, UnicodeDecodeError):
            continue                     # deleted, or not text: no path to read
        portable_text = _portable_json(path, prefixes) if path.name.startswith("run-") and path.suffix == ".json" \
            else None
        if portable_text is None:
            portable_text = _portable_text(text, prefixes)
        if portable_text != text:
            out.append(path)
    return out


def check_paths(root: Path) -> int:
    found = evidence_files_with_machine_paths(root)
    for path in found:
        print(f"MACHINE-PATHS {proc.rel(root, path)}")
    print(f"{len(found)} evidence file(s) with machine paths"
          + (" (run record copies: python3 scripts/evidence.py redact-runs --request <file>; "
             "other files: replace the path with a repository-relative one or ~)" if found else ""))
    return 1 if found else 0


def redact_runs(root: Path, request: str | None, agent_id: str | None, check: bool) -> int:
    found = run_copies_with_machine_paths(root)
    for path, _ in found:
        print(f"{'MACHINE-PATHS' if check else 'REDACTED'} {proc.rel(root, path)}")
    if check:
        print(f"{len(found)} run record cop{'y' if len(found) == 1 else 'ies'} with machine paths"
              + (" (python3 scripts/evidence.py redact-runs --request <file> rewrites them)" if found else ""))
        return 1 if found else 0
    if found:
        if not request:
            raise proc.ProcessError(proc.INVALID, "redact-runs rewrites files: name the request that owns them "
                                    "(--request <file>), or use --check")
        worktool.ensure_owned(root, Path(request).name, agent_id, [proc.rel(root, p) for p, _ in found])
        for path, text in found:
            proc.atomic_write_text(path, text)
    print(f"{len(found)} run record cop{'y' if len(found) == 1 else 'ies'} redacted")
    return 0


def create(root: Path, work_id: str, agent_id: str, status: str, command: str, result: str, runs: list[str],
           notes: str = "") -> Path:
    if status not in cfgmod.VERIFICATION_STATES:
        raise proc.ProcessError(proc.INVALID, f"status {status!r} is not one of {', '.join(cfgmod.VERIFICATION_STATES)}")
    record = worktool.find_record(root, work_id)
    wtext = record.read_text(encoding="utf-8")
    request = worktool.request_of(root, wtext)
    proc.require_owner(root, request, agent_id)
    for rid in runs:
        _run_record(root, rid)                      # refuse before anything is written
    with proc.exclusive(root, "work"):              # record, manifests and work links change together
        return _create(root, work_id, agent_id, status, command, result, runs, notes, record, wtext, request)


def _create(root, work_id, agent_id, status, command, result, runs, notes, record, wtext, request) -> Path:
    ver_id = proc.allocate_id(root, "VER", agent_id)
    title = f"{work_id} verification"
    path = cfgmod.path(root, "evidence") / f"{ver_id}-{records.slug(work_id + '-' + status)}.md"
    manifest = cfgmod.path(root, "evidence_manifest")
    worktool.ensure_owned(root, request, agent_id, [proc.rel(root, path), proc.rel(root, record)])
    worktool.ensure_owned(root, request, agent_id, [proc.rel(root, manifest)], shared=True)
    proc.add_tokens(root, request, agent_id, [ver_id, work_id])
    requirements = ", ".join(records.cited_requirements(wtext)) or "-"
    import subprocess
    head = subprocess.run(["git", "rev-parse", "--short", "HEAD"], cwd=root, capture_output=True, text=True).stdout.strip()
    run_lines = "".join(f"**Test-Run:** {rid}\n" for rid in runs)
    # The record is committed: the command, result and notes an agent passes
    # often name a request by its absolute path. They get the same redaction
    # as the run record copies (REQ-CHAT-20261202-004, ADR-000325).
    prefixes = machine_prefixes(root)
    command, result, notes = (_portable_text(v, prefixes) if v else v for v in (command, result, notes))
    text = TEMPLATE.format(ver_id=ver_id, title=title, status=status.upper(), requirements=requirements,
                           work_id=work_id, command=command, result=result, runs=run_lines, head=head or "-",
                           now=proc.now_iso(), agent=agent_id, notes=notes or "-")
    proc.create_exclusive_text(path, text)
    for rid in runs:
        attach_run(root, request, agent_id, ver_id, rid)
    mtext = manifest.read_text(encoding="utf-8") if manifest.exists() else \
        "# Verification Evidence Manifest\n\nFormat: `VER-ID | classification | date | requirements/work | record`\n\n"
    row = (f"{ver_id} | {status} | {datetime.now().strftime('%Y-%m-%d')} | {requirements} / {work_id} | "
           f"{path.name}")
    proc.atomic_write_text(manifest, records.upsert_manifest_row(mtext, ver_id, row))
    # Link from the work record (Evidence header, Test-Run lines).
    evidence = records.header(wtext, "Evidence") or ""
    ids = [x for x in re.findall(r"VER-\d{6}", evidence)] + [ver_id]
    wtext = records.set_header(wtext, "Evidence", ", ".join(dict.fromkeys(ids)))
    for rid in runs:
        if rid not in wtext:
            wtext = records.set_header(wtext, "Test-Run", rid) if records.header(wtext, "Test-Run") is None else \
                re.sub(r"^(\s*\*\*Test-Run:\*\*.*)$", lambda m: f"{m.group(1)}\n**Test-Run:** {rid}", wtext,
                       count=1, flags=re.MULTILINE)
    proc.atomic_write_text(record, wtext)
    worktool.update_manifest(root, request, agent_id, work_id, record.parent.name, record)
    worktool.journal(root, {"evidence": ver_id, "work": work_id, "event": "evidence-created", "status": status,
                            "runs": runs, "agent_id": agent_id})
    return path


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    c = sub.add_parser("create")
    c.add_argument("--work", required=True)
    c.add_argument("--status", required=True, choices=cfgmod.VERIFICATION_STATES)
    c.add_argument("--command", required=True)
    c.add_argument("--result", required=True)
    c.add_argument("--test-run", nargs="*", default=[])
    c.add_argument("--notes", default="")
    r = sub.add_parser("attach-run")
    r.add_argument("ver")
    r.add_argument("run")
    s = sub.add_parser("show")
    s.add_argument("ver")
    x = sub.add_parser("redact-runs", help="make the run record copies in evidence/ portable (no machine paths)")
    x.add_argument("--check", action="store_true", help="list the copies that carry machine paths; change nothing")
    x.add_argument("--request", help="the request that registers the rewritten copies")
    sub.add_parser("check-paths", help="list the files of evidence/ that carry machine paths (exit 1 if any)")
    for p in (c, r, x):
        p.add_argument("--agent-id", default=os.environ.get("AGENT_ID"))
    a = ap.parse_args(argv)
    root = proc.repo_root()
    try:
        if a.cmd == "create":
            path = create(root, a.work, a.agent_id, a.status, a.command, a.result, a.test_run, a.notes)
            print(f"CREATED {proc.rel(root, path)}")
            print(f"VER-ID {path.name[:10]}")
            return 0
        if a.cmd == "attach-run":
            ev = sorted(cfgmod.path(root, "evidence").glob(f"{a.ver}-*.md"))
            if not ev:
                raise proc.ProcessError(proc.NOT_FOUND, f"no evidence record {a.ver}")
            wid = records.header(ev[0].read_text(encoding="utf-8"), "Work") or ""
            wid = (re.findall(r"WORK-\d{6}", wid) or [""])[0]
            request = worktool.request_of(root, worktool.find_record(root, wid).read_text(encoding="utf-8"))
            dst = attach_run(root, request, a.agent_id, a.ver, a.run)
            text = ev[0].read_text(encoding="utf-8")
            if a.run not in text:
                worktool.ensure_owned(root, request, a.agent_id, [proc.rel(root, ev[0])])
                proc.atomic_write_text(ev[0], text.rstrip("\n") + f"\n**Test-Run:** {a.run}\n")
            print(f"ATTACHED {proc.rel(root, dst)}")
            return 0
        if a.cmd == "redact-runs":
            return redact_runs(root, a.request, a.agent_id, a.check)
        if a.cmd == "check-paths":
            return check_paths(root)
        if a.cmd == "show":
            ev = sorted(cfgmod.path(root, "evidence").glob(f"{a.ver}-*.md"))
            if not ev:
                raise proc.ProcessError(proc.NOT_FOUND, f"no evidence record {a.ver}")
            print(ev[0].read_text(encoding="utf-8"))
            return 0
    except proc.ProcessError as e:
        print(e.message, file=sys.stderr)
        return e.code
    return proc.INVALID


if __name__ == "__main__":
    sys.exit(main())
