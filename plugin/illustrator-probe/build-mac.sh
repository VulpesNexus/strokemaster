#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Vixen420. With an Adobe SDK linking exception: see LICENSE-EXCEPTION.
#
# StrokeMaster for Illustrator on macOS, with its menu in place of the panel: runs the suites, builds a universal bundle,
# signs it ad hoc, checks it, and packs it. The counterpart of build_region_native.py. It installs nothing and starts no
# Adobe program.
#
#     bash plugin/illustrator-probe/build-mac.sh <Illustrator SDK> [<output folder>]
#
# The SDK's year decides which Illustrator the build is for (30 is 2026, 31 is 2027); 103 of its files are read.
# Environment: STROKEMASTER_ROOT, ARCHS ("arm64 x86_64"), MIN_MACOS (12.0), DEVELOPER_DIR (else Xcode 16.2 if installed), JOBS (how many
# programs at a time, else as many as the machine has cores), CORES_FROM (the output folder of the other year's build, just made).
# macOS brings bash 3.2: "set -e" passes over a failing subshell there, and an empty array counts as unset. In every bash, it
# passes over a program that fails inside "$(...)" among the words of another command.

set -euo pipefail
export LC_ALL=C                      # Adobe's headers are not all UTF-8, which macOS' own tr and sed refuse
unset MACOSX_DEPLOYMENT_TARGET       # the options below say it

die() { echo "build-mac: $*" >&2; exit 1; }
say() { echo "== $*"; }

