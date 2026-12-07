#!/usr/bin/env python3
"""Fetch the corresponding sources of the LGPL libraries a Linux ZIP carries (REQ-CHAT-20261207-002,
RES-REL-008), to be published next to the ZIP.

The ZIP's own list of what it carries (licenses/third_party/components.json, written by package.py)
names each bundled library's Ubuntu packages and versions. For every component under the GNU LGPL
this tool finds the source package and version each of those packages was built from (dpkg, on the
machine that built the ZIP), downloads that source package from Ubuntu's archive on Launchpad (the
.dsc and every file it lists) and checks each file's size and SHA-256 against the .dsc.

    python3 tools/release/fetch_corresponding_sources.py dist/RESONANT-Linux-x86_64-<v>.zip \\
        --output dist/sources-<v> [--plan]

It writes into the output folder: the source files, `SOURCES.md` (component, licence, the packages in
the ZIP, the source package and version, its files) and `SHA256SUMS`. `--plan` prints what would be
fetched and downloads nothing.

It fails, and names the reason, when a bundled package is no longer installed in the bundled version
(the sources would then not be those of the ZIP: fetch on the machine and at the time the ZIP was
built), when a download fails, or when a file does not match its .dsc.

A library that comes from no system package (one inside a Python wheel) has no source package to look
up. `tools/release/third_party.json` then declares its source (`correspondingSource`: the file in the
ZIP, the GNU build ID that identifies the build it is, the source file, its address, size and SHA-256),
and the ZIP's component list carries that declaration. The tool checks that the file in the ZIP still
has the declared build ID (a new wheel with other libraries fails here, and the declaration has to be
made again) and fetches and checks the declared file.

A component under the LGPL with neither a package nor a declared source is listed in `SOURCES.md` under
"Not fetched", and the tool exits with 3 unless --allow-unfetched names it: publishing is then a
decision, not an oversight.
"""
from __future__ import annotations

import argparse
import fnmatch
import hashlib
import json
import re
import struct
import subprocess
import sys
import urllib.error
import urllib.parse
import urllib.request
import zipfile
from pathlib import Path

ARCHIVE = "https://launchpad.net/ubuntu/+archive/primary/+sourcefiles"
COMPONENTS = "licenses/third_party/components.json"
LGPL = re.compile(r"\bLGPL\b|\bLGPL-")


def components_of(zip_path: Path) -> list[dict]:
    """The components the ZIP lists (its licenses/third_party/components.json)."""
    with zipfile.ZipFile(zip_path) as z:
        names = [n for n in z.namelist() if n.endswith("/" + COMPONENTS) or n == COMPONENTS]
        if len(names) != 1:
            raise RuntimeError(f"{zip_path.name} holds {len(names)} files named {COMPONENTS}; expected one")
        return json.loads(z.read(names[0]).decode("utf-8"))["components"]


def lgpl(component: dict) -> bool:
    return bool(LGPL.search(component.get("license", "")))


def installed(package: str, query=None) -> tuple[str, str, str] | None:
    """(binary version, source package, source version) of an installed package, or None."""
    if query is None:
        def query(name):
            r = subprocess.run(["dpkg-query", "-W", "-f", "${Version}\t${source:Package}\t${source:Version}\t${db:Status-Status}", name],
                               capture_output=True, text=True)
            return r.stdout if r.returncode == 0 else ""
    fields = query(package).strip().split("\t")
    if len(fields) < 3 or not fields[0] or (len(fields) > 3 and fields[3] != "installed"):
        return None
    return fields[0], fields[1], fields[2]


