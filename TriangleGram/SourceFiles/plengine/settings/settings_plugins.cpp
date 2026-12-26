#include "plengine/settings/settings_plugins.h"

#include "trianglegram/plugins/tg_plugins.h"
#include "trianglegram/plugins/tg_plugins_ui.h"
#include "ExternSharedVariables.h"
#include "lang/lang_keys.h"
#include "plengine/PLEMains.h"
#include "plengine/plugin_preferences.h"
#include "plengine/plugin_settings.h"
#include "plengine/settings/settings_engine.h"
#include "settings/settings_builder.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "styles/style_widgets.h"
#include "trianglegram/ui/settings/settings_trianglegram_utils.h"
#include "trianglegram/ui/settings/trianglegram_builder.h"
#include "ui/boxes/confirm_box.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"

#include <QtCore/QPointer>
#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>
#include <algorithm>

namespace Settings {
namespace {

using namespace Builder;
using namespace Settings::TriangleGramBuilder;

bool Matches(const PluginData &plugin, const QString &query) {
	const auto text = QString::fromStdString(plugin.name + '\n'
		+ plugin.description + '\n' + plugin.modulePath);
	for (const auto &word : query.split(' ', Qt::SkipEmptyParts)) {
		if (!text.contains(word, Qt::CaseInsensitive)) return false;
	}
	return true;
}

std::vector<PluginData> InstalledPlugins() {
	auto result = pluginsData;
	for (const auto &file : QDir(QString::fromStdString(getPLFolder()))
			.entryList({ "*.dll" }, QDir::Files | QDir::NoSymLinks)) {
		const auto known = std::any_of(result.begin(), result.end(), [&](const auto &plugin) {
			return QFileInfo(QString::fromStdString(plugin.modulePath)).fileName()
				.compare(file, Qt::CaseInsensitive) == 0;
		});
		if (!known) {
			auto plugin = PluginData();
			plugin.name = file.toStdString();
			plugin.modulePath = file.toStdString();
			result.push_back(std::move(plugin));
		}
	}
	return result;
}

void SetPreference(
		not_null<Window::SessionController*> controller,
		const QString &key,
		bool value,
		bool restart) {
	if (!PLEngine::SetPluginPreference(key, value)) {
		controller->showToast(QString::fromUtf8("Не удалось сохранить настройку"));
	} else if (restart) {
		ShowRestartPrompt(controller);
	}
}

void EditPluginInput(
		not_null<Window::SessionController*> controller,
		const QString &file,
		PLEngine::PluginSetting item,
		Fn<void()> refresh) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		const auto weakBox = QPointer<Ui::GenericBox>(box.get());
		box->setTitle(rpl::single(item.title));
		const auto input = box->addRow(object_ptr<Ui::InputField>(
			box, st::defaultInputField, rpl::single(item.description),
			PLEngine::PluginSettingValue(file, item).toString()));
		input->setMaxLength(item.limit);
		const auto save = [=] {
			if (!weakBox) return;
			if (!PLEngine::SetPluginSetting(file, item.key, input->getLastText())) {
				if (weakBox) controller->showToast(QString::fromUtf8("Не удалось сохранить настройку"));
				return;
			}
			refresh();
			if (weakBox) weakBox->closeBox();
		};
		box->addButton(tr::lng_settings_save(), save);
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
		input->submits() | rpl::on_next([=] { save(); }, input->lifetime());
		box->setFocusCallback([=] { input->setFocus(); });
	}));
}

