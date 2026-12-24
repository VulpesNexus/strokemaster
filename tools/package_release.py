"""Make the archives of a release from tested builds, in the layout of the published ones.

    python tools/package_release.py --version 1.2.2 --date 2026-12-24 --commit <the commit it was built from>
        --report docs/RELEASE_1.2.2.md --candidate <folder> --sums-sha256 <of its SHA256SUMS.txt> --out build/release-1.2.2
        --host Illustrator-2026=<version tested> --host Illustrator-2027=<...> [--host InDesign-2026=<...> --host InDesign-2027=<...>]
        [--certification InDesign-2026=<label>] [--note InDesign=<file with what an update must know>]

One call makes an archive for each host. A program goes out for both years or not at all; one program can go
out alone, as Illustrator did in 1.2.2, and then the other's files are not needed. The candidate
folder holds, for each year, Illustrator/StrokeMasterRegionProbe.aip and InDesign/<plugin>/<plugin>.pln with
its resources folder, each with the build's host-major.txt beside it, as the build scripts leave them.
Its SHA256SUMS.txt (sha256sum's format) lists every file and is written when the builds are made; its own
hash, noted then, stands for all the tested files.

The licenses come from the commit named, the installation text from tools/release/. The same input
gives the same bytes. No archive is written when a file is missing or not the tested one, or when a plugin
was built for another year, carries another version number, or holds a path of the machine it was built on.
Uploads nothing.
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
YEARS = (2026, 2027)
FIRST_YEAR = {"InDesign": 2005, "Illustrator": 1996}   # InDesign 2026 is version 21, Illustrator 2026 is 30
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


def tested_files(candidate, expected):
    """The tested files' hashes by path, from the candidate's own list."""
    data = (candidate / "SHA256SUMS.txt").read_bytes()
    if digest(data) != expected:
        raise ValueError("SHA256SUMS.txt is not the list of the tested files: its SHA-256 differs")
    return {line[66:]: line[:64] for line in data.decode("utf-8").splitlines()}


def plugin_files(candidate, sums, app, name, year, version):
    """One plugin's files from the candidate: the binary and, for InDesign, its resources folder."""
    stem = Path(name).stem
    home = f"{year}/{app}/" + (f"{stem}/" if app == "InDesign" else "")
    files = {p[len(home):]: (candidate / p).read_bytes() for p in sums if p.startswith(home)}
    for path, data in files.items():
        if digest(data) != sums[home + path]:
            raise ValueError(f"{home}{path} is not the tested file: its SHA-256 differs")
    major = files.get("host-major.txt", b"").decode("utf-8-sig").strip()
    if major != str(year - FIRST_YEAR[app]):
        raise ValueError(f"{home}{name} was not built for {app} {year} (host-major.txt)")
    data = files.get(name, b"")
    header = struct.unpack_from("<I", data, 0x3C)[0] if data[:2] == b"MZ" and len(data) > 0x40 else 0
    if data[header:header + 4] != b"PE\0\0" or struct.unpack_from("<H", data, header + 4)[0] != 0x8664:
        raise ValueError(f"{home}{name} is missing or not a 64-bit Windows binary")
    if version.encode("utf-16-le") not in data:
        raise ValueError(f"{home}{name} does not carry the version number {version}: an older build?")
    if app == "Illustrator":
        return {name: data}
    resources = {p: d for p, d in files.items() if p.startswith(f"({stem} Resources)/")}
    if not resources:
        raise ValueError(f"{home}{name} has no resources beside it")
    return {f"Plug-Ins/{stem}/{p}": d for p, d in {name: data, **resources}.items()}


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


