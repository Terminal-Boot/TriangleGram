// Copyright @Radolyn, 2026
#include "trianglegram/ui/settings/settings_chats.h"

#include "lang_auto.h"
#include "trianglegram/trianglegram_settings.h"
#include "trianglegram/ui/boxes/edit_mark_box.h"
#include "trianglegram/ui/components/message_preview.h"
#include "trianglegram/ui/settings/trianglegram_builder.h"
#include "trianglegram/ui/settings/settings_trianglegram_utils.h"
#include "trianglegram/ui/settings/settings_main.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "styles/style_trianglegram_icons.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"

#include <memory>

namespace Settings {

using namespace Builder;
using namespace TriangleGramBuilder;

namespace {

struct PreviewState {
	MessagePreview *widget = nullptr;
};

void BuildStickersAndEmoji(SectionBuilder &builder, TriangleGramSectionBuilder &sectionExtras) {
	builder.addSubsectionTitle(tr::lng_settings_stickers_emoji());

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showOnlyAddedEmojisAndStickers"_q,
		.title = tr::tri_ShowOnlyAddedEmojisAndStickers(),
		.getter = &TriangleGramSettings::showOnlyAddedEmojisAndStickers,
		.setter = &TriangleGramSettings::setShowOnlyAddedEmojisAndStickers,
	});

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/unlimitedRecentStickers"_q,
		.altIds = { u"trianglegram/recentStickersCount"_q },
		.title = tr::tri_SettingsUnlimitedRecentStickers(),
		.getter = &TriangleGramSettings::unlimitedRecentStickers,
		.setter = &TriangleGramSettings::setUnlimitedRecentStickers,
	});

	sectionExtras.addCollapsibleToggle({
		.id = u"trianglegram/hideReactions"_q,
		.title = tr::tri_HideReactions(),
		.checkboxes = {
			NestedEntry{
				tr::tri_HideReactionsInChannels(tr::now),
				[] { return !TriangleGramSettings::getInstance().showChannelReactions(); },
				[](bool v) { TriangleGramSettings::getInstance().setShowChannelReactions(!v); }
			},
			NestedEntry{
				tr::tri_HideReactionsInGroups(tr::now),
				[] { return !TriangleGramSettings::getInstance().showGroupReactions(); },
				[](bool v) { TriangleGramSettings::getInstance().setShowGroupReactions(!v); }
			},
			NestedEntry{
				tr::tri_HideReactionsInPrivateChats(tr::now),
				[] { return !TriangleGramSettings::getInstance().showPrivateChatReactions(); },
				[](bool v) { TriangleGramSettings::getInstance().setShowPrivateChatReactions(!v); }
			}
		},
		.toggledWhenAll = false,
	});

	sectionExtras.addSectionDivider();
}

void BuildGroupsAndChannels(SectionBuilder &builder, TriangleGramSectionBuilder &sectionExtras) {
	auto *settings = &TriangleGramSettings::getInstance();

	builder.addSubsectionTitle(tr::lng_premium_double_limits_subtitle_channels());

	sectionExtras.addChooseButton({
		.id = u"trianglegram/channelBottomButton"_q,
		.altIds = { u"trianglegram/bottomButton"_q },
		.title = tr::tri_ChannelBottomButton(),
		.boxTitle = tr::tri_ChannelBottomButton(),
		.initialSelection = static_cast<int>(settings->channelBottomButton()),
		.options = {
			tr::tri_ChannelBottomButtonHide(tr::now),
			tr::tri_ChannelBottomButtonMute(tr::now),
			tr::tri_ChannelBottomButtonDiscuss(tr::now),
		},
		.setter = [](int index) {
			TriangleGramSettings::getInstance().setChannelBottomButton(
				static_cast<ChannelBottomButton>(index));
		},
	});

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/quickAdminShortcuts"_q,
		.title = tr::tri_QuickAdminShortcuts(),
		.getter = &TriangleGramSettings::quickAdminShortcuts,
		.setter = &TriangleGramSettings::setQuickAdminShortcuts,
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/disableGreetingSticker"_q,
		.title = tr::tri_DisableGreetingSticker(),
		.getter = &TriangleGramSettings::disableGreetingSticker,
		.setter = &TriangleGramSettings::setDisableGreetingSticker,
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showMessageShot"_q,
		.title = tr::tri_SettingsShowMessageShot(),
		.getter = &TriangleGramSettings::showMessageShot,
		.setter = &TriangleGramSettings::setShowMessageShot,
	});

	builder.addSkip();
	builder.addDividerText(tr::tri_SettingsShowMessageShotDescription());
	builder.addSkip();
}

