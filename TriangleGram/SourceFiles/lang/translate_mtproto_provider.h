#pragma once

#include "translate_provider.h"

namespace Main {
class Session;
}

namespace Ui {

[[nodiscard]] std::unique_ptr<TranslateProvider> CreateMTProtoTranslateProvider(
	not_null<Main::Session*> session);

}
