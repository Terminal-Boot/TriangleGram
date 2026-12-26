import argparse
import os
import ctypes
from ctypes import wintypes
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile


parser = argparse.ArgumentParser()
parser.add_argument('--build', type=Path, required=True)
parser.add_argument('--scratch', type=Path, required=True)
args = parser.parse_args()
build = args.build.resolve()
source = Path(__file__).resolve().parent / 'window_title_geometry_test.cpp'
entries = json.loads((build / 'compile_commands.json').read_text(encoding='utf-8'))
entry = next(item for item in entries if item['file'].replace('\\', '/').endswith('/trianglegram/features/round_video.cpp')
             and '/release/sourcefiles/trianglegram/features/round_video.cpp.obj' in item['command'].replace('\\', '/').lower())
split = ctypes.windll.shell32.CommandLineToArgvW
split.argtypes = [wintypes.LPCWSTR, ctypes.POINTER(ctypes.c_int)]
split.restype = ctypes.POINTER(wintypes.LPWSTR)
count = ctypes.c_int()
allocated = split(entry['command'], ctypes.byref(count))
try:
    command = [allocated[i] for i in range(count.value)]
finally:
    ctypes.windll.kernel32.LocalFree(ctypes.cast(allocated, ctypes.c_void_p))
if Path(command[0]).name.lower() != 'cl.exe':
    raise RuntimeError('This test requires the native MSVC build configuration.')
args.scratch.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory(prefix='window-title-', dir=args.scratch) as scratch:
    root = Path(scratch).resolve()
    obj = root / 'fixture.obj'
    changed_source = changed_output = 0
    for i, argument in enumerate(command):
        normalized = argument.replace('\\', '/').lower()
        if normalized == entry['file'].replace('\\', '/').lower():
            command[i] = str(source)
            changed_source += 1
        elif argument.lower().startswith(('/fo', '-fo')):
            command[i] = '/Fo' + str(obj)
            changed_output += 1
        elif argument.lower().startswith(('/fd', '-fd')):
            command[i] = '/Fd' + str(root / 'fixture.pdb')
    if changed_source != 1 or changed_output != 1:
        raise RuntimeError('Could not isolate native test compiler outputs.')
    command = [argument for argument in command if argument.lower() not in ('/showincludes', '-showincludes')]
    result = subprocess.run(command, cwd=entry['directory'], capture_output=True)
    print(result.stdout.decode(errors='replace'))
    print(result.stderr.decode(errors='replace'))
    if result.returncode:
        raise SystemExit('Native window-title fixture compilation failed.')
    response = (build / 'CMakeFiles/TriangleGram.Release.rsp').read_text(encoding='utf-8-sig')
    tokens = re.findall(r'"[^"\n]*"|\S+', response)
    def excluded(token):
        normalized = token.strip('"').replace('\\', '/').lower()
        return normalized.endswith('/sourcefiles/main.cpp.obj')
    if sum(excluded(token) for token in tokens) != 1:
        raise RuntimeError('Could not isolate native test entry point and media implementation.')
    response = '\n'.join(token for token in tokens if not excluded(token))
    link_response = root / 'fixture.rsp'
    link_response.write_text(response + '\n' + subprocess.list2cmdline([str(obj)]), encoding='utf-8')
    linker = shutil.which('lld-link')
    if not linker:
        raise RuntimeError('The native LLD linker is required.')
    linker = str(Path(linker).with_name('lld-link.exe'))
    executable = root / 'window_title_test.exe'
    subprocess.run([linker, '/nologo', '@' + str(link_response), '/out:' + str(executable),
                    '/subsystem:console', '/MANIFEST:EMBED', '/MANIFESTINPUT:' + str(source.parents[2] / 'Resources/winrc/TriangleGram.manifest'), '/DEBUG:NONE', '/OPT:REF', '/INCREMENTAL:NO', '/machine:x64'],
                   cwd=build, check=True)
    env = os.environ.copy()
    env.update(AYUPL_PORT='0', AYUPL_CONSOLE='0')
    subprocess.run([str(executable), '-noupdate', '-workdir', str(root)], cwd=root, env=env, check=True, timeout=90)
