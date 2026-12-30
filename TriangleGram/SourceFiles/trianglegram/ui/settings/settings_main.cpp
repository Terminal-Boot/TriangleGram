#include "trianglegram/ui/settings/settings_main.h"

#include "core/version.h"
#include "trianglegram/core_version.h"
#include "lang_auto.h"
#include "main/main_session.h"
#include "plengine/settings/settings_plugins.h"
#include "settings/sections/settings_main.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "styles/style_trianglegram_settings.h"
#include "trianglegram/features/channel_feed.h"
#include "trianglegram/features/streamer_mode/streamer_mode_ext.h"
#include "trianglegram/trianglegram_settings.h"
#include "trianglegram/trianglegram_ui_settings.h"
#include "trianglegram/ui/modern_ui.h"
#include "trianglegram/ui/settings/settings_appearance.h"
#include "trianglegram/ui/settings/settings_chats.h"
#include "trianglegram/ui/settings/settings_filters.h"
#include "trianglegram/ui/settings/settings_general.h"
#include "trianglegram/ui/settings/settings_other.h"
#include "trianglegram/ui/settings/settings_trianglegram.h"
#include "trianglegram/ui/settings/trianglegram_builder.h"
#include "trianglegram/ui/trianglegram_logo.h"
#include "ui/painter.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"

#include <QtGui/QPainterPath>
#include <QtGui/QRadialGradient>

namespace Settings {

using namespace Builder;
using namespace TriangleGramBuilder;

namespace {

void BuildHeroCard(SectionBuilder &builder) {
	builder.add([](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		auto card = object_ptr<Ui::RpWidget>(ctx.container);
		const auto raw = card.data();
		const auto badgeText = TriangleGram::CoreVersionText();
		const auto badgeH = std::max(
			style::ConvertScale(22),
			st::semiboldFont->height + style::ConvertScale(4));
		const auto cardH = style::ConvertScale(110)
			+ st::boxTitle.style.font->height + st::normalFont->height + badgeH;
		raw->resize(raw->width(), cardH);
		raw->paintRequest(
		) | rpl::on_next([=] {
			auto p = QPainter(raw);
			auto hq = PainterHighQualityEnabler(p);
			const auto isDark = (st::windowBg->c.lightness() < 128);
			const auto hInset = style::ConvertScale(14);
			const auto vInset = style::ConvertScale(6);
			const auto bounds = raw->rect().marginsRemoved(
				QMargins(hInset, vInset, hInset, vInset));
			const auto rad = style::ConvertScale(18);
			const auto bgBase = isDark ? st::windowBgOver->c : st::windowBg->c;
			TriangleGram::ModernUi::PaintGlassPill(p, bounds, rad, bgBase, true);

			p.save();
			auto clip = QPainterPath();
			clip.addRoundedRect(QRectF(bounds), rad, rad);
			p.setClipPath(clip);
			auto glow = QRadialGradient(
				QPointF(bounds.center().x(), bounds.top() + style::ConvertScale(20)),
				bounds.width() * 0.72);
			auto g0 = st::windowBgActive->c;
			g0.setAlpha(isDark ? 56 : 36);
			auto g1 = st::windowBgActive->c;
			g1.setAlpha(0);
			glow.setColorAt(0., g0);
			glow.setColorAt(1., g1);
			p.fillRect(bounds, glow);
			p.restore();

			const auto logoSize = style::ConvertScale(56);
			const auto logoX = bounds.center().x() - logoSize / 2;
			const auto logoY = bounds.top() + style::ConvertScale(14);
			const auto image = TriangleGramAssets::currentAppLogoPad();
			if (!image.isNull()) {
				p.setRenderHint(QPainter::SmoothPixmapTransform);
				p.drawImage(QRect(logoX, logoY, logoSize, logoSize), image);
			}

			const auto titleY = logoY + logoSize + style::ConvertScale(8);
			p.setFont(st::boxTitle.style.font);
			p.setPen(st::windowBoldFg);
			const auto textWidth = std::max(0, bounds.width() - style::ConvertScale(28));
			const auto textLeft = bounds.center().x() - textWidth / 2;
			p.drawText(
				QRect(textLeft, titleY, textWidth, st::boxTitle.style.font->height),
				Qt::AlignCenter,
				st::boxTitle.style.font->elided(
					u"TriangleGram v"_q + QString::fromLatin1(AppVersionStr),
					textWidth));

			const auto subY = titleY + st::boxTitle.style.font->height + style::ConvertScale(2);
			p.setFont(st::normalFont);
			p.setPen(st::windowSubTextFg);
			p.drawText(
				QRect(textLeft, subY, textWidth, st::normalFont->height),
				Qt::AlignCenter,
				st::normalFont->elided(
					u"Приватность, Liquid Glass и плагины"_q,
					textWidth));

			p.setFont(st::semiboldFont);
			const auto badgeW = std::min(
				std::max(0, bounds.width() - style::ConvertScale(16)),
				st::semiboldFont->width(badgeText) + style::ConvertScale(18));
			const auto badgeRect = QRect(
				bounds.center().x() - badgeW / 2,
				subY + st::normalFont->height + style::ConvertScale(8),
				badgeW,
				badgeH);
			auto badgeBg = st::windowBgActive->c;
			badgeBg.setAlpha(isDark ? 48 : 34);
			p.setPen(QPen(QColor(st::windowBgActive->c.red(), st::windowBgActive->c.green(), st::windowBgActive->c.blue(), 110), 1.));
			p.setBrush(badgeBg);
			p.drawRoundedRect(QRectF(badgeRect), badgeH / 2., badgeH / 2.);
			p.setPen(st::windowActiveTextFg);
			p.drawText(
				badgeRect,
				Qt::AlignCenter,
				st::semiboldFont->elided(
					badgeText,
					std::max(0, badgeW - style::ConvertScale(12))));
		}, raw->lifetime());
		return { .widget = std::move(card) };
	});
}

void BuildQuickActions(SectionBuilder &builder, TriangleGramSectionBuilder &sectionExtras) {
	const auto session = builder.session();
	const auto controller = builder.controller();
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();

	builder.addSubsectionTitle(rpl::single(QString::fromUtf8("Быстрый доступ")));

	sectionExtras.addToggle({
		.id = u"trianglegram/quickGhost"_q,
		.title = rpl::single(QString::fromUtf8("Режим призрака")),
		.getter = [=] {
			return TriangleGramSettings::ghost(session).isGhostModeActive();
		},
		.setter = [=](bool enabled) {
			TriangleGramSettings::ghost(session).setGhostModeEnabled(enabled);
		},
	});

	sectionExtras.addToggle({
		.id = u"trianglegram/quickStreamer"_q,
		.title = rpl::single(QString::fromUtf8("Режим стримера")),
		.getter = [] {
			return TriangleGram::StreamerExt::Active();
		},
		.setter = [](bool enabled) {
			TriangleGramSettings::getInstance().setStreamerMode(enabled);
			TriangleGram::StreamerExt::SetActive(enabled);
		},
	});

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/quickLiquidGlass"_q,
		.title = rpl::single(QString::fromUtf8("Эффект стекла Liquid Glass")),
		.getter = &TriangleGramSettings::frostedChatBars,
		.setter = &TriangleGramSettings::setFrostedChatBars,
	});

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/quickFloatingCompose"_q,
		.title = rpl::single(QString::fromUtf8("Парящее поле ввода")),
		.getter = &TriangleGramSettings::floatingComposeBar,
		.setter = &TriangleGramSettings::setFloatingComposeBar,
	});

	builder.addButton({
		.id = u"trianglegram/openChannelFeed"_q,
		.title = rpl::single(QString::fromUtf8("Открыть ленту каналов")),
		.icon = { &st::menuIconChannel },
		.onClick = [=] {
			if (controller) {
				TriangleGram::ChannelFeed::Show(controller);
			}
		},
	});
}

