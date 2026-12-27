"""Bounded geometry-enabled region target; compile, mock tests, and verify identity.

Never installs, loads the plugin, or writes to the external SDK. Builds the real
topology core from the reviewed freeze input and links it into the region plugin.

    python build_region_native.py <Illustrator SDK> [<Boost 1.74 headers>]

Without the second path, Boost is taken from an InDesign 2026 SDK beside the Illustrator SDK.
The Illustrator 2026 SDK builds into build/region-native, the 2027 SDK into build/region-native-AI31,
and host-major.txt beside the plugin records which Illustrator the build is for.
"""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
from xml.sax.saxutils import escape as xml_escape

root = Path(__file__).resolve().parent
sdk = Path(sys.argv[1]).resolve()
# The Illustrator a build is for is its SDK's version: 30 is Illustrator 2026, 31 is 2027.
interface = re.search(r'^#define\s+kPluginInterfaceVersion\s+kPluginInterfaceVersion(\d\d)\d{3}\b',
                      (sdk / 'illustratorapi/illustrator/AITypes.h').read_text(encoding='latin-1'), re.M)
if interface is None:
    raise RuntimeError('Cannot read the Illustrator version from the SDK (kPluginInterfaceVersion in AITypes.h)')
host_major = int(interface[1])
# Illustrator 2026 keeps the folder names every other tool knows; a later Illustrator gets its own.
edition = '' if host_major == 30 else f'-AI{host_major}'
out = root / f'build/region-native{edition}'
digest = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
frozen = {root / 'build/native-prep4-frozen.aip': '45fab742d70bfb12497b3735a1e3c9d4b14dd8dc9195551f0221f1c4297b1c78',
          root / 'build/native-prep5-frozen.aip': '201dd19cb25174c7fb9628fd1bf2769aa41e7d4dd4f2c6b77e5e9d7aea0fc9c7',
          root / 'build/region-prep2-frozen.aip': 'bd6bd27b905285898f72be0df408bc1f935b3e99e8b0d0855e79bb6938a334cb'}
frozen = {p: h for p, h in frozen.items() if p.is_file()}   # local evidence, absent from a clone
assert all(digest(p) == h for p, h in frozen.items()), 'Frozen prep artifact mismatch'
core_header = root.parents[1] / 'tools/topology_region_core.h'
core_cpp = root.parents[1] / 'tools/topology_region.cpp'
header_sha = digest(core_header)
cpp_sha = digest(core_cpp)
# The reviewed hash is that of the committed bytes; Git may check the file out with Windows line endings.
assert hashlib.sha256(core_header.read_bytes().replace(b'\r\n', b'\n')).hexdigest() == \
    '97f01eb213e30463bd6161ee2341e3725d284182fadff13c2f2092dc0d17ffa7', 'Core header differs from reviewed freeze input'
boost = (Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else
         sdk.parents[0] / 'Adobe InDesign 2026 SDK/external/dva/third_party/boost_libraries')
if not (boost / 'boost/version.hpp').is_file():
    raise RuntimeError('External Boost headers unavailable')
toolset = '14.42.34433'
# The Visual Studio, of any edition, that has this toolset (as build.ps1 finds it).
found = subprocess.run([os.path.join(os.environ['ProgramFiles(x86)'], 'Microsoft Visual Studio/Installer/vswhere.exe'), '-all', '-products', '*',
                        '-requires', 'Microsoft.Component.MSBuild', '-property', 'installationPath'],
                       capture_output=True, text=True, check=True, creationflags=subprocess.CREATE_NO_WINDOW).stdout.splitlines()
msbuild = next((Path(p) / 'MSBuild/Current/Bin/MSBuild.exe' for p in found
                if (Path(p) / 'VC/Tools/MSVC' / toolset / 'bin/Hostx64/x64/cl.exe').is_file()), None)
if msbuild is None:
    raise RuntimeError(f'MSVC {toolset} is unavailable')
out.mkdir(parents=True, exist_ok=True)
props = ('<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003"><PropertyGroup>'
         f'<ProbeSdkRoot>{xml_escape(str(sdk))}</ProbeSdkRoot>'
         f'<RegionEdition>{edition}</RegionEdition>'
         f'<VCToolsVersion>{toolset}</VCToolsVersion>'
         '<WindowsTargetPlatformVersion>10.0.26100.0</WindowsTargetPlatformVersion>'
         f'<RegionBoostRoot>{xml_escape(str(boost))}</RegionBoostRoot>'
         '</PropertyGroup></Project>')
