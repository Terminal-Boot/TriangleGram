#pragma once

#include "base/basic_types.h"

#include <QtCore/QString>

#include <optional>
#include <vector>

namespace Test {

class Runner;

inline constexpr auto kClipboardRoundTripAttempts = 10;
inline constexpr auto kClipboardRoundTripDelay = crl::time(300);

struct ClipboardAccessor {
	QString name;
	Fn<void(const QString &text)> write;
	Fn<QString()> read;
	Fn<bool()> owns;
};

[[nodiscard]] ClipboardAccessor SystemClipboardAccessor();

enum class ClipboardContent {
	Empty,
	Expected,
	HarnessSentinel,
	Foreign,
};

[[nodiscard]] QString ClipboardContentName(ClipboardContent content);

struct ClipboardAttempt {
	QString sentinel;
	QString heldSentinel;
	std::optional<bool> owns;
	std::optional<bool> yielded;
	crl::time atMs = 0;
	crl::time writeMs = 0;
	ClipboardContent content = ClipboardContent::Empty;
	int index = 0;
};

enum class ClipboardRefusal {
	None,
	InvalidBound,
	ReadEmpty,
	ReadStaleSentinel,
	ReadForeign,
};

[[nodiscard]] QString ClipboardRefusalName(ClipboardRefusal refusal);

struct ClipboardRoundTrip {
	QString label;
	QString accessor;
	QString platform;
	std::vector<ClipboardAttempt> attempts;
	QString reason;
	crl::time delay = 0;
	crl::time elapsedMs = 0;
	ClipboardRefusal refusal = ClipboardRefusal::None;
	int bound = 0;
	int succeededAt = 0;
	bool finished = false;
	bool ok = false;
};

struct ClipboardRoundTripArgs {
	QString label;
	ClipboardAccessor accessor;
	crl::time delay = kClipboardRoundTripDelay;
	int attempts = kClipboardRoundTripAttempts;
};

[[nodiscard]] auto AppendClipboardRoundTrip(
	not_null<Runner*> runner,
	ClipboardRoundTripArgs args)
-> std::shared_ptr<const ClipboardRoundTrip>;

[[nodiscard]] QString ClipboardAttemptText(
	const ClipboardRoundTrip &trip,
	const ClipboardAttempt &attempt);

[[nodiscard]] QString ClipboardRoundTripText(const ClipboardRoundTrip &trip);

struct ClipboardReading {
	QString accessor;
	QString platform;
	QString heldSentinel;
	std::optional<bool> owns;
	ClipboardContent content = ClipboardContent::Empty;

	[[nodiscard]] bool matches() const {
		return (content == ClipboardContent::Expected);
	}
};

[[nodiscard]] ClipboardReading ReadClipboard(
	const QString &expected,
	const ClipboardAccessor &accessor = {});
[[nodiscard]] QString ClipboardReadingText(const ClipboardReading &reading);

void AppendClipboardRoundTripSelfTest(not_null<Runner*> runner);

}
