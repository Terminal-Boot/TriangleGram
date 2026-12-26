// Copyright @Radolyn, 2026
#include "trianglegram/ui/settings/settings_appearance.h"

#include "lang_auto.h"
#include "trianglegram/trianglegram_settings.h"
#include "trianglegram/trianglegram_ui_settings.h"
#include "trianglegram/ui/modern_ui.h"
#include "trianglegram/ui/boxes/font_selector.h"
#include "trianglegram/ui/components/avatar_corners_preview.h"
#include "trianglegram/ui/components/icon_picker.h"
#include "trianglegram/ui/settings/trianglegram_builder.h"
#include "trianglegram/ui/settings/settings_trianglegram_utils.h"
#include "trianglegram/ui/settings/settings_main.h"
#include "inline_bots/bot_attach_web_view.h"
#include "main/main_session.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "styles/style_trianglegram_icons.h"
#include "styles/style_trianglegram_styles.h"
#include "styles/style_dialogs.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "ui/painter.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/padding_wrap.h"
#include "ui/wrap/vertical_layout.h"
#include "window/themes/window_theme.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"

#include <QtGui/QLinearGradient>
#include <QtGui/QPainterPath>
#include <QtGui/QtEvents>
#include <array>

namespace Settings {

using namespace Builder;
using namespace TriangleGramBuilder;

namespace {

bool HasDrawerBots(not_null<Window::SessionController*> controller) {
	const auto bots = &controller->session().attachWebView();
	for (const auto &bot : bots->attachBots()) {
		if (!bot.inMainMenu || !bot.media) {
			continue;
		}
		return true;
	}
	return false;
}

void BuildAppIcon(SectionBuilder &builder, TriangleGramSectionBuilder &sectionExtras) {
	builder.addSubsectionTitle({
		.id = u"trianglegram/appIcon"_q,
		.title = tr::tri_AppIconHeader(),
	});

	builder.add([](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		return {
			.widget = object_ptr<IconPicker>(ctx.container),
			.margin = st::settingsButtonNoIcon.padding,
		};
	});

#if defined Q_OS_WIN || defined Q_OS_MAC
	builder.addDivider();
	builder.addSkip();
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/hideNotificationBadge"_q,
		.title = tr::tri_HideNotificationBadge(),
		.getter = &TriangleGramSettings::hideNotificationBadge,
		.setter = &TriangleGramSettings::setHideNotificationBadge,
	});
	builder.addSkip();
	builder.addDividerText(tr::tri_HideNotificationBadgeDescription());
	builder.addSkip();
#else
    builder.addDivider();
    builder.addSkip();
#endif
}

