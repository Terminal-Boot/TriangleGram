"""Build and publish TriangleGram Windows x64 releases."""

import argparse
import base64
import hashlib
import json
import mmap
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zipfile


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


def project_version():
    header = (ROOT / 'TriangleGram/SourceFiles/core/version.h').read_text()
    return re.search(r'constexpr auto AppVersion = (\d+);', header)[1]


def verify_version(executable, version):
    import win32api

    info = win32api.GetFileVersionInfo(str(executable), '\\')
    major, minor = divmod(info['FileVersionMS'], 65536)
    patch, revision = divmod(info['FileVersionLS'], 65536)
    if revision or int(version) != major * 1000000 + minor * 1000 + patch:
        raise ValueError(f'Expected stable build {version}, got {major}.{minor}.{patch}.{revision}')
    return f'{major}.{minor}.{patch}'


def setup_name(display, unsigned):
    suffix = '-unsigned' if unsigned else ''
    return f'TriangleGram-Setup-{display}-x64{suffix}'


def check_runtime(build):
    # The installer copies this tree recursively. Reject leftovers from prior runs.
    manifests = build.parent / 'TriangleGram'
    runtime = build / 'python'
    expected = set()
    for name, folder in [('trianglegram_python', runtime), ('trianglegram_extera', runtime / 'extera')]:
        paths = (manifests / (name + '.files')).read_text(encoding='utf-8').splitlines()
        expected.update(folder / path for path in paths)
    actual = set()
    pending = [runtime]
    while pending:
        path = pending.pop()
        if path.is_symlink() or path.is_junction():
            raise ValueError(f'Unexpected runtime link: {path}')
        if path.is_dir():
            pending.extend(path.iterdir())
            continue
        with path.open('rb') as source:
            if source.read(16).startswith((b'TDF$', b'SQLite format 3\x00')):
                raise ValueError(f'Refusing user data in runtime: {path}')
        actual.add(path)
    if actual != expected:
        raise ValueError(f'Unexpected or missing runtime file: {min(actual ^ expected)}')
    for name in ('python312.dll', 'python312.zip', 'extera/base_plugin.py'):
        if runtime / name not in actual:
            raise ValueError(f'Incomplete Python runtime: {name}')


def installer(build, output, unsigned, shortcut_check=False):
    if __package__:
        from .package_windows import check_pe
    else:
        from package_windows import check_pe

    build = build.resolve()
    display = verify_version(build / 'TriangleGram.exe', project_version())
    for name in ('TriangleGram.exe', 'Updater.exe'):
        check_pe(build / name)
    with (build / 'TriangleGram.exe').open('rb') as exe:
        with mmap.mmap(exe.fileno(), 0, access=mmap.ACCESS_READ) as image:
            if image.find(b'https://github.com/Terminal-Boot/TriangleGram/releases/latest/download/') < 0:
                raise ValueError('Expected a client built with GitHub updates enabled')
    check_runtime(build)
    d3d = build / 'modules/x64/d3d/d3dcompiler_47.dll'
    subprocess.run([sys.executable, str(ROOT / 'cmake/validate_d3d_compiler.py'), str(d3d)],
                   check=True)
    compiler = shutil.which('ISCC.exe')
    if not compiler:
        for folder in ('LOCALAPPDATA', 'ProgramFiles(x86)', 'ProgramFiles'):
            if folder in os.environ:
                base = Path(os.environ[folder])
                if folder == 'LOCALAPPDATA':
                    base /= 'Programs'
                path = base / 'Inno Setup 6/ISCC.exe'
                if path.is_file():
                    compiler = str(path)
                    break
    if not compiler:
        raise FileNotFoundError('Install Inno Setup 6 or add ISCC.exe to PATH')
    name = setup_name(display, unsigned)
    output.mkdir(parents=True, exist_ok=True)
    target = output / (name + '.exe')
    if target.exists():
        raise FileExistsError(target)
    if shortcut_check:
        subprocess.run([
            'cl.exe', '/nologo', '/std:c++20', '/utf-8', '/MT', '/O2', '/EHsc',
            '/W4', '/WX', '/DUNICODE', '/D_UNICODE', '/DNOMINMAX',
            f'/I{ROOT / "TriangleGram/SourceFiles"}', str(ROOT / 'tools/windows_start.cpp'),
            '/Fe:TriangleGramStart.exe', '/link', '/SUBSYSTEM:WINDOWS',
            'winhttp.lib', 'version.lib', 'user32.lib', 'shell32.lib',
        ], cwd=build, check=True)
        check_pe(build / 'TriangleGramStart.exe')
    subprocess.run([
        compiler, '/Q', f'/O{output.resolve()}', f'/F{name}', '/DMyBuildTarget=win64',
        f'/DMyAppVersion={display}', f'/DMyAppVersionFull={display}', f'/DReleasePath={build}',
        *(['/DShortcutCheck'] if shortcut_check else []),
        *(['/DUnsignedSetup'] if unsigned else []), str(ROOT / 'TriangleGram/build/setup.iss'),
    ], check=True)
    print(target.resolve())