[ $# -ge 1 ] || die "usage: build-mac.sh <Illustrator SDK> [<output folder>]"
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
root=$(cd "${STROKEMASTER_ROOT:-$here/../..}" && pwd)
sdk=$(cd "$1" && pwd)
archs=${ARCHS:-arm64 x86_64}
min_macos=${MIN_MACOS:-12.0}
probe="$root/plugin/illustrator-probe"
native="$root/tests/native-repaint"
api="$sdk/illustratorapi"
name=StrokeMasterRegionProbe         # the name scripts address, on both systems
entry=PluginMain
bundle_id=org.strokemaster.illustrator

for f in "$probe/RegionProbe.cpp" "$probe/StrokeMasterMenu.h" "$api/illustrator/AITypes.h" "$api/illustrator/AIUser.h" "$sdk/tools/pipl/create_pipl.py"; do
    [ -f "$f" ] || die "missing: ${f##*/}"
done
major=$(tr -d '\r' < "$api/illustrator/AITypes.h" |
    sed -n 's/^#define[[:space:]][[:space:]]*kPluginInterfaceVersion[[:space:]][[:space:]]*kPluginInterfaceVersion\([0-9][0-9]\)[0-9][0-9][0-9].*/\1/p')
[ -n "$major" ] || die "cannot read the Illustrator version from the SDK (kPluginInterfaceVersion in AITypes.h)"
year=$((major + 1996))
version=$(tr -d '\r' < "$root/plugin/ui/StrokeMasterAboutRes.h" |
    awk '$1 == "#define" && $2 ~ /^SM_VERSION_(MAJOR|MINOR|PATCH)$/ { printf "%s%s", dot, $3; dot = "." }')
[ -n "$version" ] || die "cannot read the version from plugin/ui/StrokeMasterAboutRes.h"
test_=$(tr -d '\r' < "$probe/StrokeMasterMenu.h" | awk '$1 == "#define" && $2 == "SM_MAC_TEST" { print $3 }')
[ -n "$test_" ] || die "cannot read the number of the test build from StrokeMasterMenu.h (SM_MAC_TEST)"
label="$version, Mac test $test_"    # as the plugin says it

out=${2:-$probe/build/region-mac-AI$major}
mkdir -p "$out"
out=$(cd "$out" && pwd)
bundle="$out/$name.aip"
rm -rf "$out/obj" "$out/tests" "$out/log" "$out/cores.txt" "$out/$name.dSYM" "$bundle"
mkdir -p "$out/obj" "$out/tests" "$out/log" "$bundle/Contents/MacOS" "$bundle/Contents/Resources/pipl"

if [ -z "${DEVELOPER_DIR:-}" ] && [ -d /Applications/Xcode_16.2.app ]; then   # Adobe names this one for both years
    export DEVELOPER_DIR=/Applications/Xcode_16.2.app/Contents/Developer
fi
cxx=$(xcrun --find clang++)
sysroot=$(xcrun --sdk macosx --show-sdk-path)
say "StrokeMaster $label, for Illustrator $year, macOS $min_macos and later: $archs"
"$cxx" --version | sed -n 1p

# --- Options ----------------------------------------------------------------------------------------------------
# As the Windows project: what sees Adobe's headers is not optimized, the geometry is. -ffp-contract=off: clang would
# otherwise fuse multiplications and additions on Apple silicon, and the geometry would round differently from Windows.
common=(-isysroot "$sysroot" "-mmacosx-version-min=$min_macos" -std=c++17 -stdlib=libc++ -g -DNDEBUG -ffp-contract=off -fno-strict-aliasing
    -fno-caret-diagnostics "-ffile-prefix-map=$root=strokemaster" "-ffile-prefix-map=$sdk=illustrator-sdk" -I "$root/plugin/third_party/clipper2/include")
host=(-O0 -DPROBE_TRACE -include "$probe/MacPrefix.h" -isystem "$api/illustrator" -isystem "$api/ate" -isystem "$api/pica_sp")

# --- At the same time --------------------------------------------------------------------------------------------------
# As many programs run at a time as the machine has cores. Each has a file for what it says, and one for how it ended, because
# bash 3.2 cannot wait for whichever ends first. "finish" waits for all of them and names every one that failed. Of a compiler's
# messages, the log gets their places and texts, never a line of source.
lanes=${JOBS:-$(sysctl -n hw.ncpu 2>/dev/null || echo 2)}
started=""
busy() { local what n=0; for what in $started; do [ -e "$out/obj/$what.ended" ] || n=$((n + 1)); done; echo "$n"; }
start() {    # <what> <program> <arguments>
    local what=$1
    shift
    while [ "$(busy)" -ge "$lanes" ]; do sleep 0.2; done
    { code=0; "$@" > "$out/log/$what.txt" 2>&1 || code=$?; echo "$code" > "$out/obj/$what.ended"; } &
    started="$started $what"
}
finish() {   # <what a failure is called>
    local what failed=""
    wait
    for what in $started; do
        if [ "$(cat "$out/obj/$what.ended" 2>/dev/null)" = 0 ]; then continue; fi
        failed="$failed $what"
        echo "-- $what:" >&2
        case $what in
            *-run) tail -5 "$out/log/$what.txt" ;;
            *) grep -E ': (fatal )?error: |^ld: |Undefined symbols' "$out/log/$what.txt" | sed -e 's|^.*/\([^/]*:[0-9]\)|\1|' | head -20 ;;
        esac >&2 || true
    done
    started=""
    [ -z "$failed" ] || die "$1:$failed"
}
object() {   # <source> <options>: compiles it for each processor
    local source=$1 what arch
    shift
    what=${source##*/}
    what=${what%.cpp}
    for arch in $archs; do start "$what-$arch" "$cxx" "${common[@]}" -arch "$arch" "$@" -c "$source" -o "$out/obj/$arch/$what.o"; done
}
suite() {    # <its object> <further objects>: links it for each processor
    local arch each parts
    for arch in $archs; do
        parts=()
        for each; do parts+=("$out/obj/$arch/$each.o"); done
        start "$1-$arch-link" "$cxx" "${common[@]}" -arch "$arch" "${parts[@]}" -framework CoreFoundation -o "$out/tests/$1.$arch"
    done
}
can_run() { arch "-$1" /usr/bin/true 2>/dev/null; }   # Intel code runs on Apple silicon through Rosetta
runs=""
not_run=""      # set where this machine cannot run something: the archive is not for testers then
for arch in $archs; do
    mkdir -p "$out/obj/$arch"
    if can_run "$arch"; then runs="$runs $arch"; else not_run=yes; fi
done

# --- The suites and the plugin -------------------------------------------------------------------------------------------
# The geometry and the suites that need no Adobe SDK are the same for both years. A second build in the same run takes them from the
# first (CORES_FROM) if the first one's record names the same commit, compiler, and machine.
core_suites="MiterCoreTests IllustratorContourTests StrokeBehindCoreTests TopologyAdapterTests"
host_suites="AppearanceTests RegionProbeTests MenuTests RegionSdkOutputTests StrokeBehindTests TextBehindTests"
commit=$(git -C "$root" rev-parse HEAD 2>/dev/null || true)
changes() { git -C "$root" status --porcelain 2>/dev/null || echo "not known"; }      # says nothing when nothing is changed
key="commit ${commit:-not known}$([ -z "$(changes)" ] || echo ", changed since"); $("$cxx" --version | sed -n 1p); $sysroot; macOS $min_macos; built for $archs; run on$runs"
taken=""
if [ -n "${CORES_FROM:-}" ] && [ -n "$commit" ] && [ -z "$(changes)" ] && [ "$(sed -n 1p "$CORES_FROM/cores.txt" 2>/dev/null)" = "$key" ]; then
    taken=${CORES_FROM##*/}
    for arch in $archs; do
        for t in IseRegionCore IseClipper2 TopologyNone; do cp -p "$CORES_FROM/obj/$arch/$t.o" "$out/obj/$arch/" 2>/dev/null || taken=""; done
    done
fi

say "Compiling, $lanes at a time"
if [ -z "$taken" ]; then
    for t in "$native/MiterCoreTests" "$native/IllustratorContourTests" "$native/StrokeBehindCoreTests" "$probe/TopologyAdapterTests" "$probe/TopologyNone" \
        "$root/plugin/source/IseRegionCore" "$root/plugin/source/IseClipper2"; do object "$t.cpp" -O2; done
fi
for t in RegionProbe $host_suites; do object "$probe/$t.cpp" "${host[@]}"; done
object "$api/illustrator/IAIUnicodeString.cpp" "${host[@]}"
finish "does not compile"

if [ -z "$taken" ]; then
    for t in MiterCoreTests IllustratorContourTests; do suite "$t" IseRegionCore IseClipper2; done
    suite StrokeBehindCoreTests
    suite TopologyAdapterTests TopologyNone
fi
for t in AppearanceTests RegionProbeTests MenuTests; do suite "$t" IseRegionCore IseClipper2 IAIUnicodeString; done
for t in RegionSdkOutputTests StrokeBehindTests TextBehindTests; do suite "$t"; done
# The plugin is a Mach-O bundle that exports the entry point only, as Probe.def does.
slices=()
for arch in $archs; do
    parts=()
    for t in RegionProbe TopologyNone IAIUnicodeString IseRegionCore IseClipper2; do parts+=("$out/obj/$arch/$t.o"); done
    start "$name-$arch-link" "$cxx" "${common[@]}" -arch "$arch" -bundle -Wl,-dead_strip "-Wl,-exported_symbol,_$entry" "${parts[@]}" -framework CoreFoundation -o "$out/obj/$name.$arch"
    slices+=("$out/obj/$name.$arch")
done
finish "does not link"

say "The suites, $lanes at a time"
tell() {     # <suites>: what each one said, for each processor
    local suite arch said
    for suite; do
        for arch in $archs; do
            said="built, but this machine cannot run it"
            case " $runs " in *" $arch "*) said=$(grep -E '[0-9]+ ' "$out/log/$suite-$arch-run.txt" | tail -1) || die "$suite says nothing on $arch" ;; esac
            echo "-- $arch $suite: $said"
        done
    done
}
# Each in a folder of its own, for its temporary files, too: a suite runs for both processors at the same time.
alone() { mkdir -p "$1" && cd "$1" && shift && TMPDIR=$PWD "$@"; }
to_run=$host_suites
[ -n "$taken" ] || to_run="$host_suites $core_suites"
for t in $to_run; do
    for arch in $runs; do start "$t-$arch-run" alone "$out/tests/$t-$arch" arch "-$arch" "$out/tests/$t.$arch"; done
done
finish "fails"
if [ -n "$taken" ]; then cp "$CORES_FROM/cores.txt" "$out/cores.txt"; else { echo "$key"; tell $core_suites; } > "$out/cores.txt"; fi
for arch in $archs; do
    [ "$(grep -c "^-- $arch " "$out/cores.txt")" = "$(echo $core_suites | wc -w | tr -d ' ')" ] || die "the record of the suites without Adobe's SDK is not complete for $arch"
done
echo "Those without Adobe's SDK${taken:+, taken from the build in $taken (same commit, compiler, and machine)}:"
sed 1d "$out/cores.txt"
echo "Those that imitate Illustrator:"
tell $host_suites

say "The plugin"
xcrun lipo -create "${slices[@]}" -output "$out/obj/$name"
xcrun dsymutil "$out/obj/$name" -o "$out/$name.dSYM"        # reads a crash report from the tester's Mac; never handed on
xcrun strip -S -x -o "$bundle/Contents/MacOS/$name" "$out/obj/$name"

# --- The bundle -----------------------------------------------------------------------------------------------------
res="$bundle/Contents/Resources"
if ! (cd "$res/pipl" && python3 -B "$sdk/tools/pipl/create_pipl.py" -input "[{\"name\":\"$name\",\"entry_point\":\"$entry\"}]") > "$out/obj/pipl.txt" 2>&1; then
    # Python shows lines of the tool's source, so only the places and the last line are passed on.
    { grep '^  File ' "$out/obj/pipl.txt" | sed 's|"/.*/|"|'; tail -1 "$out/obj/pipl.txt" | cut -c1-200; } >&2 || true
    die "create_pipl.py failed"
fi
for word in SPEA mi32 "$entry" "$name"; do grep -a -q "$word" "$res/pipl/plugin.pipl" || die "the PiPL lacks $word"; done
# A resource file without resources, as Apple's Rez writes it: Illustrator 2027 refuses a bundle that has none. The map at
# its end repeats the header, as in every published plugin looked at.
rsrc_head() { printf '\0\0\1\0\0\0\1\0\0\0\0\0\0\0\0\036'; }
{ rsrc_head; head -c 240 /dev/zero; rsrc_head; printf '\0\0\0\0\0\0\0\0\0\034\0\036\377\377'; } > "$res/$name.rsrc"
[ "$(shasum -a 256 < "$res/$name.rsrc" | cut -c1-16)" = 40dc81615e0c31b2 ] || die "the empty resource file is not the one Rez writes"
printf 'ARPIART5' > "$bundle/Contents/PkgInfo"
{
    printf '%s\n' '<?xml version="1.0" encoding="UTF-8"?>' '<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">' '<plist version="1.0">' '<dict>'
    while IFS='=' read -r key value; do printf '\t<key>%s</key>\n\t<string>%s</string>\n' "$key" "$value"; done <<EOF
CFBundleDevelopmentRegion=en
CFBundleDisplayName=StrokeMaster
CFBundleExecutable=$name
CFBundleGetInfoString=StrokeMaster $label, for Illustrator $year
CFBundleIdentifier=$bundle_id
CFBundleInfoDictionaryVersion=6.0
CFBundleName=$name
CFBundlePackageType=ARPI
CFBundleShortVersionString=$version
CFBundleSignature=ART5
CFBundleVersion=$version
LSMinimumSystemVersion=$min_macos
EOF
    printf '\t<key>%s</key>\n\t<true/>\n' CSResourcesFileMapped LSRequiresCarbon
    printf '%s\n' '</dict>' '</plist>'
} > "$bundle/Contents/Info.plist"
plutil -lint "$bundle/Contents/Info.plist"
codesign --force --sign - --timestamp=none "$bundle"        # last: it seals every file above
codesign --verify --strict --verbose=2 "$bundle"

# --- What can be checked without Illustrator --------------------------------------------------------------------------
say "Checks"
binary="$bundle/Contents/MacOS/$name"
sorted() { tr ' ' '\n' | sort | xargs; }
[ "$(xcrun lipo -archs "$binary" | sorted)" = "$(echo "$archs" | sorted)" ] || die "not all processors are in the binary"
for arch in $archs; do
    exported=$(xcrun nm -arch "$arch" -gUj "$binary" | tr -d '\r' | sort -u | xargs)
    [ "$exported" = "_$entry" ] || die "$arch exports: $exported"
    libraries=$(xcrun otool -arch "$arch" -L "$binary" | tr -d '\r' | sed 1d | awk '{ print $1 }') || die "otool fails on $arch"
    grep -q '^/usr/lib/libSystem' <<< "$libraries" || die "otool does not list the libraries of $arch"      # every program has this one
    foreign=$(grep -v -E '^(/usr/lib/|/System/Library/)' <<< "$libraries" || true)
    [ -z "$foreign" ] || die "$arch needs a library that a Mac does not bring: $foreign"
done
if grep -a -q -F -e "$HOME" -e "$root" -e "$sdk" "$binary"; then die "the binary names a folder of this machine"; fi
grep -a -q -F "$label" "$binary" || die "the binary does not say that it is $label"
cat > "$out/obj/loadcheck.c" <<'EOF'
#include <CoreFoundation/CoreFoundation.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
int main(int argc, char** argv) {   /* as a host does: load the bundle, find the entry point and the PiPL, call it once without a message */
    if (argc < 2) return 2;
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*)argv[1], (CFIndex)strlen(argv[1]), true);
    CFBundleRef bundle = url ? CFBundleCreate(NULL, url) : NULL;
    CFErrorRef error = NULL;
    if (!bundle) { puts("not a bundle"); return 3; }
    if (!CFBundleLoadExecutableAndReturnError(bundle, &error)) { if (error) CFShow(error); return 4; }
    int (*entry)(char*, char*, void*) = (int (*)(char*, char*, void*))CFBundleGetFunctionPointerForName(bundle, CFSTR("PluginMain"));
    CFURLRef pipl = CFBundleCopyResourceURL(bundle, CFSTR("plugin"), CFSTR("pipl"), CFSTR("pipl"));
    UInt32 type = 0, creator = 0;
    CFBundleGetPackageInfo(bundle, &type, &creator);
    int answer = entry ? entry(NULL, NULL, NULL) : 0;
    printf("entry point %s, answer %08x, PiPL %s, type %08x\n", entry ? "found" : "MISSING", (unsigned)answer, pipl ? "found" : "MISSING", (unsigned)type);
    return entry && pipl && answer == 0x5041524d && type == 0x41525049 ? 0 : 5;   /* 'PARM', 'ARPI' */
}
EOF
ran=""
for arch in $archs; do
    "$cxx" -arch "$arch" -isysroot "$sysroot" "-mmacosx-version-min=$min_macos" -Wno-deprecated-declarations -x c "$out/obj/loadcheck.c" -framework CoreFoundation -o "$out/tests/loadcheck.$arch"
    if can_run "$arch"; then
        said=$(arch "-$arch" "$out/tests/loadcheck.$arch" "$bundle" 2>&1) || die "$arch does not load: $said"
        echo "-- $arch loads: $said"
        ran="$ran $arch"
    else
        echo "-- $arch: this machine cannot load it"
        not_run=yes
    fi