# RegionProbe.vcxproj imports build\inputs.props relative to the project directory,
# the same shared file the probe build script writes for Probe.vcxproj.
(root / 'build/inputs.props').write_text(props, encoding='utf-8')
env = {k.upper(): v for k, v in os.environ.items()}
def run(name, args, timeout=120):
    result = subprocess.run(args, cwd=out, env=env, capture_output=True, timeout=timeout,
                            creationflags=subprocess.CREATE_NO_WINDOW)
    (out / (name + '.log')).write_bytes(result.stdout + result.stderr)
    print((result.stdout + result.stderr).decode('utf-8', errors='replace'))
    result.check_returncode()
run('pipl', [sys.executable, '-B', str(sdk / 'tools/pipl/create_pipl.py'), '-input',
             json.dumps([{'name': 'StrokeMasterRegionProbe', 'entry_point': 'PluginMain'}])])
args = [str(msbuild), str(root / 'RegionProbe.vcxproj'), '/p:Configuration=Release', '/p:Platform=x64', '/m:1', '/v:minimal', '/nologo']
run('compile', args)
run('test-compile', args + ['/p:RegionProbeTests=true'])
run('tests', [str(out / 'RegionProbeTests.exe')])
# The output backend, the stroke-behind and text-behind transforms, and what is written into an
# object's appearance carry their own mock suites.
for project, folder in (('RegionSdkOutputTests', 'region-sdk-output-tests'), ('StrokeBehindTests', 'stroke-behind-tests'),
                        ('TextBehindTests', 'text-behind-tests'), ('AppearanceTests', 'appearance-tests')):
    run(project + '-compile', [str(msbuild), str(root / (project + '.vcxproj')), '/p:Configuration=Release',
                               '/p:Platform=x64', '/m:1', '/v:minimal', '/nologo'])
    run(project, [str(root / 'build' / (folder + edition) / (project + '.exe'))])
binary = out / 'StrokeMasterRegionProbe.aip'
assert (out / 'plugin.pipl').read_bytes() in binary.read_bytes(), 'PiPL resource missing'
assert b'StrokeMasterRegionProbe' in (out / 'plugin.pipl').read_bytes(), 'Wrong PiPL identity'
# Boost puts the full path of its headers into exceptions unless BOOST_DISABLE_CURRENT_LOCATION is defined.
assert not re.search(rb'[A-Za-z]:[\\/][^\x00]{4,400}?\.(?:hpp|cpp|h)\x00', binary.read_bytes()), 'The plugin names the folder it was built in'
assert all(digest(p) == h for p, h in frozen.items()), 'Frozen prep artifact changed during build'
assert digest(core_header) == header_sha and digest(core_cpp) == cpp_sha, 'Core changed during build'
record = {'status': 'PROPOSED_NATIVE_ROUTE', 'plugin': 'StrokeMasterRegionProbe', 'build': 'region-prep-57', 'illustratorMajor': host_major,
          'sha256': digest(binary), 'bytes': binary.stat().st_size, 'geometryEnabled': True, 'coreLinked': True,
          'hostTested': False, 'piplEmbedded': True, 'frozenArtifactsUnchanged': sorted(p.name for p in frozen),
          'coreHeaderSha256': header_sha, 'coreCppSha256': cpp_sha,
          'supportedEnvelope': 'marked analytic fixture only; all other input refused before staging',
          'sourceSha256': {n: digest(root / n) for n in ['RegionProbe.cpp', 'RegionProbeTests.cpp', 'RegionProbe.vcxproj',
                                                        'IllustratorContour.h', 'IllustratorSdkContour.h',
                                                        'TextBehind.h', 'StrokeBehind.h', 'TextBehindTests.cpp', 'AppearanceTests.cpp', 'NativeMiter.h',
                                                        'NativeRegion.h']}}
(out / 'host-major.txt').write_text(f'{host_major}\n', encoding='ascii')
(out / 'artifact.json').write_text(json.dumps(record, indent=2) + '\n', encoding='utf-8')
print(json.dumps(record))
