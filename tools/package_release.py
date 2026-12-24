"""Make a release archive from tested builds, in the layout of the published ones.

    python tools/package_release.py --host InDesign-2026 --version 1.2.1 --tested 21.6.1 --date 2026-12-12
        --commit <the commit it was built from> --certification C43 --report docs/<the test report>.md
        --note <file with what an update must know> --out build/release-1.2.1
        --engine build/Release-RouteX --panel build/Release-UI
        --sha256 InDesignStrokeEngine.pln=<of the tested file> --sha256 StrokeMasterUI.pln=<of the tested file>
    python tools/package_release.py --host Illustrator-2026 ... --plugin <.aip> --sha256 StrokeMasterRegionProbe.aip=<...>

The licenses come from the commit named, the installation text from tools/release/. The same input
gives the same bytes. Nothing is written when a binary is not the tested one, was built for another
InDesign, or holds a path of the machine it was built on. SHA256SUMS.txt covers every archive in the
output folder. Uploads nothing.
"""
import argparse
import datetime
import getpass
import hashlib
import json
import re
import socket
import string
import struct
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REPO = "https://github.com/VulpesNexus/strokemaster"
PLUGINS = {"InDesign": ("InDesignStrokeEngine.pln", "StrokeMasterUI.pln"), "Illustrator": ("StrokeMasterRegionProbe.aip",)}
# A source file's or debug file's full path, as compilers and libraries leave it in a binary.
BUILD_PATH = re.compile(rb"[A-Za-z]:[\\/][^\x00\r\n\"<>|]{1,400}?\.(?:cpp|hpp|cxx|c|h|inl|fr|rc|pdb|obj|lib)\b", re.I)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def machine_words():
    """What names this machine or its user, longest first. The repository's own name is public."""
    home = Path.home()
    words = {getpass.getuser(), socket.gethostname(), str(home), home.as_posix(), str(ROOT), ROOT.as_posix(), str(ROOT.parent), ROOT.parent.as_posix()}
    return sorted((w for w in words if len(w) > 2), key=len, reverse=True)


def leaks(data, words):
    """Kinds of private text found in a file, in UTF-8 or UTF-16. The text itself is never printed."""
    found = []
    for name, plain in (("UTF-8", data), ("UTF-16", data[::2]), ("UTF-16", data[1::2])):
        if BUILD_PATH.search(plain):
            found.append(f"a source path ({name})")
        text = plain.decode("latin-1") if name == "UTF-16" else plain.decode("utf-8", errors="replace")
        for word in words:
            edge = r"(?<![A-Za-z0-9])%s(?![A-Za-z0-9])" if re.fullmatch(r"[\w.-]+", word) else "%s"
            if re.search(edge % re.escape(word), text, re.I):
                found.append(f"a name of this machine ({name})")
                break
    return sorted(set(found))


def binary(path, expected):
    data = path.read_bytes()
    if digest(data) != expected:
        raise ValueError(f"{path.name} is not the tested file: its SHA-256 differs")
    header = struct.unpack_from("<I", data, 0x3C)[0] if data[:2] == b"MZ" and len(data) > 0x40 else 0
    if data[header:header + 4] != b"PE\0\0" or struct.unpack_from("<H", data, header + 4)[0] != 0x8664:
        raise ValueError(f"{path.name} is not a 64-bit Windows binary")
    return data


def committed(commit, path):
    """A file as the commit has it, so that a checkout's line endings do not reach the archive."""
    return subprocess.run(["git", "-C", str(ROOT), "show", f"{commit}:{path}"], check=True, capture_output=True).stdout


def install_text(app, values, note):
    text = (ROOT / "tools/release" / f"INSTALL-{app}.txt").read_text(encoding="ascii")
    return string.Template(text).substitute(values, note=note.strip() + "\n\n" if note.strip() else "").encode("ascii")


def source_text(app, year, version, commit, report):
    build = {"InDesign": "plugin/build-plugin.ps1", "Illustrator": "plugin/illustrator-probe/build_region_native.py"}[app]
    return (f"Corresponding source: {REPO}/tree/{commit}\n"
            f"Build instructions: {build} ({app}).\n"
            f"The external Adobe {app} {year} SDK and MSVC are required; SDK files are not redistributed.\n"
            f"Usage and limitations: {REPO}/blob/v{version}/docs/WHAT_TO_KNOW.md\n"
            f"Verification: {REPO}/blob/v{version}/{report}\n").encode("ascii")


