#include "base/event_filter.h"

#include "base/weak_qptr.h"

namespace base {
namespace details {

EventFilter::EventFilter(
	not_null<QObject*> parent,
	not_null<QObject*> object,
	Fn<EventFilterResult(not_null<QEvent*>)> filter)
: QObject(parent)
, _filter(std::move(filter)) {
	object->installEventFilter(this);
}

bool EventFilter::eventFilter(QObject *watched, QEvent *event) {
	return (_filter(event) == EventFilterResult::Cancel);
}

}

not_null<QObject*> install_event_filter(
		not_null<QObject*> object,
		Fn<EventFilterResult(not_null<QEvent*>)> filter) {
	return install_event_filter(object, object, std::move(filter));
}

not_null<QObject*> install_event_filter(
		not_null<QObject*> context,
		not_null<QObject*> object,
		Fn<EventFilterResult(not_null<QEvent*>)> filter) {
	return new details::EventFilter(context, object, std::move(filter));
}

void install_event_filter(
		not_null<QObject*> object,
		Fn<EventFilterResult(not_null<QEvent*>)> filter,
		rpl::lifetime &lifetime) {

	const auto raw = install_event_filter(object, std::move(filter));
	lifetime.add([weak = make_weak(raw)] {
		if (const auto strong = weak.get()) {
			delete strong;
		}
	});
}

}
