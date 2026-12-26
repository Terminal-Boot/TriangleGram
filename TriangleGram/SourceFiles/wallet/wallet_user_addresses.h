#pragma once

#include "base/flat_map.h"
#include "base/flat_set.h"
#include "data/data_peer_id.h"
#include "mtproto/sender.h"
#include "rpl/variable.h"

namespace Main {
class Session;
}

namespace Wallet {

enum class UserAddressState : uchar {
	Unknown,
	Absent,
	Known,
};

struct UserAddress {
	UserAddressState state = UserAddressState::Unknown;
	QString address;

	friend bool operator==(const UserAddress &, const UserAddress &) = default;
};

struct ForceResolveError {
	QString type;
	bool silent = false;
};

struct AddressOwner {
	UserId userId = UserId();
	QString address;
	QByteArray publicKey;
};

class UserAddresses final {
public:
	explicit UserAddresses(not_null<Main::Session*> session);

	void resolve(std::vector<UserId> ids, Fn<void()> done);

	void forceResolve(
		UserId id,
		Fn<void(QString)> done,
		Fn<void(ForceResolveError)> fail);
	[[nodiscard]] QString forceResolveError(UserId id) const;
	[[nodiscard]] QString recipientError(UserId id) const;


	void resolveOwner(
		QString address,
		Fn<void(AddressOwner)> done,
		Fn<void(bool silent)> fail);

	[[nodiscard]] QByteArray publicKey(const QString &address) const;

	[[nodiscard]] UserAddress known(UserId id) const;

	[[nodiscard]] bool unavailable() const;
	[[nodiscard]] rpl::producer<bool> unavailableValue() const;
	void resetUnavailable();

private:
	struct Job {
		Fn<void()> done;
		int chunks = 0;
	};

	void sendChunk(const std::shared_ptr<Job> &job, std::vector<UserId> ids);
	void applyChunk(
		const std::vector<UserId> &asked,
		const QVector<MTPWalletUserAddress> &reply,
		uint64 serial);
	const QVector<MTPWalletUserAddress> &processReply(
		const MTPwallet_UserAddresses &result);
	void rememberKeys(const QVector<MTPWalletUserAddress> &reply);
	void finishChunk(const std::shared_ptr<Job> &job);
	[[nodiscard]] bool answerIsNewest(UserId id, uint64 serial) const;
	void noteAnswer(UserId id, uint64 serial);
	void finish(const std::shared_ptr<Job> &job);
	void finishOwner(
		const QString &address,
		std::optional<AddressOwner> owner,
		bool cache,
		bool silent);

	const not_null<Main::Session*> _session;
	MTP::Sender _api;
	rpl::variable<bool> _unavailable = false;
	base::flat_map<QString, QByteArray> _publicKeys;
	base::flat_map<QString, AddressOwner> _owners;
	struct OwnerWaiter {
		Fn<void(AddressOwner)> done;
		Fn<void(bool silent)> fail;
	};
	base::flat_map<QString, std::vector<OwnerWaiter>> _ownerWaiting;
	base::flat_set<QString> _ownerRequested;
	base::flat_map<UserId, uint64> _answeredBy;
	uint64 _requestSerial = 0;

};

}