void BuildMarks(
		SectionBuilder &builder,
		TriangleGramSectionBuilder &sectionExtras,
		std::shared_ptr<PreviewState> previewState) {
	auto *settings = &TriangleGramSettings::getInstance();
	const auto controller = builder.controller();

	builder.addSubsectionTitle(tr::lng_settings_messages());

	builder.add([=](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		auto preview = object_ptr<MessagePreview>(ctx.container, controller);
		previewState->widget = preview.data();
		return {
			.widget = std::move(preview),
			.margin = style::margins(
				0,
				st::defaultVerticalListSkip,
				0,
				st::settingsPrivacySkipTop),
		};
	});

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/replaceBottomInfoWithIcons"_q,
		.altIds = { u"trianglegram/replaceEditedWithIcon"_q },
		.title = tr::tri_ReplaceMarksWithIcons(),
		.getter = &TriangleGramSettings::replaceBottomInfoWithIcons,
		.setter = &TriangleGramSettings::setReplaceBottomInfoWithIcons,
	});

	builder.scope([&] {
		builder.addButton({
			.id = u"trianglegram/deletedMark"_q,
			.title = tr::tri_DeletedMarkText(),
			.st = &st::settingsButtonNoIcon,
			.label = TriangleGramSettings::getInstance().deletedMarkValue(),
			.onClick = [=] {
				auto box = Box<EditMarkBox>(
					tr::tri_DeletedMarkText(),
					settings->deletedMark(),
					QString("🧹"),
					[=](const QString &value) {
						TriangleGramSettings::getInstance().setDeletedMark(value);
					});
				Ui::show(std::move(box));
			},
		});

		builder.addButton({
			.id = u"trianglegram/editedMark"_q,
			.title = tr::tri_EditedMarkText(),
			.st = &st::settingsButtonNoIcon,
			.label = TriangleGramSettings::getInstance().editedMarkValue(),
			.onClick = [=] {
				auto box = Box<EditMarkBox>(
					tr::tri_EditedMarkText(),
					settings->editedMark(),
					tr::lng_edited(tr::now),
					[=](const QString &value) {
						TriangleGramSettings::getInstance().setEditedMark(value);
					});
				Ui::show(std::move(box));
			},
		});
	}, TriangleGramSettings::getInstance().replaceBottomInfoWithIconsValue()
		| rpl::map([](bool v) { return !v; }));

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/removeMessageTail"_q,
		.title = tr::tri_RemoveMessageTail(),
		.getter = &TriangleGramSettings::removeMessageTail,
		.setter = &TriangleGramSettings::setRemoveMessageTail,
	});

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/hideFastShare"_q,
		.altIds = { u"trianglegram/hideShareButton"_q },
		.title = tr::tri_HideShareButton(),
		.getter = &TriangleGramSettings::hideFastShare,
		.setter = &TriangleGramSettings::setHideFastShare,
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/simpleQuotesAndReplies"_q,
		.altIds = { u"trianglegram/disableColorfulReplies"_q, u"trianglegram/replyElements"_q },
		.title = tr::tri_SimpleQuotesAndReplies(),
		.getter = &TriangleGramSettings::simpleQuotesAndReplies,
		.setter = &TriangleGramSettings::setSimpleQuotesAndReplies,
	});

	const auto semiTransparent = sectionExtras.addSettingToggle({
		.id = u"trianglegram/semiTransparentDeletedMessages"_q,
		.altIds = { u"trianglegram/translucentDeletedMessages"_q },
		.title = tr::tri_SemiTransparentDeletedMessages(),
		.getter = &TriangleGramSettings::semiTransparentDeletedMessages,
		.setter = &TriangleGramSettings::setSemiTransparentDeletedMessages,
	});
	if (semiTransparent) {
		sectionExtras.addBetaBadge(semiTransparent);
	}

	sectionExtras.addSectionDivider();
}

