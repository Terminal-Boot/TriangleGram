#pragma once

#include <QtCore/QPointer>

class QWindow;

namespace base {

enum class PowerSaveBlockType {
	PreventAppSuspension,
	PreventDisplaySleep,

	kCount,
};

class PowerSaveBlocker final {
public:
	PowerSaveBlocker(
		PowerSaveBlockType type,
		const QString &description,
		QWindow *window);
	~PowerSaveBlocker();

	[[nodiscard]] PowerSaveBlockType type() const {
		return _type;
	}
	[[nodiscard]] const QString &description() const {
		return _description;
	}
	[[nodiscard]] QPointer<QWindow> window() const;

private:
	const PowerSaveBlockType _type = {};
	const QString _description;
	const QPointer<QWindow> _window;

};

template <typename DescriptionResolver, typename WindowResolver>
void UpdatePowerSaveBlocker(
		std::unique_ptr<PowerSaveBlocker> &blocker,
		bool block,
		PowerSaveBlockType type,
		DescriptionResolver &&description,
		WindowResolver &&window) {
	if (block && !blocker) {
		blocker = std::make_unique<PowerSaveBlocker>(
			type,
			description(),
			window());
	} else if (!block && blocker) {
		blocker = nullptr;
	}
}

}