def archive(path, folder, payload, manifest, date):
    """Write one archive: every file listed in manifest.json, sorted, dated `date`, and read back."""
    files = [dict(path=k, bytes=len(v), sha256=digest(v)) for k, v in sorted(payload.items())]
    payload = {**payload, "manifest.json": (json.dumps({**manifest, "files": files}, indent=2) + "\n").encode("utf-8")}
    with zipfile.ZipFile(path, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, data in sorted(payload.items()):
            entry = zipfile.ZipInfo(f"{folder}/{name}", date_time=(date.year, date.month, date.day, 0, 0, 0))
            entry.compress_type = zipfile.ZIP_DEFLATED
            entry.external_attr = 0o644 << 16
            z.writestr(entry, data)
    with zipfile.ZipFile(path) as z:
        if z.testzip() or {n: z.read(n) for n in z.namelist()} != {f"{folder}/{k}": v for k, v in payload.items()}:
            raise ValueError("the archive does not read back as written")
    return path


def pair(text):
    key, _, value = text.partition("=")
    if not value:
        raise argparse.ArgumentTypeError(f"{text}: expected NAME=VALUE")
    return key, value


def main(argv=None):
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--host", required=True, action="append", type=pair, metavar="HOST=VERSION",
                   help="Illustrator-2026, InDesign-2027, ..., and the host version it was tested on, such as 21.6.1")
    a.add_argument("--version", required=True)
    a.add_argument("--date", required=True, type=datetime.date.fromisoformat, help="the date of the files in the archives")
    a.add_argument("--commit", required=True, help="the commit the binaries were built from, in full")
    a.add_argument("--report", required=True, help="the document that records the tests, such as docs/REVIEW.md")
    a.add_argument("--candidate", required=True, type=Path, help="the folder with the tested builds")
    a.add_argument("--sums-sha256", required=True, help="the hash of the candidate's SHA256SUMS.txt")
    a.add_argument("--certification", action="append", default=[], type=pair, metavar="HOST=LABEL", help="a certification run's label")
    a.add_argument("--note", action="append", default=[], type=pair, metavar="PROGRAM=FILE", help="a text for INSTALL.txt: what an update must know")
    a.add_argument("--out", required=True, type=Path)
    args = a.parse_args(argv)
    hosts, notes, labels = dict(args.host), dict(args.note), dict(args.certification)
    apps = [app for app in PLUGINS if any(h.startswith(app + "-") for h in hosts)]
    if set(hosts) != {f"{app}-{year}" for app in apps for year in YEARS}:
        a.error("--host takes both years of a program: " + ", ".join(f"{app}-{year}" for app in PLUGINS for year in YEARS))
    if not set(notes) <= set(apps) or not set(labels) <= set(hosts):
        a.error("--note names a program and --certification a host that is packed here")
    if not re.fullmatch(r"[0-9a-f]{40}", args.commit):
        a.error("--commit takes all 40 digits")
    made = []
    try:
        licenses = {p: committed(args.commit, p) for p in ("LICENSE", "LICENSE-EXCEPTION")}
        licenses["THIRD-PARTY/Clipper2-LICENSE.txt"] = committed(args.commit, "plugin/third_party/clipper2/LICENSE")
        sums, words, ready = tested_files(args.candidate, args.sums_sha256), machine_words(), []
        for host, tested in hosts.items():
            app, year = host.split("-")[0], int(host.split("-")[1])
            payload = dict(licenses)
            for name in PLUGINS[app]:
                payload.update(plugin_files(args.candidate, sums, app, name, year, args.version))
            values = dict(version=args.version, year=year, major=year - FIRST_YEAR[app], tested=tested, other=sum(YEARS) - year)
            note = Path(notes[app]).read_text(encoding="ascii") if app in notes else ""
            payload["INSTALL.txt"] = install_text(app, values, note)
            payload["SOURCE.txt"] = source_text(app, year, args.version, args.commit, args.report)
            for name, data in payload.items():
                found = leaks(data, words)
                if found:
                    raise ValueError(f"{name} holds {', '.join(found)}: not packaged")
            manifest = dict(version=args.version, host=f"{app} {year}", platform="Windows x64", sourceCommit=args.commit, binariesUnmodified=True)
            if host in labels:
                manifest["certification"] = labels[host]
            path = args.out / f"StrokeMaster-{args.version}-{host}-Windows-x64.zip"
            if path.exists():
                raise ValueError(f"{path.name} exists: use a new folder")
            ready.append((path, f"StrokeMaster-{app}", payload, manifest))
        args.out.mkdir(parents=True, exist_ok=True)
        for path, folder, payload, manifest in ready:
            made.append(archive(path, folder, payload, manifest, args.date))
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        print(f"refused: {error}", file=sys.stderr)
        return 1
    hashes = {p.name: digest(p.read_bytes()) for p in sorted(args.out.glob("*.zip"))}
    (args.out / "SHA256SUMS.txt").write_text("".join(f"{h}  {n}\n" for n, h in hashes.items()), encoding="ascii", newline="\n")
    for path in made:
        print(f"{path.name}: {hashes[path.name]}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
