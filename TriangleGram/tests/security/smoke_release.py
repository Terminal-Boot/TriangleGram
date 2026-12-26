import argparse
import ctypes
from ctypes import wintypes
import hashlib
import json
import os
from pathlib import Path
import shutil
import socket
import sqlite3
import subprocess
import tempfile
import time
import urllib.error
import urllib.request

parser = argparse.ArgumentParser()
parser.add_argument('executable', type=Path)
parser.add_argument('--marker-dll', type=Path, required=True)
parser.add_argument('--legacy-template', type=Path, required=True)
parser.add_argument('--reputation-dll', type=Path)
args = parser.parse_args()
parser_scratch = Path(tempfile.gettempdir())
root = Path(tempfile.mkdtemp(prefix='TriangleGram-private-release-', dir=parser_scratch))
startup = subprocess.STARTUPINFO()
startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
startup.wShowWindow = 0


def request(port, path):
    try:
        with urllib.request.urlopen(f'http://127.0.0.1:{port}' + path, timeout=2) as reply:
            return reply.status, json.load(reply)
    except urllib.error.HTTPError as reply:
        return reply.code, json.load(reply)


def windows(pid):
    user = ctypes.WinDLL('user32', use_last_error=True)
    found = []
    callback_type = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    @callback_type
    def visit(window, _):
        owner = wintypes.DWORD()
        user.GetWindowThreadProcessId(window, ctypes.byref(owner))
        if owner.value == pid:
            title = ctypes.create_unicode_buffer(512)
            user.GetWindowTextW(window, title, len(title))
            if title.value:
                found.append(title.value)
        return True
    user.EnumWindows(visit, 0)
    return found


