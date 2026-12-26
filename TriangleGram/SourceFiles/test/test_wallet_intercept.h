#pragma once

#include "base/weak_ptr.h"
#include "mtproto/details/mtproto_serialized_request.h"
#include "test/test_probe.h"
#include "test/test_rpc_fixture.h"

namespace MTP {
class Instance;
}

namespace Test {

class Runner;


inline constexpr auto kWalletEngineQuiet = crl::time(1500);
inline constexpr auto kWalletEngineDrainTimeout = crl::time(30000);

class InterceptRequester {
public:
	virtual ~InterceptRequester() = default;

	[[nodiscard]] virtual const void *identity() const = 0;

	[[nodiscard]] virtual bool waiting(mtpRequestId id) const = 0;

	[[nodiscard]] virtual ControlledRpcDelivery answerError(
		mtpRequestId id,
		int code,
		const QString &type) = 0;

	virtual void cancel(mtpRequestId id) = 0;

};

[[nodiscard]] std::shared_ptr<InterceptRequester> MtpInterceptRequester(
	not_null<MTP::Instance*> instance);

struct WalletInterceptRecord {
	std::shared_ptr<InterceptRequester> requester;
	mtpRequestId id = 0;
	mtpTypeId type = 0;
	QString endpoint;
	crl::time registeredAt = 0;
	crl::time releasedAt = 0;
	bool suppressed = false;
	bool sealedOnly = false;
	bool provider = false;
	bool post = false;
	bool sendBoc = false;
	bool answered = false;
};

struct WalletEngineWorker {
	int queued = 0;
	int started = 0;
	int finished = 0;
	bool absent = false;
};

[[nodiscard]] bool WalletEngineWorkerIdle(const WalletEngineWorker &worker);

[[nodiscard]] QString WalletEngineWorkerText(const WalletEngineWorker &worker);

enum class WalletReadinessState {
	Ready,
	WorkerUnread,
	WorkerBusy,
	ProviderHeld,
	Quiet,
};

[[nodiscard]] QString WalletReadinessStateName(WalletReadinessState state);

struct WalletReadiness {
	WalletReadinessState state = WalletReadinessState::WorkerUnread;
	int held = 0;
	crl::time quietFor = -1;
	QString observation;

	[[nodiscard]] bool ready() const {
		return state == WalletReadinessState::Ready;
	}
};

[[nodiscard]] bool IsWalletTransferRequest(
	const MTP::details::SerializedRequest &request);

class WalletIntercept final : public base::has_weak_ptr {
public:
	explicit WalletIntercept(QString probeName = u"wallet-intercept"_q);

	void arm(const void *identity);

	void seal();

	void disarm();

	[[nodiscard]] bool armed() const;
	[[nodiscard]] bool everArmed() const;
	[[nodiscard]] bool sealed() const;

	[[nodiscard]] crl::time disarmedAt() const;

	[[nodiscard]] bool intercept(
		std::shared_ptr<InterceptRequester> requester,
		const MTP::details::SerializedRequest &request);

	void onRegistered(Fn<void(int index)> callback);

	void markAnswered(int index);

	void setReleasing(bool releasing);
	[[nodiscard]] bool releasing() const;

	int releaseHeld();

	[[nodiscard]] int mark() const;

	[[nodiscard]] const WalletInterceptRecord &record(int index) const;

	[[nodiscard]] int latest(mtpTypeId type, int from = 0) const;

	[[nodiscard]] bool held(int index) const;
	[[nodiscard]] int heldCount(int from = 0, int till = -1) const;

	[[nodiscard]] QString heldText(int from = 0, int till = -1) const;

	[[nodiscard]] int releasedCount() const;
	[[nodiscard]] int sealedSuppressionsSince(int mark) const;
	[[nodiscard]] int passedTransfers() const;

	[[nodiscard]] WalletReadiness readiness(
		crl::time now,
		std::optional<WalletEngineWorker> worker,
		crl::time quiet = kWalletEngineQuiet) const;

	void teardown(Fn<void()> quiesce);

	[[nodiscard]] Probe &probe();

private:
	void release(int index);
	[[nodiscard]] int find(const void *identity, mtpRequestId id) const;
	[[nodiscard]] QString heldList(int from, int till, crl::time now) const;

	Probe _probe;
	std::vector<WalletInterceptRecord> _records;
	Fn<void(int)> _registered;
	const void *_identity = nullptr;
	crl::time _disarmedAt = 0;
	crl::time _providerActivityAt = 0;
	int _released = 0;
	int _passedTransfers = 0;
	bool _armed = false;
	bool _everArmed = false;
	bool _sealed = false;
	bool _releasing = false;

};

[[nodiscard]] WalletIntercept &ControlledWalletIntercept();

[[nodiscard]] bool InterceptWalletRequest(
	not_null<MTP::Instance*> instance,
	const MTP::details::SerializedRequest &request);

struct WalletDrainGate {
	int requestMark = 0;
	int releasedInDrain = 0;
	crl::time startedAt = 0;
	crl::time readyAt = 0;
};

void AppendWalletEngineDrain(
	not_null<Runner*> runner,
	const QString &name,
	not_null<WalletIntercept*> intercept,
	Fn<std::optional<WalletEngineWorker>()> worker,
	std::shared_ptr<WalletDrainGate> gate = nullptr,
	Fn<QString()> skip = nullptr,
	crl::time timeout = kWalletEngineDrainTimeout);

void CheckNoEarlierProviderCallHeld(
	const QString &name,
	const WalletIntercept &intercept,
	int boxMark,
	std::optional<WalletEngineWorker> worker = std::nullopt);

void AppendWalletInterceptSelfTest(not_null<Runner*> runner);

}