void BuildAvatarCorners(SectionBuilder &builder, TriangleGramSectionBuilder &sectionExtras) {
	auto *settings = &TriangleGramSettings::getInstance();
	const auto controller = builder.controller();

	const auto mapRadius = [](int val)
	{
		if (val == 0) {
			return tr::tri_AvatarCornersSquare(tr::now).toUpper();
		} else if (val == TriangleGramUiSettings::kMaxAvatarCorners) {
			return tr::tri_AvatarCornersCircle(tr::now).toUpper();
		}
		return QString::number(val);
	};

	builder.add([=](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		const auto container = ctx.container;
		auto title = object_ptr<Ui::FlatLabel>(
			container,
			tr::tri_AvatarCorners(),
			st::defaultSubsectionTitle);
		const auto titleRaw = title.data();

		const auto badge = Ui::CreateChild<Ui::PaddingWrap<Ui::FlatLabel>>(
			container,
			object_ptr<Ui::FlatLabel>(
				container,
				settings->avatarCornersValue() | rpl::map(mapRadius),
				st::settingsPremiumNewBadge),
			st::triBetaBadgePadding);
		badge->show();
		badge->setAttribute(Qt::WA_TransparentForMouseEvents);
		badge->paintRequest() | rpl::on_next([=] {
			auto p = QPainter(badge);
			auto hq = PainterHighQualityEnabler(p);
			p.setPen(Qt::NoPen);
			p.setBrush(st::windowBgActive);
			const auto r = st::triBetaBadgePadding.left();
			p.drawRoundedRect(badge->rect(), r, r);
		}, badge->lifetime());

		titleRaw->geometryValue() | rpl::on_next([=](QRect geometry) {
			badge->moveToLeft(
				geometry.x()
					+ titleRaw->textMaxWidth()
					+ st::settingsPremiumNewBadgePosition.x(),
				geometry.y()
					+ (geometry.height() - badge->height()) / 2);
		}, badge->lifetime());

		return {
			.widget = std::move(title),
			.margin = st::defaultSubsectionTitlePadding,
		};
	}, [] {
		return SearchEntry{
			.id = u"trianglegram/avatarCorners"_q,
			.title = tr::tri_AvatarCorners(tr::now),
		};
	});

	auto *previewRaw = static_cast<AvatarCornersPreview*>(nullptr);
	builder.add([&](const Builder::WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		auto preview = object_ptr<AvatarCornersPreview>(
			ctx.container,
			controller);
		previewRaw = preview.data();
		const auto vMargin = st::settingsButtonNoIcon.padding
			- st::defaultDialogRow.padding;
		return {
			.widget = std::move(preview),
			.margin = QMargins(0, vMargin.top(), 0, vMargin.bottom()),
		};
	});

	sectionExtras.addSlider({
		.id = u"trianglegram/avatarCornersSlider"_q,
		.title = rpl::single(QString()),
		.showTitle = false,
		.steps = TriangleGramUiSettings::kMaxAvatarCorners + 1,
		.current = settings->avatarCorners(),
		.onChanged = [=](int val) {
			TriangleGramSettings::getInstance().setAvatarCorners(val);
			if (previewRaw) {
				previewRaw->update();
			}
		},
		.onFinalChanged = [=](int val) {
			TriangleGramSettings::getInstance().setAvatarCorners(val);
			ShowRestartPrompt(controller);
		},
	});

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/singleCornerRadius"_q,
		.title = tr::tri_SingleCornerRadius(),
		.getter = &TriangleGramSettings::singleCornerRadius,
		.setter = &TriangleGramSettings::setSingleCornerRadius,
	});

	builder.addSkip();
	builder.addDividerText(tr::tri_SingleCornerRadiusDescription());
	builder.addSkip();
}

