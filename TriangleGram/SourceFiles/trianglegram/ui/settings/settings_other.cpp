#include "trianglegram/ui/settings/settings_other.h"

#include "boxes/abstract_box.h"
#include "core/application.h"
#include "lang/lang_text_entity.h"
#include "lang_auto.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "trianglegram/trianglegram_settings.h"
#include "trianglegram/ui/settings/settings_main.h"
#include "trianglegram/ui/settings/settings_trianglegram_utils.h"
#include "trianglegram/ui/settings/trianglegram_builder.h"
#include "ui/boxes/confirm_box.h"
#include "ui/integration.h"
#include "ui/painter.h"
#include "ui/rect.h"
#include "ui/text/text_utilities.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"

namespace Settings {

using namespace Builder;
using namespace TriangleGramBuilder;

namespace {

void BuildCrashReporting(SectionBuilder &builder, TriangleGramSectionBuilder &sectionExtras) {
#ifndef TDESKTOP_DISABLE_AUTOUPDATE
	builder.addSkip();
	builder.addSubsectionTitle(tr::tri_CategoryOther());

	sectionExtras.addSettingToggle({
		.id = u"trianglegram/crashReporting"_q,
		.altIds = { u"trianglegram/crashlytics"_q },
		.title = tr::tri_CrashReporting(),
		.getter = &TriangleGramSettings::crashReporting,
		.setter = &TriangleGramSettings::setCrashReporting,
		.icon = { &st::menuIconReport },
	});
	builder.addSkip();
	builder.addDividerText(tr::tri_CrashReportingDescription());
#endif
}

void BuildOtherThings(SectionBuilder &builder) {
	const auto controller = builder.controller();

	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(QString::fromUtf8("Системная интеграция и сброс")));
	builder.addButton({
		.id = u"trianglegram/registerUrlScheme"_q,
		.title = tr::tri_RegisterURLScheme(),
		.icon = { &st::menuIconLink },
		.onClick = [=] {
			Core::Application::RegisterUrlScheme();
			controller->showToast(tr::lng_box_done(tr::now));
		},
	});
	builder.addButton({
		.id = u"trianglegram/resetSettings"_q,
		.title = tr::tri_ResetSettings(),
		.icon = { &st::menuIconRestore },
		.onClick = [=] {
			controller->show(Ui::MakeConfirmBox({
				.text = tr::tri_ResetSettingsConfirmation(tr::rich),
				.confirmed = [=](Fn<void()> &&close) {
					TriangleGramSettings::reset();
					controller->showToast(tr::lng_box_done(tr::now));
					close();
				},
				.confirmText = tr::lng_box_yes(),
			}));
		},
	});
	builder.addSkip();
}

const auto kMeta = BuildHelper({
	.id = TriangleGramOther::Id(),
	.parentId = TriangleGramMain::Id(),
	.title = &tr::tri_CategoryOther,
	.icon = &st::menuIconFave,
}, [](SectionBuilder &builder) {
	auto sectionExtras = TriangleGramSectionBuilder(builder);

	BuildCrashReporting(builder, sectionExtras);
	BuildOtherThings(builder);
});

}

rpl::producer<QString> TriangleGramOther::title() {
	return tr::tri_CategoryOther();
}

TriangleGramOther::TriangleGramOther(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

void TriangleGramOther::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

Type TriangleGramOtherId() {
	return TriangleGramOther::Id();
}

}