done

# --- What the tester gets -------------------------------------------------------------------------------------------------
# The plugin, how to install it, a page to try it on, a report, a script for when it does not load, the licenses, and where the
# source is. The texts are written with Unix line ends, whatever the checkout has.
folder="StrokeMaster-$version-Illustrator-$year-macOS-test$test_"
stage="$out/pack/$folder"
release="$root/tools/release"
rm -rf "$out/pack"
mkdir -p "$stage/THIRD-PARTY"
cp -R "$bundle" "$stage/"
unix() { tr -d '\r' < "$1" > "$stage/$2"; }
unix "$root/tools/jsx/mac-test-page.jsx" "1 Test page.jsx"
unix "$root/tools/jsx/mac-report.jsx" "2 Report.jsx"
unix "$release/If it does not load.sh" "If it does not load.sh"
unix "$root/LICENSE" LICENSE
unix "$root/LICENSE-EXCEPTION" LICENSE-EXCEPTION
unix "$root/plugin/third_party/clipper2/LICENSE" THIRD-PARTY/Clipper2-LICENSE.txt
case $major in 30) least=30.8 ;; *) least=$major.0 ;; esac    # the oldest that the plugin was tried in
other=$((year == 2026 ? 2027 : 2026))
sed -e "s/\\\$version/$version/g" -e "s/\\\$test/$test_/g" -e "s/\\\$year/$year/g" -e "s/\\\$least/$least/g" -e "s/\\\$other/$other/g" \
    < "$release/INSTALL-Illustrator-macOS.txt" | tr -d '\r' > "$stage/INSTALL.txt"
