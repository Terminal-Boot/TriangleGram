#pragma once

#include "base/flat_set.h"
#include "data/data_msg_id.h"
#include "mtproto/details/mtproto_serialized_request.h"
#include "mtproto/mtp_instance.h"
#include "test/test_probe.h"

#include <QtCore/QPointer>

#include <vector>


namespace Test {

class Runner;

enum class FixtureIdKind {
	Message,
	Peer,
};

struct FixtureIdMatch {
	FixtureIdKind kind = FixtureIdKind::Message;
	uint64 value = 0;

	friend inline constexpr bool operator==(
		FixtureIdMatch,
		FixtureIdMatch) = default;
};

struct FixtureFenceRefusal {
	QPointer<MTP::Instance> instance;
	mtpRequestId requestId = 0;
	QString method;
	std::vector<FixtureIdMatch> matches;
};

enum class FixtureFenceState {
	Clean,
	Refusals,
	NothingInspected,
};

struct FixtureFenceVerdict {
	FixtureFenceState state = FixtureFenceState::NothingInspected;
	int inspected = 0;
	int registered = 0;
	int refusals = 0;
	QString observation;

	[[nodiscard]] bool clean() const {
		return state == FixtureFenceState::Clean;
	}
};

class FixtureFence final {
public:
	explicit FixtureFence(QString probeName = u"fixture-fence"_q);

	void registerMessage(FullMsgId id);

	void registerPeer(PeerId peer);

	[[nodiscard]] bool inspect(
		MTP::Instance *instance,
		const MTP::details::SerializedRequest &request);

	[[nodiscard]] int inspectedCount() const;

	[[nodiscard]] int mark() const;

	[[nodiscard]] int refusalCount(int from = 0) const;

	[[nodiscard]] const FixtureFenceRefusal &refusal(int index) const;

	[[nodiscard]] FixtureFenceVerdict verdict() const;

	[[nodiscard]] Probe &probe();

private:
	Probe _probe;
	base::flat_set<int32> _messages;
	base::flat_set<uint64> _peers;
	std::vector<FixtureFenceRefusal> _refusals;
	int _inspected = 0;

};

[[nodiscard]] FixtureFence &ProcessFixtureFence();

[[nodiscard]] bool FenceFixtureRequest(
	not_null<MTP::Instance*> instance,
	const MTP::details::SerializedRequest &request);

void AppendFixtureFenceCheck(not_null<Runner*> runner, const QString &what);

void AppendFixtureFenceSelfTest(not_null<Runner*> runner);

}
