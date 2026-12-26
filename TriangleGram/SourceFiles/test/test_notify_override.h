#pragma once

#include "base/weak_ptr.h"
#include "data/notify/data_peer_notify_settings.h"

class PeerData;

namespace Main {
class Session;
}

namespace MTP::details {
class SerializedRequest;
}

namespace Test {

class Runner;


struct PeerNotifyState {
	bool read = false;
	bool known = false;
	bool valuePresent = false;
	std::optional<TimeId> muteUntil;
	std::optional<Data::NotifySound> sound;
	std::optional<bool> silentPosts;
	std::optional<bool> showPreviews;
	std::optional<bool> storiesMuted;
	bool muteUnknown = false;
	bool muted = false;
	int historyMuted = -1;
	int exception = -1;

	friend bool operator==(
		const PeerNotifyState &a,
		const PeerNotifyState &b) = default;
};

[[nodiscard]] PeerNotifyState ReadPeerNotifyState(not_null<PeerData*> peer);

[[nodiscard]] QString PeerNotifyStateText(const PeerNotifyState &state);

[[nodiscard]] QString DefaultNotifyStateText(
	not_null<Main::Session*> session);

struct NotifyOverrideValues {
	std::optional<TimeId> muteUntil;
	std::optional<Data::NotifySound> sound;
	std::optional<bool> silentPosts;
	std::optional<bool> showPreviews;
	std::optional<bool> storiesMuted;
};

[[nodiscard]] NotifyOverrideValues UnmutedSilentNotify();

[[nodiscard]] NotifyOverrideValues MutedSilentNotify();

enum class NotifyOverrideGate {
	None,
	SettingsUnknown,
	AlreadyOverridden,
};

[[nodiscard]] QString NotifyOverrideGateName(NotifyOverrideGate gate);

struct NotifyRestoreReading {
	NotifyOverrideGate refused = NotifyOverrideGate::None;
	bool applied = false;
	bool intact = false;
	bool sessionGone = false;
	bool equal = false;
	QString captured;
	QString now;

	[[nodiscard]] bool restored() const;
};

[[nodiscard]] QString NotifyRestoreText(const NotifyRestoreReading &reading);

bool CheckNotifyRestored(
	const NotifyRestoreReading &reading,
	const QString &what);

class NotifyOverride final {
public:
	[[nodiscard]] bool applied() const;
	[[nodiscard]] NotifyOverrideGate gate() const;
	[[nodiscard]] PeerId peerId() const;

	[[nodiscard]] Main::Session *session() const;

	[[nodiscard]] const PeerNotifyState &captured() const;
	[[nodiscard]] const PeerNotifyState &overridden() const;

	[[nodiscard]] int firstRequestMark() const;
	[[nodiscard]] crl::time appliedAt() const;

	[[nodiscard]] crl::time lastRestoreAt() const;

	[[nodiscard]] bool restored() const;

	[[nodiscard]] NotifyRestoreReading restore();

private:
	NotifyOverride() = default;

	base::weak_ptr<Main::Session> _session;
	PeerId _peerId = 0;
	NotifyOverrideGate _gate = NotifyOverrideGate::None;
	PeerNotifyState _captured;
	PeerNotifyState _overridden;
	int _requestMark = 0;
	crl::time _appliedAt = 0;
	crl::time _lastRestoreAt = 0;
	bool _applied = false;
	bool _restored = false;

	friend std::shared_ptr<NotifyOverride> OverrideNotify(
		not_null<Runner*> runner,
		not_null<PeerData*> peer,
		const NotifyOverrideValues &values);

};

[[nodiscard]] std::shared_ptr<NotifyOverride> OverrideNotify(
	not_null<Runner*> runner,
	not_null<PeerData*> peer,
	const NotifyOverrideValues &values = UnmutedSilentNotify());

[[nodiscard]] bool InterceptNotifyRequest(
	const MTP::details::SerializedRequest &request);

void AppendNotifyLocalityCheck(
	not_null<Runner*> runner,
	Fn<std::shared_ptr<NotifyOverride>()> resolve,
	const QString &what);

void AppendNotifyOverrideSelfTest(not_null<Runner*> runner);

}
