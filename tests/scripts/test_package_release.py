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


def program(extra=b""):
    head = bytearray(0x80)
    head[:2] = b"MZ"
    head[0x3C] = 0x40
    head[0x40:0x46] = b"PE\0\0\x64\x86"
    return bytes(head) + b"code" + extra


class PackageRelease(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.dir = Path(temp.name)
        self.commit = subprocess.run(["git", "-C", str(ROOT), "rev-parse", "HEAD"], check=True, capture_output=True, text=True).stdout.strip()

    def build(self, name, extra=b"", major="21"):
        folder = self.dir / name.split(".")[0]
        resources = folder / f"({folder.name} Resources)"
        resources.mkdir(parents=True, exist_ok=True)
        (folder / name).write_bytes(program(extra))
        (folder / "host-major.txt").write_text(major)
        (resources / "1.idrc").write_bytes(b"resource")
        return folder

    def make(self, out="out", engine=b"", major="21", tested=None):
        folders = [self.build("InDesignStrokeEngine.pln", engine, major), self.build("StrokeMasterUI.pln", b"", major)]
        hashes = [hashlib.sha256((f / f"{f.name}.pln").read_bytes()).hexdigest() for f in folders]
        said = io.StringIO()
        with contextlib.redirect_stderr(said), contextlib.redirect_stdout(said):
            code = package_release.main([
                "--host", "InDesign-2026", "--version", "9.9.9", "--tested", "21.0", "--date", "2026-12-24", "--commit", self.commit,
                "--report", "docs/REVIEW.md", "--out", str(self.dir / out), "--engine", str(folders[0]), "--panel", str(folders[1]),
                "--sha256", f"InDesignStrokeEngine.pln={tested or hashes[0]}", "--sha256", f"StrokeMasterUI.pln={hashes[1]}"])
        return code, said.getvalue()

    def assertRefused(self, why, **kwargs):
        code, said = self.make(**kwargs)
        self.assertEqual(code, 1, said)
        self.assertIn(why, said)
        self.assertFalse(list(self.dir.glob("out/*.zip")), "nothing is written")

    def test_archive(self):
        self.assertEqual(self.make()[0], 0)
        self.assertEqual(self.make("again")[0], 0)
        name = "StrokeMaster-9.9.9-InDesign-2026-Windows-x64.zip"
        data = (self.dir / "out" / name).read_bytes()
        self.assertEqual(data, (self.dir / "again" / name).read_bytes(), "the same input gives the same bytes")
        self.assertEqual((self.dir / "out/SHA256SUMS.txt").read_text(), f"{hashlib.sha256(data).hexdigest()}  {name}\n")
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            manifest = json.loads(z.read("StrokeMaster-InDesign/manifest.json"))
            listed = {f["path"]: f["sha256"] for f in manifest["files"]}
            held = {n.split("/", 1)[1]: hashlib.sha256(z.read(n)).hexdigest() for n in z.namelist() if not n.endswith("manifest.json")}
            install = z.read("StrokeMaster-InDesign/INSTALL.txt").decode("ascii")
        self.assertEqual(listed, held)
        self.assertIn("StrokeMaster 9.9.9 for Adobe InDesign 2026 (21.x)", install)
        self.assertNotIn("$", install)
        self.assertEqual(self.make()[0], 1, "an archive is never overwritten")

    def test_refusals(self):
        self.assertRefused("not the tested file", tested="0" * 64)
        self.assertRefused("not built for InDesign 2026", major="22")
        # Paths a compiler or a library could leave, spelled so that this file holds none.
        source = "D:" + "\\work\\boost\\throw.hpp"
        self.assertRefused("a source path (UTF-8)", engine=source.encode() + b"\0")
        self.assertRefused("a source path (UTF-16)", engine=source.encode("utf-16-le") + b"\0\0")
        self.assertRefused("a source path (UTF-16)", engine=b"x" + source.encode("utf-16-le") + b"\0\0")
        self.assertRefused("a name of this machine", engine=str(Path.home()).encode())


if __name__ == "__main__":
    unittest.main()
