from pathlib import Path
import os
import subprocess


def build_and_run(root, qmake, jom, *, modules, includes=(), libraries=(), timeout=60):
    root, qmake, jom = Path(root), Path(qmake), Path(jom)
    (root / 'test.pro').write_text(
        f'QT = {" ".join(modules)}\nCONFIG += console c++17 debug\n'
        'CONFIG -= app_bundle debug_and_release\nTARGET = native_qt_test\nSOURCES = test.cpp\n'
        f'INCLUDEPATH += {" ".join(Path(path).as_posix() for path in includes)}\n'
        f'LIBS += {" ".join(libraries)}\n', encoding='utf-8')
    subprocess.run([str(qmake), str(root / 'test.pro')], cwd=root, check=True)
    dependencies = qmake.parent.parent.parent
    angle = dependencies / 'tg_angle/out/Debug/tg_angle.lib'
    if angle.exists():
        makefile = root / 'Makefile'
        commands = makefile.read_text()
        for name in ('libEGL.lib', 'libGLESv2.lib'):
            missing = qmake.parent.parent / 'lib' / name
            if not missing.exists():
                commands = commands.replace(str(missing), str(angle))
                commands = commands.replace(missing.as_posix(), angle.as_posix())
        zlib = dependencies / 'zlib/Debug/libzsd.lib'
        commands = '\n'.join(
            line.replace('=', f'= {zlib} d3d9.lib dxgi.lib dxguid.lib ', 1)
            if line.startswith('LIBS ') else line for line in commands.splitlines())
        makefile.write_text(commands)
    subprocess.run([str(jom), '/J', '2'], cwd=root, check=True)
    env = os.environ.copy()
    env['PATH'] = str(qmake.parent) + os.pathsep + env.get('PATH', '')
    env['QT_QPA_PLATFORM'] = 'windows'
    subprocess.run([str(root / 'native_qt_test.exe')], cwd=root, env=env, check=True, timeout=timeout)