void BuildModernUi(SectionBuilder &builder, TriangleGramSectionBuilder &sectionExtras) {
	const auto controller = builder.controller();
	auto *settings = &TriangleGramSettings::getInstance();

	builder.addSubsectionTitle(rpl::single(QString::fromUtf8("Современный интерфейс")));

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/modernUi"_q,
		.title = rpl::single(QString::fromUtf8("Современный интерфейс")),
		.getter = &TriangleGramSettings::modernUi,
		.setter = &TriangleGramSettings::setModernUi,
	});

	builder.scope([&] {
		sectionExtras.addSettingToggle({
			.id = u"trianglegram/floatingComposeBar"_q,
			.title = rpl::single(QString::fromUtf8("Парящее поле ввода сообщений")),
			.getter = &TriangleGramSettings::floatingComposeBar,
			.setter = &TriangleGramSettings::setFloatingComposeBar,
		});
		sectionExtras.addSettingToggle({
			.id = u"trianglegram/frostedChatBars"_q,
			.title = rpl::single(QString::fromUtf8("Эффект стекла в панели чата")),
			.getter = &TriangleGramSettings::frostedChatBars,
			.setter = &TriangleGramSettings::setFrostedChatBars,
		});
	}, settings->modernUiValue());

	const auto applyModernTheme = [controller](const QString &path, bool night) {
		if (!controller) {
			return;
		}
		if (Window::Theme::IsNightMode() == night) {
			Window::Theme::ApplyDefaultWithPath(path);
			Window::Theme::KeepApplied();
		} else {
			Window::Theme::ToggleNightModeWithConfirmation(
				&controller->window(),
				[=] {
					Window::Theme::ToggleNightMode(path);
					Window::Theme::KeepApplied();
				});
		}
	};

	struct ThemeCardItem {
		QString name;
		QString subtitle;
		QString path;
		bool night = true;
		QColor bg;
		QColor msgIn;
		QColor msgOut;
		QColor accent;
	};

	class ThemeGalleryWidget final : public Ui::RpWidget {
	public:
		ThemeGalleryWidget(
			QWidget *parent,
			Fn<void(const QString&, bool)> applyCallback)
		: Ui::RpWidget(parent)
		, _apply(std::move(applyCallback))
		, _items({
			ThemeCardItem{
				QString::fromUtf8("Графит"),
				QString::fromUtf8("Глубокий тёмный"),
				u":/gui/graphite.tdesktop-theme"_q,
				true,
				QColor(0x0e, 0x0f, 0x12),
				QColor(0x16, 0x18, 0x1e),
				QColor(0x24, 0x2b, 0x36),
				QColor(0x6f, 0x7f, 0x96),
			},
			ThemeCardItem{
				QString::fromUtf8("Обсидиан"),
				QString::fromUtf8("Тёмный аметист"),
				u":/gui/obsidian.tdesktop-theme"_q,
				true,
				QColor(0x15, 0x0f, 0x21),
				QColor(0x26, 0x1c, 0x39),
				QColor(0x51, 0x2f, 0x86),
				QColor(0x87, 0x52, 0xda),
			},
			ThemeCardItem{
				QString::fromUtf8("GTA 6"),
				QString::fromUtf8("Неон Vice City"),
				u":/gui/gta6.tdesktop-theme"_q,
				true,
				QColor(0x15, 0x0d, 0x21),
				QColor(0x24, 0x16, 0x36),
				QColor(0x59, 0x1e, 0x5d),
				QColor(0xff, 0x4f, 0x9a),
			},
			ThemeCardItem{
				QString::fromUtf8("Clean Light"),
				QString::fromUtf8("Чистый светлый"),
				u":/gui/clean-light.tdesktop-theme"_q,
				false,
				QColor(0xf3, 0xf6, 0xfb),
				QColor(0xff, 0xff, 0xff),
				QColor(0xdc, 0xeb, 0xff),
				QColor(0x25, 0x63, 0xeb),
			},
		}) {
			setMouseTracking(true);
		}

	protected:
		int resizeGetHeight(int newWidth) override {
			const auto cardH = style::ConvertScale(108);
			const auto gap = style::ConvertScale(10);
			return style::ConvertScale(8) + 2 * cardH + gap + style::ConvertScale(8);
		}

		void paintEvent(QPaintEvent *e) override {
			auto p = QPainter(this);
			auto hq = PainterHighQualityEnabler(p);
			const auto rects = cardRects();
			for (auto i = 0; i < int(_items.size()); ++i) {
				const auto &item = _items[i];
				const auto r = rects[i];
				const auto hovered = (_hovered == i);
				const auto rad = style::ConvertScale(14);
				TriangleGram::ModernUi::PaintGlassPill(
					p,
					r,
					rad,
					item.bg,
					true,
					hovered ? item.accent : QColor());

				const auto pad = style::ConvertScale(10);
				const auto barRect = QRect(
					r.left() + pad,
					r.top() + style::ConvertScale(8),
					r.width() - 2 * pad,
					style::ConvertScale(12));
				p.setPen(Qt::NoPen);
				p.setBrush(item.night ? QColor(255, 255, 255, 18) : QColor(15, 23, 42, 14));
				p.drawRoundedRect(barRect, barRect.height() / 2., barRect.height() / 2.);

				const auto msgInRect = QRect(
					r.left() + pad,
					barRect.bottom() + style::ConvertScale(7),
					int((r.width() - 2 * pad) * 0.62),
					style::ConvertScale(14));
				p.setBrush(item.msgIn);
				p.drawRoundedRect(msgInRect, style::ConvertScale(6), style::ConvertScale(6));

				const auto msgOutW = int((r.width() - 2 * pad) * 0.56);
				const auto msgOutRect = QRect(
					r.right() - pad - msgOutW,
					msgInRect.bottom() + style::ConvertScale(5),
					msgOutW,
					style::ConvertScale(14));
				p.setBrush(item.msgOut);
				p.drawRoundedRect(msgOutRect, style::ConvertScale(6), style::ConvertScale(6));

				const auto dotSize = style::ConvertScale(8);
				const auto textY = r.bottom() - style::ConvertScale(38);
				p.setBrush(item.accent);
				p.drawEllipse(
					r.left() + pad,
					textY + (st::semiboldFont->height - dotSize) / 2,
					dotSize,
					dotSize);

				p.setFont(st::semiboldFont);
				p.setPen(item.night ? QColor(244, 246, 250) : QColor(15, 23, 42));
				p.drawText(
					QRect(
						r.left() + pad + dotSize + style::ConvertScale(6),
						textY,
						r.width() - 2 * pad - dotSize - style::ConvertScale(6),
						st::semiboldFont->height),
					Qt::AlignLeft | Qt::AlignVCenter,
					item.name);

				p.setFont(st::normalFont);
				p.setPen(item.night ? QColor(158, 166, 184) : QColor(90, 102, 122));
				p.drawText(
					QRect(
						r.left() + pad,
						textY + st::semiboldFont->height + style::ConvertScale(1),
						r.width() - 2 * pad,
						st::normalFont->height),
					Qt::AlignLeft | Qt::AlignVCenter,
					item.subtitle);
			}
		}

		void mouseMoveEvent(QMouseEvent *e) override {
			const auto idx = hitTest(e->pos());
			if (_hovered != idx) {
				_hovered = idx;
				setCursor((_hovered >= 0) ? style::cur_pointer : style::cur_default);
				update();
			}
		}

		void leaveEventHook(QEvent *e) override {
			if (_hovered != -1) {
				_hovered = -1;
				setCursor(style::cur_default);
				update();
			}
		}

		void mousePressEvent(QMouseEvent *e) override {
			if (e->button() == Qt::LeftButton) {
				const auto idx = hitTest(e->pos());
				if (idx >= 0 && idx < int(_items.size()) && _apply) {
					_apply(_items[idx].path, _items[idx].night);
				}
			}
		}

	private:
		std::array<QRect, 4> cardRects() const {
			const auto side = style::ConvertScale(16);
			const auto gap = style::ConvertScale(10);
			const auto top = style::ConvertScale(8);
			const auto cardH = style::ConvertScale(108);
			const auto cardW = std::max(style::ConvertScale(60), (width() - 2 * side - gap) / 2);
			return {
				QRect(side, top, cardW, cardH),
				QRect(side + cardW + gap, top, cardW, cardH),
				QRect(side, top + cardH + gap, cardW, cardH),
				QRect(side + cardW + gap, top + cardH + gap, cardW, cardH),
			};
		}

		int hitTest(QPoint pos) const {
			const auto rects = cardRects();
			for (auto i = 0; i < int(rects.size()); ++i) {
				if (rects[i].contains(pos)) {
					return i;
				}
			}
			return -1;
		}

		Fn<void(const QString&, bool)> _apply;
		std::array<ThemeCardItem, 4> _items;
		int _hovered = -1;
	};

	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(QString::fromUtf8("Встроенные темы TriangleGram")));
	builder.add([=](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		return {
			.widget = object_ptr<ThemeGalleryWidget>(ctx.container, applyModernTheme),
		};
	});

	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
}

