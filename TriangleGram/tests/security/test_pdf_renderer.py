import argparse
from pathlib import Path
import tempfile
from native_qt import build_and_run


parser = argparse.ArgumentParser()
parser.add_argument('--qmake', type=Path, required=True)
parser.add_argument('--jom', type=Path, required=True)
parser.add_argument('--scratch', type=Path, required=True)
args = parser.parse_args()
source = Path(__file__).resolve().parents[2] / 'SourceFiles/trianglegram/features/pdf_viewer.cpp'
body = source.read_text(encoding='utf-8').split('struct PageResult', 1)[1].split('#ifdef Q_OS_WIN\n', 1)[1].split('\n#endif', 1)[0]
args.scratch.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory(prefix='pdf-renderer-', dir=args.scratch) as scratch:
    root = Path(scratch)
    objects = [b'<< /Type /Catalog /Pages 2 0 R >>',
               b'<< /Type /Pages /Kids [3 0 R 4 0 R 5 0 R] /Count 3 >>']
    objects += [f'<< /Type /Page /Parent 2 0 R /MediaBox [0 0 360 720] /Resources << >> /Contents {i + 6} 0 R >>'.encode() for i in range(3)]
    for color in (b'1 0 0', b'0 1 0', b'0 0 1'):
        content = color + b' rg 0 0 360 720 re f\n'
        objects.append(f'<< /Length {len(content)} >>\nstream\n'.encode() + content + b'endstream')
    pdf, offsets = b'%PDF-1.4\n', [0]
    for i, value in enumerate(objects, 1):
        offsets.append(len(pdf))
        pdf += f'{i} 0 obj\n'.encode() + value + b'\nendobj\n'
    xref = len(pdf)
    pdf += f'xref\n0 {len(objects) + 1}\n0000000000 65535 f \n'.encode()
    pdf += b''.join(f'{offset:010d} 00000 n \n'.encode() for offset in offsets[1:])
    pdf += f'trailer\n<< /Size {len(objects) + 1} /Root 1 0 R >>\nstartxref\n{xref}\n%%EOF\n'.encode()
    (root / 'valid.pdf').write_bytes(pdf)
    (root / 'broken.pdf').write_bytes(b'%PDF-1.4\nbroken')
    prefix = r'''
#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QBuffer>
#include <QtGui/QImage>
#include <QtGui/QImageReader>
#include <atomic>
#include <memory>
#include <functional>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <crtdbg.h>
#include <winrt/Windows.Data.Pdf.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>
template <typename T> using Fn = std::function<T>;
namespace crl {
template <typename T> void async(T callback) { callback(); }
template <typename T> void on_main(T callback) { callback(); }
}
namespace base::WinRT {
template <typename T> bool Try(T callback) {
    try { callback(); return true; }
    catch (const winrt::hresult_error &error) { fprintf(stderr, "WinRT HRESULT: %08x\n", unsigned(error.code().value)); return false; }
    catch (...) { fputs("WinRT operation failed\n", stderr); return false; }
}
}
struct PageResult { int count = 0; QImage image; };
void Check(bool value) { if (!value) { fputs("PDF renderer assertion failed\n", stderr); std::abort(); } }
'''
    suffix = r'''
int main(int argc, char *argv[]) {
    _set_error_mode(_OUT_TO_STDERR);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    QCoreApplication application(argc, argv);
    const auto closed = std::make_shared<std::atomic<bool>>(false);
    for (const auto index : { 0, 2, 1 }) {
        auto called = false;
        RenderPage(QDir::current().absoluteFilePath("valid.pdf"), index, closed, [&](PageResult result) {
            called = true;
            fprintf(stderr, "Page %d: count=%d image=%dx%d\n", index, result.count, result.image.width(), result.image.height());
            Check(result.count == 3 && !result.image.isNull());
            Check(result.image.width() <= 2048 && result.image.height() <= 4096);
            const auto color = result.image.pixelColor(result.image.width() / 2, result.image.height() / 2);
            Check((index == 0 ? color.red() : index == 1 ? color.green() : color.blue()) > 240);
            Check((index == 0 ? color.green() : color.red()) < 10);
            Check((index == 2 ? color.green() : color.blue()) < 10);
        });
        Check(called);
    }
    for (const auto index : { -1, 3, 2147483647 }) {
        auto called = false;
        RenderPage(QDir::current().absoluteFilePath("valid.pdf"), index, closed, [&](PageResult result) {
            called = true;
            Check(result.image.isNull());
        });
        Check(called);
    }
    auto brokenCalled = false;
    RenderPage(QDir::current().absoluteFilePath("broken.pdf"), 0, closed, [&](PageResult result) {
        brokenCalled = true;
        Check(result.image.isNull());
    });
    Check(brokenCalled);
    closed->store(true);
    RenderPage(QDir::current().absoluteFilePath("valid.pdf"), 0, closed, [](PageResult) { Check(false); });
    puts("PASS Windows PDF rendering, on-demand page order, bounded output, invalid page/file and cancellation");
}
'''
    (root / 'test.cpp').write_text(prefix + body + suffix, encoding='utf-8')
    build_and_run(root, args.qmake, args.jom, modules=['gui'], libraries=['-lwindowsapp', '-lruntimeobject'])
