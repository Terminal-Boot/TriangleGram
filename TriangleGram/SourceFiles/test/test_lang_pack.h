#pragma once

#include "base/basic_types.h"

#include <QtCore/QByteArray>
#include <QtCore/QString>
#include <rpl/lifetime.h>

#include <memory>
#include <vector>

namespace Test {

class Runner;


struct LangOverride {
	QByteArray key;
	QString value;
};

struct LangFrozenValue {
	QByteArray key;
	ushort index = 0;
	QString value;
	QString original;
	bool wasNonDefault = false;
	crl::time atMs = 0;
};

enum class LangRestoreFault {
	None,
	LeaveOneInstalled,
	SuppressNotification,
};

class LangPackFixture final {
public:
	~LangPackFixture();

	[[nodiscard]] bool installed() const;
	[[nodiscard]] QString refusal() const;

	[[nodiscard]] const LangFrozenValue *frozen(const QByteArray &key) const;

	void checkInstalled(const QString &what);
	void checkRestored(const QString &what);

	void remove();

private:
	LangPackFixture() = default;

	[[nodiscard]] static std::shared_ptr<LangPackFixture> Install(
		not_null<Runner*> runner,
		std::vector<LangOverride> overrides,
		LangRestoreFault fault);

	[[nodiscard]] QString certifyRefusal() const;

	bool _installed = false;
	bool _wasInstalled = false;
	QString _refusal;
	LangRestoreFault _fault = LangRestoreFault::None;
	std::vector<LangOverride> _overrides;
	std::vector<LangFrozenValue> _frozen;
	QString _frozenId;
	QString _frozenBaseId;
	QString _frozenName;
	QString _frozenNativeName;
	QByteArray _frozenSnapshot;
	int _updatedFires = 0;
	rpl::lifetime _updatedLifetime;

	friend std::shared_ptr<LangPackFixture> InstallLangPack(
		not_null<Runner*> runner,
		std::vector<LangOverride> overrides);
	friend void AppendLangPackSelfTest(
		not_null<Runner*> runner,
		LangRestoreFault fault);

};

[[nodiscard]] std::shared_ptr<LangPackFixture> InstallLangPack(
	not_null<Runner*> runner,
	std::vector<LangOverride> overrides);

void AppendLangPackSelfTest(
	not_null<Runner*> runner,
	LangRestoreFault fault = LangRestoreFault::None);

}
