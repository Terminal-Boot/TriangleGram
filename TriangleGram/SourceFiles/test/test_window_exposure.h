#pragma once

#include "base/basic_types.h"

#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtGui/QWindow>

class QWidget;

namespace Test {

class Runner;

struct WindowExposure {
	QPointer<QWindow> window;
	QString identity;
	bool exposed = false;
	bool active = false;
	bool stayOnTop = false;
	bool applied = false;
	Qt::ApplicationState applicationState = Qt::ApplicationInactive;
	QPointer<QWindow> focusWindow;
	QString focusIdentity;
	QString refusal;
};

[[nodiscard]] WindowExposure ReadWindowExposure(QWidget *widget);
[[nodiscard]] WindowExposure KeepWindowExposed(QWidget *widget);
void RestoreWindowExposure(const WindowExposure &reading);
[[nodiscard]] QString WindowExposureText(const WindowExposure &reading);

void AppendKeepWindowExposedSelfTest(not_null<Runner*> runner);

}
