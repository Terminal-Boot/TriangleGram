#include "base/platform/mac/base_power_save_blocker_mac.h"

#include "base/debug_log.h"

#include <crl/crl_object_on_thread.h>


#include <IOKit/pwr_mgt/IOPMLib.h>

namespace base::Platform {
namespace {


class BlockManager final {
public:
	explicit BlockManager(crl::weak_on_thread<BlockManager> weak);

	void block(PowerSaveBlockType type, const QString &description);
	void unblock(PowerSaveBlockType type);

private:
	crl::weak_on_thread<BlockManager> _weak;
	IOPMAssertionID _assertions[kPowerSaveBlockTypeCount] = {};

};

BlockManager::BlockManager(crl::weak_on_thread<BlockManager> weak)
: _weak(weak) {
}

void BlockManager::block(PowerSaveBlockType type, const QString &description) {
	const auto level = CFStringRef([&] {
		switch (type) {
		case PowerSaveBlockType::PreventAppSuspension:
			return kIOPMAssertionTypeNoIdleSleep;
		case PowerSaveBlockType::PreventDisplaySleep:
			return kIOPMAssertionTypeNoDisplaySleep;
		}
		Unexpected("Type in BlockManager::block.");
	}());
	const auto reason = description.toCFString();
	IOReturn result = IOPMAssertionCreateWithName(
		level,
		kIOPMAssertionLevelOn,
		reason,
		&_assertions[PowerSaveBlockTypeIndex(type)]);
	CFRelease(reason);
	if (result != kIOReturnSuccess) {
		LOG(("System Error: IOPMAssertionCreate: %1").arg(result));
	}
}

void BlockManager::unblock(PowerSaveBlockType type) {
	const auto index = PowerSaveBlockTypeIndex(type);
	if (_assertions[index] != kIOPMNullAssertionID) {
		IOReturn result = IOPMAssertionRelease(_assertions[index]);
		_assertions[index] = kIOPMNullAssertionID;
		if (result != kIOReturnSuccess) {
			LOG(("System Error: IOPMAssertionRelease: %1").arg(result));
		}
	}
}

[[nodiscard]] crl::object_on_thread<BlockManager> &Manager() {
	static auto result = crl::object_on_thread<BlockManager>();
	return result;
}

}

void BlockPowerSave(
		PowerSaveBlockType type,
		const QString &description,
		QPointer<QWindow> window) {
	Manager().with([=](BlockManager &instance) {
		instance.block(type, description);
	});
}

void UnblockPowerSave(PowerSaveBlockType type, QPointer<QWindow> window) {
	Manager().with([=](BlockManager &instance) {
		instance.unblock(type);
	});
}

}