if grep -q '\$[a-z]' "$stage/INSTALL.txt"; then die "INSTALL.txt has a word that was not filled in"; fi
cat > "$stage/SOURCE.txt" <<EOF
Corresponding source: https://github.com/VulpesNexus/strokemaster/tree/$commit
Build instructions: plugin/illustrator-probe/build-mac.sh.
Xcode and the Adobe Illustrator $year SDK are required. SDK files are not redistributed.
Usage and limitations: https://github.com/VulpesNexus/strokemaster/blob/v$version/docs/WHAT_TO_KNOW.md
That page describes the Windows version. On the Mac, Correct automatically is off at first, and Window > StrokeMaster is a menu.
EOF
# An archive that lacks something is still made, to look at, but its name keeps it from being handed out.
lacks=""
if [ -f "$release/mac-test-page.png" ]; then cp "$release/mac-test-page.png" "$stage/expected.png"; else lacks="$lacks, expected.png (the test page after Correct Selection)"; fi
if [ -z "$commit" ] || [ -n "$(changes)" ]; then lacks="$lacks, a commit that SOURCE.txt can name"; fi
if [ -n "$not_run" ]; then lacks="$lacks, a run of every suite and of the load check on every processor"; fi
if grep -r -a -q -F -e "$HOME" -e "$root" -e "$sdk" "$stage"; then die "a file for the tester names a folder of this machine"; fi

