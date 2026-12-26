#pragma once

#include "base/basic_types.h"

#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtWidgets/QWidget>

namespace Test {

class Runner;

struct BoxShellButtons {
	QPointer<QWidget> root;
	QPointer<QWidget> match;
	int shellButtons = 0;
	int shellRoundButtons = 0;
	int contentRoundButtons = 0;
	QStringList labels;
	QString refusal;
	QString identity;
	bool present = false;
	bool disabled = false;
	bool hidden = false;

	[[nodiscard]] bool matched() const {
		return match != nullptr;
	}
};

[[nodiscard]] BoxShellButtons ReadBoxButtons(
	QWidget *box,
	const QString &label);

[[nodiscard]] bool BoxButtonReady(QWidget *box, const QString &label);

[[nodiscard]] bool BoxButtonDisabled(QWidget *box, const QString &label);
[[nodiscard]] bool BoxButtonHidden(QWidget *box, const QString &label);

[[nodiscard]] QString BoxButtonDetails(QWidget *box, const QString &label);

bool ClickBoxButton(QWidget *box, const QString &label);

void AppendBoxButtonClickSelfTest(not_null<Runner*> runner);

void AppendButtonStateSelfTest(not_null<Runner*> runner);

}
