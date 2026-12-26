#pragma once

#include "base/timer.h"
#include "base/weak_ptr.h"
#include "mtproto/mtproto_response.h"


namespace Test {

class Runner;

inline constexpr auto kFixtureMaxWait = crl::time(60000);

using FixtureState = QByteArray;

struct FixtureTransport {
	Fn<void(
		Fn<void(FixtureState)> done,
		Fn<void(const MTP::Error &)> fail)> read;
	Fn<void(
		const FixtureState &state,
		Fn<void()> done,
		Fn<void(const MTP::Error &)> fail)> write;
};

struct FixtureClock {
	Fn<crl::time()> now;
	Fn<void(crl::time at, Fn<void()> callback)> schedule;
};

struct FixtureTransactionArgs {
	QString label;
	QString target;
	Fn<QString()> authorize;
	FixtureTransport transport;
	Fn<bool(const FixtureState &, const FixtureState &)> equal;
	FixtureClock clock;
	QString recordDir;
	crl::time maxWait = kFixtureMaxWait;
};

enum class FixtureOperation {
	None,
	Transition,
	Restore,
};

enum class FixtureOutcome {
	None,
	Equal,
	Written,
	Unresolved,
	Refused,
};

struct FixtureResult {
	FixtureOperation operation = FixtureOperation::None;
	FixtureOutcome outcome = FixtureOutcome::None;
	QString reason;
	crl::time notBefore = 0;
	int reads = 0;
	int writes = 0;
	int waits = 0;
	bool pending = false;
};

class FixtureTransaction final : public base::has_weak_ptr {
public:
	explicit FixtureTransaction(FixtureTransactionArgs &&args);

	void transition(FixtureState requested);

	void restore();

	void release();

	[[nodiscard]] bool busy() const;
	[[nodiscard]] const FixtureResult &result() const;

private:
	struct Record {
		FixtureState original;
		crl::time notBefore = 0;
		bool pending = false;
		bool originalKnown = false;
	};
	enum class RecordLoad {
		Absent,
		Valid,
		Malformed,
		Foreign,
	};

	[[nodiscard]] static RecordLoad LoadRecord(
		const QString &path,
		const QString &label,
		const QString &target,
		Record &record);
	[[nodiscard]] static bool SaveRecord(
		const QString &path,
		const QString &label,
		const QString &target,
		const Record &record);

	[[nodiscard]] crl::time now() const;
	[[nodiscard]] bool persist(const Record &record) const;
	[[nodiscard]] bool authorized();
	void begin(FixtureOperation operation, FixtureState target);
	void proceed();
	void wait(crl::time at);
	void resume();
	void sendRead();
	void sendWrite();
	void onRead(FixtureState current);
	void onWritten();
	void onError(const MTP::Error &error);
	void finishRestored(FixtureOutcome outcome);
	void finish(FixtureOutcome outcome, const QString &reason = QString());
	void conclude(FixtureOutcome outcome, const QString &reason);

	FixtureTransactionArgs _args;
	QString _path;
	QString _refusal;
	Record _record;
	FixtureState _target;
	FixtureResult _result;
	base::Timer _timer;
	bool _verifying = false;
	bool _ownsObligation = false;
	bool _originalUsable = false;
	bool _busy = false;
	bool _released = false;

};

[[nodiscard]] std::shared_ptr<FixtureTransaction> OpenFixtureTransaction(
	not_null<Runner*> runner,
	FixtureTransactionArgs args);

void AppendFixtureTransactionSelfTest(not_null<Runner*> runner);

}
