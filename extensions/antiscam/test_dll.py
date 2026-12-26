import argparse
import ctypes
import json
from pathlib import Path
import tempfile
import time


class Entry(ctypes.Structure):
    _fields_ = [('size', ctypes.c_uint32), ('evidence', ctypes.c_char * 2048)]


Start = ctypes.CFUNCTYPE(ctypes.c_int, ctypes.c_wchar_p)
Stop = ctypes.CFUNCTYPE(None)
Revision = ctypes.CFUNCTYPE(ctypes.c_uint64)
Lookup = ctypes.CFUNCTYPE(ctypes.c_int, ctypes.c_uint64, ctypes.c_uint32, ctypes.POINTER(Entry))


class Plugin(ctypes.Structure):
    _fields_ = [('size', ctypes.c_uint32), ('version', ctypes.c_uint32),
                ('id', ctypes.c_char * 32), ('name', ctypes.c_char * 64),
                ('description', ctypes.c_char * 256), ('start', Start), ('stop', Stop),
                ('revision', Revision), ('lookup', Lookup)]


parser = argparse.ArgumentParser()
parser.add_argument('dll', type=Path)
parser.add_argument('--public-database', type=Path, required=True)
args = parser.parse_args()
expected = json.loads(args.public_database.read_bytes())
peer_id = next(int(key) for key in expected if key.isdigit())
directory = Path(tempfile.mkdtemp(prefix='TriangleGram-AntiScam-network-'))
cache = directory / 'scambase.json'
module = ctypes.WinDLL(str(args.dll.resolve()))
get_api = module.trianglegramReputationPluginV1
get_api.restype = ctypes.POINTER(Plugin)
api = get_api().contents
assert api.size == ctypes.sizeof(Plugin) and api.version == 1 and api.id == b'antiscam'
assert api.start(str(cache)) == 1
try:
    deadline = time.monotonic() + 75
    while not api.revision() or not cache.exists() or list(directory.glob('*.new-*')):
        assert time.monotonic() < deadline, 'Native HTTPS download or cache save did not complete'
        time.sleep(0.05)
    entry = Entry(size=ctypes.sizeof(Entry))
    for kind in (1, 2, 3):
        assert api.lookup(peer_id, kind, ctypes.byref(entry)) == 1
        assert entry.evidence.decode('utf-8') == expected[str(peer_id)]
    assert api.lookup(peer_id, 0, ctypes.byref(entry)) == 0
    saved = json.loads(cache.read_bytes())
    assert str(peer_id) in saved and cache.stat().st_size <= 4 * 1024 * 1024
    print('PASS actual DLL HTTPS download, bounded atomic cache, user/bot/channel lookup and ABI')
    print('Public database cache:', cache)
finally:
    api.stop()
