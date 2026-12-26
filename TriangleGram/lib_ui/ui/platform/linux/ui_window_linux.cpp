#include "ui/platform/linux/ui_window_linux.h"

namespace Ui::Platform {

std::unique_ptr<BasicWindowHelper> CreateSpecialWindowHelper(
		not_null<RpWidget*> window) {
	return nullptr;
}

bool NativeWindowFrameSupported() {
	return true;
}

rpl::producer<FullScreenEvent> FullScreenEvents(
		not_null<RpWidget*> window) {
	return rpl::never<FullScreenEvent>();
}

}
