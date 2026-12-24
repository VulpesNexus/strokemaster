"""tools/package_release.py: what it refuses, and that the same input gives the same archive.
Needs no build and no Adobe software: the binaries are minimal stand-ins."""
import contextlib
import hashlib
import io
import json
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import package_release  # noqa: E402


def sha(data):
    return hashlib.sha256(data).hexdigest()


def program(version="9.9.9", extra=b""):
    head = bytearray(0x80)
    head[:2] = b"MZ"
    head[0x3C] = 0x40
    head[0x40:0x46] = b"PE\0\0\x64\x86"
    return bytes(head) + version.encode("utf-16-le") + extra


HOSTS = ("Illustrator-2026", "Illustrator-2027", "InDesign-2026", "InDesign-2027")
MAJOR = {"Illustrator-2026": 30, "Illustrator-2027": 31, "InDesign-2026": 21, "InDesign-2027": 22}
PLUGIN = "2027/Illustrator/StrokeMasterRegionProbe.aip"
ENGINE = "2026/InDesign/InDesignStrokeEngine/InDesignStrokeEngine.pln"


def candidate():
    """The files of a complete candidate, by path."""
    files = {}
    for host, major in MAJOR.items():
        app, year = host.split("-")
        for name in package_release.PLUGINS[app]:
            stem = Path(name).stem
            home = f"{year}/{app}/" + (f"{stem}/" if app == "InDesign" else "")
            files[home + name] = program(extra=host.encode())
            files[home + "host-major.txt"] = b"%d\r\n" % major
            if app == "InDesign":
                files[home + f"({stem} Resources)/1.idrc"] = b"resource"
    return files


