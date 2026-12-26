#include "base/platform/linux/base_battery_saving_linux.h"

#include "base/battery_saving.h"
#include "base/integration.h"

#include <QtCore/QDir>
#include <gio/gio.h>
#include <dlfcn.h>

extern "C" {
typedef struct _GPowerProfileMonitor GPowerProfileMonitor;
}

namespace base::Platform {
namespace {

class BatterySaving final : public AbstractBatterySaving {
public:
	BatterySaving(Fn<void()> changedCallback);
	~BatterySaving();

	std::optional<bool> enabled() const override;

private:
	GPowerProfileMonitor *_monitor = nullptr;
	gulong _handlerId = 0;
	Fn<void()> _changedCallback;

};

BatterySaving::BatterySaving(Fn<void()> changedCallback)
: _changedCallback(std::move(changedCallback)) {
	if (QDir(u"/sys/class/power_supply"_q).isEmpty()) {
		return;
	}

	static const auto dup_default = [] {
		const auto guard = gsl::finally([] { dlerror(); });
		return reinterpret_cast<GPowerProfileMonitor*(*)()>(
			dlsym(RTLD_DEFAULT, "g_power_profile_monitor_dup_default"));
	}();

	if (!dup_default) {
		return;
	}

	_monitor = dup_default();

	if (_changedCallback) {
		_handlerId = g_signal_connect_swapped(
			_monitor,
			"notify::power-saver-enabled",
			G_CALLBACK(+[](BatterySaving *instance) {
				Integration::Instance().enterFromEventLoop([&] {
					instance->_changedCallback();
				});
			}), this);
	}
}

BatterySaving::~BatterySaving() {
	if (_monitor) {
		if (_handlerId) {
			g_signal_handler_disconnect(_monitor, _handlerId);
		}

		g_object_unref(_monitor);
	}
}

std::optional<bool> BatterySaving::enabled() const {
	if (!_monitor) {
		return std::nullopt;
	}

	static const auto get_power_saver_enabled = [] {
		const auto guard = gsl::finally([] { dlerror(); });
		return reinterpret_cast<gboolean(*)(GPowerProfileMonitor*)>(
			dlsym(
				RTLD_DEFAULT,
				"g_power_profile_monitor_get_power_saver_enabled"));
	}();

	if (!get_power_saver_enabled) {
		return std::nullopt;
	}

	return get_power_saver_enabled(_monitor);
}

}

std::unique_ptr<AbstractBatterySaving> CreateBatterySaving(
		Fn<void()> changedCallback) {
	return std::make_unique<BatterySaving>(std::move(changedCallback));
}

}
