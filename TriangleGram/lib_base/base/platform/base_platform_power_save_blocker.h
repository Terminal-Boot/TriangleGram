#pragma once

#include "base/power_save_blocker.h"

namespace base::Platform {

inline constexpr int kPowerSaveBlockTypeCount = static_cast<int>(
	PowerSaveBlockType::kCount);

[[nodiscard]] inline constexpr int PowerSaveBlockTypeIndex(
		PowerSaveBlockType type) {
	Expects(static_cast<int>(type) >= 0);
	Expects(type < PowerSaveBlockType::kCount);

	return static_cast<int>(type);
}

void BlockPowerSave(
	PowerSaveBlockType type,
	const QString &description,
	QPointer<QWindow> window);
void UnblockPowerSave(PowerSaveBlockType type, QPointer<QWindow> window);

}