def build_id(data: bytes) -> str | None:
    """The GNU build ID of an ELF file (its NT_GNU_BUILD_ID note) in hexadecimal, or None."""
    if data[:4] != b"\x7fELF" or len(data) < 0x40:
        return None
    wide, e = data[4] == 2, "<" if data[5] == 1 else ">"
    try:
        if wide:
            (table,), (entry, count) = struct.unpack_from(e + "Q", data, 0x20), struct.unpack_from(e + "HH", data, 0x36)
        else:
            (table,), (entry, count) = struct.unpack_from(e + "I", data, 0x1C), struct.unpack_from(e + "HH", data, 0x2A)
        for k in range(count):
            at = table + k * entry
            if struct.unpack_from(e + "I", data, at)[0] != 4:  # PT_NOTE
                continue
            offset, size = (struct.unpack_from(e + "Q", data, at + 8)[0], struct.unpack_from(e + "Q", data, at + 32)[0]) if wide \
                else (struct.unpack_from(e + "I", data, at + 4)[0], struct.unpack_from(e + "I", data, at + 16)[0])
            p, end = offset, min(offset + size, len(data))
            while p + 12 <= end:
                name_size, value_size, kind = struct.unpack_from(e + "III", data, p)
                name = data[p + 12:p + 12 + name_size]
                value_at = p + 12 + ((name_size + 3) & ~3)
                if kind == 3 and name.rstrip(b"\0") == b"GNU":
                    return data[value_at:value_at + value_size].hex()
                p = value_at + ((value_size + 3) & ~3)
    except struct.error:
        return None
    return None


def declared(components: list[dict], zip_path: Path) -> tuple[list[dict], list[str]]:
    """The sources the ZIP's component list declares (`correspondingSource`), each checked against the
    file in the ZIP it is the source of; and the reasons a declaration does not hold."""
    entries, problems = [], []
    wanted = [(c, d) for c in components for d in c.get("correspondingSource", [])]
    if not wanted:
        return entries, problems
    with zipfile.ZipFile(zip_path) as z:
        names = z.namelist()
        for c, d in wanted:
            missing = [k for k in ("covers", "inPackage", "buildId", "file", "url", "bytes", "sha256") if not d.get(k)]
            if missing:
                problems.append(f"{c['name']}: a declared source states no {', '.join(missing)}")
                continue
            found = [n for n in names if fnmatch.fnmatchcase(n.split("/", 1)[-1], d["inPackage"])]
            if len(found) != 1:
                problems.append(f"{c['name']}: {len(found)} files in the ZIP match {d['inPackage']}; the declared source "
                                f"{d['file']} is that of exactly one")
                continue
            actual = build_id(z.read(found[0]))
            if actual != d["buildId"]:
                problems.append(f"{c['name']}: {found[0].split('/', 1)[-1]} has the build ID {actual or 'none'}, and the declared source "
                                f"{d['file']} is that of the build {d['buildId']}: identify the library again "
                                "(tools/release/third_party.json)")
                continue
            entries.append({"component": c["name"], "covers": d["covers"], "inPackage": found[0].split("/", 1)[-1], "buildId": actual,
                            "builtAs": d.get("builtAs", ""), "file": d["file"], "url": d["url"], "bytes": int(d["bytes"]), "sha256": d["sha256"]})
    return entries, problems


def plan(components: list[dict], query=None) -> tuple[list[dict], list[dict], list[str]]:
    """What to fetch: one entry per source package and version, with the components and packages it
    serves; the LGPL components that come from no package and declare no source; and the reasons
    nothing can be fetched."""
    sources: dict[tuple[str, str], dict] = {}
    unfetched, problems = [], []
    for c in components:
        if not lgpl(c):
            continue
        if not c.get("packages"):
            if not c.get("correspondingSource"):
                unfetched.append(c)
            continue
        for package in c["packages"]:
            found = installed(package, query)
            if found is None:
                problems.append(f"{c['name']}: the package {package} is not installed on this machine")
                continue
            version, source, source_version = found
            if version not in c.get("versions", []):
                problems.append(f"{c['name']}: {package} is installed in version {version}, but the ZIP carries "
                                f"{', '.join(c.get('versions', [])) or 'no stated version'}")
                continue
            entry = sources.setdefault((source, source_version), {"source": source, "version": source_version, "components": [],
                                                                  "licenses": [], "packages": []})
            if c["name"] not in entry["components"]:
                entry["components"].append(c["name"])
                entry["licenses"].append(c["license"])
            entry["packages"].append(f"{package} {version}")
    return [sources[k] for k in sorted(sources)], unfetched, problems


def upstream(version: str) -> str:
    """A Debian version without its epoch, as file names carry it."""
    return version.split(":", 1)[1] if ":" in version else version


def dsc_url(source: str, version: str) -> str:
    return f"{ARCHIVE}/{urllib.parse.quote(source)}/{urllib.parse.quote(version, safe='')}/{urllib.parse.quote(source + '_' + upstream(version) + '.dsc')}"


def file_url(source: str, version: str, name: str) -> str:
    return f"{ARCHIVE}/{urllib.parse.quote(source)}/{urllib.parse.quote(version, safe='')}/{urllib.parse.quote(name)}"


