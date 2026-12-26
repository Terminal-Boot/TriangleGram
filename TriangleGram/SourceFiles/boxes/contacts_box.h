#pragma once

namespace Ui {
class BoxContent;
}

namespace Window {
class SessionController;
}

[[nodiscard]] object_ptr<Ui::BoxContent> PrepareContactsBox(
	not_null<Window::SessionController*> window);
