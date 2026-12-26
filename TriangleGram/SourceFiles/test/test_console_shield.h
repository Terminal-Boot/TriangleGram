#pragma once

#include "base/basic_types.h"

#include <QtCore/QString>

#include <array>

namespace Test {

class Runner;

inline constexpr auto kConsoleShieldRefront = crl::time(100);

enum class ConsoleInputClass {
	Key,
	ShortcutOverride,
	Shortcut,
	InputMethod,
	MouseButton,
	Pointer,
	Wheel,
	Touch,
	ContextMenu,
	Drop,
	Close,
};

inline constexpr auto kConsoleInputClassCount
	= int(ConsoleInputClass::Close) + 1;

struct ConsoleShieldReading {
	QString label;
	crl::time armedAt = 0;
	int vetoes = 0;
	std::array<int, kConsoleInputClassCount> counts = {};
	bool armed = false;

	[[nodiscard]] int count(ConsoleInputClass inputClass) const {
		return counts[int(inputClass)];
	}
};

void ArmConsoleShield(not_null<Runner*> runner, const QString &label);

bool ReleaseConsoleShield(const QString &by);

[[nodiscard]] ConsoleShieldReading ReadConsoleShield();

[[nodiscard]] QString ConsoleShieldSummary(
	const ConsoleShieldReading &reading);


class HarnessInputScope final {
public:
	HarnessInputScope();
	HarnessInputScope(const HarnessInputScope &other) = delete;
	HarnessInputScope &operator=(const HarnessInputScope &other) = delete;
	~HarnessInputScope();

private:
	int _previous = 0;

};

void AppendConsoleShieldSelfTest(not_null<Runner*> runner);

}
