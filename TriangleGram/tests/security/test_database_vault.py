import argparse
import hashlib
import json
from pathlib import Path
import shutil
import sqlite3
import struct
import subprocess
import sys
import tempfile
import time


parser = argparse.ArgumentParser()
parser.add_argument('executable', type=Path)
parser.add_argument('--scratch', type=Path, required=True)
args = parser.parse_args()
args.scratch.mkdir(parents=True, exist_ok=True)
root = Path(tempfile.mkdtemp(prefix='vault-regression-', dir=args.scratch))


def run(path, key='a', mode='prepare', success=True):
    result = subprocess.run([str(args.executable), str(path), key, mode],
                            capture_output=True, text=True, timeout=60)
    assert (result.returncode == 0) == success, (path, result.returncode, result.stdout, result.stderr)
    return result.stdout


def case(name):
    path = root / name
    path.mkdir()
    return path


def fixture(path, large=False):
    db = sqlite3.connect(path / 'ayudata.db')
    db.executescript('''
        CREATE TABLE messages(id INTEGER PRIMARY KEY AUTOINCREMENT, text TEXT, payload BLOB, number REAL, optional);
        CREATE INDEX messages_text ON messages(text);
        CREATE VIEW message_text AS SELECT text FROM messages;
        CREATE TABLE audit(value TEXT);
        CREATE TRIGGER record_insert AFTER INSERT ON messages BEGIN INSERT INTO audit VALUES(new.text); END;
        CREATE TABLE keyed(id TEXT PRIMARY KEY, value TEXT) WITHOUT ROWID;
        PRAGMA user_version=123;
        PRAGMA application_id=321;
    ''')
    db.executemany('INSERT INTO messages VALUES(?,?,?,?,?)', [
        (1, 'PRIVATE_TEST_SENTINEL: Привет\0🌍', b'\0\1\xff', 1.25, None),
        (9, '', b'', -0.125, -9223372036854775807),
    ])
    db.execute('INSERT INTO keyed VALUES(?,?)', ('ключ', 'значение'))
    if large:
        db.executemany('INSERT INTO messages(text) VALUES(?)', [('PRIVATE_TEST_SENTINEL' * 50,)] * 16000)
    db.commit()
    expected = snapshot(db)
    db.close()
    return expected


def cell(value):
    if value is None:
        return [5, '']
    if isinstance(value, int):
        return [1, str(value)]
    if isinstance(value, float):
        return [2, struct.pack('=d', value).hex()]
    if isinstance(value, str):
        return [3, value.encode().hex()]
    return [4, value.hex()]


def snapshot(db):
    result = []
    for name, sql in db.execute("SELECT name,sql FROM sqlite_master WHERE type='table' ORDER BY name"):
        quoted = name.replace('"', '""')
        rows = [[cell(value) for value in row] for row in db.execute(f'SELECT * FROM "{quoted}"')]
        result.append(dict(name=name, sql=sql, rows=rows))
    return dict(tables=result,
                user_version=db.execute('PRAGMA user_version').fetchone()[0],
                application_id=db.execute('PRAGMA application_id').fetchone()[0])


def normalized(tables):
    for table in tables['tables']:
        table['rows'].sort(key=lambda row: json.dumps(row, ensure_ascii=True))
    return tables


def encrypted(path):
    for file in path.iterdir():
        if file.is_file() and '.db' in file.name:
            data = file.read_bytes()
            assert not data.startswith(b'SQLite format 3\0'), file
            assert b'PRIVATE_TEST_SENTINEL' not in data, file


def preserved(path, expected):
    actual = json.loads(run(path, mode='snapshot'))
    assert normalized(actual) == normalized(expected), path
    encrypted(path)


fresh = case('fresh')
run(fresh, mode='write')
encrypted(fresh)
print('PASS fresh encrypted database', flush=True)

legacy = case('legacy')
expected = fixture(legacy)
plain = (legacy / 'ayudata.db').read_bytes()
shutil.copyfile(legacy / 'ayudata.db', legacy / 'ayudata_123.db')
run(legacy)
preserved(legacy, expected)
assert (legacy / 'ayudata.db.cipher-backup').exists()
assert (legacy / 'ayudata_123.db.cipher-backup').exists()
print('PASS typed contents, schema, sequences and legacy backups', flush=True)

before = {p.name: p.read_bytes() for p in legacy.iterdir() if p.is_file()}
run(legacy, key='b', success=False)
assert before == {p.name: p.read_bytes() for p in legacy.iterdir() if p.is_file()}
print('PASS wrong key preserves files', flush=True)

run(legacy, mode='verify')
damaged_page = case('damaged-data-page')
run(damaged_page, mode='write')
damaged_file = damaged_page / 'ayudata.db'
damaged = bytearray(damaged_file.read_bytes())
assert len(damaged) >= 8192
damaged[-100] ^= 1
damaged_file.write_bytes(damaged)
run(damaged_page)
run(damaged_page, mode='verify', success=False)
assert damaged_file.read_bytes() == damaged
print('PASS normal open authenticates schema; full diagnostics detects damaged data pages without resetting', flush=True)

