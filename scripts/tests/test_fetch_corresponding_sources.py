"""The corresponding sources of a ZIP's LGPL libraries (tools/release/fetch_corresponding_sources.py;
REQ-CHAT-20261207-002, RES-REL-008).

From a small ZIP with a component list, a stand-in for dpkg and a stand-in for the archive: only the
LGPL components are fetched, by the source package and version their bundled packages were built
from; every file is checked against its .dsc; a package that is no longer the bundled version, a
file that does not match, and an LGPL component from no package each stop the tool with the reason.
A library inside a Python package is fetched from its declared source, and only while the file in
the ZIP still has the build ID the declaration names. Nothing here touches the network or the
machine's packages.
"""
import hashlib
import importlib.util
import json
import pathlib
import struct
import subprocess
import sys
import tempfile
import unittest
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
TOOL = ROOT / "tools" / "release" / "fetch_corresponding_sources.py"
spec = importlib.util.spec_from_file_location("fetch_corresponding_sources", TOOL)
fcs = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fcs)

COMPONENTS = [
    {"id": "gmp", "name": "GMP", "versions": ["2:6.3.0+dfsg-2ubuntu6.1"], "license": "LGPL-3.0-or-later", "packages": ["libgmp10"],
     "source": "https://gmplib.org/", "notes": ""},
    {"id": "nettle", "name": "Nettle", "versions": ["3.9.1-2.2build1.1"], "license": "LGPL-3.0-or-later",
     "packages": ["libhogweed6t64", "libnettle8t64"], "source": "", "notes": ""},
    {"id": "brotli", "name": "Brotli", "versions": ["1.1.0-2ubuntu0.1"], "license": "MIT", "packages": ["libbrotli1"], "source": "", "notes": ""},
    {"id": "numpy", "name": "NumPy (with libquadmath)", "versions": ["2.2.6"],
     "license": "BSD-3-Clause AND LGPL-2.1-or-later", "packages": [], "source": "https://numpy.org/ (the PyPI wheel)",
     "notes": "Its wheel bundles libquadmath."},
]
DPKG = {
    "libgmp10": "2:6.3.0+dfsg-2ubuntu6.1\tgmp\t2:6.3.0+dfsg-2ubuntu6.1\tinstalled",
    "libhogweed6t64": "3.9.1-2.2build1.1\tnettle\t3.9.1-2.2build1.1\tinstalled",
    "libnettle8t64": "3.9.1-2.2build1.1\tnettle\t3.9.1-2.2build1.1\tinstalled",
    "libbrotli1": "1.1.0-2ubuntu0.1\tbrotli\t1.1.0-2ubuntu0.1\tinstalled",
}


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def elf(build: bytes) -> bytes:
    """A minimal 64-bit ELF file whose only content is a note segment with a GNU build ID."""
    note = struct.pack("<III", 4, len(build), 3) + b"GNU\0" + build
    header = b"\x7fELF" + bytes([2, 1, 1, 0]) + bytes(8) + struct.pack("<HHIQQQIHHHHHH", 3, 62, 1, 0, 64, 0, 0, 64, 56, 1, 0, 0, 0)
    segment = struct.pack("<IIQQQQQQ", 4, 4, 120, 0, 0, len(note), len(note), 4)
    return header + segment + note


QUADMATH = bytes.fromhex("549b4c82347785459571c79239872ad31509dcf4")
SOURCE_RPM = b"the compiler's source package"
DECLARED = {"covers": "libquadmath (LGPL-2.1-or-later)", "inPackage": "python/site-packages/numpy.libs/libquadmath-*.so.0.0.0",
            "buildId": QUADMATH.hex(), "builtAs": "libquadmath-4.8.5-44.el7.x86_64 (CentOS 7)", "file": "gcc-4.8.5-44.el7.src.rpm",
            "url": "https://vault.example/gcc-4.8.5-44.el7.src.rpm", "bytes": len(SOURCE_RPM), "sha256": digest(SOURCE_RPM)}