def extract_client(archive, sha256, build):
    with archive.open('rb') as source:
        if hashlib.file_digest(source, 'sha256').hexdigest() != sha256.lower():
            raise ValueError('ZIP checksum mismatch')
        source.seek(0)
        with zipfile.ZipFile(source) as package:
            for entry in package.infolist():
                name = entry.filename.removeprefix('TriangleGram/')
                if entry.is_dir() or not (name == 'TriangleGram.exe' or name.startswith('python/')):
                    continue
                if '\\' in name or ':' in name or '..' in name.split('/'):
                    raise ValueError('Invalid ZIP entry')
                target = build / name
                target.parent.mkdir(parents=True, exist_ok=True)
                with package.open(entry) as src, target.open('xb') as dest:
                    shutil.copyfileobj(src, dest)


def installer_from_zip(archive, sha256, d3d, output, unsigned):
    # Reuse the published client and its trust root. Never run files from the ZIP.
    with tempfile.TemporaryDirectory() as temp:
        work = Path(temp)
        build = work / 'Release'
        extract_client(archive, sha256, build)
        modules = build / 'modules/x64/d3d'
        modules.mkdir(parents=True)
        shutil.copyfile(d3d, modules / 'd3dcompiler_47.dll')
        subprocess.run(['cmake', '-G', 'Ninja', '-S', str(ROOT / 'tools/installer'),
                        '-B', str(work / 'TriangleGram')], check=True)

        # Older published updaters refer to Telegram's uninstall entry.
        app = ROOT / 'TriangleGram'
        base = app / 'lib_base'
        subprocess.run(['rc.exe', '/nologo', '/fo', 'Updater.res',
                        str(app / 'Resources/winrc/Updater.rc')], cwd=work, check=True)
        subprocess.run([
            'cl.exe', '/nologo', '/std:c++20', '/O2', '/MT', '/EHsc', '/DUNICODE',
            '/D_UNICODE', '/DNDEBUG', '/DNOMINMAX', f'/I{base}',
            str(app / 'SourceFiles/_other/updater_win.cpp'),
            str(base / 'base/platform/win/base_windows_safe_library.cpp'),
            '/Fe:Release/Updater.exe', '/link', 'Updater.res', '/SUBSYSTEM:WINDOWS',
            'delayimp.lib', 'user32.lib', 'advapi32.lib', 'shell32.lib', 'ole32.lib',
            '/DELAYLOAD:user32.dll', '/DELAYLOAD:advapi32.dll',
            '/DELAYLOAD:shell32.dll', '/DELAYLOAD:ole32.dll',
        ], cwd=work, check=True)
        installer(build, output, unsigned, shortcut_check=True)


def package(build, keys, output):
    version = project_version()
    verify_version(build / 'TriangleGram.exe', version)
    check_runtime(build)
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
    # Packer verifies the signed envelope before writing it. Pin those exact bytes.
    digest = file_digest(build / package_name)
    shutil.copyfile(build / package_name, output / package_name)
    (output / (package_name + '.sha256')).write_text(digest, encoding='ascii')
    (output / 'win-x64.txt').write_text(version, encoding='ascii')


