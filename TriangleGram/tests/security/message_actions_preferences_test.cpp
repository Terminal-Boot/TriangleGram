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
	{
		auto legacy = QSettings("tdata/message-actions.ini", QSettings::IniFormat);
		legacy.setValue("quick/0", 6);
		legacy.setValue("quick/4", 7);
		legacy.sync();
		Check(legacy.status() == QSettings::NoError);
	}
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
	{
		auto file = QSettings("tdata/message-actions.ini", QSettings::IniFormat);
		file.setValue("left/incoming", 2147483647);
		file.setValue("right/incoming", "broken");
		Check(file.value("quick/0").toInt() == 6);
		file.sync();
	}
	Check(GetMessageAction(false, false) == MessageAction::Default);
	Check(GetMessageAction(false, true) == MessageAction::Default);
	Check(GetMessageAction(true, false) == MessageAction::Edit);
	puts("PASS independent mouse/direction preferences, legacy settings, persistence and invalid configuration");
}
