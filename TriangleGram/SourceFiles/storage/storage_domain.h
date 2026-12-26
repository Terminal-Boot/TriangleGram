#pragma once

namespace MTP {
class Config;
class AuthKey;
using AuthKeyPtr = std::shared_ptr<AuthKey>;
}

namespace Main {
class Account;
class Domain;
}

namespace Storage {

struct PasscodeWrap;
struct KeyData;
struct WalletEngineValue;

class PasscodeDerivation final {
public:
	PasscodeDerivation(PasscodeDerivation &&other) noexcept;
	PasscodeDerivation &operator=(PasscodeDerivation &&other) noexcept;
	~PasscodeDerivation();

	void run();
	[[nodiscard]] bool empty() const;

private:
	friend class Domain;

	PasscodeDerivation(
		std::unique_ptr<PasscodeWrap> wrap,
		const QByteArray &passcode,
		bool prepareDatabase = false);

	[[nodiscard]] MTP::AuthKeyPtr keyFor(const PasscodeWrap &wrap);
	void cleanse();

	std::unique_ptr<PasscodeWrap> _wrap;
	QByteArray _passcode;
	MTP::AuthKeyPtr _key;
	bool _cleansed = false;
	bool _prepareDatabase = false;
	bool _databaseError = false;

};

template <typename Job, typename Done>
void DeriveOnWorker(Job job, Done done) {
	crl::async([job = std::move(job), done = std::move(done)]() mutable {
		job.run();
		crl::on_main([job = std::move(job), done = std::move(done)]() mutable {
			done(std::move(job));
		});
	});
}

enum class StartResult : uchar {
	Success,
	IncorrectPasscode,
	IncorrectPasscodeLegacy,
	DatabaseError,
};

enum class SetPasscodeResult : uchar {
	Success,
	NeedsVerification,
	Failed,
};

class PasscodeVerification final {
public:
	PasscodeVerification() = default;

private:
	friend class Domain;

	explicit PasscodeVerification(quint64 nonce);

	quint64 _nonce = 0;

};

class Domain final {
public:
	Domain(not_null<Main::Domain*> owner, const QString &dataName);
	~Domain();

	[[nodiscard]] StartResult start(PasscodeDerivation derived);
	void startAdded(
		not_null<Main::Account*> account,
		std::unique_ptr<MTP::Config> config);
	void writeAccounts();
	bool startFromScratch();

	[[nodiscard]] WalletEngineValue readWalletKeyring() const;
	[[nodiscard]] bool writeWalletKeyring(const QByteArray &bytes) const;
	[[nodiscard]] bool removeWalletKeyring();

	[[nodiscard]] PasscodeDerivation prepareOpen(
		const QByteArray &passcode,
		bool prepareDatabase = false) const;
	[[nodiscard]] PasscodeDerivation prepareNewWrap(
		const QByteArray &passcode) const;
	[[nodiscard]] bool checkPasscode(PasscodeDerivation derived) const;
	[[nodiscard]] std::optional<PasscodeVerification> verifyPasscode(
		const QByteArray &passcode);
	[[nodiscard]] std::optional<PasscodeVerification> verifyPasscode(
		PasscodeDerivation derived);
	[[nodiscard]] SetPasscodeResult setPasscode(
		const QByteArray &passcode,
		PasscodeVerification verification);
	[[nodiscard]] SetPasscodeResult setPasscode(
		PasscodeDerivation derived,
		PasscodeVerification verification);
	[[nodiscard]] SetPasscodeResult createPasscodeWithoutAppLock(
		PasscodeDerivation derived);
	[[nodiscard]] SetPasscodeResult setAppLockEnabled(
		bool enabled,
		PasscodeVerification verification);
	void clearPasscodeAfterReset();

	[[nodiscard]] int oldVersion() const;
	void clearOldVersion();

	[[nodiscard]] rpl::producer<> localPasscodeChanged() const;
	[[nodiscard]] bool hasPasscode() const;
	[[nodiscard]] bool appLockEnabled() const;
	[[nodiscard]] bool hasLocalPasscode() const;

private:
	enum class StartModernResult {
		Success,
		IncorrectPasscode,
		DatabaseError,
		Failed,
		Empty,
	};

	[[nodiscard]] StartModernResult startModern(PasscodeDerivation &derived);
	bool startWithSingleAccount(
		const QByteArray &passcode,
		std::unique_ptr<Main::Account> account);
	void generateLocalKey();
	void installOpenWrap(KeyData &data) const;
	void dropOpenWrap(KeyData &data) const;
	void installLegacyWrap(KeyData &data, const QByteArray &passcode) const;
	[[nodiscard]] MTP::AuthKeyPtr installPasscodeWrap(
		KeyData &data,
		PasscodeDerivation &derived,
		quint32 generation) const;
	void migrateFromLegacy(const QByteArray &passcode);
	[[nodiscard]] QByteArray prepareAccountsInfo() const;
	bool writeKeyData(const KeyData &data, bool sync) const;
	[[nodiscard]] bool writeKeyDataChecked(const KeyData &data) const;
	[[nodiscard]] bool wrapOnDiskOpensLocalKey(
		const PasscodeWrap &staged,
		const MTP::AuthKeyPtr &wrapKey) const;
	[[nodiscard]] std::unique_ptr<PasscodeWrap> wrapToOpen() const;
	[[nodiscard]] bool accepts(PasscodeVerification verification) const;
	[[nodiscard]] SetPasscodeResult changePasscode(
		PasscodeDerivation *derived,
		PasscodeVerification verification);
	[[nodiscard]] SetPasscodeResult installPasscode(
		PasscodeDerivation &derived,
		bool keepOpenWrap);

	const not_null<Main::Domain*> _owner;
	const QString _dataName;

	MTP::AuthKeyPtr _localKey;
	std::unique_ptr<KeyData> _keyData;
	quint64 _verificationNonce = 0;
	int _oldVersion = 0;
	bool _keyDataDirty = false;

	rpl::event_stream<> _passcodeKeyChanged;

};

}
