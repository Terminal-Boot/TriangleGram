#pragma once

#include "wallet/wallet_vault.h"

namespace Main {
class Session;
class SessionShow;
}

namespace Ui {
class GenericBox;
}

namespace Wallet {

using VaultAuthorization = std::shared_ptr<VaultGrant>;

struct CustodyInstall {
	VaultAuthorization grant;
	std::optional<quint32> passcodeCreatedFromEpoch;
};

enum class CustodyOutcome {
	Installed,
	Cancelled,
	WriteFailed,
};

enum class CustodyResetResult {
	Done,
	Refused,
	Failed,
};

struct CustodyInstallRequest {
	Fn<void(CustodyInstall)> ready;
	Fn<bool(quint32 previousEpoch, quint32 epoch)> passcodeCreated;
	Fn<void(std::optional<quint32>, Fn<void(CustodyResetResult)>)> resetUnusableVault;
};

using CustodyInstaller = Fn<void(CustodyInstallRequest request)>;

struct KeyAuthorization {
	VaultAuthorization grant;
	CustodyInstaller install;

	[[nodiscard]] bool valid() const;
};

struct VaultUnlockArgs {
	std::shared_ptr<Main::SessionShow> show;
	bool mayInstall = false;
	Fn<void(KeyAuthorization)> done;
};

void AcquireVaultUnlock(VaultUnlockArgs args);

[[nodiscard]] bool VaultUnlockSilent(not_null<Main::Session*> session);
[[nodiscard]] VaultAuthorization AcquireSilentVaultUnlock(
	not_null<Main::Session*> session);

[[nodiscard]] CustodyInstaller MakeCustodyInstaller(
	std::shared_ptr<Main::SessionShow> show,
	VaultAuthorization authorization = nullptr);

void DropUnusedPasscode();

enum class WalletPasscodeCheck {
	Vault,
	KeyData,
};

struct WalletPasscodeGate {
	VaultGrant grant;
	SecureBytes passcode;
};

struct WalletPasscodeBoxArgs {
	std::shared_ptr<Main::SessionShow> show;
	WalletPasscodeCheck check = WalletPasscodeCheck::Vault;
	Fn<void(WalletPasscodeGate)> passed;
	Fn<void()> cancelled;
};

void WalletPasscodeBox(
	not_null<Ui::GenericBox*> box,
	WalletPasscodeBoxArgs args);

}