# --- The archive and the record -------------------------------------------------------------------------------------------
echo "$major" > "$out/host-major.txt"
digest=$(shasum -a 256 < "$binary" | cut -c1-64) || digest=""
[ ${#digest} -eq 64 ] || die "no SHA-256 of the binary"
cat > "$out/artifact.json" <<EOF
{
  "plugin": "$name",
  "version": "$label",
  "illustratorMajor": $major,
  "architectures": "$archs",
  "minimumMacOS": "$min_macos",
  "binarySha256": "$digest",
  "signature": "ad hoc",
  "loadedOn": "$(echo $ran)",
  "suitesWithoutSdk": "${taken:-run in this build}",
  "commit": "$commit",
  "hostTested": false
}
EOF
cat "$out/artifact.json"
archive="$out/$folder${lacks:+-NOT-FOR-TESTERS}.zip"
rm -f "$out"/StrokeMaster-*.zip
ditto -c -k --norsrc --noextattr --noqtn --keepParent "$stage" "$archive"
mkdir "$out/pack/again"
ditto -x -k "$archive" "$out/pack/again"
diff -r "$stage" "$out/pack/again/$folder" || die "the archive does not unpack to what was packed"
codesign --verify --strict "$out/pack/again/$folder/$name.aip"
[ -z "$lacks" ] || echo "-- not for testers yet: it lacks${lacks#,}"
say "Done: ${archive##*/}"
