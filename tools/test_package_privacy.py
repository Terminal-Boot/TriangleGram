import hashlib
import struct
import subprocess
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest.mock import patch


if __package__:
    from . import github_release
else:
    import github_release


ROOT = Path(__file__).resolve().parents[1]
APP = ROOT / "TriangleGram"


class PackagePrivacy(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.work = Path(tmp.name)

    def write(self, name, data=b"fixture"):
        path = self.work / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)

    def command(self, *args, success=True):
        result = subprocess.run(
            args, cwd=self.work, stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True, errors="replace",
        )
        self.assertEqual(result.returncode == 0, success, result.stdout)
        return result.stdout

    def test_python_runtime(self):
        allowed = {
            "embed/python312.dll": "python312.dll",
            "embed/Lib/site-packages/pkg/sessions.py": "Lib/site-packages/pkg/sessions.py",
            "embed/Lib/site-packages/pytz/zoneinfo/UTC": "Lib/site-packages/pytz/zoneinfo/UTC",
            "plugins/ui/widgets.py": "extera/ui/widgets.py",
            "plugins/tl/api.tl": "extera/tl/api.tl",
        }
        for name in allowed:
            self.write(name)
        for name in (
            "embed/tdata/key_datas", "embed/tdata/extra.pyd",
            "embed/Lib/site-packages/pkg/account.session",
            "embed/Lib/site-packages/pkg/logs/debug.txt",
            "embed/Lib/site-packages/pkg/tdata/profile.py",
            "embed/Lib/site-packages/pkg/account.db",
            "plugins/another.session", "plugins/key_datas",
            "plugins/__pycache__/user.pyc", "plugins/tdata/user.py",
        ):
            self.write(name)

        module = (APP / "cmake/stage_python.cmake").as_posix()
        self.write("CMakeLists.txt", f"""cmake_minimum_required(VERSION 3.25)
project(Portable NONE)
add_custom_target(TriangleGram)
get_property(is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
set(output_folder "${{CMAKE_BINARY_DIR}}/result")
include("{module}")
trianglegram_copy_runtime(trianglegram_python "${{CMAKE_SOURCE_DIR}}/embed" python)
trianglegram_copy_runtime(trianglegram_extera "${{CMAKE_SOURCE_DIR}}/plugins" python/extera)
""".encode())
        self.command("cmake", "-S", ".", "-B", "build", "-G", "Ninja Multi-Config",
                     "-DCMAKE_CONFIGURATION_TYPES=Release")
        build = ["cmake", "--build", "build", "--config", "Release", "--target", "TriangleGram"]
        self.command(*build)
        root = self.work / "build/result/Release/python"
        actual = {p.relative_to(root).as_posix() for p in root.rglob("*") if p.is_file()}
        self.assertEqual(actual, set(allowed.values()))
        for header in (b"TDF$fixture", b"SQLite format 3\x00"):
            with self.subTest(header=header):
                self.write("plugins/extra.py", header)
                log = self.command(*build, success=False)
                self.assertIn("Refusing user data", log)
                self.assertFalse((root / "extera/extra.py").exists())

    def test_publish_windows_release(self):
        version = github_release.project_version()
        major, rest = divmod(int(version), 1000000)
        display = f'{major}.{rest // 1000}.{rest % 1000}'
        installer = f'TriangleGram-Setup-{display}-x64-unsigned.exe'
        update = f'td-update-win-x64-{version}'
        self.write(installer)
        self.write('win-x64.txt', version.encode())
        self.write('private.pem')
        self.write('portable.zip')
        self.write('notes.md', b'Changes')
        self.write(update, b'broken')
        with self.assertRaisesRegex(ValueError, 'stable Windows'):
            github_release.release_assets(self.work, version, True)
        header = struct.pack('<4sIBBBQ', b'TDUP', 2, 0, 0, 1, int(version) << 32)
        packed = header + b'fixture payload'
        self.write(update + '.sha256', hashlib.sha256(packed).hexdigest().encode())
        self.write(update, header)
        with self.assertRaisesRegex(ValueError, 'verified Packer output'):
            github_release.release_assets(self.work, version, True)
        self.write(update, packed)
        self.write('win-x64.txt', (version + '\n\n').encode())
        with self.assertRaisesRegex(ValueError, 'does not match'):
            github_release.release_assets(self.work, version, True)
        self.write('win-x64.txt', version.encode())
        with patch.object(github_release, 'verify_version'), patch.object(subprocess, 'run') as run:
            github_release.publish(self.work, self.work / 'notes.md', True)
        command, = run.call_args.args
        self.assertIn(f'v{display}', command)
        self.assertIn('--verify-tag', command)
        self.assertIn(f'/v{display}/{installer}', run.call_args.kwargs['input'].decode())
        files = [installer, update, 'win-x64.txt']
        self.assertEqual([p.name for p in command if isinstance(p, Path)], files + ['SHA256SUMS.txt'])
        self.assertEqual((self.work / 'SHA256SUMS.txt').read_bytes(), b''.join(
            f'{hashlib.sha256((self.work / name).read_bytes()).hexdigest()}  {name}\n'.encode()
            for name in files))

    def test_installer_rejects_bad_archive(self):
        archive = self.work / 'client.zip'
        with zipfile.ZipFile(archive, 'w') as package:
            package.writestr('TriangleGram/python/../TriangleGram.exe', b'fixture')
        with self.assertRaisesRegex(ValueError, 'checksum mismatch'):
            github_release.installer_from_zip(archive, '0' * 64, None, self.work, True)
        digest = hashlib.sha256(archive.read_bytes()).hexdigest()
        with self.assertRaisesRegex(ValueError, 'Invalid ZIP entry'):
            github_release.installer_from_zip(archive, digest, None, self.work, True)

    def test_installer_and_update_runtime(self):
        self.write("TriangleGram/trianglegram_python.files", b"python312.dll\npython312.zip\n")
        self.write("TriangleGram/trianglegram_extera.files", b"base_plugin.py\n")
        for path in ("python312.dll", "python312.zip", "extera/base_plugin.py"):
            self.write("Release/python/" + path)
        build = self.work / "Release"
        github_release.check_runtime(build)
        self.write("Release/python/tdata/key_datas")
        with self.assertRaisesRegex(ValueError, "Unexpected or missing"):
            github_release.check_runtime(build)
        (build / "python/tdata/key_datas").unlink()
        self.write("Release/python/extera/base_plugin.py", b"TDF$fixture")
        with self.assertRaisesRegex(ValueError, "Refusing user data"):
            github_release.check_runtime(build)
        (build / "python/extera/base_plugin.py").unlink()
        with self.assertRaisesRegex(ValueError, "Unexpected or missing"):
            github_release.check_runtime(build)

    def test_windows_portable(self):
        batch = (APP / "build/build.bat").read_text(encoding="utf-8")
        pack = batch[batch.index("\n:packportable\n"):batch.index("\n:packportableretry\n")]
        exe = "TriangleGram/TriangleGram.exe"
        dll = "TriangleGram/modules/x64/d3d/d3dcompiler_47.dll"
        self.write(exe)
        self.write(dll)
        for name in ("tdata/key_datas", "tdata/settingss", "user.session", "key_data",
                     "log.txt", "plugins/cache.py", "unknown.dll"):
            self.write("TriangleGram/" + name)

        for arm in (0, 1):
            with self.subTest(arm=arm):
                archive = self.work / f"portable-{arm}.zip"
                script = self.work / "pack.cmd"
                script.write_text(
                    '@echo off\nset "BinaryName=TriangleGram"\nset "Platform=x64"\n'
                    f'set "BuildARM={arm}"\nset "PortableFile={archive.name}"\n'
                    'call :packportable\nexit /b %errorlevel%\n'
                    + pack + "\n:packportableretry\nexit /b 3\n",
                    encoding="utf-8",
                )
                self.command("cmd.exe", "/d", "/c", str(script))
                with zipfile.ZipFile(archive) as package:
                    self.assertCountEqual(package.namelist(), [exe] if arm else [exe, dll])
                original = archive.read_bytes()
                self.command("cmd.exe", "/d", "/c", str(script), success=False)
                self.assertEqual(archive.read_bytes(), original)


if __name__ == "__main__":
    unittest.main()