void AddPluginSetting(
		SectionBuilder &builder,
		TriangleGramSectionBuilder &sectionExtras,
		const QString &file,
		const PLEngine::PluginSetting &item,
		Fn<void()> refresh) {
	using Type = PLEngine::PluginSettingType;
	const auto controller = builder.controller();
	const auto save = [=](QJsonValue value) {
		if (!PLEngine::SetPluginSetting(file, item.key, value)) {
			controller->showToast(QString::fromUtf8("Не удалось сохранить настройку"));
		}
	};
	switch (item.type) {
	case Type::Header: builder.addSubsectionTitle(rpl::single(item.title)); break;
	case Type::Divider: builder.addDivider(); break;
	case Type::Text: builder.addDividerText(rpl::single(item.title)); break;
	case Type::Switch:
		sectionExtras.addToggle({
			.title = rpl::single(item.title),
			.getter = [=] { return PLEngine::PluginSettingValue(file, item).toBool(); },
			.setter = [=](bool value) { save(value); },
		});
		break;
	case Type::Input:
		builder.addButton({
			.title = rpl::single(item.title),
			.label = rpl::single(PLEngine::PluginSettingValue(file, item).toString().simplified().left(64)),
			.onClick = [=] { EditPluginInput(controller, file, item, refresh); },
		});
		break;
	case Type::Selector:
		sectionExtras.addChooseButton({
			.title = rpl::single(item.title),
			.boxTitle = rpl::single(item.title),
			.initialSelection = PLEngine::PluginSettingValue(file, item).toInt(),
			.options = std::vector<QString>(item.options.begin(), item.options.end()),
			.setter = [=](int value) { save(value); },
		});
		break;
	}
	if (!item.description.isEmpty()) builder.addDividerText(rpl::single(item.description));
}

}

rpl::producer<QString> PLEPlugins::title() {
	return rpl::single(QString::fromUtf8("Плагины"));
}

