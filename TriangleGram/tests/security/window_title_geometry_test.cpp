#include "core/launcher.h"
#include "core/application.h"
#include "ui/widgets/rp_window.h"
#include "ui/abstract_button.h"
#include <QtWidgets/QApplication>
#include <QtCore/QTimer>
#include <QtGui/QWindow>
#include <private/qhighdpiscaling_p.h>
#include <windows.h>
#include <windowsx.h>
#include <cstdio>
#include <openssl/crypto.h>

int Failures = 0;
bool Completed = false;
void InspectTitle() {
 static auto phase = 0;
 static QSize restoredSize;
 Ui::RpWindow *visible = nullptr;
 auto found = 0;
 for (auto widget : QApplication::topLevelWidgets()) {
  auto window = dynamic_cast<Ui::RpWindow*>(widget);
  if (!window || !window->isVisible() || !window->titleWidget() || window->titleWidget()->isHidden()) continue;
  ++found;
  visible = window;
  if (window->isMaximized() != (phase == 1)) ++Failures;
  if (!phase) restoredSize = window->size();
  if (phase == 2 && restoredSize != window->size()) ++Failures;
  const auto handle = reinterpret_cast<HWND>(window->winId());
  const auto ratio = window->windowHandle()->devicePixelRatio();
  RECT client;
  GetClientRect(handle, &client);
  RECT frame;
  GetWindowRect(handle, &frame);
  MONITORINFO work{};
  work.cbSize = sizeof(work);
  GetMonitorInfo(MonitorFromWindow(handle, MONITOR_DEFAULTTONEAREST), &work);
  const auto fm = window->windowHandle()->frameMargins();
  fprintf(stderr, "frame=%ld,%ld,%ld,%ld work=%ld,%ld,%ld,%ld qtMargins=%d,%d,%d,%d style=%llx\n", frame.left,frame.top,frame.right,frame.bottom,work.rcWork.left,work.rcWork.top,work.rcWork.right,work.rcWork.bottom,fm.left(),fm.top(),fm.right(),fm.bottom(),static_cast<unsigned long long>(GetWindowLongPtr(handle,GWL_STYLE)));
  if (window->isMaximized()) {
   MONITORINFO monitor{};
   monitor.cbSize = sizeof(monitor);
   GetMonitorInfo(MonitorFromWindow(handle, MONITOR_DEFAULTTONEAREST), &monitor);
   if (std::abs(client.right - (monitor.rcWork.right - monitor.rcWork.left)) > 1
    || std::abs(client.bottom - (monitor.rcWork.bottom - monitor.rcWork.top)) > 1) ++Failures;
  }
  if (std::abs(window->width() * ratio - client.right) > 1
   || std::abs(window->height() * ratio - client.bottom) > 1) ++Failures;
  fprintf(stderr, "hwnd=%p ratio=%.3f qt=%dx%d native=%ldx%ld\n", handle, ratio, window->width(), window->height(), client.right, client.bottom);
  const auto style = GetWindowLongPtr(handle, GWL_STYLE);
  if (!(style & WS_THICKFRAME) || !(style & WS_MAXIMIZEBOX)) ++Failures;
  const auto checkHit = [&](QPoint point, LRESULT expected) {
   POINT screen{ point.x(), point.y() };
   ClientToScreen(handle, &screen);
   const auto hit = SendMessage(handle, WM_NCHITTEST, 0, MAKELPARAM(screen.x, screen.y));
   if (hit != expected) {
    fprintf(stderr, "hit at %d,%d: expected %lld, got %lld\n", point.x(), point.y(), expected, hit);
    ++Failures;
   }
  };
  checkHit({ int(client.right / 2), int(window->titleWidget()->height() * ratio / 2) }, HTCAPTION);
  if (!window->isMaximized()) {
   checkHit({ 0, int(client.bottom / 2) }, HTLEFT);
   checkHit({ int(client.right - 1), int(client.bottom / 2) }, HTRIGHT);
   checkHit({ int(client.right / 2), int(client.bottom - 1) }, HTBOTTOM);
   checkHit({ 0, 0 }, HTTOPLEFT);
  }
  auto buttons = 0;
  Ui::AbstractButton *maximizeButton = nullptr;
  for (auto child : window->titleWidget()->findChildren<QWidget*>()) {
   auto button = dynamic_cast<Ui::AbstractButton*>(child);
   if (!button || button->isHidden()) continue;
   ++buttons;
   if (buttons == 2) maximizeButton = button;
   const auto position = button->mapTo(window, QPoint());
   fprintf(stderr, "button%d rect=%d,%d %dx%d\n", buttons, position.x(), position.y(), button->width(), button->height());
   for (auto local : {QPoint(1,1), QPoint(button->width()/2,1), button->rect().center(), QPoint(button->width()-2,button->height()-2)}) {
    const auto global = window->mapToGlobal(position + local);
    const auto native = QHighDpi::toNativePixels(global, window->windowHandle());
    const auto hit = SendMessage(handle, WM_NCHITTEST, 0, MAKELPARAM(native.x(), native.y()));
    const auto expected = buttons == 1 ? HTMINBUTTON : buttons == 2 ? HTMAXBUTTON : HTCLOSE;
    fprintf(stderr, "  p=%d,%d native=%d,%d hit=%lld expected=%d over=%d\n", local.x(),local.y(),native.x(),native.y(),static_cast<long long>(hit),expected,button->isOver());
    if (hit != expected || !button->isOver()) ++Failures;
   }
  }
  if (buttons != 3) ++Failures;
  if (visible && phase < 2 && maximizeButton) {
   maximizeButton->clicked(Qt::NoModifier, Qt::LeftButton);
   ++phase;
   QTimer::singleShot(700, qApp, InspectTitle);
   return;
  }
 }
 if (found != 1) ++Failures;
 fprintf(stderr, "failures=%d windows=%d\n", Failures, found);
 Completed = true;
 if (!Failures) puts("PASS: native resize style, title drag hit, resize edges, buttons, and maximized/restored geometry");
 Core::Quit();
}
void ScheduleTitleTest() {
 QTimer::singleShot(8000, qApp, InspectTitle);
}
Q_COREAPP_STARTUP_FUNCTION(ScheduleTitleTest)
int main(int argc, char **argv) {
 OPENSSL_init_crypto(OPENSSL_INIT_NO_ATEXIT, nullptr);
 const auto launcher = Core::Launcher::Create(argc, argv);
 const auto result = launcher ? launcher->exec() : 1;
 return result ? result : (Failures || !Completed) ? 1 : 0;
}
