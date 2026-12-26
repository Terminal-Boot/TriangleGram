#pragma once

class HistoryItem;

namespace Window {
class SessionController;
}

namespace ChatHelpers {

void ShowTTLMediaLayerWidget(
	not_null<Window::SessionController*> controller,
	not_null<HistoryItem*> item);

}
