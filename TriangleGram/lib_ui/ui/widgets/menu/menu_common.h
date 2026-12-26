#pragma once

namespace Ui::Menu {

enum class TriggeredSource {
	Mouse,
	Keyboard,
};

struct CallbackData {
	QAction *action = nullptr;
	int actionTop = 0;
	TriggeredSource source;
	int index = 0;
	bool selected = false;
	bool preventClose = false;
};

not_null<QAction*> CreateAction(
	QWidget *parent,
	const QString &text,
	Fn<void()> &&callback);

}
