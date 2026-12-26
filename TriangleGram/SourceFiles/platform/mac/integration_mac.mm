#include "platform/mac/integration_mac.h"

#include "platform/platform_integration.h"

namespace Platform {
namespace {

class MacIntegration final : public Integration {
};

}

std::unique_ptr<Integration> CreateIntegration() {
	return std::make_unique<MacIntegration>();
}

}
