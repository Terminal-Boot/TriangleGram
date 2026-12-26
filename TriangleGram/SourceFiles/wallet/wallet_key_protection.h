#pragma once

#include "base/weak_ptr.h"
#include "wallet/wallet_vault.h"

namespace Main {
class Account;
class SessionShow;
}

namespace Storage {
class Account;
class PasscodeVerification;
}

namespace Ui {
class GenericBox;
}

namespace Wallet {

enum class ProtectionError : uchar {
	None,
	Cancelled,
	AuthenticationFailed,
	Unavailable,
	Corrupt,
	Absent,
};

struct ProtectionEnrollResult {
	std::optional<VaultPreparedWrap> wrap;
	ProtectionError error = ProtectionError::Unavailable;
};

struct ProtectionUnwrapResult {
	std::optional<SecureBytes> key;
	ProtectionError error = ProtectionError::Unavailable;
};

class ProtectionProvider {
public:
	virtual ~ProtectionProvider() = default;

	[[nodiscard]] virtual VaultKind kind() const = 0;
	[[nodiscard]] virtual rpl::producer<bool> available() const = 0;
	[[nodiscard]] virtual rpl::producer<QString> title() const = 0;
	[[nodiscard]] virtual rpl::producer<QString> description() const = 0;

	[[nodiscard]] virtual rpl::producer<QString> label() const;

	virtual void enroll(
		not_null<Storage::Account*> local,
		Fn<void(ProtectionEnrollResult)> done) = 0;
	virtual void unwrap(
		not_null<Storage::Account*> local,
		VaultWrap wrap,
		Fn<void(ProtectionUnwrapResult)> done) = 0;
	virtual void remove(
		not_null<Storage::Account*> local,
		VaultWrap wrap,
		Fn<void(ProtectionError)> done) = 0;

};

void RegisterProtectionProvider(std::unique_ptr<ProtectionProvider> provider);

[[nodiscard]] auto ProtectionProviders()
-> const std::vector<std::unique_ptr<ProtectionProvider>> &;

[[nodiscard]] ProtectionProvider *ProtectionProviderFor(VaultKind kind);

enum class KeyProtectionMode {
	Install,
	Change,
	Removal,
};

struct KeyProtectionResult {
	bool cancelled = true;
	bool failed = false;
	VaultKind kind = VaultKind::Passcode;
	VaultGrant grant;
	std::optional<quint32> passcodeCreatedFromEpoch;
};

struct KeyProtectionArgs {
	KeyProtectionMode mode = KeyProtectionMode::Change;
	std::vector<base::weak_ptr<Main::Account>> accounts;
	Fn<bool(quint32 previousEpoch, quint32 epoch)> passcodeCreated;
	Fn<void(std::optional<quint32>, Fn<void(bool)>)> resetUnusableVault;
	Fn<void(KeyProtectionResult)> done;
};

void SubmitBoxOnEnter(not_null<Ui::GenericBox*> box, Fn<void()> submit);

void SetupSystemPromptBox(
	not_null<Ui::GenericBox*> box,
	not_null<ProtectionProvider*> provider,
	rpl::producer<bool> asking,
	Fn<void()> retry);

void ShowKeyProtectionBox(
	std::shared_ptr<Main::SessionShow> show,
	KeyProtectionArgs args,
	SecureBytes verified = SecureBytes());

[[nodiscard]] bool CurrentVaultWrap(
	const VaultRuntime &vault,
	const VaultWrap &wrap);

void MintVerificationOnWorker(
	not_null<QObject*> guard,
	const SecureBytes &passcode,
	Fn<void(std::optional<Storage::PasscodeVerification>)> done);

[[nodiscard]] std::optional<VaultKind> LiveKeyProtection();

enum class LocalPasscodeChangeResult {
	Done,
	CommitFailed,
	Stale,
	VaultFailed,
	PasscodeFailed,
};

void ChangeLocalPasscode(
	not_null<QObject*> guard,
	const SecureBytes &current,
	const QByteArray &updated,
	Fn<void(LocalPasscodeChangeResult)> done);

}
