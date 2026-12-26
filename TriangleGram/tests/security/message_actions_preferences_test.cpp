#include "trianglegram/features/message_actions.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QTemporaryDir>
#include <cstdlib>
#include <cstdio>

void Check(bool value) { if (!value) std::abort(); }

int main(int argc, char *argv[]) {
	QCoreApplication application(argc, argv);
	QTemporaryDir profile;
	Check(profile.isValid() && QDir::setCurrent(profile.path()));
	using namespace TriangleGram;
	for (const auto outgoing : { false, true }) {
		for (const auto right : { false, true }) {
			Check(GetMessageAction(outgoing, right) == MessageAction::Default);
		}
	}
	Check(SetMessageAction(false, false, MessageAction::Reply));
	Check(SetMessageAction(true, false, MessageAction::Edit));
	Check(SetMessageAction(false, true, MessageAction::Copy));
	Check(SetMessageAction(true, true, MessageAction::Forward));
	Check(GetMessageAction(false, false) == MessageAction::Reply);
	Check(GetMessageAction(true, false) == MessageAction::Edit);
	Check(GetMessageAction(false, true) == MessageAction::Copy);
	Check(GetMessageAction(true, true) == MessageAction::Forward);
	Check(!SetMessageAction(false, false, MessageAction(-1)));
	Check(!SetMessageAction(false, false, MessageAction(100)));
	Check(GetMessageAction(false, false) == MessageAction::Reply);
	Check(QuickActionSlot(0) == 1 && QuickActionSlot(4) == 7);
	Check(SetQuickActionSlot(0, 6));
	Check(QuickActionSlot(0) == 6 && QuickActionSlot(1) == 2);
	Check(!SetQuickActionSlot(5, 1) && !SetQuickActionSlot(-1, 1));
	Check(!SetQuickActionSlot(0, 8));
	{
		auto file = QSettings("tdata/message-actions.ini", QSettings::IniFormat);
		file.setValue("left/incoming", 2147483647);
		file.setValue("right/incoming", "broken");
		file.setValue("quick/0", -1);
		file.sync();
	}
	Check(GetMessageAction(false, false) == MessageAction::Default);
	Check(GetMessageAction(false, true) == MessageAction::Default);
	Check(QuickActionSlot(0) == 0);
	Check(GetMessageAction(true, false) == MessageAction::Edit);
	puts("PASS independent mouse/direction preferences, quick slots, persistence and invalid configuration");
}