PLEPlugins::PLEPlugins(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

PLEPlugins::~PLEPlugins() = default;

void PLEPlugins::resetContent() {
	_content.destroy();
	_content = object_ptr<Ui::VerticalLayout>(this);
	Ui::ResizeFitChild(this, _content);
}

void PLEPlugins::setupContent() {
	resetContent();
	auto builder = SectionBuilder(WidgetContext(_content, controller()));
	auto sectionExtras = TriangleGramSectionBuilder(builder);
	const auto controller = this->controller();
	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(QString::fromUtf8("Плагины .plugin (Python / Android)")));
	builder.addButton({
		.id = u"tg_plugins/open_manager"_q,
		.title = rpl::single(QString::fromUtf8("Менеджер плагинов (.plugin)")),
		.icon = { &st::tgPlgIconPlugins },
		.onClick = [controller] {
			TgPlugins::Plugins::ShowPluginsWindow(controller);
		},
	});
	builder.addButton({
		.id = u"tg_plugins/install_file"_q,
		.title = rpl::single(QString::fromUtf8("Установить .plugin из файла")),
		.icon = { &st::menuIconAddToFolder },
		.onClick = [controller] {
			TgPlugins::Plugins::ChooseAndInstall(controller);
		},
	});
	builder.addButton({
		.id = u"tg_plugins/engine_settings"_q,
		.title = rpl::single(QString::fromUtf8("Движок и защита .plugin")),
		.icon = { &st::menuIconLock },
		.onClick = [controller] {
			TgPlugins::Plugins::ShowPluginsWindow(controller, true);
		},
	});
	builder.add([controller](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		auto box = object_ptr<Ui::VerticalLayout>(ctx.container);
		TgPlugins::Plugins::FillPluginsList(box.data(), controller);
		return { .widget = std::move(box) };
	});
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(QString::fromUtf8("Нативные модули (DLL)")));
	sectionExtras.addToggle({
		.title = rpl::single(QString::fromUtf8("Загружать плагины при запуске")),
		.getter = [] { return PLEngine::PluginPreference("engineEnabled", true); },
		.setter = [controller](bool value) { SetPreference(controller, "engineEnabled", value, true); },
	});
	builder.addButton({
		.title = rpl::single(QString::fromUtf8("Открыть папку DLL-плагинов")),
		.icon = { &st::menuIconForward },
		.onClick = [] { openPluginsFolder(); },
	});
	builder.addButton({
		.title = rpl::single(QString::fromUtf8("Параметры DLL-движка (HTTP API и консоль)")),
		.icon = { &st::menuIconSettings },
		.onClick = [controller] { controller->showSettings(PLEEngine::Id()); },
	});
	builder.addDividerText(rpl::single(QString::fromUtf8(
		"DLL-плагины активируются после ввода код-пароля. Изменение состояния применяется после перезапуска.")));

	auto installed = InstalledPlugins();
	const auto pinned = [](const PluginData &plugin) {
		return PLEngine::PluginPreference(PLEngine::PluginPreferenceKey(
			QString::fromStdString(plugin.modulePath), "pinned"), false);
	};
	std::stable_sort(installed.begin(), installed.end(), [&](const auto &a, const auto &b) {
		if (pinned(a) != pinned(b)) return pinned(a);
		return QString::fromStdString(a.name).compare(QString::fromStdString(b.name), Qt::CaseInsensitive) < 0;
	});
	const auto query = std::make_shared<rpl::variable<QString>>(_query);
	if (installed.size() > 1 || !_query.isEmpty()) {
		builder.add([=](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
			auto input = object_ptr<Ui::InputField>(ctx.container, st::defaultInputField,
				rpl::single(QString::fromUtf8("Поиск по названию, описанию или файлу")), _query);
			const auto raw = input.data();
			raw->changes() | rpl::on_next([=] {
				_query = raw->getLastText();
				*query = _query.trimmed();
			}, raw->lifetime());
			return { .widget = std::move(input), .margin = QMargins(22, 10, 22, 8) };
		});
	}
	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(QString::fromUtf8("Установленные плагины (%1)").arg(installed.size())));
	if (installed.empty()) {
		builder.addDividerText(rpl::single(QString::fromUtf8("В папке plugins пока нет установленных DLL-плагинов.")));
	} else {
		builder.scope([&] {
			builder.addDividerText(rpl::single(QString::fromUtf8("По вашему запросу ничего не найдено.")));
		}, query->value() | rpl::map([installed](const QString &text) {
			return std::none_of(installed.begin(), installed.end(), [&](const auto &plugin) {
				return Matches(plugin, text);
			});
		}));
	}
	for (const auto &plugin : installed) {
		builder.scope([&] {
			const auto file = QString::fromStdString(plugin.modulePath);
			const auto enabled = PLEngine::PluginPreference(PLEngine::PluginPreferenceKey(file, "enabled"), true);
			const auto menu = PLEngine::PluginSettings(file);
			const auto isPinned = pinned(plugin);
			const auto title = (isPinned ? QString::fromUtf8("📌 ") : QString())
				+ QString::fromStdString(plugin.name);
			const auto status = !menu.error.isEmpty()
				? QString::fromUtf8("Ошибка")
				: QString::fromUtf8(enabled ? "Включён" : "Выключен");
			builder.addButton({
				.title = rpl::single(title),
				.icon = { (plugin.drawGUI || !menu.items.empty()) ? &st::menuIconSettings : &st::menuIconExperimental },
				.label = rpl::single(status),
				.onClick = [=] { crl::on_main(this, [=] { showPlugin(plugin); }); },
			});
		}, query->value() | rpl::map([plugin](const QString &text) { return Matches(plugin, text); }));
	}
	if (!installed.empty()) {
		builder.addSkip();
		builder.addDividerText(rpl::single(QString::fromUtf8(
			"Нажмите на плагин, чтобы открыть его описание, настройки и переключатель состояния.")));
	}
	builder.addSkip();
	_content->show();
}

