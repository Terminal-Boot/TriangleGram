#pragma once

#include "base/basic_types.h"
#include "test/test_probe.h"

#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtWidgets/QWidget>

#include <optional>
#include <vector>

namespace Ui {
class SeparatePanel;
}

namespace Test {

class Runner;


enum class PanelShowState {
	Hidden,
	ShowCache,
	Live,
};

[[nodiscard]] QString PanelShowStateName(PanelShowState state);

[[nodiscard]] PanelShowState ReadPanelShowState(not_null<QWidget*> panel);

[[nodiscard]] bool PanelShowSettled(
	const QString &name,
	not_null<QWidget*> panel,
	crl::time deadline);


enum class PanelLiveness {
	Shown,
	Settled,
};

[[nodiscard]] QString PanelLivenessName(PanelLiveness liveness);

using PanelList = std::vector<QPointer<QWidget>>;

[[nodiscard]] bool PanelListHolds(const PanelList &list, QWidget *panel);

struct PanelWalkQuery {
	PanelLiveness liveness = PanelLiveness::Settled;
	PanelList exclude;
	std::optional<PanelList> before;
};

struct PanelWalk {
	PanelList panels;
	PanelList added;
	QString refusal;
	PanelLiveness liveness = PanelLiveness::Settled;
	int examined = 0;
	int seen = 0;
	int excluded = 0;
	bool differenced = false;

	[[nodiscard]] bool certified() const {
		return refusal.isEmpty();
	}
};

struct PanelPick {
	QPointer<QWidget> panel;
	QString refusal;

	[[nodiscard]] bool resolved() const {
		return panel != nullptr;
	}
};

[[nodiscard]] DiscriminatingScan MakePanelScan(const QString &name);

[[nodiscard]] PanelWalk WalkPanels(
	not_null<DiscriminatingScan*> scan,
	const PanelWalkQuery &query = {});

[[nodiscard]] PanelList PanelsAdded(
	const PanelList &before,
	const PanelList &after);

[[nodiscard]] PanelPick PickPanel(const PanelList &panels);

[[nodiscard]] QString PanelListText(const PanelList &panels);
[[nodiscard]] QString PanelWalkText(const PanelWalk &reading);

void LogPanelWalk(const QString &name, const PanelWalk &reading);


[[nodiscard]] QString WindowStatesText(Qt::WindowStates states);
[[nodiscard]] QString PanelSizeModeRefusal(Qt::WindowStates states);
[[nodiscard]] Qt::WindowStates PanelSizeModeStates(
	Qt::WindowStates states,
	QSize outer,
	QSize minimum,
	QSize maximum);

struct PanelSizing {
	QPointer<Ui::SeparatePanel> panel;
	QRect outer;
	QRect body;
	QSize request;
	QSize minimum;
	QSize maximum;
	Qt::WindowStates state = Qt::WindowNoState;
	QSize applied;
	QString refusal;
	bool owed = false;
};

[[nodiscard]] PanelSizing GrowPanelInnerHeight(
	not_null<Ui::SeparatePanel*> panel,
	int extra);
[[nodiscard]] bool PanelSizingApplied(const PanelSizing &sizing);
void RestorePanelSizing(PanelSizing &sizing);
[[nodiscard]] bool PanelSizingRestored(const PanelSizing &sizing);

[[nodiscard]] QString PanelSizingText(const PanelSizing &sizing);

void AppendSeparatePanelWalkSelfTest(not_null<Runner*> runner);

}
