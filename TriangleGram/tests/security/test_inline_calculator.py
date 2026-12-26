from pathlib import Path
import subprocess
import tempfile


source = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory(prefix='TriangleGram-calculator-') as scratch:
    executable = Path(scratch) / 'inline_calculator_test.exe'
    subprocess.run(['cl', '/nologo', '/std:c++17', '/EHsc', '/MT', '/W4',
                    '/I' + str(source.parents[1] / 'SourceFiles'),
                    str(source / 'inline_calculator_test.cpp'),
                    '/Fe:' + str(executable)], cwd=scratch, check=True)
    subprocess.run([str(executable)], check=True, timeout=10)