void BuildAppearance(SectionBuilder &builder, TriangleGramSectionBuilder &sectionExtras) {
	auto *settings = &TriangleGramSettings::getInstance();

	builder.addSubsectionTitle(tr::tri_CategoryAppearance());

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/materialSwitches"_q,
		.altIds = { u"trianglegram/newSwitchStyle"_q },
		.title = tr::tri_MaterialSwitches(),
		.getter = &TriangleGramSettings::materialSwitches,
		.setter = &TriangleGramSettings::setMaterialSwitches,
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/disableCustomBackgrounds"_q,
		.altIds = { u"trianglegram/customThemes"_q },
		.title = tr::tri_DisableCustomBackgrounds(),
		.getter = &TriangleGramSettings::disableCustomBackgrounds,
		.setter = &TriangleGramSettings::setDisableCustomBackgrounds,
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/hidePremiumStatuses"_q,
		.title = tr::tri_HidePremiumStatuses(),
		.getter = &TriangleGramSettings::hidePremiumStatuses,
		.setter = &TriangleGramSettings::setHidePremiumStatuses,
	});

	const auto controller = builder.controller();
	builder.addButton({
		.id = u"trianglegram/monoFont"_q,
		.title = tr::tri_MonospaceFont(),
		.st = &st::settingsButtonNoIcon,
		.label = rpl::single(
			settings->monoFont().isEmpty()
				? tr::tri_FontDefault(tr::now)
				: settings->monoFont()),
		.onClick = [=] {
			TriangleGramUi::FontSelectorBox::Show(
				controller,
				[=](const QString &font) {
					TriangleGramSettings::getInstance().setMonoFont(font);
				});
		},
	});

	sectionExtras.addSectionDivider();
}

