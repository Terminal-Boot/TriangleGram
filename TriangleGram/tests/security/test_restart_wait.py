import argparse
import ctypes
from ctypes import wintypes
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

parser = argparse.ArgumentParser()
parser.add_argument('--scratch', type=Path, required=True)
args = parser.parse_args()
scratch = Path(tempfile.mkdtemp(prefix='restart-wait-', dir=args.scratch))
source = (Path(__file__).resolve().parents[2] / 'SourceFiles/main.cpp').read_text()
start = source.index('int main(')
end = source.index('\n\t// OpenSSL', start)
prefix = '#define Q_OS_WIN\n#include <windows.h>\n#include <cstdint>\n#include <charconv>\n#include <string_view>\n#include <cstdio>\n#include <cstdlib>\n'
suffix = r'''
auto file = fopen(getenv("TRIANGLEGRAM_RESTART_MARKER"), "wb");
if (!file) return 2;
fprintf(file, "%d:%s", argc, argc > 1 ? argv[1] : "");
fclose(file);
return 0;
}
'''
(scratch / 'restart.cpp').write_text(prefix + source[start:end] + suffix)
subprocess.run(['cl', '/nologo', '/std:c++20', '/EHsc', '/MT', 'restart.cpp', '/Fe:restart.exe'], cwd=scratch, check=True)
exe = scratch / 'restart.exe'
marker = scratch / 'started.marker'
env = os.environ.copy()
env['TRIANGLEGRAM_RESTART_MARKER'] = str(marker)
kernel = ctypes.WinDLL('kernel32', use_last_error=True)
kernel.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
kernel.OpenProcess.restype = wintypes.HANDLE
kernel.GetProcessTimes.argtypes = [wintypes.HANDLE] + [ctypes.POINTER(wintypes.FILETIME)] * 4
kernel.GetProcessTimes.restype = wintypes.BOOL
kernel.CloseHandle.argtypes = [wintypes.HANDLE]
parent = subprocess.Popen([sys.executable, '-c', 'import time; time.sleep(20)'])
try:
    handle = kernel.OpenProcess(0x1000, False, parent.pid)
    assert handle
    times = [wintypes.FILETIME() for _ in range(4)]
    assert kernel.GetProcessTimes(handle, *(ctypes.byref(t) for t in times))
    kernel.CloseHandle(handle)
    created = (times[0].dwHighDateTime << 32) | times[0].dwLowDateTime
    invalid = [[], ['0', str(created)], [str(parent.pid)], [str(parent.pid), 'bad'],
               [str(parent.pid), str(created + 1)]]
    for values in invalid:
        result = subprocess.run([str(exe), '-waitparent', *values], env=env, timeout=5)
        assert result.returncode == 1 and not marker.exists(), values
    child = subprocess.Popen([str(exe), '-waitparent', str(parent.pid), str(created), 'kept'], env=env)
    time.sleep(0.25)
    assert child.poll() is None and not marker.exists()
    parent.terminate()
    parent.wait(timeout=5)
    assert child.wait(timeout=5) == 0
    assert marker.read_text() == '2:kept'
finally:
    if parent.poll() is None:
        parent.kill()
        parent.wait(timeout=5)
print('PASS relaunch waits for the exact parent process and preserves arguments; invalid identities fail closed')
print('Scratch:', scratch)
