// Copyright @Radolyn, 2026
#include "trianglegram/ui/settings/settings_general.h"

#include "trianglegram/features/channel_feed.h"
#include "trianglegram/features/streamer_mode/streamer_mode_ext.h"
#include "trianglegram/features/message_actions.h"

#include "lang_auto.h"
#include "trianglegram/trianglegram_settings.h"
#include "trianglegram/ui/settings/trianglegram_builder.h"
#include "trianglegram/ui/settings/settings_trianglegram_utils.h"
#include "trianglegram/ui/settings/settings_main.h"
#include "base/platform/base_platform_info.h"
#include "core/application.h"
#include "lang/lang_text_entity.h"
#include "platform/platform_translate_provider.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "ui/boxes/single_choice_box.h"
#include "ui/toast/toast.h"
#include "ui/widgets/buttons.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"

namespace Settings {

using namespace Builder;
using namespace TriangleGramBuilder;

namespace {

void BuildTranslator(SectionBuilder &builder, TriangleGramSectionBuilder &sectionExtras) {
	builder.addSubsectionTitle(tr::lng_translate_settings_subtitle());

	auto *settings = &TriangleGramSettings::getInstance();

	const auto options = std::vector{
		std::pair(TranslationProvider::Telegram, QString("TriangleGram")),
		std::pair(TranslationProvider::Google, QString("Google")),
		std::pair(TranslationProvider::Yandex, QString("Yandex")),
	};
	const auto nativeAvailable = Platform::IsTranslateProviderAvailable();
	auto availableOptions = options;
	if (nativeAvailable) {
		availableOptions.push_back(std::pair(
			TranslationProvider::Native,
			[] {
				if constexpr (Platform::IsMac()) {
					return QString("macOS");
				} else if constexpr (Platform::IsWindows()) {
					return QString("Windows");
				} else {
					return QString("Linux");
				}
			}()));
	}
	auto optionLabels = std::vector<QString>();
	optionLabels.reserve(availableOptions.size());
	for (const auto &option : availableOptions) {
		optionLabels.push_back(option.second);
	}

	const auto getIndex = [=](TranslationProvider val) {
		const auto i = ranges::find(
			availableOptions,
			val,
			&std::pair<TranslationProvider, QString>::first);
		return (i != end(availableOptions))
			? int(i - begin(availableOptions))
			: 0;
	};

	auto currentVal = TriangleGramSettings::getInstance().translationProviderValue()
		| rpl::map(getIndex)
		| rpl::map([=](int val) { return availableOptions[val].second; });

	const auto button = builder.addButton({
		.id = u"trianglegram/translationProvider"_q,
		.title = tr::tri_TranslationProvider(),
		.st = &st::settingsButtonNoIcon,
		.label = std::move(currentVal),
		.onClick = [=] {
			if (const auto controller = Core::App().activeWindow()->sessionController()) {
				controller->show(Box(
						[=](not_null<Ui::GenericBox*> box) {
							const auto save = [=](int index) {
								const auto option = availableOptions[index].first;
								TriangleGramSettings::getInstance().setTranslationProvider(option);

								if constexpr (Platform::IsMac()) {
									if (option == TranslationProvider::Native) {
										controller->showToast(Ui::Toast::Config{
											.text = tr::lng_translate_settings_use_platform_mac_about(tr::now, tr::rich),
											.duration = 6 * crl::time(1000)
										});
									}
								}
							};
							SingleChoiceBox(box, {
								.title = tr::tri_TranslationProvider(),
								.options = optionLabels,
								.initialSelection = getIndex(settings->translationProvider()),
								.callback = save,
							});
						}));
			}
		},
	});
	if (button) {
		sectionExtras.addBetaBadge(button);
	}
}

void BuildShowPeerId(SectionBuilder &builder) {
	auto *settings = &TriangleGramSettings::getInstance();

	const auto options = std::vector{
		QString(tr::tri_SettingsShowID_Hide(tr::now)),
		QString("Telegram API"),
		QString("Bot API")
	};

	auto currentVal = TriangleGramSettings::getInstance().showPeerIdValue()
		| rpl::map([=](PeerIdDisplay val) {
			return options[static_cast<int>(val)];
		});

	const auto controller = builder.controller();
	builder.addButton({
		.id = u"trianglegram/showPeerId"_q,
		.altIds = { u"trianglegram/showIdAndDc"_q },
		.title = tr::tri_SettingsShowID(),
		.st = &st::settingsButtonNoIcon,
		.label = std::move(currentVal),
		.onClick = [=] {
			controller->show(Box(
				[=](not_null<Ui::GenericBox*> box) {
					const auto save = [=](int index) {
						TriangleGramSettings::getInstance().setShowPeerId(
							static_cast<PeerIdDisplay>(index));
					};
					SingleChoiceBox(box, {
						.title = tr::tri_SettingsShowID(),
						.options = options,
						.initialSelection = static_cast<int>(settings->showPeerId()),
						.callback = save,
					});
				}));
		},
	});
}

void BuildQoLToggles(SectionBuilder &builder, TriangleGramSectionBuilder &sectionExtras) {
	auto *settings = &TriangleGramSettings::getInstance();

	BuildTranslator(builder, sectionExtras);
	sectionExtras.addSectionDivider();
	builder.addSubsectionTitle(rpl::single(QString::fromUtf8("Панель быстрых действий")));
	for (auto slot = 0; slot != 5; ++slot) {
		sectionExtras.addChooseButton({
			.id = u"trianglegram/quickAction/"_q + QString::number(slot),
			.title = rpl::single(QString::fromUtf8("Кнопка %1").arg(slot + 1)),
			.initialSelection = TriangleGram::QuickActionSlot(slot),
			.options = { QString::fromUtf8("Не показывать"), QString::fromUtf8("Ответить"),
				QString::fromUtf8("Скопировать"), QString::fromUtf8("Переслать"),
				QString::fromUtf8("Редактировать"), QString::fromUtf8("Удалить"),
				QString::fromUtf8("Закрепить / открепить"), QString::fromUtf8("Выделить") },
			.setter = [slot, controller = builder.controller()](int value) {
				if (!TriangleGram::SetQuickActionSlot(slot, value)) {
					controller->showToast(QString::fromUtf8("Не удалось сохранить настройку"));
				}
			},
		});
	}
	builder.addDividerText(rpl::single(QString::fromUtf8("В меню сообщения показываются только доступные для него действия. Настройки применяются сразу.")));
	sectionExtras.addSectionDivider();
	builder.addSubsectionTitle(rpl::single(QString::fromUtf8("Двойной клик по сообщению")));
	for (const auto right : { false, true }) {
		for (const auto outgoing : { false, true }) {
			sectionExtras.addChooseButton({
				.id = u"trianglegram/doubleClick/"_q + TriangleGram::MessageActionKey(outgoing, right),
				.title = rpl::single(QString::fromUtf8(right
					? (outgoing ? "Правая кнопка · исходящие" : "Правая кнопка · входящие")
					: (outgoing ? "Левая кнопка · исходящие" : "Левая кнопка · входящие"))),
				.initialSelection = int(TriangleGram::GetMessageAction(outgoing, right)),
				.options = {
					QString::fromUtf8(right ? "Обычное меню" : "По настройке Telegram"),
					QString::fromUtf8("Ответить"), QString::fromUtf8("Реакция"),
					QString::fromUtf8("Редактировать"), QString::fromUtf8("Скопировать"),
					QString::fromUtf8("Переслать"), QString::fromUtf8("Без действия"),
				},
				.setter = [=, controller = builder.controller()](int value) {
					if (!TriangleGram::SetMessageAction(outgoing, right, TriangleGram::MessageAction(value))) {
						controller->showToast(QString::fromUtf8("Не удалось сохранить настройку"));
					}
				},
			});
		}
	}
	builder.addDividerText(rpl::single(QString::fromUtf8(
		"Если для правой кнопки выбрано действие, одиночный клик открывает меню после ожидания второго клика.")));
	sectionExtras.addSectionDivider();

	builder.addSubsectionTitle(tr::tri_CategoryGeneral());

	const auto controller = builder.controller();
	sectionExtras.addToggle({
		.id = u"trianglegram/disableStories"_q,
		.altIds = { u"trianglegram/hideStories"_q },
		.title = tr::tri_DisableStories(),
		.getter = [=] { return settings->disableStories(); },
		.setter = [=](bool enabled) {
			TriangleGramSettings::getInstance().setDisableStories(enabled);
			ShowRestartPrompt(controller);
		},
	});

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/disableOpenLinkWarning"_q,
		.title = tr::tri_DisableOpenLinkWarning(),
		.getter = &TriangleGramSettings::disableOpenLinkWarning,
		.setter = &TriangleGramSettings::setDisableOpenLinkWarning,
	});

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/keepSessionOnPasscodeLock"_q,
		.title = rpl::single(QString::fromUtf8("Принимать сообщения при блокировке код-паролем")),
		.getter = &TriangleGramSettings::keepSessionOnPasscodeLock,
		.setter = &TriangleGramSettings::setKeepSessionOnPasscodeLock,
	});
	builder.addSkip();
	builder.addDividerText(rpl::single(QString::fromUtf8(
		"Если включено, окно ввода код-пароля не закрывает TriangleGram и не разрывает сессию — сообщения продолжают приходить. Отключите для строгой блокировки с перезапуском.")));
	builder.addSkip();

	sectionExtras.addCollapsibleToggle({
		.id = u"trianglegram/similarChannels"_q,
		.title = tr::tri_DisableSimilarChannels(),
		.checkboxes = {
			NestedEntry{
				tr::tri_CollapseSimilarChannels(tr::now),
				[] { return TriangleGramSettings::getInstance().collapseSimilarChannels(); },
				[](bool v) { TriangleGramSettings::getInstance().setCollapseSimilarChannels(v); }
			},
			NestedEntry{
				tr::tri_HideSimilarChannelsTab(tr::now),
				[] { return TriangleGramSettings::getInstance().hideSimilarChannels(); },
				[](bool v) { TriangleGramSettings::getInstance().setHideSimilarChannels(v); }
			}
		},
		.toggledWhenAll = true,
	});

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/disableNotificationsDelay"_q,
		.title = tr::tri_DisableNotificationsDelay(),
		.getter = &TriangleGramSettings::disableNotificationsDelay,
		.setter = &TriangleGramSettings::setDisableNotificationsDelay,
	});

	sectionExtras.addSectionDivider();

	const auto zalgoButton = builder.addButton({
		.id = u"trianglegram/filterZalgo"_q,
		.title = tr::tri_FilterZalgo(),
		.st = &st::settingsButtonNoIcon,
		.toggled = rpl::single(settings->filterZalgo()),
	});
	if (zalgoButton) {
		zalgoButton->toggledValue(
		) | rpl::filter(
			[=](bool enabled) {
				return (enabled != settings->filterZalgo());
			}
		) | on_next(
			[=](bool enabled) {
				TriangleGramSettings::getInstance().setFilterZalgo(enabled);
				ShowRestartPrompt(controller);
			},
			zalgoButton->lifetime());
		sectionExtras.addBetaBadge(zalgoButton);
	}

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/improveLinkPreviews"_q,
		.title = tr::tri_ImproveLinkPreviews(),
		.getter = &TriangleGramSettings::improveLinkPreviews,
		.setter = &TriangleGramSettings::setImproveLinkPreviews,
	});
	sectionExtras.addCollapsibleToggle({
		.id = u"trianglegram/confirmations"_q,
		.title = tr::tri_ConfirmationsTitle(),
		.checkboxes = {
			NestedEntry{
				tr::tri_StickerConfirmation(tr::now),
				[] { return TriangleGramSettings::getInstance().stickerConfirmation(); },
				[](bool v) { TriangleGramSettings::getInstance().setStickerConfirmation(v); }
			},
			NestedEntry{
				tr::tri_GIFConfirmation(tr::now),
				[] { return TriangleGramSettings::getInstance().gifConfirmation(); },
				[](bool v) { TriangleGramSettings::getInstance().setGifConfirmation(v); }
			},
			NestedEntry{
				tr::tri_VoiceConfirmation(tr::now),
				[] { return TriangleGramSettings::getInstance().voiceConfirmation(); },
				[](bool v) { TriangleGramSettings::getInstance().setVoiceConfirmation(v); }
			},
			NestedEntry{
				tr::tri_RoundConfirmation(tr::now),
				[] { return TriangleGramSettings::getInstance().roundConfirmation(); },
				[](bool v) { TriangleGramSettings::getInstance().setRoundConfirmation(v); }
			}
		},
		.toggledWhenAll = false,
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showMessageSeconds"_q,
		.altIds = { u"trianglegram/formatTimeWithSeconds"_q },
		.title = tr::tri_SettingsShowMessageSeconds(),
		.getter = &TriangleGramSettings::showMessageSeconds,
		.setter = &TriangleGramSettings::setShowMessageSeconds,
	});

	BuildShowPeerId(builder);

	sectionExtras.addSectionDivider();

	builder.addSubsectionTitle(rpl::single(QString("Webview")));

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/spoofWebviewAsAndroid"_q,
		.title = tr::tri_SettingsSpoofWebviewAsAndroid(),
		.getter = &TriangleGramSettings::spoofWebviewAsAndroid,
		.setter = &TriangleGramSettings::setSpoofWebviewAsAndroid,
	});

	sectionExtras.addCollapsibleToggle({
		.id = u"trianglegram/biggerWindow"_q,
		.title = tr::tri_SettingsBiggerWindow(),
		.checkboxes = {
			NestedEntry{
				tr::tri_SettingsIncreaseWebviewHeight(tr::now),
				[] { return TriangleGramSettings::getInstance().increaseWebviewHeight(); },
				[](bool v) { TriangleGramSettings::getInstance().setIncreaseWebviewHeight(v); }
			},
			NestedEntry{
				tr::tri_SettingsIncreaseWebviewWidth(tr::now),
				[] { return TriangleGramSettings::getInstance().increaseWebviewWidth(); },
				[](bool v) { TriangleGramSettings::getInstance().setIncreaseWebviewWidth(v); }
			}
		},
		.toggledWhenAll = false,
	});
}

