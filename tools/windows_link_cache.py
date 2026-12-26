"""CMake linker launcher for Ninja builds on a slow Windows volume."""

import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile


INPUT = re.compile(r'(?<!\S)(?:"([^"]+)"|([^"\s]+))(?!\S)')
RESERVE = 12 * 1024**3


def cache_inputs(content, root):
    root.mkdir(parents=True, exist_ok=True)
    remaining = shutil.disk_usage(root).free - RESERVE
    copied = hits = 0

    def replace(match):
        nonlocal remaining, copied, hits
        name = match[1] or match[2]
        if not name.lower().endswith(('.obj', '.lib')) or name.startswith(('/', '-', '@')):
            return match[0]
        source = Path(name)
        if source.parent == Path('.') or source.absolute().drive == root.drive:
            return match[0]
        try:
            info = source.stat()
        except FileNotFoundError:
            return match[0]
        folder = os.path.normcase(os.path.abspath(source.parent))
        dest = root / hashlib.sha256(folder.encode()).hexdigest()[:24] / source.name
        try:
            cached = dest.stat()
        except FileNotFoundError:
            cached = None
        if cached and (cached.st_size, cached.st_mtime_ns) == (info.st_size, info.st_mtime_ns):
            hits += 1
        elif info.st_size <= remaining:
            dest.parent.mkdir(exist_ok=True)
            with tempfile.NamedTemporaryFile(dir=root, delete=False) as tmp:
                temp = Path(tmp.name)
            try:
                shutil.copyfile(source, temp)
                os.utime(temp, ns=(info.st_atime_ns, info.st_mtime_ns))
                temp.replace(dest)
            finally:
                temp.unlink(missing_ok=True)
            remaining -= info.st_size - (cached.st_size if cached else 0)
            copied += 1
        else:
            return match[0]
        return f'"{dest}"'

    result = INPUT.sub(replace, content)
    print(f'Link cache: {hits} reused, {copied} copied', flush=True)
    return result


def main(root, command):
    for i, arg in enumerate(command):
        if not arg.startswith('@') or not arg.lower().endswith('.rsp'):
            continue
        try:
            rsp = Path(arg[1:])
            data = cache_inputs(rsp.read_text(encoding='utf-8-sig'), root)
            with tempfile.NamedTemporaryFile(
                    mode='w', encoding='utf-8', dir=root, suffix='.rsp', delete=False) as f:
                f.write(data)
            command[i] = '@' + f.name
        except (OSError, UnicodeError) as error:
            print(f'Link cache unavailable, using original inputs: {error}', file=sys.stderr)
            break
        try:
            return subprocess.call(command)
        finally:
            Path(f.name).unlink(missing_ok=True)
    return subprocess.call(command)


if __name__ == '__main__':
    sys.exit(main(Path(sys.argv[1]).absolute(), sys.argv[2:]))
