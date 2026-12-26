// Copyright @Radolyn, 2026
#pragma once

#include "trianglegram/trianglegram_settings.h"
#include "translate_provider.h"

#include <memory>

namespace Main {
class Session;
}

namespace Ui {

[[nodiscard]] std::unique_ptr<TranslateProvider> CreateTriTranslateProvider(
	not_null<Main::Session*> session,
	TranslationProvider provider);

}
