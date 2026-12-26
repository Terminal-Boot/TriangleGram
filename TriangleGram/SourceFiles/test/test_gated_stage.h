#pragma once

#include "base/basic_types.h"

namespace Test {

class Runner;

void AppendGatedStageSelfTest(not_null<Runner*> runner);

enum class StageGroupGatePath {
	Complete,
	SkippedToEnd,
	Timeout,
	Watchdog,
};

void AppendStageGroupGateSelfTest(
	not_null<Runner*> runner,
	StageGroupGatePath path);

}
