#pragma once

class UserData;

namespace Info::Profile {
class BalancePill;
}

namespace Window {
class SessionController;
}

namespace Wallet {

void ShowCardView(
	not_null<Window::SessionController*> controller,
	not_null<UserData*> user,
	not_null<Info::Profile::BalancePill*> origin);

}
