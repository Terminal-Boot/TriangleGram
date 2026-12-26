#include "base/platform/linux/base_process_linux.h"

#include "base/platform/base_platform_info.h"
#include "base/platform/linux/base_linux_xcb_utilities.h"

#include <QtGui/QGuiApplication>

namespace base::Platform {
namespace {

using namespace XCB::Library;

void XCBActivateWindow(WId window) {
	const XCB::Connection connection;
	if (!connection || xcb_connection_has_error(connection)) {
		return;
	}

	const auto root = XCB::GetRootWindow(connection);
	if (!root) {
		return;
	}

	const auto timestamp = XCB::GetTimestamp(connection);
	if (!timestamp) {
		return;
	}

	const auto activeWindowAtom = XCB::GetAtom(
		connection,
		"_NET_ACTIVE_WINDOW");

	if (!activeWindowAtom) {
		return;
	}

	const auto focusWindow = QGuiApplication::focusWindow();

	free(
		xcb_request_check(
			connection,
			xcb_map_window_checked(connection, window)));

	uint32_t values[] = { XCB_STACK_MODE_ABOVE };
	free(
		xcb_request_check(
			connection,
			xcb_configure_window_checked(
				connection,
				window,
				XCB_CONFIG_WINDOW_STACK_MODE,
				values)));

	xcb_client_message_event_t xev;
	xev.response_type = XCB_CLIENT_MESSAGE;
	xev.format = 32;
	xev.sequence = 0;
	xev.window = window;
	xev.type = activeWindowAtom;
	xev.data.data32[0] = 1;
	xev.data.data32[1] = timestamp;
	xev.data.data32[2] = focusWindow
		? focusWindow->winId()
		: XCB_NONE;
	xev.data.data32[3] = 0;
	xev.data.data32[4] = 0;

	free(
		xcb_request_check(
			connection,
			xcb_send_event_checked(
				connection,
				false,
				root,
				XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT
					| XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
				reinterpret_cast<const char *>(&xev))));
}

}

void ActivateProcessWindow(int64 pid, WId windowId) {
	if (::Platform::IsX11()) {
		XCBActivateWindow(windowId);
	}
}

void ActivateThisProcessWindow(WId windowId) {
	if (::Platform::IsX11()) {
		XCBActivateWindow(windowId);
	}
}

}
