#pragma once

#include "base/timer.h"

class QImage;
class QWidget;

namespace Test {

inline constexpr auto kDefaultStageTimeout = crl::time(10000);
inline constexpr auto kStartupStageTimeout = crl::time(30000);

struct Stage {
	QString name;
	Fn<QString()> skipReason;
	Fn<void()> run;
	Fn<bool()> until;
	Fn<void()> then;
	crl::time timeout = kDefaultStageTimeout;
	Fn<QString()> timeoutDetails;
};

class Runner final {
public:
	void add(Stage stage);

	void addGated(Fn<QString()> gate, Fn<void()> compose);

	void addRecovery(Stage stage);

	void waitEvent(
		const QString &event,
		crl::time timeout = kStartupStageTimeout);
	void waitForSessionReady(crl::time timeout = kStartupStageTimeout);
	void waitForChatsLoaded(crl::time timeout = kStartupStageTimeout);
	void waitForChatsLoadedStrict(crl::time timeout = kStartupStageTimeout);

	void actOnWidget(
		const QString &name,
		Fn<QWidget*()> resolve,
		Fn<void(QWidget*)> action,
		Fn<bool(QWidget*)> ready = {},
		crl::time timeout = kDefaultStageTimeout,
		Fn<QString(QWidget*)> readinessDetails = {});

	void captureWidget(
		const QString &name,
		Fn<QWidget*()> resolve,
		Fn<bool(QWidget*)> ready = {},
		crl::time timeout = kDefaultStageTimeout,
		Fn<QString(QWidget*)> readinessDetails = {});

	void captureAndInspect(
		const QString &name,
		Fn<QWidget*()> resolve,
		Fn<bool(QWidget*)> ready,
		Fn<void(QWidget*, const QImage &)> inspect,
		crl::time timeout = kDefaultStageTimeout,
		Fn<QString(QWidget*)> readinessDetails = {},
		Fn<QString()> skipReason = {});

	void onFinish(Fn<void()> callback);

	[[nodiscard]] bool empty() const;

	void start();

private:
	void tick();
	void beginStage();
	void completeStage();
	void finish();

	std::vector<Stage> _stages;
	std::vector<Fn<QString()>> _inheritedGates;
	int _index = 0;
	bool _started = false;
	bool _finished = false;
	crl::time _stageStarted = 0;
	base::Timer _ticker;
	base::Timer _watchdog;
	std::vector<Fn<void()>> _onFinish;

};

void SetupScenario(not_null<Runner*> runner);

void RegisterScenarioProvider(Fn<bool(not_null<Runner*>)> provider);

enum class FinishReleasePath {
	Timeout,
	Watchdog,
	Complete,
	CompleteWithTeardown,
	SkipAll,
	LateRegister,
};

void AppendFinishReleaseSelfTest(
	not_null<Runner*> runner,
	FinishReleasePath path,
	bool registerRelease = true);

}
