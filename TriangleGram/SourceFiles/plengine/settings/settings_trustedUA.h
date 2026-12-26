// Copyright (c) 2026 Emil Kh (Pomorgite). GPL-3.0.
#pragma once

#include "settings/settings_common.h"
#include "settings/settings_common_session.h"

namespace Window {
class Controller;
class SessionController;
}

namespace Settings {

class PLETrusted : public Section<PLETrusted> {
public:
	PLETrusted(QWidget *parent, not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

private:
	void setupContent();
};

[[nodiscard]] Type PLETrustedId();

}
