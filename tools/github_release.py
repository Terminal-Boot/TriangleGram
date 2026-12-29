"""Create TriangleGram signing keys or stage a signed Windows x64 update."""

import argparse
import base64
import json
from pathlib import Path
import re
import subprocess
import time


ROOT = Path(__file__).resolve().parents[1]


def init_keys(directory):
    from cryptography.hazmat.primitives import serialization
    from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

    if directory.resolve().is_relative_to(ROOT):
        raise ValueError('Keep signing keys outside the checkout')
    directory.mkdir(mode=0o700, parents=True)
    public = directory / 'public'
    public.mkdir()
    root = Ed25519PrivateKey.generate()
    release = Ed25519PrivateKey.generate()
    for name, key in [('root', root), ('release', release)]:
        path = directory / f'{name}.pem'
        path.write_bytes(key.private_bytes(
            serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8,
            serialization.NoEncryption()))
    (public / 'root-public.pem').write_bytes(root.public_key().public_bytes(
        serialization.Encoding.PEM, serialization.PublicFormat.SubjectPublicKeyInfo))
    x = base64.urlsafe_b64encode(release.public_key().public_bytes_raw())
    manifest = json.dumps({
        'format': 1, 'manifest_version': 1, 'issued': int(time.time()),
        'keys': [{'id': 'release', 'alg': 'Ed25519', 'x': x.rstrip(b'=').decode()}],
        'channels': {'stable': [['release']]}, 'revoked': [],
    }, separators=(',', ':')).encode()
    (public / 'manifest.min.json').write_bytes(manifest)
    (public / 'manifest.sig').write_bytes(root.sign(manifest))


def package(build, keys, output):
    header = (ROOT / 'TriangleGram/SourceFiles/core/version.h').read_text()
    version = re.search(r'constexpr auto AppVersion = (\d+);', header)[1]
    import win32api

    info = win32api.GetFileVersionInfo(str(build / 'TriangleGram.exe'), '\\')
    major, minor = divmod(info['FileVersionMS'], 65536)
    patch, revision = divmod(info['FileVersionLS'], 65536)
    if revision or int(version) != major * 1000000 + minor * 1000 + patch:
        raise ValueError(f'Expected stable build {version}, got {major}.{minor}.{patch}.{revision}')
    package_name = f'td-update-win-x64-{version}'
    if keys.resolve().is_relative_to(build.resolve()):
        raise ValueError('Keep signing keys outside the build directory')
    output.mkdir(parents=True)
    subprocess.run([
        str((build / 'Packer.exe').resolve()), '-channel', 'stable',
        '-target', 'win64', '-version', version,
        '-keys-loc', str((keys / 'public').resolve()),
        '-local-key', str((keys / 'release.pem').resolve()),
        '-local-key-id', 'release', '-path', 'TriangleGram.exe',
        '-path', 'Updater.exe', '-path', 'python',
    ], cwd=build, check=True)
    (output / package_name).write_bytes((build / package_name).read_bytes())
    (output / 'win-x64.txt').write_text(version, encoding='ascii')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(required=True, dest='command')
    init = commands.add_parser('init')
    init.add_argument('keys', type=Path)
    pack = commands.add_parser('pack')
    pack.add_argument('build', type=Path)
    pack.add_argument('keys', type=Path)
    pack.add_argument('output', type=Path)
    args = parser.parse_args()
    if args.command == 'init':
        init_keys(args.keys)
    else:
        package(args.build, args.keys, args.output)