void BuildChatFolders(SectionBuilder &builder, TriangleGramSectionBuilder &sectionExtras) {
	builder.addSubsectionTitle(tr::tri_ChatFoldersHeader());

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/hideNotificationCounters"_q,
		.altIds = { u"trianglegram/tabCounter"_q },
		.title = tr::tri_HideNotificationCounters(),
		.getter = &TriangleGramSettings::hideNotificationCounters,
		.setter = &TriangleGramSettings::setHideNotificationCounters,
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/hideAllChatsFolder"_q,
		.altIds = { u"trianglegram/hideAllChats"_q },
		.title = tr::tri_HideAllChats(),
		.getter = &TriangleGramSettings::hideAllChatsFolder,
		.setter = &TriangleGramSettings::setHideAllChatsFolder,
	});

	sectionExtras.addSectionDivider();
}

void BuildTrayElements(SectionBuilder &builder, TriangleGramSectionBuilder &sectionExtras) {
	builder.addSubsectionTitle(tr::tri_TrayElementsHeader());

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showGhostToggleInTray"_q,
		.title = tr::tri_EnableGhostModeTray(),
		.getter = &TriangleGramSettings::showGhostToggleInTray,
		.setter = &TriangleGramSettings::setShowGhostToggleInTray,
	});

#if defined Q_OS_WIN || defined Q_OS_MAC
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showStreamerToggleInTray"_q,
		.title = tr::tri_EnableStreamerModeTray(),
		.getter = &TriangleGramSettings::showStreamerToggleInTray,
		.setter = &TriangleGramSettings::setShowStreamerToggleInTray,
	});
#endif

	sectionExtras.addSectionDivider();
}

