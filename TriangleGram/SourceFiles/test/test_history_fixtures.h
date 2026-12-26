#pragma once

#include "base/basic_types.h"

class History;
class HistoryItem;
class PeerData;

namespace rpl {
class lifetime;
}

namespace Test {

struct ServiceMessageFields {
	PeerData *from = nullptr;
	bool local = false;
	QString diagnosticTag = u"service"_q;
};

[[nodiscard]] HistoryItem *InjectServiceMessage(
	not_null<History*> history,
	const MTPMessageAction &action,
	ServiceMessageFields fields,
	rpl::lifetime &lifetime);

void LogServiceMessagePredicates(
	HistoryItem *item,
	const QString &tag);

}
