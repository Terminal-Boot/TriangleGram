#pragma once

namespace Api {
struct SendAction;
}

namespace Ui {
class GenericBox;
}

namespace Window {
class SessionController;
}

class PeerData;

void MusicAttachBox(
	not_null<Ui::GenericBox*> box,
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer,
	Fn<Api::SendAction()> actionFactory);
