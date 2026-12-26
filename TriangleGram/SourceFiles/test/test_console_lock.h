#pragma once

#include <QtCore/QString>

namespace Test {

enum class ConsoleLockState {
	NotApplicable,
	Unlocked,
	Locked,
	Unknown,
};

struct ConsoleLockReading {
	QString source;
	QString raw;
	QString reason;
	ConsoleLockState state = ConsoleLockState::NotApplicable;

	[[nodiscard]] bool locked() const {
		return (state == ConsoleLockState::Locked);
	}
};

[[nodiscard]] ConsoleLockReading ReadConsoleLock();

[[nodiscard]] QString ConsoleLockText(const ConsoleLockReading &reading);

[[nodiscard]] QString ConsoleLockGate(const ConsoleLockReading &reading);

}
