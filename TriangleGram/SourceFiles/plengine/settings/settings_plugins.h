// Copyright (c) 2026 Emil Kh (Pomorgite). GPL-3.0.
#pragma once

#include "settings/settings_common.h"
#include "settings/settings_common_session.h"

namespace Window {
class Controller;
class SessionController;
}

struct PluginData;

namespace Settings {

class PLEPlugins : public Section<PLEPlugins> {
public:
	PLEPlugins(QWidget *parent, not_null<Window::SessionController*> controller);
	~PLEPlugins() override;

	[[nodiscard]] rpl::producer<QString> title() override;

private:
	void setupContent();
	void showPlugin(PluginData plugin);
	void resetContent();
	object_ptr<Ui::VerticalLayout> _content = { nullptr };
	QString _query;
};

[[nodiscard]] Type PLEPluginsId();

}