void BuildWideMessagesMultiplier(
		SectionBuilder &builder,
		TriangleGramSectionBuilder &sectionExtras,
		std::shared_ptr<PreviewState> previewState) {
	auto *settings = &TriangleGramSettings::getInstance();

	constexpr auto kMinSize = 1.00;
	constexpr auto kStep = 0.05;

	const auto valueToIndex = [=](double value) {
		return static_cast<int>(std::round((value - kMinSize) / kStep));
	};

	const auto controller = builder.controller();
	sectionExtras.addSlider({
		.id = u"trianglegram/messageBubbleRadius"_q,
		.title = tr::tri_MessageBubbleRadius(),
		.steps = 17,
		.current = settings->messageBubbleRadius(),
		.indexToValue = [](int index) { return index; },
		.onChanged = [=](int index) {
			if (previewState->widget) {
				previewState->widget->setBubbleRadius(index);
			}
		},
		.onFinalChanged = [=](int index) {
			if (previewState->widget) {
				previewState->widget->setBubbleRadius(index);
			}
			TriangleGramSettings::getInstance().setMessageBubbleRadius(index);
			ShowRestartPrompt(controller);
		},
		.formatLabel = [](int index) {
			return QString::number(index);
		},
	});

	sectionExtras.addSectionDivider();

	sectionExtras.addSlider({
		.id = u"trianglegram/wideMultiplier"_q,
		.title = tr::tri_SettingsWideMultiplier(),
		.steps = 61,
		.current = valueToIndex(settings->wideMultiplier()),
		.indexToValue = [](int index) { return index; },
		.onChanged = nullptr,
		.onFinalChanged = [=](int index) {
			TriangleGramSettings::getInstance().setWideMultiplier(
				kMinSize + index * kStep);
			ShowRestartPrompt(controller);
		},
		.formatLabel = [=](int index) {
			return QString::number(kMinSize + index * kStep, 'f', 2);
		},
	});

	builder.addSkip();
	builder.addDividerText(tr::tri_SettingsWideMultiplierDescription());
	builder.addSkip();
}

