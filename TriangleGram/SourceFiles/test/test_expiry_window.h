#pragma once

#include "base/basic_types.h"

#include <crl/crl_time.h>


namespace Test {

class Runner;

struct ServerClockReading {
	std::optional<int64> serverMs;
};

[[nodiscard]] ServerClockReading ReadServerClock();

struct ExpiryObservation {
	QPointer<QObject> owner;
	std::optional<uint64> generation;
	QString link;
	std::optional<TimeId> servedExpires;
	ServerClockReading receipt;
};

struct ExpiryReading {
	QPointer<QObject> owner;
	std::optional<uint64> generation;
	QString link;
	std::optional<TimeId> productExpires;
	ServerClockReading clock;
};

enum class ExpiryRefusal {
	None,
	NotEvaluated,
	OwnerNotLive,
	WrongOwner,
	GenerationAbsent,
	ObsoleteGeneration,
	LinkAbsent,
	WrongLink,
	ServedExpiryAbsent,
	ServedExpiryNotPositive,
	ReceiptAbsent,
	ReceiptNotPositive,
	ProductExpiryAbsent,
	ProductExpiryNotPositive,
	ProductExpiryDiffers,
	ClockAbsent,
	ClockNotPositive,
	CutoffNotAhead,
	BoundaryUnconfirmed,
};

[[nodiscard]] QString ExpiryRefusalName(ExpiryRefusal refusal);

struct ExpiryWindowArgs {
	QString label;
	crl::time cutoffLead = 0;
	crl::time minimumAhead = 0;
};

struct ExpiryFreeze;

[[nodiscard]] ExpiryFreeze FreezeExpiryWindow(
	const ExpiryWindowArgs &args,
	const ExpiryObservation &observation,
	const ExpiryReading &current);

class ExpiryWindow final {
public:
	ExpiryWindow(const ExpiryWindow &other) = delete;
	ExpiryWindow &operator=(const ExpiryWindow &other) = delete;

	[[nodiscard]] const QString &label() const;
	[[nodiscard]] QObject *owner() const;
	[[nodiscard]] uint64 generation() const;
	[[nodiscard]] const QString &link() const;
	[[nodiscard]] TimeId servedExpires() const;
	[[nodiscard]] int64 receiptServerMs() const;
	[[nodiscard]] int64 frozenServerMs() const;
	[[nodiscard]] crl::time cutoffLead() const;
	[[nodiscard]] int64 cutoffServerMs() const;

private:
	friend ExpiryFreeze FreezeExpiryWindow(
		const ExpiryWindowArgs &args,
		const ExpiryObservation &observation,
		const ExpiryReading &current);

	ExpiryWindow(
		const ExpiryWindowArgs &args,
		const ExpiryObservation &observation,
		int64 frozenServerMs);

	const QString _label;
	const QPointer<QObject> _owner;
	const QString _link;
	const uint64 _generation = 0;
	const int64 _receiptServerMs = 0;
	const int64 _frozenServerMs = 0;
	const crl::time _cutoffLead = 0;
	const TimeId _servedExpires = 0;

};

struct ExpiryFreeze {
	std::shared_ptr<const ExpiryWindow> window;
	ExpiryRefusal refusal = ExpiryRefusal::NotEvaluated;
	QString details;

	[[nodiscard]] bool frozen() const {
		return window && (refusal == ExpiryRefusal::None);
	}
};

struct ExpiryPlan {
	std::optional<int64> untilCutoffMs;
	ExpiryRefusal refusal = ExpiryRefusal::NotEvaluated;
	QString details;

	[[nodiscard]] bool accepted() const {
		return untilCutoffMs.has_value() && (refusal == ExpiryRefusal::None);
	}
};

[[nodiscard]] ExpiryPlan PlanExpirySample(
	const ExpiryWindow &window,
	const ExpiryReading &current);

enum class ExpiryWatchState {
	Waiting,
	Reached,
	Refused,
};

class ExpiryBoundaryWatch final {
public:
	ExpiryBoundaryWatch(const ExpiryFreeze &freeze, crl::time offset);

	ExpiryWatchState poll(const ExpiryReading &current);

	[[nodiscard]] ExpiryWatchState state() const;
	[[nodiscard]] ExpiryRefusal refusal() const;
	[[nodiscard]] const std::shared_ptr<const ExpiryWindow> &window() const;
	[[nodiscard]] std::optional<int64> boundaryServerMs() const;
	[[nodiscard]] std::optional<int64> untilBoundaryMs() const;
	[[nodiscard]] std::optional<int64> reachedServerMs() const;
	[[nodiscard]] int polls() const;
	[[nodiscard]] int confirmations() const;
	[[nodiscard]] QString details() const;

private:
	void refuse(ExpiryRefusal refusal);

	const std::shared_ptr<const ExpiryWindow> _window;
	const crl::time _offset = 0;
	std::optional<int64> _untilBoundaryMs;
	std::optional<int64> _confirmedServerMs;
	std::optional<int64> _reachedServerMs;
	QString _premise;
	ExpiryWatchState _state = ExpiryWatchState::Waiting;
	ExpiryRefusal _refusal = ExpiryRefusal::None;
	int _polls = 0;
	int _confirmations = 0;

};

void AppendExpiryWindowSelfTest(not_null<Runner*> runner);

}
