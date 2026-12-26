from pathlib import Path
import subprocess
import tempfile


source = Path(__file__).resolve().parents[2] / 'lib_ui/ui/platform/win/ui_window_win.cpp'
text = source.read_text(encoding='utf-8')
start = text.index('*result = [&]() -> LRESULT {', text.index('case WM_NCHITTEST:'))
start = text.index('{', start) + 1
end = text.index('\n\t\t}();', start)
body = text[start:end]
fixture = r'''
#include <windows.h>
#include <cassert>
#include <cmath>
#include <cstdio>
struct QPoint { int _x, _y; int x() const { return _x; } int y() const { return _y; } };
struct Rect { bool contains(QPoint p) const { return p.x() >= 0 && p.x() < 800 && p.y() >= 0 && p.y() < 600; } };
enum class HitTestResult { None, Client, Caption, Top, TopRight, Right, BottomRight, Bottom, BottomLeft, Left, TopLeft, Minimize, MaximizeRestore, Close };
struct HitTestRequest { QPoint point; HitTestResult result = HitTestResult::None; };
namespace st { int windowTitleHeight = 40; }
struct Window {
 bool maximized = false;
 Rect rect() const { return {}; }
 bool isMaximized() const { return maximized; }
 bool isFullScreen() const { return false; }
};
struct Requests {
 bool buttons = true;
 void fire(HitTestRequest *r) {
  r->result = r->point.y() < 40 ? HitTestResult::Caption : HitTestResult::Client;
  if (buttons && r->point.y() < 40 && r->point.x() >= 650) {
   r->result = r->point.x() < 700 ? HitTestResult::Minimize : r->point.x() < 750 ? HitTestResult::MaximizeRestore : HitTestResult::Close;
  }
 }
};
struct Helper {
 Window value;
 Requests _hitTestRequests;
 HWND _handle = nullptr;
 Window *window() { return &value; }
 bool nativeResize() const { return true; }
 LRESULT systemButtonHitTest(HitTestResult r) {
  return r == HitTestResult::Minimize ? HTMINBUTTON : r == HitTestResult::MaximizeRestore ? HTMAXBUTTON : HTCLOSE;
 }
 LRESULT hit(QPoint mapped) {
  UINT msg = WM_NCHITTEST; WPARAM wParam = 0; LPARAM lParam = 0;
  return [&]() -> LRESULT { BODY }();
 }
};
int main() {
 Helper h;
 for (const auto ratio : { 1., 1.25, 1.5, 2., 3. }) {
  for (int x = 650; x < 800; ++x) for (int y = 0; y < 40; ++y) {
   const QPoint p{int(std::ceil(x * ratio)), int(std::ceil(y * ratio))};
   const QPoint mapped{int(std::floor(p.x() / ratio)), int(std::floor(p.y() / ratio))};
   const auto expected = x < 700 ? HTMINBUTTON : x < 750 ? HTMAXBUTTON : HTCLOSE;
   assert(h.hit(mapped) == expected);
  }
 }
 assert(h.hit({100, 0}) == HTTOP);
 assert(h.hit({100, 3}) == HTTOP);
 assert(h.hit({100, 4}) == HTCAPTION);
 assert(h.hit({100, 39}) == HTCAPTION);
 assert(h.hit({100, 40}) == HTCLIENT);
 h.value.maximized = true;
 assert(h.hit({100, 0}) == HTCAPTION);
 assert(h.hit({790, 0}) == HTCLOSE);
 h.value.maximized = false;
 h._hitTestRequests.buttons = false;
 assert(h.hit({790, 0}) == HTTOP);
 puts("PASS: production title hit test, 30000 button points, resize border, maximized window");
}
'''.replace('BODY', body).replace('#include <cstdio>', '#include <cstdio>\n#include <initializer_list>')
with tempfile.TemporaryDirectory(prefix='trianglegram-hit-test-') as temp:
    root = Path(temp)
    (root / 'test.cpp').write_text(fixture, encoding='utf-8')
    subprocess.run(['cl', '/nologo', '/std:c++20', '/EHsc', '/W4', '/Fe:test.exe', 'test.cpp', 'user32.lib'], cwd=root, check=True)
    subprocess.run([str(root / 'test.exe')], cwd=root, check=True)