void BuildContextMenuElements(SectionBuilder &builder, TriangleGramSectionBuilder &sectionExtras) {
	auto *settings = &TriangleGramSettings::getInstance();

	builder.addSubsectionTitle(tr::tri_ContextMenuElementsHeader());

	const auto options = std::vector{
		tr::tri_SettingsContextMenuItemHidden(tr::now),
		tr::tri_SettingsContextMenuItemShown(tr::now),
		tr::tri_SettingsContextMenuItemExtended(tr::now),
	};

	sectionExtras.addChooseButton({
		.id = u"trianglegram/showReactionsPanelInContextMenu"_q,
		.title = tr::tri_SettingsContextMenuReactionsPanel(),
		.boxTitle = tr::tri_SettingsContextMenuTitle(),
		.initialSelection = static_cast<int>(settings->showReactionsPanelInContextMenu()),
		.options = options,
		.setter = [](int i) { TriangleGramSettings::getInstance().setShowReactionsPanelInContextMenu(static_cast<ContextMenuVisibility>(i)); },
		.icon = { &st::menuIconReactions },
	});
	sectionExtras.addChooseButton({
		.id = u"trianglegram/showViewsPanelInContextMenu"_q,
		.title = tr::tri_SettingsContextMenuViewsPanel(),
		.boxTitle = tr::tri_SettingsContextMenuTitle(),
		.initialSelection = static_cast<int>(settings->showViewsPanelInContextMenu()),
		.options = options,
		.setter = [](int i) { TriangleGramSettings::getInstance().setShowViewsPanelInContextMenu(static_cast<ContextMenuVisibility>(i)); },
		.icon = { &st::menuIconShowInChat },
	});
	sectionExtras.addChooseButton({
		.id = u"trianglegram/showHideMessageInContextMenu"_q,
		.title = tr::tri_ContextHideMessage(),
		.boxTitle = tr::tri_SettingsContextMenuTitle(),
		.initialSelection = static_cast<int>(settings->showHideMessageInContextMenu()),
		.options = options,
		.setter = [](int i) { TriangleGramSettings::getInstance().setShowHideMessageInContextMenu(static_cast<ContextMenuVisibility>(i)); },
		.icon = { &st::menuIconClear },
	});
	sectionExtras.addChooseButton({
		.id = u"trianglegram/showUserMessagesInContextMenu"_q,
		.title = tr::tri_UserMessagesMenuText(),
		.boxTitle = tr::tri_SettingsContextMenuTitle(),
		.initialSelection = static_cast<int>(settings->showUserMessagesInContextMenu()),
		.options = options,
		.setter = [](int i) { TriangleGramSettings::getInstance().setShowUserMessagesInContextMenu(static_cast<ContextMenuVisibility>(i)); },
		.icon = { &st::menuIconTTL },
	});
	sectionExtras.addChooseButton({
		.id = u"trianglegram/showMessageDetailsInContextMenu"_q,
		.title = tr::tri_MessageDetailsPC(),
		.boxTitle = tr::tri_SettingsContextMenuTitle(),
		.initialSelection = static_cast<int>(settings->showMessageDetailsInContextMenu()),
		.options = options,
		.setter = [](int i) { TriangleGramSettings::getInstance().setShowMessageDetailsInContextMenu(static_cast<ContextMenuVisibility>(i)); },
		.icon = { &st::menuIconInfo },
	});
	sectionExtras.addChooseButton({
		.id = u"trianglegram/showRepeatMessageInContextMenu"_q,
		.title = tr::tri_RepeatMessage(),
		.boxTitle = tr::tri_SettingsContextMenuTitle(),
		.initialSelection = static_cast<int>(settings->showRepeatMessageInContextMenu()),
		.options = options,
		.setter = [](int i) { TriangleGramSettings::getInstance().setShowRepeatMessageInContextMenu(static_cast<ContextMenuVisibility>(i)); },
		.icon = { &st::triRepeatMenuIcon },
	});
	if (settings->filtersEnabled()) {
		sectionExtras.addChooseButton({
			.id = u"trianglegram/showAddFilterInContextMenu"_q,
			.title = tr::tri_RegexFilterQuickAdd(),
			.boxTitle = tr::tri_SettingsContextMenuTitle(),
			.initialSelection = static_cast<int>(settings->showAddFilterInContextMenu()),
			.options = options,
			.setter = [](int i) { TriangleGramSettings::getInstance().setShowAddFilterInContextMenu(static_cast<ContextMenuVisibility>(i)); },
			.icon = { &st::menuIconAddToFolder },
		});
	}

	builder.addSkip();
	builder.addDividerText(tr::tri_SettingsContextMenuDescription());
	builder.addSkip();
}

