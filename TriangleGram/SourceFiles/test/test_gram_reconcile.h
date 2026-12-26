#pragma once

#include "base/basic_types.h"

#include <QtCore/QByteArray>
#include <QtCore/QString>

#include <optional>
#include <vector>

namespace Main {
class Session;
}

namespace Test {

class Runner;

enum class GramReconcileCase {
	NoOp,
	RewroteFromReveal,
	RestoredFromFile,
	Refused,
};

enum class GramReconcileGate {
	None,
	NotActive,
	ServedUnknown,
	FixtureAbsent,
	FixtureOtherWallet,
	CustodyUnreadable,
	CustodyBusy,
	NoReadableCurrentRecord,
	NoOpenGrant,
	RevealFailed,
	RevealedNotServedKey,
	RevealedNotServedAddress,
	RevealedShorterThanFile,
	IdentityUnderivable,
	RewriteFailed,
	RereadMismatch,
	RestoreFailed,
	ConfirmMismatch,
	DrivenWriteSuppressed,
};

[[nodiscard]] QString GramReconcileCaseName(GramReconcileCase value);
[[nodiscard]] QString GramReconcileGateName(GramReconcileGate gate);

struct GramReconcileDrive {
	std::optional<QByteArray> servedKey;
	std::optional<QString> servedAddressRaw;
	std::optional<bool> currentRecordReadable;
	std::optional<int> obsoleteRecordWords;

	[[nodiscard]] bool active() const;
};

struct GramReconcileResult {
	GramReconcileCase kind = GramReconcileCase::Refused;
	GramReconcileGate gate = GramReconcileGate::None;
	QString detail;
	bool driven = false;
	int fileWords = 0;
	int localWords = 0;
	int revealedWords = 0;
	bool fileSignsServed = false;
	bool fileDerivesServed = false;
	bool revealedSignsServed = false;
	bool revealedDerivesServed = false;
	bool revealedEqualsFile = false;
	bool currentRecord = false;
	bool currentReadable = false;
	bool obsoleteHeld = false;
	bool openGrant = false;
	bool revealRequested = false;
	int keyringKind = 0;
	bool live = false;
	bool golden = false;
	bool rereadEqual = false;
	bool confirmEqual = false;
	int hostCalls = 0;
	QString servedKeyHex;
	QString servedAddressRaw;
	QString fileAnchorHex;
	QString fileSigningHex;
	QString revealedAnchorHex;
	QString revealedSigningHex;
	std::vector<std::vector<QString>> phrases;

	[[nodiscard]] bool reconciled() const;
};

[[nodiscard]] QString GramReconcileRow(const GramReconcileResult &result);

void ReconcileGramAccount(
	not_null<Main::Session*> session,
	GramReconcileDrive drive,
	Fn<void(GramReconcileResult)> done);

struct GramReconcileStageArgs {
	QString name;
	Fn<Main::Session*()> resolve;
	GramReconcileDrive drive;
	std::optional<GramReconcileCase> expectCase;
	std::optional<GramReconcileGate> expectGate;
	Fn<QString()> skipReason;
	Fn<void()> prepare;
	Fn<void(const GramReconcileResult&)> then;
};
void AppendGramReconcile(
	not_null<Runner*> runner,
	GramReconcileStageArgs args);

[[nodiscard]] std::vector<QString> GramCustodySecretTokens(
	not_null<Main::Session*> session);

void AppendGramReconcileSelfTest(
	not_null<Runner*> runner,
	Fn<Main::Session*()> resolve);

}
