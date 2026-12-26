import argparse
from pathlib import Path
import tempfile
from native_qt import build_and_run


parser = argparse.ArgumentParser()
parser.add_argument('--qmake', type=Path, required=True)
parser.add_argument('--jom', type=Path, required=True)
parser.add_argument('--scratch', type=Path, required=True)
args = parser.parse_args()
source = Path(__file__).resolve().parents[2] / 'SourceFiles/media/view/media_view_overlay_widget.cpp'
text = source.read_text(encoding='utf-8')
methods = text[text.index('void OverlayWidget::cancelStaticPreparation()'):text.index('bool OverlayWidget::contentShown()')]
size = text[text.index('[[nodiscard]] QSize BoundDisplaySize('):text.index('[[nodiscard]] QImage PrepareStaticImage(')]
alpha = text[text.index('[[nodiscard]] bool IsSemitransparent('):text.index('[[nodiscard]] std::optional<WebPageCollage::Item>')]
prefix = r'''
#include <QtCore/QCoreApplication>
#include <QtCore/QPointer>
#include <QtCore/QThread>
#include <QtGui/QImage>
#include <atomic>
#include <future>
#include <functional>
#include <vector>
#include <memory>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <crtdbg.h>
using uint32 = unsigned int;
template <typename T> using Fn = std::function<T>;
void CheckAt(bool value, int line) { if (!value) { fprintf(stderr, "Media assertion failed at %d\n", line); std::abort(); } }
#define Check(value) CheckAt(bool(value), __LINE__)
#define Assert(value) Check(value)
constexpr auto kMaxDisplayImageSize = 4096;
namespace style { int DevicePixelRatio() { return 2; } QSize ConvertScale(QSize size) { return size; } }
namespace base {
 template <typename T> T take(T &value) { auto result = std::move(value); value = {}; return result; }
 QPointer<QObject> make_weak(QObject *value) { return value; }
}
namespace crl {
 std::vector<std::future<void>> tasks;
 template <typename Callback> void async(Callback callback) { tasks.push_back(std::async(std::launch::async, std::move(callback))); }
 template <typename Callback> void on_main(QPointer<QObject> weak, Callback callback) {
  QMetaObject::invokeMethod(QCoreApplication::instance(), [weak, callback = std::move(callback)]() mutable { if (weak) callback(); }, Qt::QueuedConnection);
 }
}
enum class TouchBarItemType { Photo };
struct OverlayWidget {
 QObject *_widget;
 unsigned long long _displayGeneration = 0;
 std::shared_ptr<std::atomic<bool>> _staticPreparationCancelled;
 bool _staticPreparationBlurred = false;
 Qt::Orientations _flip;
 QImage _staticContent;
 bool _staticContentTransparent = false, _blurred = false;
 bool _photo = false, _document = false, videoReady = false;
 bool videoShown() const { return videoReady; }
 int _w = 0, _h = 0, updates = 0, documentUpdates = 0;
 struct { void fire(TouchBarItemType) {} } _touchbarDisplay;
 void refreshRecognitionResult() { Check(QThread::currentThread() == QCoreApplication::instance()->thread()); }
 QSize flipSizeByRotation(QSize size) { return size; }
 void contentSizeChanged() { ++documentUpdates; }
 void updateControls() {}
 void tryStartTextRecognition() {}
 void update() { ++updates; }
 void cancelStaticPreparation();
 void prepareStaticContent(Fn<QImage()> read, bool blurred, bool document);
};
'''
suffix = r'''
void Finish() {
 for (auto &task : crl::tasks) task.get();
 crl::tasks.clear();
 QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall);
 QCoreApplication::processEvents();
}
QImage Solid(QColor color, QSize size = {100, 60}) {
 QImage image(size, QImage::Format_RGBA8888);
 image.fill(color);
 return image;
}
int main(int argc, char **argv) {
 _set_error_mode(_OUT_TO_STDERR);
 _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
 _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
 _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
 QCoreApplication app(argc, argv);
 QObject context;
 OverlayWidget viewer{&context};
 auto original = Solid(Qt::red, {6000, 3000});
 viewer.prepareStaticContent([snapshot = original] {
  Check(QThread::currentThread() != QCoreApplication::instance()->thread());
  return snapshot;
 }, false, true);
 original.fill(Qt::blue);
 Finish();
 Check(viewer._staticContent.size() == QSize(4096, 2048));
 Check(viewer._staticContent.pixelColor(100,100) == QColor(Qt::red));
 Check(viewer._staticContent.devicePixelRatio() == 2);
 Check(!viewer._staticContentTransparent && viewer.documentUpdates == 1);
 auto release = std::make_shared<std::promise<void>>();
 auto ready = std::make_shared<std::promise<void>>();
 auto released = release->get_future().share();
 viewer.prepareStaticContent([=] { ready->set_value(); released.wait(); return Solid(Qt::red); }, true, false);
 ready->get_future().wait();
 viewer.prepareStaticContent([] { return Solid(Qt::green); }, false, false);
 release->set_value();
 Finish();
 Check(viewer._staticContent.pixelColor(0,0) == QColor(Qt::green));
 Check(!viewer._blurred && viewer.updates == 2);
 viewer.prepareStaticContent([] { return Solid(Qt::blue); }, false, false);
 viewer.cancelStaticPreparation();
 Finish();
 Check(viewer.updates == 2);
 viewer.prepareStaticContent([] { return Solid(Qt::blue); }, false, false);
 ++viewer._displayGeneration;
 Finish();
 Check(viewer.updates == 2);
 viewer.prepareStaticContent([] { return Solid(QColor(0, 0, 0, 128)); }, false, false);
 Finish();
 Check(viewer._staticContentTransparent);
 Check(viewer._staticContent.format() == QImage::Format_ARGB32_Premultiplied);
 viewer.prepareStaticContent([] { return QImage(); }, false, true);
 Finish();
 Check(viewer.updates == 3 && viewer.documentUpdates == 1);
 viewer._document = true;
 viewer.prepareStaticContent([] { return Solid(Qt::blue); }, false, false);
 Finish();
 Check(viewer.documentUpdates == 2 && viewer._w == 100 && viewer._h == 60);
 viewer.videoReady = true;
 viewer.prepareStaticContent([] { return Solid(Qt::red, {200, 120}); }, false, false);
 Finish();
 Check(viewer.documentUpdates == 2 && viewer._w == 100 && viewer._h == 60);
 auto *temporary = new QObject();
 auto *closed = new OverlayWidget{temporary};
 closed->prepareStaticContent([] { return Solid(Qt::red); }, false, false);
 delete temporary;
 delete closed;
 Finish();
 puts("PASS: production media preparation, worker thread, owned image, cancellation, stale generation, closed viewer, alpha, bounds");
}
'''
args.scratch.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory(prefix='media-preparation-', dir=args.scratch) as scratch:
    root = Path(scratch)
    (root / 'test.cpp').write_text(prefix + size + alpha + methods + suffix, encoding='utf-8')
    build_and_run(root, args.qmake, args.jom, modules=['core', 'gui'])
