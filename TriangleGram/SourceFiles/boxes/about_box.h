#pragma once

#include "ui/layers/generic_box.h"

namespace Window {
class SessionController;
}

void AboutBox(not_null<Ui::GenericBox*> box, Window::SessionController* controller);
void ArchiveHintBox(
	not_null<Ui::GenericBox*> box,
	bool unarchiveOnNewMessage,
	Fn<void()> onUnarchive);

QString telegramFaqLink();
QString currentVersionText();
QString currentVersionShortText();