def launch(profile, label):
    with socket.socket() as reservation:
        reservation.bind(('127.0.0.1', 0))
        port = reservation.getsockname()[1]
    env = os.environ.copy()
    env.update(AYUPL_HOST='127.0.0.1', AYUPL_PORT=str(port), AYUPL_CONSOLE='0', AYUPL_SSL_CERT='', AYUPL_SSL_KEY='',
               TRIANGLEGRAM_TEST_MARKER=str(profile / 'plugin-loaded.marker'))
    output = (root / (label + '.stdout')).open('wb')
    errors = (root / (label + '.stderr')).open('wb')
    process = subprocess.Popen([str(args.executable), '-noupdate', '-debug', '-workdir', str(profile)],
                               cwd=profile, env=env, startupinfo=startup, stdout=output, stderr=errors)
    try:
        limit = time.monotonic() + 90
        database = profile / 'tdata/ayudata.db'
        while True:
            assert process.poll() is None, (label, process.returncode)
            try:
                ping = request(port, '/api/ping')
                if ping[0] == 200 and database.exists() and database.stat().st_size >= 4096 and windows(process.pid):
                    break
            except (OSError, ValueError):
                pass
            assert time.monotonic() < limit, label
            time.sleep(0.25)
        for endpoint in ['/api/runtime/load?name=marker.dll', '/api/runtime/export', '/api/runtime/setPolling?rate=10', '/api/session/get']:
            status, response = request(port, endpoint)
            assert status == 403 and response['ok'] is False, (endpoint, status, response)
            assert response['result_json'] in ['null', ''], response
        status, response = request(port, '/api/runtime/setPolling?rate=invalid')
        assert status == 400 and response['ok'] is False
        time.sleep(6)
        assert process.poll() is None and not (profile / 'plugin-loaded.marker').exists()
        if args.reputation_dll:
            assert not (profile / 'tdata/plugin-cache').exists()
        encrypted = database.read_bytes()
        assert not encrypted.startswith(b'SQLite format 3\0') and b'PRIVATE_TEST_SENTINEL' not in encrypted
        debug = profile / 'DebugLogs'
        assert not debug.exists() or not any(p.is_file() and p.stat().st_size for p in debug.rglob('*'))
        assert not list(profile.rglob('*.dmp'))
        if (profile / 'log.txt').exists():
            assert (profile / 'log.txt').stat().st_size == 0
        quit_env = env.copy()
        quit_env['AYUPL_PORT'] = ''
        quit_process = subprocess.Popen([str(args.executable), '-quit', '-noupdate', '-workdir', str(profile)],
                                        cwd=profile, env=quit_env, startupinfo=startup, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            assert process.wait(timeout=15) == 0
            assert quit_process.wait(timeout=10) == 0
        finally:
            if quit_process.poll() is None:
                quit_process.kill()
                quit_process.wait()
        return dict(profile=str(profile), startup=True, api_denied=True, dll_blocked=True,
                    encrypted_database=True, no_debug_logs_or_dumps=True, graceful_exit=True)
    finally:
        if process.poll() is None:
            process.kill()
            process.wait(timeout=10)
        output.close()
        errors.close()


def profile(name):
    path = root / name
    (path / 'tdata').mkdir(parents=True)
    (path / 'tdata/experimental_options.json').write_text('{"skip-url-scheme-register":true}')
    (path / 'tdata/withdebug').write_text('1')
    (path / 'tdata/ayu_settings.json').write_text(json.dumps({'ghostModeSettings': {'0': {'sendReadMessages': False}, 'invalid-account': {}}, 'useGlobalGhostMode': True}))
    (path / 'plugins').mkdir()
    shutil.copyfile(args.marker_dll, path / 'plugins/marker.dll')
    if args.reputation_dll:
        shutil.copyfile(args.reputation_dll, path / 'plugins/antiscam.dll')
    return path


fresh = profile('fresh')
results = [launch(fresh, 'fresh-first')]
settings_path = fresh / 'tdata/trianglegram_settings.json'
assert settings_path.exists()
settings = json.loads(settings_path.read_text())
assert settings['ghostModeSettings']['0']['sendReadMessages'] is False
assert 'invalid-account' not in settings['ghostModeSettings']
(fresh / 'tdata/ayu_settings.json').write_text(json.dumps({'ghostModeSettings': {'0': {'sendReadMessages': True}}}))
before = hashlib.sha256((fresh / 'tdata/ayudata.db').read_bytes()).hexdigest()
results.append(launch(fresh, 'fresh-reopen'))
assert json.loads(settings_path.read_text())['ghostModeSettings']['0']['sendReadMessages'] is False
print('PASS settings filename migration, malformed account keys and current-file precedence', flush=True)
assert hashlib.sha256((fresh / 'tdata/ayudata.db').read_bytes()).hexdigest() == before
print('PASS Release startup, same-profile reopen, passwordless DLL/API denial, disabled logs and graceful exit', flush=True)
legacy = profile('legacy')
shutil.copyfile(args.legacy_template, legacy / 'tdata/ayudata.db')
db = sqlite3.connect(legacy / 'tdata/ayudata.db')
db.execute('UPDATE SchemaVersion SET version=0')
db.execute('INSERT OR REPLACE INTO RegexFilter VALUES(?,?,?,?,?,?)',
           (b'fixture-filter', 'PRIVATE_TEST_SENTINEL', 0, 0, 0, None))
db.commit()
db.close()
results.append(launch(legacy, 'legacy-import'))
for file in (legacy / 'tdata').glob('ayudata*.db*'):
    data = file.read_bytes()
    assert not data.startswith(b'SQLite format 3\0') and b'PRIVATE_TEST_SENTINEL' not in data, file
assert (legacy / 'tdata/ayudata.db.cipher-backup').exists()
print('PASS Release real startup migrates the legacy schema without plaintext backups', flush=True)
report = dict(executable=str(args.executable), scratch=str(root), authorized_telegram_account=False, results=results)
(root / 'result.json').write_text(json.dumps(report, ensure_ascii=False, indent=2))

print('Report:', root / 'result.json', flush=True)
