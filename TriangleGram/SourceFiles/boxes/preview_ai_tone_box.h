#pragma once

#include "base/weak_ptr.h"

namespace Data {
struct AiComposeTone;
}

namespace Main {
class Session;
}

namespace Window {
class SessionController;
}

namespace Ui {
class GenericBox;
}

void PreviewAiToneBox(
	not_null<Ui::GenericBox*> box,
	not_null<Main::Session*> session,
	Data::AiComposeTone tone,
	base::weak_ptr<Window::SessionController> controller);
