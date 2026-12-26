#pragma once

#include "base/basic_types.h"

#include <QtCore/QString>
#include <QtGui/QColor>

#include <memory>
#include <optional>

namespace Test {

class Runner;


enum class PaletteMode {
	Day,
	Night,
};

[[nodiscard]] QString PaletteModeName(PaletteMode mode);

inline constexpr auto kPaletteStableFor = crl::time(400);
inline constexpr auto kPaletteSettleBound = crl::time(4000);

struct PaletteModes {
	bool read = false;
	bool started = false;
	bool editing = false;
	bool night = false;
	bool follow = false;
	std::optional<bool> systemDark;
	bool changeAllowed = false;

	friend bool operator==(
		const PaletteModes &a,
		const PaletteModes &b) = default;
};

[[nodiscard]] QString PaletteModesText(const PaletteModes &modes);

enum class PaletteRefusal {
	None,
	InvalidArguments,
	NotStarted,
	ThemeEditing,
	AlreadySwitched,
	InvalidSample,
	RouteRefused,
	NotSettled,
	SampleUnchanged,
	NothingCaptured,
	SystemModeChanged,
	ModesDiffer,
	SampleDiffers,
};

[[nodiscard]] QString PaletteRefusalName(PaletteRefusal refusal);

struct PaletteSwitchArgs {
	QString name;
	PaletteMode mode = PaletteMode::Day;
	Fn<QString()> skipReason;
	QString sampleLabel;
	Fn<QColor()> sample;
	crl::time stableFor = kPaletteStableFor;
	crl::time bound = kPaletteSettleBound;
};

struct PaletteSwitch {
	QString name;
	QString sampleLabel;
	QString reason;
	PaletteMode requested = PaletteMode::Day;
	PaletteModes before;
	PaletteModes after;
	QColor sampleBefore;
	QColor sampleAfter;
	crl::time stableFor = 0;
	crl::time bound = 0;
	crl::time waitedMs = 0;
	int samples = 0;
	PaletteRefusal refusal = PaletteRefusal::None;
	bool needed = false;
	bool followPaused = false;
	bool toggled = false;
	bool committed = false;
	bool settled = false;
	bool applied = false;
	bool finished = false;

	[[nodiscard]] bool succeeded() const {
		return finished && (refusal == PaletteRefusal::None);
	}
};

[[nodiscard]] QString PaletteSwitchText(const PaletteSwitch &reading);

[[nodiscard]] std::shared_ptr<const PaletteSwitch> AppendPaletteSwitch(
	not_null<Runner*> runner,
	PaletteSwitchArgs args);

struct PaletteRestore {
	QString name;
	QString switchName;
	QString sampleLabel;
	QString reason;
	PaletteModes captured;
	PaletteModes before;
	PaletteModes after;
	QColor sampleCaptured;
	QColor sampleBefore;
	QColor sampleAfter;
	crl::time stableFor = 0;
	crl::time bound = 0;
	crl::time waitedMs = 0;
	int samples = 0;
	PaletteRefusal refusal = PaletteRefusal::None;
	bool outstanding = false;
	bool followPaused = false;
	bool toggled = false;
	bool followRestored = false;
	bool saved = false;
	bool settled = false;
	bool equal = false;
	bool finished = false;

	[[nodiscard]] bool restored() const {
		return finished && (refusal == PaletteRefusal::None) && equal;
	}
};

[[nodiscard]] QString PaletteRestoreText(const PaletteRestore &reading);

[[nodiscard]] std::shared_ptr<const PaletteRestore> AppendPaletteRestore(
	not_null<Runner*> runner,
	std::shared_ptr<const PaletteSwitch> switched,
	QString name = QString(),
	Fn<QString()> skipReason = {});

void AppendPaletteSwitchSelfTest(not_null<Runner*> runner);

}
