import argparse
from pathlib import Path
import tempfile
import os
from native_qt import build_and_run


parser = argparse.ArgumentParser()
parser.add_argument('--qmake', type=Path, required=True)
parser.add_argument('--jom', type=Path, required=True)
parser.add_argument('--scratch', type=Path, required=True)
parser.add_argument('--example-dll', type=Path)
args = parser.parse_args()
if args.example_dll:
    os.environ['TRIANGLEGRAM_SETTINGS_EXAMPLE_DLL'] = str(args.example_dll.resolve(strict=True))
source = Path(__file__).resolve().parents[2] / 'SourceFiles'
args.scratch.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory(prefix='plugin-settings-', dir=args.scratch) as temp:
    root = Path(temp)
    (root / 'test.cpp').write_bytes(Path(__file__).with_name('plugin_settings_test.cpp').read_bytes())
    build_and_run(root, args.qmake, args.jom, modules=['core'], includes=[source])
