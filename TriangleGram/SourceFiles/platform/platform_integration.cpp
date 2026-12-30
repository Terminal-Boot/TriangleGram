#include "platform/platform_integration.h"

#if defined Q_OS_WINRT || defined Q_OS_WIN
#include "platform/win/integration_win.h"
#elif defined Q_OS_MACOS
#include "platform/mac/integration_mac.h"
#else
#include "platform/linux/integration_linux.h"
#endif

namespace Platform {
namespace {

Integration *GlobalInstance/* = nullptr*/;

}

Integration::~Integration() {
	GlobalInstance = nullptr;
}

std::unique_ptr<Integration> Integration::Create() {
	Expects(GlobalInstance == nullptr);

	auto result = CreateIntegration();
	GlobalInstance = result.get();
	return result;
}

Integration &Integration::Instance() {
	Expects(GlobalInstance != nullptr);

	return *GlobalInstance;
};

void Integration::requestConnectionCheck() {
	_connectionCheckRequests.fire({});
}

rpl::producer<> Integration::connectionCheckRequests() const {
	return _connectionCheckRequests.events();
}

}
