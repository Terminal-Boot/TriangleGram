#include "plengine/settings/settings_main.h"

#include "trianglegram/plugins/tg_plugins.h"
#include "trianglegram/plugins/tg_plugins_ui.h"
#include "core/version.h"
#include "lang_auto.h"
#include "plengine/PLEMains.h"
#include "plengine/settings/settings_engine.h"
#include "plengine/settings/settings_plugins.h"
#include "plengine/settings/settings_trustedUA.h"
#include "settings/sections/settings_main.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "styles/style_trianglegram_settings.h"
#include "trianglegram/ui/settings/settings_main.h"
#include "trianglegram/ui/trianglegram_logo.h"
#include "ui/painter.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"

namespace Settings {

using namespace Builder;

namespace {

void BuildLogo(SectionBuilder &builder) {
	builder.add([](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		auto logo = object_ptr<Ui::RpWidget>(ctx.container);
		const auto logoRaw = logo.data();
		logoRaw->resize(
			QSize(st::settingsCloudPasswordIconSize,
				st::settingsCloudPasswordIconSize));
		logoRaw->setNaturalWidth(st::settingsCloudPasswordIconSize);
		logoRaw->paintRequest(
		) | rpl::on_next([=] {
			auto p = QPainter(logoRaw);
			const auto image = TriangleGramAssets::currentAppLogoPad();
			if (!image.isNull()) {
				const auto size = st::settingsCloudPasswordIconSize;
				const auto scaled = image.scaled(
					size * style::DevicePixelRatio(),
					size * style::DevicePixelRatio(),
					Qt::KeepAspectRatio,
					Qt::SmoothTransformation);
				p.drawImage(QRect(0, 0, size, size), scaled);
			}
		}, logoRaw->lifetime());
		return { .widget = std::move(logo), .align = style::al_top };
	});
}

void BuildVersionInfo(SectionBuilder &builder) {
	builder.add([](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		return {
			.widget = object_ptr<Ui::FlatLabel>(
				ctx.container,
				rpl::single(
					QString::fromUtf8("Плагины TriangleGram v")
					+ QString::fromLatin1(PlEngineVersionStr)),
				st::boxTitle),
			.align = style::al_top,
		};
	});

	builder.addSkip();

	builder.add([](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		return {
			.widget = object_ptr<Ui::FlatLabel>(
				ctx.container,
				rpl::single(
					QString::fromUtf8("Управление модулями, настройками плагинов и локальным API")),
				st::centeredBoxLabel),
			.align = style::al_top,
		};
	});
}

void BuildCategories(SectionBuilder &builder) {
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();

	builder.addSubsectionTitle(rpl::single(QString::fromUtf8("Плагины .plugin (Python / Android)")));

	builder.addButton({
		.id = u"tg_plugins/plugins_window"_q,
		.title = rpl::single(QString::fromUtf8("Менеджер плагинов (.plugin)")),
		.icon = { &st::tgPlgIconPlugins },
		.onClick = [controller = builder.controller()] {
			if (controller) {
				TgPlugins::Plugins::ShowPluginsWindow(controller);
			}
		},
	});
	builder.addButton({
		.id = u"tg_plugins/plugins_install"_q,
		.title = rpl::single(QString::fromUtf8("Установить .plugin из файла")),
		.icon = { &st::menuIconAddToFolder },
		.onClick = [controller = builder.controller()] {
			if (controller) {
				TgPlugins::Plugins::ChooseAndInstall(controller);
			}
		},
	});
	builder.addButton({
		.id = u"tg_plugins/plugins_engine"_q,
		.title = rpl::single(QString::fromUtf8("Движок и защита .plugin")),
		.icon = { &st::menuIconLock },
		.onClick = [controller = builder.controller()] {
			if (controller) {
				TgPlugins::Plugins::ShowPluginsWindow(controller, true);
			}
		},
	});

	builder.addSkip();
	builder.addDivider();
	builder.addSkip();

	builder.addSubsectionTitle(rpl::single(QString::fromUtf8("Нативные модули (DLL)")));

	builder.addSectionButton({
		.title = rpl::single(QString::fromUtf8("Установленные плагины")),
		.targetSection = PLEPlugins::Id(),
		.icon = { &st::menuIconExperimental },
	});
	builder.addButton({
		.id = u"ple/plugins_folder"_q,
		.title = rpl::single(QString::fromUtf8("Открыть папку плагинов")),
		.icon = { &st::menuIconForward },
		.onClick = [=] {
			openPluginsFolder();
		},
	});
	builder.addSectionButton({
		.title = rpl::single(QString::fromUtf8("Параметры движка (API и консоль)")),
		.targetSection = PLEEngine::Id(),
		.icon = { &st::menuIconSettings },
	});
	builder.addSectionButton({
		.title = rpl::single(QString::fromUtf8("Настройки TriangleGram")),
		.targetSection = TriangleGramMain::Id(),
		.icon = { &st::menuIconGroupReactions },
	});
	builder.addSkip();
}

const auto kMeta = BuildHelper({
	.id = PLEMain::Id(),
	.parentId = MainId(),
	.title = QString::fromUtf8("Плагины"),
	.icon = &st::menuIconExperimental,
}, [](SectionBuilder &builder) {
	BuildLogo(builder);
	builder.addSkip();
	BuildVersionInfo(builder);
	BuildCategories(builder);
});

}

rpl::producer<QString> PLEMain::title() {
	return rpl::single(QString::fromUtf8("Плагины"));
}

PLEMain::PLEMain(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

void PLEMain::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

Type PLEMainId() {
	return PLEMain::Id();
}

}
