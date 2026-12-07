#!/usr/bin/env python3
"""Validates the license information of a Linux package (RES-DIST-011, ADR-000218).

    python3 tools/release/validate_licenses.py <package folder>

Checked: LICENSE, licenses/application/LICENSE, THIRD_PARTY_NOTICES.txt and
licenses/third_party/components.json exist; every component names a version,
a license, a source and how it is linked, and its license files exist and are
not empty; every shared library in lib/, every Qt plugin and every Python
distribution in python/site-packages belongs to a component; no component is
under a license that tools/release/third_party.json does not accept (no plain
GPL); the GNU license texts are present when GNU-licensed components are;
Resonant's own license (RES-REL-002: the GNU LGPL, version 3) is stated with
its copyright line and its whole text in LICENSE and licenses/application/LICENSE,
and the GNU GPL, version 3, which it incorporates, is in licenses/common/GPL-3.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


# What Resonant's own license must say in a package (RES-REL-002, the owner's decision of
# 2026-12-07): the name and version, the copyright line, and passages of the license's own
# text (its title, the clause that incorporates the GPL, and its last section), so that a
# notice without the text, or a truncated text, is refused.
APPLICATION_LICENSE_TEXT = (
    "Copyright (C) 2026 the Resonant authors",
    "GNU Lesser General Public License, version 3",
    "GNU LESSER GENERAL PUBLIC LICENSE",
    "Version 3, 29 June 2007",
    "incorporates\nthe terms and conditions of version 3 of the GNU General Public\nLicense",
    "6. Revised Versions of the GNU Lesser General Public License.",
)


def application_license_errors(pkg):
    """Resonant's own license in the package: the same text in both places, complete, with
    the GNU GPL it incorporates beside it. An LGPL package without the GPL's text does not
    meet the license's own conditions (section 4 b)."""
    errors = []
    texts = []
    for rel in ("LICENSE", "licenses/application/LICENSE"):
        with open(os.path.join(pkg, rel), encoding="utf-8") as f:
            text = f.read()
        texts.append(text)
        for passage in APPLICATION_LICENSE_TEXT:
            if passage not in text:
                errors.append(f"{rel}: Resonant's license is incomplete, missing: {passage.splitlines()[0]}")
        if "MIT License" in text:
            errors.append(f"{rel}: still states the MIT License (replaced on 2026-12-07)")
    if texts[0] != texts[1]:
        errors.append("LICENSE and licenses/application/LICENSE differ")
    gpl = os.path.join(pkg, "licenses", "common", "GPL-3")
    gpl_text = ""
    if os.path.isfile(gpl):
        with open(gpl, encoding="utf-8") as f:
            gpl_text = f.read()
    if "GNU GENERAL PUBLIC LICENSE" not in gpl_text:
        errors.append("licenses/common/GPL-3 (the GNU GPL, which Resonant's license incorporates) is missing")
    return errors


def corresponding_source_errors(components):
    """A component under the LGPL has a source that can be published with the package: it comes from
    distribution packages (whose source packages are fetched by name and version), or it declares the
    source of the LGPL library it carries, with the build ID that identifies it
    (fetch_corresponding_sources.py; RES-REL-008)."""
    errors = []
    for c in components:
        declared = c.get("correspondingSource", [])
        for d in declared:
            missing = [k for k in ("covers", "inPackage", "buildId", "file", "url", "bytes", "sha256") if not d.get(k)]
            if missing:
                errors.append(f"{c['id']}: a declared corresponding source states no {', '.join(missing)}")
        if "LGPL" in c["license"] and not c.get("packages") and not any("LGPL" in d.get("covers", "") for d in declared):
            errors.append(f"{c['id']}: under the LGPL, from no distribution package, and no corresponding source is declared")
    return errors


def validate(pkg):
    errors = []
    for required in ("LICENSE", "licenses/application/LICENSE", "THIRD_PARTY_NOTICES.txt", "licenses/third_party/components.json"):
        if not os.path.exists(os.path.join(pkg, required)):
            errors.append(f"{required} is missing")
    if errors:
        return errors, 0
    errors += application_license_errors(pkg)
    components = json.load(open(os.path.join(pkg, "licenses", "third_party", "components.json"), encoding="utf-8"))["components"]
    table = json.load(open(os.path.join(HERE, "third_party.json"), encoding="utf-8"))
    accepted = set(table["accepted"])
    covered = set()
    notices = open(os.path.join(pkg, "THIRD_PARTY_NOTICES.txt"), encoding="utf-8").read()
    for c in components:
        for key in ("name", "license", "source", "linking"):
            if not c.get(key):
                errors.append(f"{c.get('id')}: no {key}")
        if not c.get("versions"):
            errors.append(f"{c['id']}: no version")
        if c["license"] not in accepted:
            errors.append(f"{c['id']}: license {c['license']} is not accepted")
        if c["license"].startswith("GPL-") and "WITH" not in c["license"]:
            errors.append(f"{c['id']}: GPL without an exception")
        for f in c["licenseFiles"]:
            p = os.path.join(pkg, f)
            if not os.path.isfile(p) or os.path.getsize(p) == 0:
                errors.append(f"{c['id']}: license file {f} is missing or empty")
        if c["name"] not in notices:
            errors.append(f"{c['id']}: not in THIRD_PARTY_NOTICES.txt")
        covered.update(c["files"])
    lib = os.path.join(pkg, "lib")
    for name in sorted(os.listdir(lib)):
        if os.path.isfile(os.path.join(lib, name)) and f"lib/{name}" not in covered:
            errors.append(f"lib/{name} belongs to no component")
    plugins = os.path.join(pkg, "lib", "qt6", "plugins")
    for dirpath, _dirs, files in os.walk(plugins):
        for name in files:
            rel = os.path.relpath(os.path.join(dirpath, name), pkg)
            if rel not in covered:
                errors.append(f"{rel} belongs to no component")
    site = os.path.join(pkg, "python", "site-packages")
    for name in sorted(os.listdir(site)):
        if name.endswith(".dist-info"):
            dist = name.split("-")[0]
            if not any(f == f"python/site-packages ({dist})" for f in covered):
                errors.append(f"the Python distribution {dist} belongs to no component")
    errors += corresponding_source_errors(components)
    if any("GPL" in c["license"] for c in components):
        for text in ("LGPL-2.1", "LGPL-3", "GPL-3"):
            if not os.path.exists(os.path.join(pkg, "licenses", "common", text)):
                errors.append(f"licenses/common/{text} is missing")
    return errors, len(components)


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    if len(argv) != 1:
        print(__doc__)
        return 2
    errors, count = validate(os.path.abspath(argv[0]))
    for e in errors[:40]:
        print(f"[licenses] ERROR {e}", file=sys.stderr)
    print(f"licenses: {'PASS' if not errors else 'FAIL'}: {count} components, every bundled library, plugin and Python package accounted for"
          if not errors else f"licenses: FAIL: {len(errors)} problems")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
