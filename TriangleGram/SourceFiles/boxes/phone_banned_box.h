#pragma once

namespace Window {
class Controller;
}

namespace Ui {

void ShowPhoneBannedError(
	not_null<Window::Controller*> controller,
	const QString &phone);

}