class PackageRelease(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.dir = Path(temp.name)
        self.commit = subprocess.run(["git", "-C", str(ROOT), "rev-parse", "HEAD"], check=True, capture_output=True, text=True).stdout.strip()

    def make(self, out="out", hosts=HOSTS, changed=None, later=None, noted=None):
        """Pack a candidate with files `changed` before its list was written, or `later`, after it (None: deleted)."""
        folder = Path(tempfile.mkdtemp(dir=self.dir))
        files = {**candidate(), **(changed or {})}
        for path, data in files.items():
            (folder / path).parent.mkdir(parents=True, exist_ok=True)
            (folder / path).write_bytes(data)
        sums = "".join(f"{sha(d)} *{p}\n" for p, d in files.items()).encode()
        (folder / "SHA256SUMS.txt").write_bytes(sums)
        for path, data in (later or {}).items():
            (folder / path).unlink() if data is None else (folder / path).write_bytes(data)
        note = self.dir / "note.txt"
        note.write_text("Documents are repaired.", encoding="ascii")
        said = io.StringIO()
        with contextlib.redirect_stderr(said), contextlib.redirect_stdout(said):
            code = package_release.main([
                *(a for h in hosts for a in ("--host", f"{h}={MAJOR[h]}.1")), "--version", "9.9.9", "--date", "2026-12-24", "--commit", self.commit,
                "--report", "docs/REVIEW.md", "--out", str(self.dir / out), "--candidate", str(folder), "--sums-sha256", noted or sha(sums),
                "--note", f"Illustrator={note}", "--certification", "Illustrator-2027=C1"])
        return code, said.getvalue()

    def assertRefused(self, why, **kwargs):
        code, said = self.make(**kwargs)
        self.assertEqual(code, 1, said)
        self.assertIn(why, said)
        self.assertFalse(list(self.dir.glob("out/*")), "nothing is written")

    def test_one_call_makes_every_archive(self):
        code, said = self.make()
        self.assertEqual(code, 0, said)
        self.assertEqual(self.make("again")[0], 0)
        names = [f"StrokeMaster-9.9.9-{h}-Windows-x64.zip" for h in HOSTS]
        self.assertEqual(sorted(p.name for p in (self.dir / "out").glob("*.zip")), names)
        archives = {n: (self.dir / "out" / n).read_bytes() for n in names}
        self.assertEqual(archives, {n: (self.dir / "again" / n).read_bytes() for n in names}, "the same input gives the same bytes")
        self.assertEqual((self.dir / "out/SHA256SUMS.txt").read_text(), "".join(f"{sha(d)}  {n}\n" for n, d in archives.items()))
        for host, data in zip(HOSTS, archives.values()):
            app, year = host.split("-")
            top = f"StrokeMaster-{app}/"
            with zipfile.ZipFile(io.BytesIO(data)) as z:
                held = {n[len(top):]: z.read(n) for n in z.namelist()}
            manifest = json.loads(held.pop("manifest.json"))
            self.assertEqual({f["path"]: f["sha256"] for f in manifest["files"]}, {n: sha(d) for n, d in held.items()})
            self.assertEqual((manifest["host"], manifest.get("certification")), (f"{app} {year}", "C1" if host == "Illustrator-2027" else None))
            plugins = [d for n, d in held.items() if n.endswith((".aip", ".pln"))]
            self.assertEqual(len(plugins), len(package_release.PLUGINS[app]))
            self.assertTrue(all(d.endswith(host.encode()) for d in plugins), "each archive holds its own year's plugins")
            install = held["INSTALL.txt"].decode("ascii")
            self.assertIn(f"StrokeMaster 9.9.9 for Adobe {app} {year} ({MAJOR[host]}.x)", install)
            self.assertIn(f"Tested on {app} {MAJOR[host]}.1.", install)
            self.assertNotIn("$", install)
            if app == "Illustrator":
                self.assertIn("Documents are repaired.", install)
                other = HOSTS[1 - HOSTS.index(host)]
                self.assertNotIn(other.split("-")[1], install, "only its own Illustrator is named")
                self.assertNotIn(f"\\{MAJOR[other]}", install, "and only its own folder")
        self.assertEqual(self.make()[0], 1, "an archive is never overwritten")

    def test_one_program_goes_out_alone(self):
        """As Illustrator in 1.2.2, with none of InDesign's files at hand."""
        code, said = self.make(hosts=HOSTS[:2], later={p: None for p in candidate() if "/InDesign/" in p})
        self.assertEqual(code, 0, said)
        names = [f"StrokeMaster-9.9.9-{h}-Windows-x64.zip" for h in HOSTS[:2]]
        self.assertEqual(sorted(p.name for p in (self.dir / "out").iterdir()), ["SHA256SUMS.txt", *names])
        self.assertEqual((self.dir / "out/SHA256SUMS.txt").read_text().split()[1::2], names)
        for name in names:
            with zipfile.ZipFile(self.dir / "out" / name) as z:
                self.assertEqual([n for n in z.namelist() if n.endswith((".aip", ".pln"))], ["StrokeMaster-Illustrator/StrokeMasterRegionProbe.aip"])
                self.assertFalse([n for n in z.namelist() if b"InDesign" in z.read(n) and "LICENSE" not in n], "nothing speaks of InDesign")

    def test_refusals(self):
        self.assertRefused("not the tested file", later={PLUGIN: program(extra=b"rebuilt")})
        self.assertRefused("No such file", later={PLUGIN: None})
        self.assertRefused("not the list of the tested files", noted="0" * 64)
        self.assertRefused("not built for Illustrator 2027", changed={PLUGIN.replace("StrokeMasterRegionProbe.aip", "host-major.txt"): b"30\n"})
        self.assertRefused("not built for InDesign 2026", changed={ENGINE.replace("InDesignStrokeEngine.pln", "host-major.txt"): b"22\n"})
        self.assertRefused("an older build?", changed={PLUGIN: program("9.9.8")})
        self.assertRefused("missing or not a 64-bit Windows binary", changed={ENGINE: b""})
        # Paths a compiler or a library could leave, spelled so that this file holds none.
        source = "D:" + "\\work\\boost\\throw.hpp"
        self.assertRefused("a source path (UTF-8)", changed={ENGINE: program(extra=source.encode() + b"\0")})
        self.assertRefused("a source path (UTF-16)", changed={PLUGIN: program(extra=source.encode("utf-16-le") + b"\0\0")})
        self.assertRefused("a source path (UTF-16)", changed={PLUGIN: program(extra=b"x" + source.encode("utf-16-le") + b"\0\0")})
        self.assertRefused("a name of this machine", changed={PLUGIN: program(extra=str(Path.home()).encode())})
        with self.assertRaises(SystemExit):
            self.make(hosts=HOSTS[1:])   # one year of Illustrator alone


if __name__ == "__main__":
    unittest.main()
