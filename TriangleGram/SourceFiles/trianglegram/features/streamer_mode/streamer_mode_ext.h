#pragma once

class PeerData;
class QPainter;

namespace Ui {
class InputField;
}

namespace Window {
class SessionController;
}

namespace TriangleGram::StreamerExt {

enum class PhoneMode {
	Unknown,
	Spoiler,
	Shown,
};

enum class UsernameMode {
	Spoiler,
	Hidden,
	Shown,
};

enum class IdMode {
	Middle,
	Full,
	Shown,
};

enum class ChatType {
	Private,
	Bot,
	Group,
	Channel,
};

struct ChatHide {
	bool avatar = false;
	bool name = false;
	bool text = false;

	[[nodiscard]] bool any() const {
		return avatar || name || text;
	}
	[[nodiscard]] bool all() const {
		return avatar && name && text;
	}
};

enum class Exception {
	None,
	Shown,
	Hidden,
};

[[nodiscard]] bool Active();
[[nodiscard]] rpl::producer<> Changes();
[[nodiscard]] bool HideSearchQuery();
void ProtectSearchField(not_null<Ui::InputField*> field);
void PaintAvatar(QPainter &p, QRect rect);
void PaintBar(QPainter &p, QRect line, bool wide = false);
[[nodiscard]] bool HideName();
[[nodiscard]] bool HideAvatar();
[[nodiscard]] bool HideProfile();
[[nodiscard]] PhoneMode Phone();
[[nodiscard]] PhoneMode SelfPhone();
[[nodiscard]] QString SelfPhoneText(const QString &formatted);
[[nodiscard]] UsernameMode Username();
[[nodiscard]] IdMode Id();

[[nodiscard]] ChatType TypeOf(not_null<const PeerData*> peer);
[[nodiscard]] ChatHide ForPeer(not_null<const PeerData*> peer);
[[nodiscard]] Exception ExceptionFor(not_null<const PeerData*> peer);
void SetException(not_null<PeerData*> peer, Exception exception);

[[nodiscard]] bool NotificationsMuted();
[[nodiscard]] bool HideNameOf(not_null<const PeerData*> peer);
[[nodiscard]] bool HideAvatarOf(not_null<const PeerData*> peer);
[[nodiscard]] bool HideTextOf(not_null<const PeerData*> peer);
[[nodiscard]] const QString &PlaceholderName();
void ShowMenu(not_null<Window::SessionController*> controller);

[[nodiscard]] QString Name();
[[nodiscard]] const QImage &Avatar();
[[nodiscard]] QString MaskId(const QString &id);

void SetActive(bool enabled);
void Refresh();
void Start();
void ShowSettings(not_null<Window::SessionController*> controller);

}