broken = case('corrupt')
(broken / 'ayudata.db').write_bytes(b'corrupt encrypted database' * 200)
before = (broken / 'ayudata.db').read_bytes()
run(broken, success=False)
assert (broken / 'ayudata.db').read_bytes() == before
print('PASS corrupt database is not replaced', flush=True)

broken_backup = case('corrupt-legacy-backup')
fixture(broken_backup)
(broken_backup / 'ayudata_123.db').write_bytes(b'damaged header PRIVATE_TEST_SENTINEL' * 100)
main_before = (broken_backup / 'ayudata.db').read_bytes()
run(broken_backup, success=False)
assert (broken_backup / 'ayudata.db').read_bytes() == main_before
print('PASS unrecognized legacy backup blocks migration without discarding data', flush=True)

wal = case('legacy-wal')
fixture(wal)
code = '''import sqlite3,sys,os
db=sqlite3.connect(sys.argv[1])
db.execute('PRAGMA journal_mode=WAL')
db.execute('INSERT INTO keyed VALUES(?,?)', ('wal', 'PRIVATE_TEST_SENTINEL_WAL'))
db.commit()
os._exit(0)
'''
subprocess.run([sys.executable, '-c', code, str(wal / 'ayudata.db')], check=True)
assert (wal / 'ayudata.db-wal').exists()
db = sqlite3.connect(f'file:{(wal / "ayudata.db").as_posix()}?mode=ro', uri=True)
wal_expected = snapshot(db)
db.close()
run(wal)
preserved(wal, wal_expected)
assert not (wal / 'ayudata.db-wal').exists()
print('PASS committed plaintext WAL is included and retired', flush=True)

cipher = (legacy / 'ayudata.db.cipher-backup').read_bytes()
digest = hashlib.sha256(cipher).hexdigest().encode()
for state in ['candidate', 'backup-only', 'sidecars-removed', 'replaced']:
    path = case('recover-' + state)
    (path / 'ayudata.db').write_bytes(cipher if state == 'replaced' else plain)
    (path / 'ayudata.db.cipher-backup').write_bytes(cipher)
    (path / 'ayudata.db.cipher-commit').write_bytes(digest)
    if state not in ['backup-only', 'replaced']:
        (path / 'ayudata.db.cipher-new').write_bytes(cipher)
    if state == 'candidate':
        for suffix in ['-wal', '-shm', '-journal']:
            (path / ('ayudata.db' + suffix)).write_bytes(b'PRIVATE_TEST_SENTINEL_OLD')
    run(path)
    preserved(path, expected)
    assert not (path / 'ayudata.db.cipher-commit').exists()
    print('PASS interrupted commit:', state, flush=True)

bad_marker = case('bad-marker')
(bad_marker / 'ayudata.db').write_bytes(plain)
(bad_marker / 'ayudata.db.cipher-new').write_bytes(cipher)
(bad_marker / 'ayudata.db.cipher-commit').write_bytes(b'0' * 64)
run(bad_marker, success=False)
assert (bad_marker / 'ayudata.db').read_bytes() == plain
print('PASS invalid recovery copy never replaces source', flush=True)

oversized = case('oversized-marker')
(oversized / 'ayudata.db').write_bytes(plain)
(oversized / 'ayudata.db.cipher-new').write_bytes(cipher)
(oversized / 'ayudata.db.cipher-commit').write_bytes(digest + b'X' * 1000)
run(oversized, success=False)
assert (oversized / 'ayudata.db').read_bytes() == plain
print('PASS oversized recovery marker is rejected', flush=True)

for checkpoint in ['.cipher-new', '.cipher-backup', '.cipher-commit']:
    path = case('kill-' + checkpoint[1:])
    expected_large = fixture(path, large=True)
    old_hash = hashlib.sha256((path / 'ayudata.db').read_bytes()).digest()
    process = subprocess.Popen([str(args.executable), str(path), 'a', 'prepare'],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    limit = time.monotonic() + 60
    while not (path / ('ayudata.db' + checkpoint)).exists():
        assert process.poll() is None and time.monotonic() < limit, checkpoint
        time.sleep(0.005)
    process.kill()
    process.wait(timeout=10)
    assert hashlib.sha256((path / 'ayudata.db').read_bytes()).digest() == old_hash
    if checkpoint == '.cipher-new':
        preparing = path / 'ayudata.db.cipher-preparing'
        tag = preparing.read_bytes()
        preparing.write_bytes(tag + b'X')
        run(path, success=False)
        assert hashlib.sha256((path / 'ayudata.db').read_bytes()).digest() == old_hash
        preparing.write_bytes(tag)
    run(path)
    preserved(path, expected_large)
    assert not list(path.glob('*.cipher-preparing'))
    print('PASS real process termination at', checkpoint, flush=True)

encrypted_wal = case('encrypted-wal')
run(encrypted_wal, mode='wal')
assert (encrypted_wal / 'ayudata.db-wal').exists()
encrypted(encrypted_wal)
run(encrypted_wal)
encrypted(encrypted_wal)
print('PASS encrypted WAL and memory-only temporary storage', flush=True)
print('All vault regressions passed. Scratch:', root, flush=True)