def files_of(dsc: str) -> list[tuple[str, int, str]]:
    """(name, size, sha256) of every file a .dsc lists under Checksums-Sha256."""
    out, inside = [], False
    for line in dsc.splitlines():
        if line.startswith("Checksums-Sha256:"):
            inside = True
            continue
        if inside:
            if not line.startswith(" "):
                break
            digest, size, name = line.split()
            out.append((name, int(size), digest))
    return out


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def download(url: str, target: Path) -> None:
    request = urllib.request.Request(url, headers={"User-Agent": "fetch-corresponding-sources"})
    partial = target.with_name(target.name + ".partial")
    with urllib.request.urlopen(request, timeout=300) as response, open(partial, "wb") as out:
        for block in iter(lambda: response.read(1 << 20), b""):
            out.write(block)
    partial.replace(target)


def fetch(entry: dict, output: Path, get=download) -> list[dict]:
    """Downloads one source package; returns its files (name, bytes, sha256), the .dsc first."""
    source, version = entry["source"], entry["version"]
    dsc = output / f"{source}_{upstream(version)}.dsc"
    if not dsc.is_file():
        get(dsc_url(source, version), dsc)
    listed = files_of(dsc.read_text(encoding="utf-8", errors="replace"))
    if not listed:
        raise RuntimeError(f"{dsc.name} lists no files with SHA-256 checksums")
    files = [{"name": dsc.name, "bytes": dsc.stat().st_size, "sha256": sha256(dsc)}]
    for name, size, digest in listed:
        target = output / name
        if not (target.is_file() and target.stat().st_size == size and sha256(target) == digest):
            get(file_url(source, version, name), target)
        if target.stat().st_size != size or sha256(target) != digest:
            raise RuntimeError(f"{name} does not match {dsc.name}: {target.stat().st_size} bytes, SHA-256 {sha256(target)}; "
                               f"expected {size} bytes, {digest}")
        files.append({"name": name, "bytes": size, "sha256": digest})
    return files


def fetch_declared(entry: dict, output: Path, get=download) -> None:
    """Downloads one declared source file and checks it against the declaration."""
    target = output / entry["file"]
    if not (target.is_file() and target.stat().st_size == entry["bytes"] and sha256(target) == entry["sha256"]):
        get(entry["url"], target)
    if target.stat().st_size != entry["bytes"] or sha256(target) != entry["sha256"]:
        raise RuntimeError(f"{entry['file']} does not match its declaration: {target.stat().st_size} bytes, SHA-256 {sha256(target)}; "
                           f"expected {entry['bytes']} bytes, {entry['sha256']}")


