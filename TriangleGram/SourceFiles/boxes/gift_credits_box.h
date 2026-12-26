#pragma once

namespace Window {
class SessionController;
}

namespace Ui {

void ShowGiftCreditsBox(
	not_null<Window::SessionController*> controller,
	Fn<void()> gifted);

}
