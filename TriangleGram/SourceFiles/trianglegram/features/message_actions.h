#pragma once

#include <QtCore/QDir>
#include <QtCore/QSettings>

namespace Ui {
class PopupMenu;
}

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

inline int QuickActionSlot(int slot) {
	if (slot < 0 || slot >= 5) return 0;
	static constexpr int defaults[] = { 1, 2, 3, 4, 7 };
	auto settings = QSettings(QDir::current().absoluteFilePath(
		"tdata/message-actions.ini"), QSettings::IniFormat);
	const auto value = settings.value(QString("quick/%1").arg(slot), defaults[slot]).toInt();
	return (value >= 0 && value <= 7) ? value : 0;
}

inline bool SetQuickActionSlot(int slot, int action) {
	if (slot < 0 || slot >= 5 || action < 0 || action > 7) return false;
	auto settings = QSettings(QDir::current().absoluteFilePath(
		"tdata/message-actions.ini"), QSettings::IniFormat);
	settings.setValue(QString("quick/%1").arg(slot), action);
	settings.sync();
	return settings.status() == QSettings::NoError;
}

void AddQuickMessageActions(Ui::PopupMenu *menu);

}