def write_manifest(output: Path, zip_name: str, zip_sha256: str, fetched: list[dict], unfetched: list[dict], named: list[dict] = ()) -> None:
    total = sum(f["bytes"] for e in fetched for f in e["files"])
    lines = [f"# Corresponding sources of the LGPL libraries in {zip_name}", "",
             f"The ZIP (SHA-256 `{zip_sha256}`) carries the libraries below as separate, unmodified shared",
             "libraries built by Ubuntu. These are the source packages they were built from, as Ubuntu's archive",
             "publishes them (https://launchpad.net/ubuntu): each `.dsc` names the upstream archive and Ubuntu's changes,",
             "and `dpkg-source -x <file>.dsc` unpacks the source that was built. Every file was checked against its `.dsc`",
             f"(size and SHA-256). {len(fetched)} source packages, {sum(len(e['files']) for e in fetched)} files, {total / 1e6:.1f} MB;",
             "`SHA256SUMS` lists them.", "",
             "| Library | Licence | In the ZIP (Ubuntu package and version) | Source package | Version | Files |",
             "|---|---|---|---|---|---|"]
    for e in fetched:
        lines.append(f"| {'; '.join(e['components'])} | {'; '.join(dict.fromkeys(e['licenses']))} | {', '.join(e['packages'])} | "
                     f"{e['source']} | {e['version']} | {', '.join(f['name'] for f in e['files'])} |")
    if named:
        lines += ["", "## Libraries inside a Python package", "",
                  "These come inside a Python package's own binary distribution, not from Ubuntu. Each was identified by the GNU",
                  "build ID of the file in the ZIP, which is that of the named build, and the file below is that build's source",
                  f"package ({sum(e['bytes'] for e in named) / 1e6:.1f} MB together; also in `SHA256SUMS`).", "",
                  "| Library | In the ZIP | Build ID | Built as | Source | From |", "|---|---|---|---|---|---|"]
        for e in named:
            lines.append(f"| {e['covers']} ({e['component']}) | {e['inPackage']} | `{e['buildId']}` | {e['builtAs']} | {e['file']} | {e['url']} |")
    if unfetched:
        lines += ["", "## Not fetched", "",
                  "Under the LGPL, in the ZIP, and from no Ubuntu package, so not fetched here:", ""]
        for c in unfetched:
            lines.append(f"- **{c['name']}** {', '.join(c.get('versions', []))} ({c['license']}): {c.get('source', '')}. "
                         f"{c.get('notes', '')}".rstrip())
    (output / "SOURCES.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    sums = sorted({(f["name"], f["sha256"]) for e in fetched for f in e["files"]} | {(e["file"], e["sha256"]) for e in named})
    (output / "SHA256SUMS").write_text("".join(f"{digest}  {name}\n" for name, digest in sums), encoding="utf-8")


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("zip", help="the Linux ZIP whose LGPL libraries' sources are wanted")
    ap.add_argument("--output", required=True, help="the folder the sources are written into")
    ap.add_argument("--plan", action="store_true", help="print what would be fetched and download nothing")
    ap.add_argument("--allow-unfetched", default="", help="comma-separated component ids that may stay unfetched (listed as such)")
    args = ap.parse_args(argv)
    zip_path = Path(args.zip)
    if not zip_path.is_file():
        print(f"fetch_corresponding_sources: {zip_path} is not a file", file=sys.stderr)
        return 2
    try:
        components = components_of(zip_path)
        sources, unfetched, problems = plan(components)
        named, undeclared = declared(components, zip_path)
        problems += undeclared
    except (RuntimeError, zipfile.BadZipFile, KeyError, json.JSONDecodeError) as e:
        print(f"fetch_corresponding_sources: {e}", file=sys.stderr)
        return 2
    for p in problems:
        print(f"fetch_corresponding_sources: {p}", file=sys.stderr)
    if problems:
        print("fetch_corresponding_sources: what is installed or declared is not what the ZIP carries; nothing was fetched", file=sys.stderr)
        return 1
    allowed = set(filter(None, args.allow_unfetched.split(",")))
    refused = [c for c in unfetched if c["id"] not in allowed]
    if args.plan:
        for e in sources:
            print(f"{e['source']} {e['version']}: {dsc_url(e['source'], e['version'])}  ({'; '.join(e['components'])})")
        for e in named:
            print(f"{e['file']}: {e['url']}  ({e['covers']} in {e['component']}; build ID {e['buildId']})")
        for c in unfetched:
            print(f"not fetched: {c['id']} ({c['name']}): from no Ubuntu package, and no source is declared")
        print(f"{len(sources)} source package(s); {len(named)} declared source file(s); {len(unfetched)} LGPL component(s) without a source")
        return 0
    output = Path(args.output)
    output.mkdir(parents=True, exist_ok=True)
    try:
        for e in sources:
            e["files"] = fetch(e, output)
            print(f"{e['source']} {e['version']}: {len(e['files'])} file(s), {sum(f['bytes'] for f in e['files']) / 1e6:.1f} MB", flush=True)
        for e in named:
            fetch_declared(e, output)
            print(f"{e['file']}: {e['bytes'] / 1e6:.1f} MB ({e['covers']})", flush=True)
    except (RuntimeError, OSError, urllib.error.URLError) as e:
        print(f"fetch_corresponding_sources: {e}", file=sys.stderr)
        return 1
    write_manifest(output, zip_path.name, sha256(zip_path), sources, unfetched, named)
    print(f"{len(sources)} source package(s) and {len(named)} declared source file(s) in {output}; {output / 'SOURCES.md'}")
    if refused:
        print("fetch_corresponding_sources: under the LGPL and not fetched (from no Ubuntu package, no declared source): "
              + ", ".join(c["id"] for c in refused) + "; declare its source in tools/release/third_party.json, or pass "
              "--allow-unfetched once that is decided", file=sys.stderr)
        return 3
    return 0


if __name__ == "__main__":
    sys.exit(main())