def file_digest(path):
    with path.open('rb') as source:
        return hashlib.file_digest(source, 'sha256').hexdigest()


def release_assets(directory, version, unsigned):
    major, remainder = divmod(int(version), 1000000)
    minor, patch = divmod(remainder, 1000)
    display = f'{major}.{minor}.{patch}'
    setup = directory / (setup_name(display, unsigned) + '.exe')
    metadata = directory / 'win-x64.txt'
    update = directory / f'td-update-win-x64-{version}'
    if metadata.read_bytes() != version.encode('ascii'):
        raise ValueError(f'{metadata} does not match {display}')
    # TDUP format 2, stable channel, Windows x64, version in the high word.
    header = struct.pack('<4sIBBBQ', b'TDUP', 2, 0, 0, 1, int(version) << 32)
    with update.open('rb') as source:
        if source.read(len(header)) != header:
            raise ValueError(f'{update} is not a stable Windows x64 update for {display}')
    assets = [setup, update, metadata]
    digests = {path: file_digest(path) for path in assets}
    if digests[update] != update.with_suffix('.sha256').read_text(encoding='ascii'):
        raise ValueError(f'{update} differs from the verified Packer output')
    verify_version(setup, version)
    lines = [f'{digest}  {path.name}\n' for path, digest in digests.items()]
    checksums = directory / 'SHA256SUMS.txt'
    checksums.write_text(''.join(lines), encoding='ascii', newline='\n')
    return f'v{display}', [*assets, checksums]


def publish(directory, notes, unsigned):
    tag, assets = release_assets(directory.resolve(), project_version(), unsigned)
    repo = 'Terminal-Boot/TriangleGram'
    url = f'https://github.com/{repo}/releases/download/{tag}/{assets[0].name}'
    body = notes.read_text(encoding='utf-8-sig').strip()
    body += f'\n\n**[Скачать установщик для Windows x64]({url})**\n'
    if unsigned:
        body += '\nУстановщик без цифровой подписи Windows.\n'
    subprocess.run([
        'gh', 'release', 'create', tag, '--repo', repo, '--verify-tag',
        '--title', f'TriangleGram {tag[1:]}', '--notes-file', '-', *assets,
    ], input=body.encode('utf-8'), check=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(required=True, dest='command')
    init = commands.add_parser('init')
    init.add_argument('keys', type=Path)
    setup = commands.add_parser('setup')
    setup.add_argument('build', type=Path)
    setup.add_argument('output', type=Path)
    portable = commands.add_parser('setup-zip')
    portable.add_argument('archive', type=Path)
    portable.add_argument('output', type=Path)
    portable.add_argument('--sha256', required=True)
    portable.add_argument('--d3d', required=True, type=Path)
    portable.add_argument('--unsigned', action='store_true', help='Skip Authenticode for local testing')
    setup.add_argument('--unsigned', action='store_true', help='Skip Authenticode for local testing')
    pack = commands.add_parser('pack')
    pack.add_argument('build', type=Path)
    pack.add_argument('keys', type=Path)
    pack.add_argument('output', type=Path)
    release = commands.add_parser('publish', help='Publish a new, already tagged Windows release')
    release.add_argument('directory', type=Path)
    release.add_argument('notes', type=Path)
    release.add_argument('--unsigned', action='store_true', help='Publish an unsigned installer')
    args = parser.parse_args()
    if args.command == 'init':
        init_keys(args.keys)
    elif args.command == 'setup':
        installer(args.build, args.output, args.unsigned)
    elif args.command == 'setup-zip':
        installer_from_zip(args.archive, args.sha256, args.d3d, args.output, args.unsigned)
    elif args.command == 'pack':
        package(args.build, args.keys, args.output)
    else:
        publish(args.directory, args.notes, args.unsigned)
