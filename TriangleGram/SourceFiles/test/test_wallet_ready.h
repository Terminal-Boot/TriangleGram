#pragma once

#include "base/basic_types.h"

#include <QtCore/QString>

namespace Wallet {
class Session;
}

namespace Test {

class Runner;


inline constexpr auto kWalletRefreshWindow = 30 * crl::time(1000);

inline constexpr auto kWalletSettleTimeout = crl::time(75000);

enum class WalletRefreshState {
	Unreadable,
	Unstamped,
	Stale,
	Ready,
};

[[nodiscard]] QString WalletRefreshStateName(WalletRefreshState state);

struct WalletFreshnessReading {
	crl::time atMs = 0;
	crl::time stateAtMs = -1;
};

struct WalletRefreshVerdict {
	WalletRefreshState state = WalletRefreshState::Unreadable;
	QString observation;

	[[nodiscard]] bool ready() const {
		return state == WalletRefreshState::Ready;
	}
};

[[nodiscard]] WalletRefreshVerdict ReadWalletRefresh(
	const WalletFreshnessReading &reading,
	crl::time window = kWalletRefreshWindow);

[[nodiscard]] bool WalletRefreshSettled(
	const QString &name,
	Fn<WalletRefreshVerdict()> observe,
	crl::time deadline = kWalletSettleTimeout);

[[nodiscard]] QString WalletRefreshSettleDetails(const QString &name);

void AppendWalletRefreshSelfTest(
	not_null<Runner*> runner,
	Fn<Wallet::Session*()> resolve,
	Fn<WalletFreshnessReading()> reading);

}
