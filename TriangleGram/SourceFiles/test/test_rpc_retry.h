#pragma once

#include "base/basic_types.h"

namespace Test {

class Probe;
class Runner;

void RecordRpcRetry(int code, const QString &type, uint32 request);

[[nodiscard]] Probe &RpcRetryProbe();

void AppendRpcRetrySelfTest(not_null<Runner*> runner);

}
