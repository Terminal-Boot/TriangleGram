#pragma once

#include "base/basic_types.h"

#include <map>

namespace Test {

class Runner;


struct SecrecySecrets {
	std::vector<std::vector<QString>> phrases;
	std::vector<QString> shortSecrets;
	std::vector<QString> tokens;
};

enum class SecrecyClass {
	TestLog,
	AppLog,
	DebugLog,
	MtpLog,
	EarlierParts,
};
[[nodiscard]] QString SecrecyClassName(SecrecyClass value);

struct SecrecyEarlierPart {
	QString name;
	QDate day;
	QString control;
};

enum class PartIdentity {
	Missing,
	Unreadable,
	Foreign,
	Accepted,
};
[[nodiscard]] QString PartIdentityName(PartIdentity value);

struct SecrecySource {
	SecrecyClass cls = SecrecyClass::TestLog;
	QString name;
	QString path;
	QString text;
	bool fromText = false;
	bool invalidName = false;
	bool sliceAtLastBanner = false;
	PartIdentity identity = PartIdentity::Accepted;
	QString control;
};

enum class LaunchLogSelection {
	Unspecified,
	Complete,
	InvalidTimes,
	ReversedWindow,
	CappedWindow,
};

struct SecrecyLaunchLogs {
	std::vector<SecrecySource> sources;
	QDateTime launchStart;
	QDateTime scanAt;
	int candidates = 0;
	LaunchLogSelection selection = LaunchLogSelection::Unspecified;
};

[[nodiscard]] SecrecyLaunchLogs SelectLaunchLogs(
	const QString &workingDir,
	const QString &evidenceDir,
	const QString &appLogText,
	const QDateTime &launchStart,
	const QDateTime &scanAt,
	const std::vector<SecrecyEarlierPart> &earlier);

[[nodiscard]] SecrecyLaunchLogs SelectThisLaunchLogs(
	const std::vector<SecrecyEarlierPart> &earlier);

struct SecrecyClassReading {
	SecrecyClass cls = SecrecyClass::TestLog;
	int candidates = 0;
	int files = 0;
	int foreign = 0;
	int unreadable = 0;
	int missing = 0;
	int invalidNames = 0;
	int withoutControl = 0;
	int mtpFiles = 0;
	int lines = 0;
	int wordRunsOther = 0;
	int wordRunsSend = 0;
	int wordRunsRecv = 0;
	int bounded = 0;
	int embedded = 0;
	int boundedOther = 0;
	int boundedSend = 0;
	int boundedRecv = 0;
	int boundedComputed = 0;
	int boundedQuoted = 0;
	int boundedUnquoted = 0;
	int tokensOther = 0;
	int tokensSend = 0;
	int tokensRecv = 0;
	int sendHeaders = 0;
	int recvHeaders = 0;
	int plantedHits = 0;
	int controlHits = 0;
	bool namedControl = false;
	bool fromLogger = false;
	std::map<QString, int> sendSites;
	std::map<QString, int> recvSites;
	std::map<QString, int> plainSites;
	std::map<QString, int> computedSites;
	QStringList names;
	std::vector<int> slicedFrom;
	bool decided = false;
	QString undecidedReason;

	[[nodiscard]] int clientWritten() const;
	[[nodiscard]] int received() const;
};

struct SecrecyReading {
	std::vector<SecrecyClassReading> classes;

	int canaryWordRuns = 0;
	int canaryWordRunsExpected = 0;
	int canaryBounded = 0;
	int canaryEmbedded = 0;
	int canarySend = 0;
	int canaryRecv = 0;
	int canaryShortExpected = 0;
	int canaryToken = 0;
	int canaryTokenExpected = 0;
	bool canariesHold = false;

	int phrasesGiven = 0;
	int shortGiven = 0;
	int tokensGiven = 0;
	int tokensTooShort = 0;
	int phrasesTooShort = 0;

	bool decided = false;
	bool clean = false;
	QStringList undecidedClasses;
	QStringList undecidedReasons;

	QDateTime launchStart;
	QDateTime scanAt;
	int candidates = 0;
	int accepted = 0;
	int foreign = 0;
	int missing = 0;
	int unreadable = 0;
	QStringList candidateIdentities;

	[[nodiscard]] const SecrecyClassReading *find(SecrecyClass cls) const;
	[[nodiscard]] int clientWritten() const;
	[[nodiscard]] int received() const;
	[[nodiscard]] int computed() const;
};

struct SecrecyComputedField {
	QString head;
	QString field;
};

struct SecrecyScanArgs {
	SecrecySecrets secrets;
	std::vector<SecrecyEarlierPart> earlierParts;
	QString testLogControl;
	QString appLogControl;
	QString debugLogControl;
	QString mtpLogControl;
	std::vector<SecrecyComputedField> computedFields;
};

[[nodiscard]] SecrecyReading ReadSecrecy(
	const SecrecySecrets &secrets,
	const SecrecyLaunchLogs &logs,
	const QString &plantedControl,
	const std::vector<SecrecyComputedField> &computedFields = {});

[[nodiscard]] QStringList SecrecyRows(const SecrecyReading &reading);

bool CheckSecrecy(const SecrecyScanArgs &args, const QString &what);

void AppendSecrecyScanSelfTest(not_null<Runner*> runner);

}