void BuildDrawerElements(SectionBuilder &builder, TriangleGramSectionBuilder &sectionExtras) {
	builder.addSubsectionTitle(tr::tri_DrawerElementsHeader());

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showMyProfileInDrawer"_q,
		.title = tr::lng_menu_my_profile(),
		.getter = &TriangleGramSettings::showMyProfileInDrawer,
		.setter = &TriangleGramSettings::setShowMyProfileInDrawer,
		.icon = { &st::menuIconProfile },
	});

	const auto controller = builder.controller();
	if (controller && HasDrawerBots(controller)) {
		sectionExtras.addSettingToggle({
			.id = u"trianglegram/showBotsInDrawer"_q,
			.title = tr::lng_filters_type_bots(),
			.getter = &TriangleGramSettings::showBotsInDrawer,
			.setter = &TriangleGramSettings::setShowBotsInDrawer,
			.icon = { &st::menuIconBot },
		});
	}

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showNewGroupInDrawer"_q,
		.title = tr::lng_create_group_title(),
		.getter = &TriangleGramSettings::showNewGroupInDrawer,
		.setter = &TriangleGramSettings::setShowNewGroupInDrawer,
		.icon = { &st::menuIconGroups },
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showNewChannelInDrawer"_q,
		.title = tr::lng_create_channel_title(),
		.getter = &TriangleGramSettings::showNewChannelInDrawer,
		.setter = &TriangleGramSettings::setShowNewChannelInDrawer,
		.icon = { &st::menuIconChannel },
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showContactsInDrawer"_q,
		.title = tr::lng_menu_contacts(),
		.getter = &TriangleGramSettings::showContactsInDrawer,
		.setter = &TriangleGramSettings::setShowContactsInDrawer,
		.icon = { &st::menuIconUserShow },
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showCallsInDrawer"_q,
		.title = tr::lng_menu_calls(),
		.getter = &TriangleGramSettings::showCallsInDrawer,
		.setter = &TriangleGramSettings::setShowCallsInDrawer,
		.icon = { &st::menuIconPhone },
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showSavedMessagesInDrawer"_q,
		.title = tr::lng_saved_messages(),
		.getter = &TriangleGramSettings::showSavedMessagesInDrawer,
		.setter = &TriangleGramSettings::setShowSavedMessagesInDrawer,
		.icon = { &st::menuIconSavedMessages },
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showLReadToggleInDrawer"_q,
		.title = tr::tri_LReadMessages(),
		.getter = &TriangleGramSettings::showLReadToggleInDrawer,
		.setter = &TriangleGramSettings::setShowLReadToggleInDrawer,
		.icon = { &st::triLReadMenuIcon },
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showSReadToggleInDrawer"_q,
		.title = tr::tri_SReadMessages(),
		.getter = &TriangleGramSettings::showSReadToggleInDrawer,
		.setter = &TriangleGramSettings::setShowSReadToggleInDrawer,
		.icon = { &st::triSReadMenuIcon },
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showNightModeToggleInDrawer"_q,
		.title = tr::lng_menu_night_mode(),
		.getter = &TriangleGramSettings::showNightModeToggleInDrawer,
		.setter = &TriangleGramSettings::setShowNightModeToggleInDrawer,
		.icon = { &st::menuIconNightMode },
	});
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showGhostToggleInDrawer"_q,
		.title = tr::tri_GhostModeToggle(),
		.getter = &TriangleGramSettings::showGhostToggleInDrawer,
		.setter = &TriangleGramSettings::setShowGhostToggleInDrawer,
		.icon = { &st::triGhostIcon },
	});

#if defined Q_OS_WIN || defined Q_OS_MAC
	sectionExtras.addSettingToggle({
		.id = u"trianglegram/showStreamerToggleInDrawer"_q,
		.title = tr::tri_StreamerModeToggle(),
		.getter = &TriangleGramSettings::showStreamerToggleInDrawer,
		.setter = &TriangleGramSettings::setShowStreamerToggleInDrawer,
		.icon = { &st::triStreamerModeMenuIcon },
	});
#endif

	builder.addSkip();
}

const auto kMeta = BuildHelper({
	.id = TriangleGramAppearance::Id(),
	.parentId = TriangleGramMain::Id(),
	.title = &tr::tri_CategoryAppearance,
	.icon = &st::menuIconPalette,
}, [](SectionBuilder &builder) {
	auto sectionExtras = TriangleGramSectionBuilder(builder);

	builder.addSkip();
	BuildModernUi(builder, sectionExtras);
	BuildAppIcon(builder, sectionExtras);
	BuildAvatarCorners(builder, sectionExtras);
	BuildAppearance(builder, sectionExtras);
	BuildChatFolders(builder, sectionExtras);
	BuildTrayElements(builder, sectionExtras);
	BuildDrawerElements(builder, sectionExtras);
	builder.addSkip();
});

}

rpl::producer<QString> TriangleGramAppearance::title() {
	return tr::tri_CategoryAppearance();
}

TriangleGramAppearance::TriangleGramAppearance(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

void TriangleGramAppearance::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

Type TriangleGramAppearanceId() {
	return TriangleGramAppearance::Id();
}

}
