from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
HEADER = (ROOT / 'TriangleGram/SourceFiles/core/version.h').read_text(encoding='utf-8-sig')
VERSION = re.search(r'AppVersionStr = "([0-9.]+)"', HEADER)[1]
PARTS = tuple(map(int, VERSION.split('.')))


class ReleaseVersionTest(unittest.TestCase):
    def test_numeric_version(self):
        value = int(re.search(r'AppVersion = ([0-9]+)', HEADER)[1])
        self.assertEqual(value, PARTS[0] * 1000000 + PARTS[1] * 1000 + PARTS[2])

    def test_build_version(self):
        values = dict(line.split(None, 1) for line in
            (ROOT / 'TriangleGram/build/version').read_text(encoding='utf-8-sig').splitlines() if line.strip())
        self.assertEqual(values['AppVersionOriginal'], VERSION)
        self.assertEqual(values['AppVersionStr'], VERSION)

    def test_windows_resources(self):
        for name in ('TriangleGram', 'Updater'):
            with self.subTest(component=name):
                resource = (ROOT / ('TriangleGram/Resources/winrc/' + name + '.rc')).read_text(encoding='utf-8-sig')
                for field in ('FILEVERSION', 'PRODUCTVERSION'):
                    values = tuple(map(int, re.search(field + r'\s+([0-9,]+)', resource)[1].split(',')))
                    self.assertEqual(values, PARTS + (0,))
                for field in ('FileVersion', 'ProductVersion'):
                    value = re.search(r'VALUE "' + field + r'",\s*"([^"]+)"', resource)[1]
                    self.assertEqual(value, VERSION + '.0')


if __name__ == '__main__':
    unittest.main()
