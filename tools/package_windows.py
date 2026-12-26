import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess


UPX_VERSION = '5.3.0'
UPX_SHA256 = 'ff30a651c9e41a2bbb363825fac9e7e23d92871c1ac82813a264e3b8d1cd302b'
UPX_URL = 'https://github.com/upx/upx/releases/download/v5.3.0/upx-5.3.0-win64.zip'


def digest(path):
    with path.open('rb') as source:
        return hashlib.file_digest(source, 'sha256').hexdigest()


def artifact(path):
    return {'bytes': path.stat().st_size, 'sha256': digest(path)}


def check_pe(path):
    with path.open('rb') as source:
        header = source.read(64)
        if header[:2] != b'MZ':
            raise ValueError(f'Not a PE executable: {path.name}')
        source.seek(struct.unpack_from('<I', header, 60)[0])
        pe = source.read(112)
    if pe[:4] != b'PE\0\0' or struct.unpack_from('<H', pe, 4)[0] != 0x8664:
        raise ValueError(f'Not Windows x64: {path.name}')
    flags = struct.unpack_from('<H', pe, 24 + 70)[0]
    if flags & 0x160 != 0x160:
        raise ValueError(f'ASLR, high entropy ASLR or NX missing: {path.name}')
    return hex(flags)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--upx', type=Path, required=True, help=f'UPX {UPX_VERSION}: {UPX_URL}')
    parser.add_argument('--executable', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    if digest(args.upx) != UPX_SHA256:
        raise ValueError('UPX executable does not match the pinned official distribution')
    check_pe(args.executable)
    output = args.output.resolve()
    if output.suffix.lower() != '.exe':
        raise ValueError('Output must be an .exe file')
    if output.exists():
        raise FileExistsError(output)
    output.parent.mkdir(parents=True, exist_ok=True)
    executable = output
    subprocess.run([str(args.upx.resolve()), '--best', '--lzma', '--compress-icons=0',
                    '-o', str(executable), str(args.executable.resolve())], check=True)
    subprocess.run([str(args.upx.resolve()), '-t', str(executable)], check=True)
    print(json.dumps({'executable': str(executable), 'upx_version': UPX_VERSION,
                      'unpacked_executable': artifact(args.executable),
                      'packed_executable': artifact(executable),
                      'pe_flags': check_pe(executable)}, indent=2), flush=True)


if __name__ == '__main__':
    main()