void PLEPlugins::showPlugin(PluginData plugin) {
	resetContent();
	auto builder = SectionBuilder(WidgetContext(_content, controller()));
	auto sectionExtras = TriangleGramSectionBuilder(builder);
	const auto controller = this->controller();
	const auto file = QString::fromStdString(plugin.modulePath);
	builder.addSkip();
	builder.addButton({
		.title = rpl::single(QString::fromUtf8("Назад к списку плагинов")),
		.icon = { &st::menuIconForward },
		.onClick = [=] { crl::on_main(this, [=] { setupContent(); }); },
	});
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(QString::fromStdString(plugin.name)));
	if (!plugin.description.empty()) {
		builder.addDividerText(rpl::single(QString::fromStdString(plugin.description)));
	}
	sectionExtras.addToggle({
		.title = rpl::single(QString::fromUtf8("Включить плагин")),
		.getter = [file] { return PLEngine::PluginPreference(PLEngine::PluginPreferenceKey(file, "enabled"), true); },
		.setter = [=](bool value) { SetPreference(controller, PLEngine::PluginPreferenceKey(file, "enabled"), value, true); },
	});
	sectionExtras.addToggle({
		.title = rpl::single(QString::fromUtf8("Закрепить в начале списка")),
		.getter = [file] { return PLEngine::PluginPreference(PLEngine::PluginPreferenceKey(file, "pinned"), false); },
		.setter = [=](bool value) { SetPreference(controller, PLEngine::PluginPreferenceKey(file, "pinned"), value, false); },
	});
	builder.addDividerText(rpl::single(QString::fromUtf8("Включение и отключение плагина применяются после перезапуска клиента.")));
	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(QString::fromUtf8("Настройки плагина")));
	const auto menu = PLEngine::PluginSettings(file);
	const auto guard = QPointer<PLEPlugins>(this);
	const auto refresh = [guard, plugin] {
		if (guard) crl::on_main(guard.data(), [guard, plugin] { if (guard) guard->showPlugin(plugin); });
	};
	if (!menu.error.isEmpty()) builder.addDividerText(rpl::single(menu.error));
	else if (!menu.items.empty()) {
		for (const auto &item : menu.items) AddPluginSetting(builder, sectionExtras, file, item, refresh);
		builder.addButton({
			.title = rpl::single(QString::fromUtf8("Сбросить настройки по умолчанию")),
			.icon = { &st::menuIconRestore },
			.onClick = [=] {
				controller->show(Ui::MakeConfirmBox({
					.text = QString::fromUtf8("Вернуть настройки этого плагина к значениям по умолчанию?"),
					.confirmed = [=] {
						if (PLEngine::ResetPluginSettings(file)) refresh();
						else controller->showToast(QString::fromUtf8("Не удалось сбросить настройки"));
					},
				}));
			},
		});
	}
	if (plugin.drawGUI) {
		plugin.drawGUI(builder, sectionExtras, this);
	} else if (menu.items.empty() && menu.error.isEmpty()) {
		builder.addDividerText(rpl::single(QString::fromUtf8("У этого плагина нет дополнительных пользовательских настроек.")));
	}
	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(QString::fromUtf8("Сведения о модуле")));
	auto details = QStringList();
	if (!menu.author.isEmpty()) details.push_back(QString::fromUtf8("Автор: %1").arg(menu.author));
	if (!menu.version.isEmpty()) details.push_back(QString::fromUtf8("Версия: %1").arg(menu.version));
	details.push_back(QString::fromUtf8("Файл: %1").arg(QFileInfo(file).fileName()));
	details.push_back(QString::fromUtf8("Обработчики: %1").arg(
		plugin.hooksList.empty() ? QString::fromUtf8("нет") : QString::fromStdString(plugin.hooksList).simplified()));
	const auto info = details.join('\n');
	builder.addDividerText(rpl::single(info));
	builder.addButton({
		.title = rpl::single(QString::fromUtf8("Скопировать техническую информацию")),
		.icon = { &st::menuIconCopy },
		.onClick = [=] {
			QGuiApplication::clipboard()->setText(info);
			controller->showToast(QString::fromUtf8("Информация скопирована"));
		},
	});
	builder.addSkip();
	_content->show();
}

Type PLEPluginsId() {
	return PLEPlugins::Id();
}

}