class Archive:
    """A stand-in for Ubuntu's archive: a .dsc and the files it lists, per source package."""

    def __init__(self):
        self.files, self.asked = {}, []
        for source, version in (("gmp", "6.3.0+dfsg-2ubuntu6.1"), ("nettle", "3.9.1-2.2build1.1")):
            orig, debian = f"{source} upstream".encode(), f"{source} packaging".encode()
            names = (f"{source}_{version.split('-')[0]}.orig.tar.xz", f"{source}_{version}.debian.tar.xz")
            self.files[names[0]], self.files[names[1]] = orig, debian
            self.files[f"{source}_{version}.dsc"] = (
                f"Format: 3.0 (quilt)\nSource: {source}\nVersion: {version}\nChecksums-Sha1:\n 00 1 ignored\n"
                f"Checksums-Sha256:\n {digest(orig)} {len(orig)} {names[0]}\n {digest(debian)} {len(debian)} {names[1]}\n"
                f"Files:\n 00 {len(orig)} {names[0]}\n").encode()

    def get(self, url, target):
        self.asked.append(url)
        name = url.rsplit("/", 1)[1].replace("%2B", "+").replace("%3A", ":")
        target.write_bytes(self.files[name])


class FetchCorrespondingSources(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(prefix="resonant-sources-")
        self.base = pathlib.Path(self.tmp.name)
        self.zip = self.base / "RESONANT-Linux-x86_64-9.9.9.zip"
        with zipfile.ZipFile(self.zip, "w") as z:
            z.writestr("RESONANT-Linux-x86_64-9.9.9/licenses/third_party/components.json",
                       json.dumps({"format": "resonant.third-party", "version": 1, "components": COMPONENTS}))

    def tearDown(self):
        self.tmp.cleanup()

    def test_only_lgpl_components_are_planned_by_the_source_their_packages_were_built_from(self):
        components = fcs.components_of(self.zip)
        self.assertEqual(len(components), 4)
        sources, unfetched, problems = fcs.plan(components, query=lambda p: DPKG.get(p, ""))
        self.assertEqual(problems, [])
        self.assertEqual([(s["source"], s["version"]) for s in sources], [("gmp", "2:6.3.0+dfsg-2ubuntu6.1"), ("nettle", "3.9.1-2.2build1.1")])
        # Two packages of one source are one source package; the MIT component is not fetched.
        self.assertEqual(sources[1]["packages"], ["libhogweed6t64 3.9.1-2.2build1.1", "libnettle8t64 3.9.1-2.2build1.1"])
        self.assertEqual([c["id"] for c in unfetched], ["numpy"])
        # The epoch is in the archive's folder and not in the file's name.
        self.assertEqual(fcs.dsc_url("gmp", "2:6.3.0+dfsg-2ubuntu6.1"),
                         fcs.ARCHIVE + "/gmp/2%3A6.3.0%2Bdfsg-2ubuntu6.1/gmp_6.3.0%2Bdfsg-2ubuntu6.1.dsc")

    def test_a_package_that_is_no_longer_the_bundled_one_stops_the_plan(self):
        newer = dict(DPKG, libgmp10="2:6.3.0+dfsg-2ubuntu6.2\tgmp\t2:6.3.0+dfsg-2ubuntu6.2\tinstalled")
        _, _, problems = fcs.plan(COMPONENTS, query=lambda p: newer.get(p, ""))
        self.assertEqual(len(problems), 1)
        self.assertIn("libgmp10 is installed in version 2:6.3.0+dfsg-2ubuntu6.2, but the ZIP carries 2:6.3.0+dfsg-2ubuntu6.1", problems[0])
        gone = {k: v for k, v in DPKG.items() if k != "libnettle8t64"}
        _, _, problems = fcs.plan(COMPONENTS, query=lambda p: gone.get(p, ""))
        self.assertIn("the package libnettle8t64 is not installed", problems[0])
        removed = dict(DPKG, libgmp10="2:6.3.0+dfsg-2ubuntu6.1\tgmp\t2:6.3.0+dfsg-2ubuntu6.1\tconfig-files")
        _, _, problems = fcs.plan(COMPONENTS, query=lambda p: removed.get(p, ""))
        self.assertIn("libgmp10 is not installed", problems[0])

    def test_every_file_is_fetched_and_checked_against_its_dsc(self):
        archive = Archive()
        sources, unfetched, _ = fcs.plan(COMPONENTS, query=lambda p: DPKG.get(p, ""))
        out = self.base / "sources"
        out.mkdir()
        for s in sources:
            s["files"] = fcs.fetch(s, out, get=archive.get)
        self.assertEqual([f["name"] for f in sources[0]["files"]],
                         ["gmp_6.3.0+dfsg-2ubuntu6.1.dsc", "gmp_6.3.0+dfsg.orig.tar.xz", "gmp_6.3.0+dfsg-2ubuntu6.1.debian.tar.xz"])
        self.assertEqual((out / "nettle_3.9.1.orig.tar.xz").read_bytes(), b"nettle upstream")
        self.assertEqual(len(archive.asked), 6)
        # Fetched again, nothing that is already there and right is downloaded again.
        fcs.fetch(sources[0], out, get=archive.get)
        self.assertEqual(len(archive.asked), 6)
        fcs.write_manifest(out, self.zip.name, "ab" * 32, sources, unfetched)
        text = (out / "SOURCES.md").read_text()
        self.assertIn("| GMP | LGPL-3.0-or-later | libgmp10 2:6.3.0+dfsg-2ubuntu6.1 | gmp | 2:6.3.0+dfsg-2ubuntu6.1 |", text)
        self.assertIn("2 source packages, 6 files", text)
        self.assertIn("## Not fetched", text)
        self.assertIn("**NumPy (with libquadmath)** 2.2.6", text)
        sums = (out / "SHA256SUMS").read_text().splitlines()
        self.assertEqual(len(sums), 6)
        self.assertIn(f"{digest(b'gmp upstream')}  gmp_6.3.0+dfsg.orig.tar.xz", sums)

    def test_a_file_that_does_not_match_its_dsc_is_refused(self):
        archive = Archive()
        archive.files["gmp_6.3.0+dfsg.orig.tar.xz"] = b"something else"
        sources, _, _ = fcs.plan(COMPONENTS, query=lambda p: DPKG.get(p, ""))
        out = self.base / "sources"
        out.mkdir()
        with self.assertRaises(RuntimeError) as refused:
            fcs.fetch(sources[0], out, get=archive.get)
        self.assertIn("gmp_6.3.0+dfsg.orig.tar.xz does not match gmp_6.3.0+dfsg-2ubuntu6.1.dsc", str(refused.exception))

    def declaring(self, library: bytes, declaration=None) -> pathlib.Path:
        """A ZIP whose NumPy declares the source of the library it carries."""
        components = [dict(c, correspondingSource=[declaration or DECLARED]) if c["id"] == "numpy" else c for c in COMPONENTS]
        path = self.base / "RESONANT-Linux-x86_64-9.9.8.zip"
        with zipfile.ZipFile(path, "w") as z:
            z.writestr("RESONANT-Linux-x86_64-9.9.8/licenses/third_party/components.json", json.dumps({"components": components}))
            z.writestr("RESONANT-Linux-x86_64-9.9.8/python/site-packages/numpy.libs/libquadmath-96973f99.so.0.0.0", library)
        return path

    def test_the_build_id_of_a_library_is_read_from_its_note(self):
        self.assertEqual(fcs.build_id(elf(QUADMATH)), QUADMATH.hex())
        self.assertIsNone(fcs.build_id(b"not a library"))
        self.assertIsNone(fcs.build_id(elf(QUADMATH)[:100]))
        # A real one: this interpreter, when the system's readelf is there to compare with.
        r = subprocess.run(["readelf", "-n", sys.executable], capture_output=True, text=True) if pathlib.Path("/usr/bin/readelf").exists() else None
        if r is not None and "Build ID: " in r.stdout:
            self.assertEqual(fcs.build_id(pathlib.Path(sys.executable).read_bytes()), r.stdout.split("Build ID: ")[1].split()[0])

    def test_a_library_inside_a_python_package_is_fetched_from_its_declared_source(self):
        path = self.declaring(elf(QUADMATH))
        components = fcs.components_of(path)
        sources, unfetched, problems = fcs.plan(components, query=lambda p: DPKG.get(p, ""))
        # With a declared source the component is no longer one that nothing can be fetched for.
        self.assertEqual((unfetched, problems), ([], []))
        named, problems = fcs.declared(components, path)
        self.assertEqual(problems, [])
        self.assertEqual([(e["file"], e["inPackage"], e["buildId"]) for e in named],
                         [("gcc-4.8.5-44.el7.src.rpm", "python/site-packages/numpy.libs/libquadmath-96973f99.so.0.0.0", QUADMATH.hex())])
        out = self.base / "sources"
        out.mkdir()
        asked = []

        def get(url, target):
            asked.append(url)
            target.write_bytes(SOURCE_RPM)
        fcs.fetch_declared(named[0], out, get=get)
        fcs.fetch_declared(named[0], out, get=get)  # already there and right: not downloaded again
        self.assertEqual(asked, ["https://vault.example/gcc-4.8.5-44.el7.src.rpm"])
        with self.assertRaises(RuntimeError) as refused:
            fcs.fetch_declared(dict(named[0], sha256="0" * 64), out, get=get)
        self.assertIn("gcc-4.8.5-44.el7.src.rpm does not match its declaration", str(refused.exception))
        fcs.write_manifest(out, path.name, "ab" * 32, [], [], named)
        text = (out / "SOURCES.md").read_text()
        self.assertIn("## Libraries inside a Python package", text)
        self.assertIn(f"| libquadmath (LGPL-2.1-or-later) (NumPy (with libquadmath)) | python/site-packages/numpy.libs/libquadmath-96973f99.so.0.0.0 | "
                      f"`{QUADMATH.hex()}` | libquadmath-4.8.5-44.el7.x86_64 (CentOS 7) | gcc-4.8.5-44.el7.src.rpm |", text)
        self.assertNotIn("## Not fetched", text)
        self.assertEqual((out / "SHA256SUMS").read_text(), f"{digest(SOURCE_RPM)}  gcc-4.8.5-44.el7.src.rpm\n")

    def test_a_declared_source_holds_only_for_the_build_it_names(self):
        other = self.declaring(elf(bytes(range(20))))
        named, problems = fcs.declared(fcs.components_of(other), other)
        self.assertEqual(named, [])
        self.assertIn("has the build ID 000102030405060708090a0b0c0d0e0f10111213, and the declared source gcc-4.8.5-44.el7.src.rpm is that of "
                      f"the build {QUADMATH.hex()}", problems[0])
        r = subprocess.run([sys.executable, str(TOOL), str(other), "--output", str(self.base / "o"), "--plan"], capture_output=True, text=True, timeout=60)
        # (The plan also reports this machine's packages; the declaration's failure is among the reasons.)
        self.assertEqual(r.returncode, 1, r.stderr)
        self.assertIn("identify the library again", r.stderr)
        self.assertFalse((self.base / "o").exists())
        absent = self.declaring(elf(QUADMATH), dict(DECLARED, inPackage="python/site-packages/numpy.libs/libother-*.so"))
        _, problems = fcs.declared(fcs.components_of(absent), absent)
        self.assertIn("0 files in the ZIP match python/site-packages/numpy.libs/libother-*.so", problems[0])
        partial = self.declaring(elf(QUADMATH), {k: v for k, v in DECLARED.items() if k not in ("sha256", "url")})
        _, problems = fcs.declared(fcs.components_of(partial), partial)
        self.assertIn("a declared source states no url, sha256", problems[0])

    def test_every_lgpl_component_of_the_package_has_a_source_to_fetch(self):
        """The repository's table: a component under the LGPL comes from a distribution source package,
        or declares the source of each library it carries, completely."""
        table = json.loads((ROOT / "tools" / "release" / "third_party.json").read_text(encoding="utf-8"))["components"]
        declared = 0
        for cid, c in table.items():
            for d in c.get("correspondingSource", []):
                declared += 1
                self.assertRegex(d["buildId"], r"^[0-9a-f]{40}$", cid)
                self.assertRegex(d["sha256"], r"^[0-9a-f]{64}$", cid)
                self.assertTrue(d["url"].startswith("https://") and d["url"].endswith("/" + d["file"]), cid)
                self.assertGreater(d["bytes"], 0, cid)
                for key in ("covers", "inPackage", "builtAs"):
                    self.assertTrue(d.get(key), f"{cid}: {key}")
            if fcs.lgpl(c) and not c.get("match", {}).get("debSource"):
                self.assertTrue(any("LGPL" in d["covers"] for d in c.get("correspondingSource", [])),
                                f"{cid} is under the LGPL, comes from no distribution package and declares no source")
        self.assertGreaterEqual(declared, 2)

    def test_the_command_refuses_what_is_not_a_zip_with_a_component_list(self):
        r = subprocess.run([sys.executable, str(TOOL), str(self.base / "none.zip"), "--output", str(self.base / "o")],
                           capture_output=True, text=True, timeout=60)
        self.assertEqual(r.returncode, 2)
        self.assertIn("is not a file", r.stderr)
        empty = self.base / "empty.zip"
        with zipfile.ZipFile(empty, "w") as z:
            z.writestr("readme.txt", "nothing")
        r = subprocess.run([sys.executable, str(TOOL), str(empty), "--output", str(self.base / "o"), "--plan"],
                           capture_output=True, text=True, timeout=60)
        self.assertEqual(r.returncode, 2)
        self.assertIn("holds 0 files named licenses/third_party/components.json", r.stderr)
        self.assertFalse((self.base / "o").exists())


if __name__ == "__main__":
    unittest.main()
