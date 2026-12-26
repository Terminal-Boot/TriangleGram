#include "plengine/settings/settings_engine.h"

#include "core/version.h"
#include "lang_auto.h"
#include "plengine/PLESettings.h"
#include "plengine/settings/settings_main.h"
#include "plengine/settings/settings_plugins.h"
#include "settings/sections/settings_main.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "styles/style_trianglegram_settings.h"
#include "trianglegram/ui/settings/settings_main.h"
#include "trianglegram/ui/settings/trianglegram_builder.h"
#include "ui/painter.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"

#include <QtCore/QFileInfo>
#include <QtWidgets/QFileDialog>

namespace Settings {

using namespace Builder;
using namespace Settings::TriangleGramBuilder;

namespace {

std::string OpenFileDialogue() {
	return QFileDialog::getOpenFileName(
		nullptr,
		QString::fromUtf8("Выберите PEM-сертификат или ключ"),
		QString(),
		QString::fromUtf8("Файлы PEM (*.pem *.crt *.key);;Все файлы (*)")).toStdString();
}

[[nodiscard]] QString FileLabel(const std::string &path) {
	if (path.empty()) {
		return QString::fromUtf8("Не выбран");
	}
	return QFileInfo(QString::fromStdString(path)).fileName();
}

void BuildCategories(SectionBuilder &builder, TriangleGramSectionBuilder &sectionExtras) {
	auto *settings = PLESettings::getInstance();
	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(QString::fromUtf8("Отладка и API")));
	sectionExtras.addToggle({
		.id = u"ple/enableConsole"_q,
		.title = rpl::single(QString::fromUtf8("Консоль отладки (после перезапуска)")),
		.getter = [=] { return settings->consoleEnabled(); },
		.setter = [=](bool val) { settings->setConsoleEnabled(val); },
	});
	sectionExtras.addToggle({
		.id = u"ple/apiEnabled"_q,
		.title = rpl::single(QString::fromUtf8("Локальный HTTP API (127.0.0.1:8081)")),
		.getter = [=] { return settings->apiEnabled(); },
		.setter = [=](bool val) { settings->setapiEnabled(val); },
	});
	builder.addDividerText(rpl::single(QString::fromUtf8(
		"Для работы HTTPS загрузите сертификат и приватный ключ в формате PEM. Изменения вступают в силу после перезапуска клиента.")));
	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(QString::fromUtf8("Сертификаты HTTPS")));
	builder.addButton({
		.id = u"ple/apiCert"_q,
		.title = rpl::single(QString::fromUtf8("SSL-сертификат (PEM)")),
		.icon = { &st::menuIconLock },
		.label = rpl::single(FileLabel(settings->apiCert())),
		.onClick = [=] {
			const auto path = OpenFileDialogue();
			if (!path.empty()) settings->setCert(path);
		},
	});
	builder.addButton({
		.id = u"ple/apiKey"_q,
		.title = rpl::single(QString::fromUtf8("Приватный ключ (PEM)")),
		.icon = { &st::menuIconPermissions },
		.label = rpl::single(FileLabel(settings->apiKey())),
		.onClick = [=] {
			const auto path = OpenFileDialogue();
			if (!path.empty()) settings->setKey(path);
		},
	});
	builder.addSkip();
}

const auto kMeta = BuildHelper({
	.id = PLEEngine::Id(),
	.parentId = PLEMain::Id(),
	.title = QString::fromUtf8("Параметры движка"),
	.icon = &st::menuIconSettings,
}, [](SectionBuilder &builder) {
	auto sectionExtras = TriangleGramSectionBuilder(builder);
	BuildCategories(builder, sectionExtras);
});

}

rpl::producer<QString> PLEEngine::title() {
	return rpl::single(QString::fromUtf8("Параметры движка"));
}

PLEEngine::PLEEngine(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

void PLEEngine::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

Type PLEEngineId() {
	return PLEEngine::Id();
}

}