def archive(path, folder, payload, manifest, date, words):
    """Write one archive: every file listed in manifest.json, sorted, dated `date`, and read back."""
    for name, data in payload.items():
        found = leaks(data, words)
        if found:
            raise ValueError(f"{name} holds {', '.join(found)}: not packaged")
    files = [dict(path=k, bytes=len(v), sha256=digest(v)) for k, v in sorted(payload.items())]
    payload = {**payload, "manifest.json": (json.dumps({**manifest, "files": files}, indent=2) + "\n").encode("utf-8")}
    try:
        with zipfile.ZipFile(path, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as z:
            for name, data in sorted(payload.items()):
                entry = zipfile.ZipInfo(f"{folder}/{name}", date_time=(date.year, date.month, date.day, 0, 0, 0))
                entry.compress_type = zipfile.ZIP_DEFLATED
                entry.external_attr = 0o644 << 16
                z.writestr(entry, data)
        with zipfile.ZipFile(path) as z:
            if z.testzip() or {n: z.read(n) for n in z.namelist()} != {f"{folder}/{k}": v for k, v in payload.items()}:
                raise ValueError("the archive does not read back as written")
    except FileExistsError:
        raise ValueError(f"{path.name} exists: use a new folder") from None
    return path


def with_resources(folder, name, expected, year):
    """An InDesign plugin's files: the .pln and its resources folder."""
    major = folder / "host-major.txt"
    if not major.is_file() or major.read_text(encoding="utf-8-sig").strip() != str(year - 2005):
        raise ValueError(f"{folder.name} was not built for InDesign {year} (host-major.txt)")
    stem = Path(name).stem
    resources = sorted(p for p in (folder / f"({stem} Resources)").rglob("*") if p.is_file())
    if not resources:
        raise ValueError(f"{folder.name} has no resources beside {name}")
    out = {f"Plug-Ins/{stem}/{name}": binary(folder / name, expected)}
    out.update({f"Plug-Ins/{stem}/{p.relative_to(folder).as_posix()}": p.read_bytes() for p in resources})
    return out


def main(argv=None):
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--host", required=True, choices=["InDesign-2026", "InDesign-2027", "Illustrator-2026", "Illustrator-2027"])
    a.add_argument("--version", required=True)
    a.add_argument("--tested", required=True, help="the host version it was tested on, such as 21.6.1")
    a.add_argument("--date", required=True, type=datetime.date.fromisoformat, help="the date of the files in the archive")
    a.add_argument("--commit", required=True, help="the commit the binaries were built from, in full")
    a.add_argument("--report", required=True, help="the document that records the tests, such as docs/REVIEW.md")
    a.add_argument("--certification", help="the certification run's label")
    a.add_argument("--note", type=Path, help="a text file for INSTALL.txt: what an update must know")
    a.add_argument("--sha256", action="append", default=[], metavar="NAME=HASH", help="the tested file's hash, one per binary")
    a.add_argument("--engine", type=Path)
    a.add_argument("--panel", type=Path)
    a.add_argument("--plugin", type=Path)
    a.add_argument("--out", required=True, type=Path)
    args = a.parse_args(argv)
    app, year = args.host.split("-")[0], int(args.host.split("-")[1])
    tested = dict(item.split("=", 1) for item in args.sha256)
    if not re.fullmatch(r"[0-9a-f]{40}", args.commit):
        a.error("--commit takes all 40 digits")
    if set(tested) != set(PLUGINS[app]):
        a.error(f"--sha256 is needed for {' and '.join(PLUGINS[app])}")
    if app == "InDesign" and not (args.engine and args.panel) or app == "Illustrator" and not args.plugin:
        a.error("--engine and --panel are needed for InDesign, --plugin for Illustrator")
    major = year - (2005 if app == "InDesign" else 1996)
    try:
        payload = {p: committed(args.commit, p) for p in ("LICENSE", "LICENSE-EXCEPTION")}
        payload["THIRD-PARTY/Clipper2-LICENSE.txt"] = committed(args.commit, "plugin/third_party/clipper2/LICENSE")
        if app == "InDesign":
            for folder, name in zip((args.engine, args.panel), PLUGINS[app]):
                payload.update(with_resources(folder.resolve(), name, tested[name], year))
        else:
            name = PLUGINS[app][0]
            payload[name] = binary(args.plugin, tested[name])
        note = args.note.read_text(encoding="ascii") if args.note else ""
        values = dict(version=args.version, year=year, major=major, tested=args.tested, other={2026: 2027, 2027: 2026}[year])
        payload["INSTALL.txt"] = install_text(app, values, note)
        payload["SOURCE.txt"] = source_text(app, year, args.version, args.commit, args.report)
        manifest = dict(version=args.version, host=f"{app} {year}", platform="Windows x64", sourceCommit=args.commit, binariesUnmodified=True)
        if args.certification:
            manifest["certification"] = args.certification
        args.out.mkdir(parents=True, exist_ok=True)
        # One Illustrator plugin serves its host versions; InDesign needs an archive for each.
        label = args.host if app == "InDesign" else app
        made = archive(args.out / f"StrokeMaster-{args.version}-{label}-Windows-x64.zip", f"StrokeMaster-{app}", payload, manifest, args.date, machine_words())
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        print(f"refused: {error}", file=sys.stderr)
        return 1
    sums = "".join(f"{digest(p.read_bytes())}  {p.name}\n" for p in sorted(args.out.glob("*.zip")))
    (args.out / "SHA256SUMS.txt").write_text(sums, encoding="ascii", newline="\n")
    print(f"{made.name}: {len(payload) + 1} files, {digest(made.read_bytes())}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
