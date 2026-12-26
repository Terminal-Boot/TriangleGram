// Copyright @Radolyn, 2026
#include "trianglegram/trianglegram_infra.h"

#include "trianglegram/trianglegram_lang.h"
#include "trianglegram/trianglegram_settings.h"
#include "trianglegram/trianglegram_ui_settings.h"
#include "trianglegram/trianglegram_worker.h"
#include "trianglegram/data/trianglegram_database.h"
#include "trianglegram/ui/trianglegram_logo.h"
#include "features/translator/trianglegram_translator.h"
#include "lang/lang_instance.h"
#include "ui/chat/chat_style_radius.h"
#include "utils/rc_manager.h"

#ifdef Q_OS_WIN
#include "trianglegram/utils/windows_utils.h"
#endif

namespace TriangleGramInfra {

void initLang() {
	QString id = Lang::GetInstance().id();
	QString baseId = Lang::GetInstance().baseId();
	if (id.isEmpty()) {
		LOG(("Language is not loaded"));
		return;
	}
	TriangleGramLanguage::init();
	TriangleGramLanguage::currentInstance()->fetchLanguage(id, baseId);
}

void initUiSettings() {
	const auto &settings = TriangleGramSettings::getInstance();

	TriangleGramUiSettings::setMonoFont(settings.monoFont());
	TriangleGramUiSettings::setWideMultiplier(settings.wideMultiplier());
	TriangleGramUiSettings::setMaterialSwitches(settings.materialSwitches());
	TriangleGramUiSettings::setAvatarCorners(settings.avatarCorners());
	TriangleGramUiSettings::setModernUi(settings.modernUi());
	TriangleGramUiSettings::setFloatingComposeBar(settings.floatingComposeBar());
	TriangleGramUiSettings::setFrostedChatBars(settings.frostedChatBars());
	Ui::SetAppliedBubbleRadius(settings.messageBubbleRadius());
}

void initWorker() {
	TriangleGramWorker::initialize();
}

void initRCManager() {
	RCManager::getInstance().start();
}

void initTranslator() {
	TriangleGram::Translator::TranslateManager::init();
}

void initIcon() {
#ifdef Q_OS_WIN
	TriangleGramAssets::loadAppIco();
	reloadAppIconFromTaskBar();
#endif
}

void init() {
    TriangleGramSettings::load();
	initLang();
	initUiSettings();
	initIcon();
	initWorker();
	initRCManager();
	initTranslator();
}

}
