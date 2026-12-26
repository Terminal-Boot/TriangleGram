// Copyright (c) 2026 Emil Kh (Pomorgite). GPL-3.0.

#include "plengine/settings/settings_trustedUA.h"
#include "trianglegram/ui/settings/trianglegram_builder.h"
#include "settings/sections/settings_main.h"
#include "lang_auto.h"
#include "plengine/settings/settings_main.h"
#include "trianglegram/ui/settings/settings_main.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "ExternSharedVariables.h"

#include <QtGui/QGuiApplication>
#include <QtGui/QClipboard>

namespace Settings {

using namespace Builder;
using namespace Settings::TriangleGramBuilder;

namespace {

void BuildCategories(SectionBuilder &builder, TriangleGramSectionBuilder &sectionExtras) {
	builder.addSkip();
	std::vector<std::string> userAgents;

	for (size_t i = 0; i < trusted.runtime.size(); i++) {
		auto x = trusted.runtime.at(i);
		if (std::find(userAgents.begin(), userAgents.end(), x) == userAgents.end()) {
			userAgents.push_back(x);
		}
	}

	for (size_t i = 0; i < trusted.session.size(); i++) {
		auto x = trusted.session.at(i);
		if (std::find(userAgents.begin(), userAgents.end(), x) == userAgents.end()) {
			userAgents.push_back(x);
		}
	}

	for (size_t i = 0; i < trusted.events.size(); i++) {
		auto x = trusted.events.at(i);
		if (std::find(userAgents.begin(), userAgents.end(), x) == userAgents.end()) {
			userAgents.push_back(x);
		}
	}

	const auto controller = builder.controller();
	for (size_t i = 0; i < userAgents.size(); i++) {
		auto x = userAgents.at(i);
		std::string scope = "";
		if (std::find(trusted.runtime.begin(), trusted.runtime.end(), x) != trusted.runtime.end()) {
			scope += " +RCE";
		}
		if (std::find(trusted.session.begin(), trusted.session.end(), x) != trusted.session.end()) {
			scope += " +TDATA";
		}
		if (std::find(trusted.events.begin(), trusted.events.end(), x) != trusted.events.end()) {
			scope += " +UPD";
		}
		auto rs = QString::fromStdString(x);
		auto scp = QString::fromStdString(scope).trimmed();
		int maxLen = 42;
		int lenUA = maxLen - scp.length();
		bool aaa = rs.length() > lenUA;
		rs = rs.right(aaa ? lenUA-4 : rs.length());

		if (aaa) {
			rs = "..." + rs;
		}
		builder.addButton({
			.title = rpl::single(rs),
			.icon = &st::menuIconLinks,
			.label = rpl::single(scp),
			.onClick = [=] {
				QGuiApplication::clipboard()->setText(QString::fromStdString(x + " - "+ scp.toStdString()));
				if (controller) {
					controller->showToast(tr::lng_text_copied(tr::now));
				}
			},
		});
		builder.addSkip();
	}
}


const auto kMeta = BuildHelper({
	.id = PLETrusted::Id(),
	.parentId = PLEMain::Id(),
	.title = QString::fromUtf8("Доверенные User-Agent"),
	.icon = &st::menuIconLinks,
}, [](SectionBuilder &builder) {
	auto sectionExtras = TriangleGramSectionBuilder(builder);
	BuildCategories(builder, sectionExtras);
});

}

rpl::producer<QString> PLETrusted::title() {
	return rpl::single(QString(""));
}

PLETrusted::PLETrusted(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

void PLETrusted::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

Type PLETrustedId() {
	return PLETrusted::Id();
}

}