const auto kMeta = BuildHelper({
	.id = TriangleGramGeneral::Id(),
	.parentId = TriangleGramMain::Id(),
	.title = &tr::tri_CategoryGeneral,
	.icon = &st::menuIconShowAll,
}, [](SectionBuilder &builder) {
	auto sectionExtras = TriangleGramSectionBuilder(builder);

	builder.addSkip();
	BuildQoLToggles(builder, sectionExtras);
	builder.addSkip();
	sectionExtras.addSectionDivider();
	const auto controller = builder.controller();
	if (const auto btn = builder.addButton({
		.id = u"trianglegram/streamerSettings"_q,
		.title = rpl::single(QString::fromUtf8("Настройки режима стримера")),
		.st = &st::settingsButtonNoIcon,
	})) {
		btn->setClickedCallback([=] {
			if (controller) {
				TriangleGram::StreamerExt::ShowSettings(controller);
			}
		});
	}
	if (const auto btn = builder.addButton({
		.id = u"trianglegram/channelFeedSettings"_q,
		.title = rpl::single(QString::fromUtf8("Настройки ленты каналов")),
		.st = &st::settingsButtonNoIcon,
	})) {
		btn->setClickedCallback([=] {
			if (controller) {
				TriangleGram::ChannelFeed::ShowSettings(controller);
			}
		});
	}
	builder.addSkip();
});

}

rpl::producer<QString> TriangleGramGeneral::title() {
	return tr::tri_CategoryGeneral();
}

TriangleGramGeneral::TriangleGramGeneral(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

void TriangleGramGeneral::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

Type TriangleGramGeneralId() {
	return TriangleGramGeneral::Id();
}

}
