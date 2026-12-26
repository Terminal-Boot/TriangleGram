// Copyright @Radolyn, 2026
#pragma once

#include "settings/settings_common.h"
#include "settings/settings_common_session.h"

namespace Window {
class SessionController;
}

namespace Settings {

class TriangleGramOther : public Section<TriangleGramOther> {
public:
	TriangleGramOther(QWidget *parent, not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

private:
	void setupContent();
};

[[nodiscard]] Type TriangleGramOtherId();

}
