#include "base/platform/mac/base_process_mac.h"

#include <Cocoa/Cocoa.h>

namespace base::Platform {

void ActivateProcessWindow(int64 pid, WId windowId) {
}

void ActivateThisProcessWindow(WId windowId) {
	[NSApp activateIgnoringOtherApps:YES];
	if (const auto view = reinterpret_cast<NSView*>(windowId)) {
		[[view window] makeKeyAndOrderFront:NSApp];
	}
}

}
