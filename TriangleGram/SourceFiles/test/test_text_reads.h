#pragma once

#include "base/basic_types.h"

#include <QtCore/QString>

namespace Test {

class Runner;

[[nodiscard]] QString NormalizeSpaces(const QString &text);

void CheckTextReads(
	const QString &read,
	const QString &expected,
	const QString &what);

void AppendTextReadsSelfTest(not_null<Runner*> runner);

}
