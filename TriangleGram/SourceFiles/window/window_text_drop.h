#pragma once

#include "base/basic_types.h"

class QString;

namespace Data {
class Thread;
}

namespace Window {

class SessionController;

void DropTextToThread(
	not_null<SessionController*> controller,
	not_null<Data::Thread*> thread,
	const QString &text,
	Fn<void(const QString &text)> insertIntoActive);

}