void BuildCategories(SectionBuilder &builder) {
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();

	builder.addSubsectionTitle(tr::tri_CategoriesHeader());

	builder.addSectionButton({
		.title = rpl::single(QString::fromUtf8("Приватность и Призрак")),
		.targetSection = TriangleGramGhost::Id(),
		.icon = { &st::menuIconGroupReactions },
	});
	builder.addSectionButton({
		.title = tr::tri_CategoryGeneral(),
		.targetSection = TriangleGramGeneral::Id(),
		.icon = { &st::menuIconShowAll },
	});
	builder.addSectionButton({
		.title = tr::tri_CategoryAppearance(),
		.targetSection = TriangleGramAppearance::Id(),
		.icon = { &st::menuIconPalette },
	});
	builder.addSectionButton({
		.title = tr::tri_CategoryChats(),
		.targetSection = TriangleGramChats::Id(),
		.icon = { &st::menuIconChatBubble },
	});
	builder.addSectionButton({
		.title = tr::tri_CategoryFilters(),
		.targetSection = TriangleGramFilters::Id(),
		.icon = { &st::menuIconTagFilter },
	});
	builder.addSectionButton({
		.title = rpl::single(QString::fromUtf8("Плагины и расширения")),
		.targetSection = PLEPlugins::Id(),
		.icon = { &st::menuIconExperimental },
	});
	builder.addSectionButton({
		.title = tr::tri_CategoryOther(),
		.targetSection = TriangleGramOther::Id(),
		.icon = { &st::menuIconSettings },
	});
	builder.addSkip();
}

const auto kMeta = BuildHelper({
	.id = TriangleGramMain::Id(),
	.parentId = MainId(),
	.title = &tr::tri_Preferences,
	.icon = &st::menuIconPremium,
}, [](SectionBuilder &builder) {
	auto sectionExtras = TriangleGramSectionBuilder(builder);
	builder.addSkip();
	BuildHeroCard(builder);
	BuildQuickActions(builder, sectionExtras);
	BuildCategories(builder);
});

}

rpl::producer<QString> TriangleGramMain::title() {
	return rpl::single(QString::fromUtf8("TriangleGram"));
}

TriangleGramMain::TriangleGramMain(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

void TriangleGramMain::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

Type TriangleGramMainId() {
	return TriangleGramMain::Id();
}

}
