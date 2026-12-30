#pragma once

#include <QtCore/QDir>
#include <QtCore/QSettings>

namespace TriangleGram {

enum class MessageAction {
	Default,
	Reply,
	React,
	Edit,
	Copy,
	Forward,
	None,
};

inline QString MessageActionKey(bool outgoing, bool right) {
	return QString(right ? "right/" : "left/") + (outgoing ? "outgoing" : "incoming");
}

inline MessageAction GetMessageAction(bool outgoing, bool right) {
	auto settings = QSettings(QDir::current().absoluteFilePath(
		"tdata/message-actions.ini"), QSettings::IniFormat);
	const auto value = settings.value(MessageActionKey(outgoing, right), 0).toInt();
	return (value >= 0 && value <= int(MessageAction::None))
		? MessageAction(value) : MessageAction::Default;
}

inline bool SetMessageAction(bool outgoing, bool right, MessageAction action) {
	if (int(action) < 0 || int(action) > int(MessageAction::None)) return false;
	auto settings = QSettings(QDir::current().absoluteFilePath(
		"tdata/message-actions.ini"), QSettings::IniFormat);
	settings.setValue(MessageActionKey(outgoing, right), int(action));
	settings.sync();
	return settings.status() == QSettings::NoError;
}

}