void BuildMessageFieldElements(SectionBuilder &builder, TriangleGramSectionBuilder &sectionExtras) {
	builder.addSubsectionTitle(tr::tri_MessageFieldElementsHeader());

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showAttachButtonInMessageField"_q,
		.title = tr::tri_MessageFieldElementAttach(),
		.getter = &TriangleGramSettings::showAttachButtonInMessageField,
		.setter = &TriangleGramSettings::setShowAttachButtonInMessageField,
		.icon = { &st::messageFieldAttachIcon },
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showCommandsButtonInMessageField"_q,
		.title = tr::tri_MessageFieldElementCommands(),
		.getter = &TriangleGramSettings::showCommandsButtonInMessageField,
		.setter = &TriangleGramSettings::setShowCommandsButtonInMessageField,
		.icon = { &st::messageFieldCommandsIcon },
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showAutoDeleteButtonInMessageField"_q,
		.title = tr::tri_MessageFieldElementTTL(),
		.getter = &TriangleGramSettings::showAutoDeleteButtonInMessageField,
		.setter = &TriangleGramSettings::setShowAutoDeleteButtonInMessageField,
		.icon = { &st::messageFieldTTLIcon },
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showEmojiButtonInMessageField"_q,
		.title = tr::tri_MessageFieldElementEmoji(),
		.getter = &TriangleGramSettings::showEmojiButtonInMessageField,
		.setter = &TriangleGramSettings::setShowEmojiButtonInMessageField,
		.icon = { &st::messageFieldEmojiIcon },
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showMicrophoneButtonInMessageField"_q,
		.title = tr::tri_MessageFieldElementVoice(),
		.getter = &TriangleGramSettings::showMicrophoneButtonInMessageField,
		.setter = &TriangleGramSettings::setShowMicrophoneButtonInMessageField,
		.icon = { &st::messageFieldVoiceIcon },
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showGiftButtonInMessageField"_q,
		.title = tr::lng_profile_action_short_gift(),
		.getter = &TriangleGramSettings::showGiftButtonInMessageField,
		.setter = &TriangleGramSettings::setShowGiftButtonInMessageField,
		.icon = { &st::settingsButtonIconGift },
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showAiEditorButtonInMessageField"_q,
		.title = tr::lng_ai_compose_title(),
		.getter = &TriangleGramSettings::showAiEditorButtonInMessageField,
		.setter = &TriangleGramSettings::setShowAiEditorButtonInMessageField,
		.icon = { &st::messageFieldCocoonAiIcon },
	});

	sectionExtras.addSectionDivider();
}

void BuildMessageFieldPopups(SectionBuilder &builder, TriangleGramSectionBuilder &sectionExtras) {
	builder.addSubsectionTitle(tr::tri_MessageFieldPopupsHeader());

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showAttachPopup"_q,
		.title = tr::tri_MessageFieldElementAttach(),
		.getter = &TriangleGramSettings::showAttachPopup,
		.setter = &TriangleGramSettings::setShowAttachPopup,
		.icon = { &st::messageFieldAttachIcon },
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showEmojiPopup"_q,
		.title = tr::tri_MessageFieldElementEmoji(),
		.getter = &TriangleGramSettings::showEmojiPopup,
		.setter = &TriangleGramSettings::setShowEmojiPopup,
		.icon = { &st::messageFieldEmojiIcon },
	});
}

const auto kMeta = BuildHelper({
	.id = TriangleGramChats::Id(),
	.parentId = TriangleGramMain::Id(),
	.title = &tr::tri_CategoryChats,
	.icon = &st::menuIconChatBubble,
}, [](SectionBuilder &builder) {
	auto sectionExtras = TriangleGramSectionBuilder(builder);
	const auto previewState = std::make_shared<PreviewState>();

	builder.addSkip();
	BuildStickersAndEmoji(builder, sectionExtras);
	BuildGroupsAndChannels(builder, sectionExtras);
	BuildMarks(builder, sectionExtras, previewState);
	BuildWideMessagesMultiplier(builder, sectionExtras, previewState);
	BuildContextMenuElements(builder, sectionExtras);
	BuildMessageFieldElements(builder, sectionExtras);
	BuildMessageFieldPopups(builder, sectionExtras);
	builder.addSkip();
});

}

rpl::producer<QString> TriangleGramChats::title() {
	return tr::tri_CategoryChats();
}

TriangleGramChats::TriangleGramChats(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

void TriangleGramChats::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

Type TriangleGramChatsId() {
	return TriangleGramChats::Id();
}

}
