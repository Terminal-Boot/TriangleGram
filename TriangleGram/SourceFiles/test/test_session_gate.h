#pragma once


#include "base/basic_types.h"

#include <QtCore/QString>

#include <memory>
#include <optional>
#include <vector>

namespace MTP {
enum class Environment : uchar;
}

namespace Test {

class Runner;
struct Stage;


struct SessionGateAccount {
	int index = -1;
	bool authorized = false;
	MTP::Environment environment = MTP::Environment();
};

struct SessionGateReading {
	std::vector<SessionGateAccount> accounts;
	int primaryIndex = -1;
	int primarySessionIndex = -1;
	int activeIndex = -1;
	bool domainStarted = false;
	bool primarySessionTest = false;
};

[[nodiscard]] SessionGateReading ReadSessionGate();

struct ProductionLegs {
	QString task;
	QString legs;
};

void DeclareProductionLegs(not_null<Runner*> runner, ProductionLegs legs);


struct TestSessionSwitch {
	QString refusal;
	int originalIndex = -1;
	int selectedIndex = -1;
	bool decided = false;
	bool switchedNothing = false;
	bool switchCalled = false;
	bool proven = false;
};

[[nodiscard]] std::shared_ptr<const TestSessionSwitch> UseTestSession(
	not_null<Runner*> runner);

struct TestSessionRestore {
	QString source;
	std::optional<MTP::Environment> activeEnvironment;
	MTP::Environment originalEnvironment = MTP::Environment();
	int originalIndex = -1;
	int selectedIndex = -1;
	int activeIndex = -1;
	int primaryIndex = -1;
	int primarySessionIndex = -1;
	bool captured = false;
	bool owed = false;
	bool applied = false;
	bool originalGone = false;
	bool primarySessionTest = false;
	bool equal = false;
};

[[nodiscard]] QString TestSessionRestoreText(
	const TestSessionRestore &restore);

[[nodiscard]] TestSessionRestore RestoreTestSession(const QString &source);

void AppendTestSessionRestore(
	not_null<Runner*> runner,
	std::shared_ptr<const TestSessionSwitch> switched);

[[nodiscard]] QString ApplySessionGate(
	not_null<Runner*> runner,
	const SessionGateReading &reading);

[[nodiscard]] crl::time FinishSessionGate(not_null<Runner*> runner);

[[nodiscard]] crl::time FinishSessionGateAfterDrain(not_null<Runner*> runner);

[[nodiscard]] Stage RefusedStage(Stage stage, const QString &reason);

void AppendSessionGateSelfTest(not_null<Runner*> runner);

}
