#pragma once

#import <AppKit/NSTouchBar.h>

namespace Main {
class Domain;
}

namespace Window {
class Controller;
}

namespace Ui {
struct MarkdownEnabledState;
}

API_AVAILABLE(macos(10.12.2))
@interface RootTouchBar : NSTouchBar<NSTouchBarDelegate>
- (id)init:(rpl::producer<Ui::MarkdownEnabledState>)markdownState
	controller:(not_null<Window::Controller*>)controller
	domain:(not_null<Main::Domain*>)domain;
- (void)invalidate;
@end
