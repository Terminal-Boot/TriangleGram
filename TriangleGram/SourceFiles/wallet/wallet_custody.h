#pragma once

namespace Storage {
class Account;
}

namespace Wallet {

inline constexpr auto kCustodyPublicKeySize = 32;

struct CustodyRecord {
	QString recordId;
	QString address;
	QByteArray publicKey;
	QByteArray signingKey;
	int network = 1;
	QString secretRef;
	bool active = false;
	bool rotatedSinceBackup = false;
	bool awaitingServerKey = false;

	[[nodiscard]] bool signsWith(const QByteArray &servedKey) const;

	[[nodiscard]] bool unresolved(const QByteArray &servedKey) const;

	friend bool operator==(
		const CustodyRecord &,
		const CustodyRecord &) = default;
};

struct PendingRotation {
	QString recordId;
	QString secretRef;
	QString operationId;

	QByteArray newPublicKey;
};

struct CustodyStore {
	std::vector<CustodyRecord> records;
	QByteArray lastSeenServerKey;
	std::optional<PendingRotation> pendingRotation;

	[[nodiscard]] const CustodyRecord *byAnchor(
		const QByteArray &publicKey) const;

	[[nodiscard]] const CustodyRecord *forAddress(
		const QString &canonicalAddress) const;

	[[nodiscard]] const CustodyRecord *current(
		const QString &canonicalAddress,
		const QByteArray &servedKey) const;

	[[nodiscard]] bool anyAwaitingServerKey() const;
};

[[nodiscard]] std::optional<CustodyStore> ReadCustodyStore(
	Storage::Account &local);
[[nodiscard]] bool WriteCustodyStore(
	Storage::Account &local,
	const CustodyStore &store);

void ForEachCustodySecretRef(
	CustodyStore &store,
	Fn<bool(const QString &secretRef)> drop);

}
