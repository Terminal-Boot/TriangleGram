#pragma once


#include "base/basic_types.h"

namespace Test {

class Runner;

struct BlockedLaunch {
	QString function;
	QString argument;

	friend inline bool operator==(
		const BlockedLaunch &a,
		const BlockedLaunch &b) = default;
};

bool BlockLaunch(const QString &function, const QString &argument);

[[nodiscard]] const std::vector<BlockedLaunch> &BlockedLaunches();

void ExpectBlockedLaunch(const QString &argument);

void ExpectPrivateBlockedLaunch(const QString &argument, const QString &label);

void CheckNoBlockedLaunchExpectations(const QString &what);

void CheckBlockedLaunchesExactly(
	const std::vector<BlockedLaunch> &expected,
	const QString &what);

void CheckNoBlockedLaunches(const QString &what);

void AppendLaunchFuseSelfTest(not_null<Runner*> runner);

}
