#pragma once

class QKeyEvent;

namespace Core {
class Application;
}

namespace Window {
class Controller;
}

void ShowKeysLegend(not_null<Window::Controller*> window);

[[nodiscard]] bool HandleKeysLegendHotkey(
	not_null<Core::Application*> app,
	not_null<QObject*> object,
	QKeyEvent *event);
