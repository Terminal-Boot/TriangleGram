#pragma once

namespace ChatHelpers {
enum class PauseReason;
}

namespace Main {
class Session;
}

namespace Ui {
class RpWidget;
}

namespace Window {
class SessionController;
}

namespace Ui {

not_null<Ui::RpWidget*> AddChatFiltersTabsStrip(
	not_null<Ui::RpWidget*> parent,
	not_null<Main::Session*> session,
	Fn<void(FilterId)> choose,
	ChatHelpers::PauseReason pauseLevel,
	Window::SessionController *controller = nullptr,
	bool trackActiveFilterAndUnreadAndReorder = false,
	bool handleKeyboardSwitch = false);

}
