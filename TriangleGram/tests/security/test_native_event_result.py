from pathlib import Path
import subprocess
import tempfile


root = Path(__file__).resolve().parents[2]
source = (root / 'SourceFiles/platform/win/integration_win.cpp').read_text(encoding='utf-8')
body = source[source.index('bool WindowsIntegration::nativeEventFilter('):source.index('void WindowsIntegration::createCustomJumpList(')]
fixture = r'''
#include <windows.h>
#include <cassert>
#include <cstdio>
struct QByteArray {};
using native_event_filter_result = long;
namespace Core {
 struct Sandbox {
  static Sandbox &Instance() { static Sandbox result; return result; }
  template <typename Callback> bool customEnterFromEventLoop(Callback callback) { return callback(); }
 };
}
struct WindowsIntegration {
 bool handled = true;
 bool nativeEventFilter(const QByteArray &, void *, native_event_filter_result *);
 bool processEvent(HWND, UINT, WPARAM, LPARAM, LRESULT *result) {
  if (result) *result = LRESULT(-1);
  return handled;
 }
};
BODY
int main() {
 static_assert(sizeof(LRESULT) == 8 && sizeof(native_event_filter_result) == 4);
 struct { long value = 7; unsigned long canary = 0x12345678; } guarded;
 MSG message{};
 WindowsIntegration filter;
 assert(filter.nativeEventFilter({}, &message, &guarded.value));
 assert(guarded.value == -1 && guarded.canary == 0x12345678);
 filter.handled = false;
 guarded.value = 7;
 assert(!filter.nativeEventFilter({}, &message, &guarded.value));
 assert(guarded.value == 7 && guarded.canary == 0x12345678);
 filter.handled = true;
 assert(filter.nativeEventFilter({}, &message, nullptr));
 puts("PASS: Qt5 native-event result, 32/64-bit boundary, adjacent memory guard, unhandled and null result");
}
'''.replace('BODY', body)
with tempfile.TemporaryDirectory(prefix='trianglegram-native-result-') as temp:
    folder = Path(temp)
    (folder / 'test.cpp').write_text(fixture, encoding='utf-8')
    subprocess.run(['cl', '/nologo', '/std:c++20', '/EHsc', '/W4', '/Fe:test.exe', 'test.cpp'], cwd=folder, check=True)
    subprocess.run([str(folder / 'test.exe')], cwd=folder, check=True)
