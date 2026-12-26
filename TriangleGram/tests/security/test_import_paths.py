from pathlib import Path
import argparse
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('--qmake', type=Path, required=True)
parser.add_argument('--jom', type=Path, required=True)
parser.add_argument('--scratch', type=Path, required=True)
args = parser.parse_args()
source = (Path(__file__).resolve().parents[2] / 'SourceFiles/iv/editor/iv_editor_clipboard_import.cpp').read_text()


def function(signature):
    start = source.index(signature)
    end = source.index('{', start) + 1
    depth = 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


code = r'''
#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QMimeData>
#include <QtCore/QUrl>
#include <cstdio>
#include <cstdlib>
template <typename T> using not_null = T;
QString operator""_q(const char16_t *text, size_t size) { return QString::fromUtf16(reinterpret_cast<const ushort*>(text), int(size)); }
void Check(bool value) { if (!value) std::abort(); }
'''
code += function('[[nodiscard]] bool IsUnsafeLocalPath(') + '\n'
code += function('[[nodiscard]] QString ExportedHtmlFilePath(') + '\n'
code += r'''
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    for (const auto path : {u"C:/NUL.html"_q, u"C:/CON/ok.html"_q, u"C:/con .html"_q,
            u"C:/COM1.html"_q, u"C:/LPT9.html"_q, u"C:/CONIN$.html"_q, u"C:/COM\u00B9.html"_q,
            u"C:/sample:stream.html"_q, u"\\\\remote.invalid\\share\\sample.html"_q,
            u"\\\\?\\C:\\sample.html"_q, u"\\\\.\\pipe\\sample.html"_q}) {
        QMimeData mime;
        mime.setUrls({QUrl::fromLocalFile(path)});
        Check(IsUnsafeLocalPath(path));
        Check(ExportedHtmlFilePath(&mime).isEmpty());
    }
    QMimeData network;
    network.setUrls({QUrl(u"file://remote.invalid/share/sample.html"_q)});
    Check(ExportedHtmlFilePath(&network).isEmpty());
    for (const auto path : {u"C:/TriangleGramNonexistentFixture/sample.html"_q,
            u"D:/TriangleGramNonexistentFixture/\u0422\u0435\u0441\u0442.HTML"_q}) {
        QMimeData mime;
        mime.setUrls({QUrl::fromLocalFile(path)});
        Check(!IsUnsafeLocalPath(path));
        Check(!ExportedHtmlFilePath(&mime).isEmpty());
    }
    std::puts("PASS actual HTML eligibility: UNC/device/ADS rejection, Unicode paths and no file read");
}
'''
scratch = Path(tempfile.mkdtemp(prefix='import-paths-', dir=args.scratch))
(scratch / 'test.cpp').write_text(code, encoding='utf-8')
(scratch / 'test.pro').write_text('QT = core\nCONFIG += console c++17 release\nCONFIG -= app_bundle debug_and_release debug\nTARGET = path_test\nSOURCES = test.cpp\n')
subprocess.run([str(args.qmake), 'test.pro'], cwd=scratch, check=True)
subprocess.run([str(args.jom), '/J', '2'], cwd=scratch, check=True)
subprocess.run([str(scratch / 'path_test.exe')], cwd=scratch, check=True, timeout=20)
