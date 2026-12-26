#pragma once

struct FullMsgId;
class UserData;

namespace Main {
class Session;
class SessionShow;
}

namespace Ui {
class SeparatePanel;
}

namespace Window {
class SessionController;
}

namespace Wallet {

struct TonConnectLink;

not_null<Ui::SeparatePanel*> ShowWallet(not_null<Main::Session*> session);

void CloseWallet(not_null<Main::Session*> session);

bool CloseActiveWindow();
bool MinimizeActiveWindow();

void OpenTransferLink(
	not_null<Window::SessionController*> controller,
	const QString &url);

void OpenSendGramsLink(
	not_null<Window::SessionController*> controller,
	const QString &to,
	const QString &amount);

void OpenAddressEntity(
	not_null<Window::SessionController*> controller,
	const QString &text);

[[nodiscard]] bool IsOldWalletBotUsername(
	not_null<Main::Session*> session,
	const QString &username);

bool OpenWalletInsteadOfOldBot(
	not_null<Window::SessionController*> controller,
	const QString &username);

[[nodiscard]] bool CanOfferSendMoney(not_null<UserData*> user);
[[nodiscard]] bool Available(not_null<Main::Session*> session);
[[nodiscard]] rpl::producer<bool> AvailableValue(
	not_null<Main::Session*> session);

void OpenSendMoney(
	not_null<Window::SessionController*> controller,
	not_null<UserData*> user,
	Fn<void()> sent = nullptr);

void OpenTonConnectLink(
	not_null<Window::SessionController*> controller,
	const TonConnectLink &link);

void OpenTonConnectRequest(
	not_null<Window::SessionController*> controller,
	FullMsgId itemId);

[[nodiscard]] std::shared_ptr<Main::SessionShow> TonConnectBoxShow(
	not_null<Window::SessionController*> controller);

[[nodiscard]] std::shared_ptr<Main::SessionShow> TonConnectBoxShowNoActivate(
	not_null<Window::SessionController*> controller);

[[nodiscard]] std::shared_ptr<Main::SessionShow> ActiveWindowShow(
	not_null<Main::Session*> session);

}
