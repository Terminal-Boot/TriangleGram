#pragma once


#include "base/basic_types.h"

#include <optional>

namespace MTP {
class Instance;
namespace details {
class SerializedRequest;
}
}

namespace Test {


void NoteLangRead(ushort key);

[[nodiscard]] std::optional<double> OverrideAppConfigDouble(
	const QString &key);
[[nodiscard]] std::optional<bool> OverrideAppConfigBool(const QString &key);
[[nodiscard]] std::optional<QString> OverrideAppConfigString(
	const QString &key);

[[nodiscard]] bool HoldRequest(
	not_null<MTP::Instance*> instance,
	const MTP::details::SerializedRequest &request);

class SendingScope final {
public:
	explicit SendingScope(not_null<MTP::Instance*> instance);
	SendingScope(const SendingScope &) = delete;
	SendingScope &operator=(const SendingScope &) = delete;
	~SendingScope();

	[[nodiscard]] bool held() const {
		return _held;
	}

private:
	bool _held = false;

};

void SetLangReadObserver(void (*observer)(ushort key));
void SetAppConfigDoubleOverride(
	std::optional<double> (*override)(const QString &key));
void SetAppConfigBoolOverride(
	std::optional<bool> (*override)(const QString &key));
void SetAppConfigStringOverride(
	std::optional<QString> (*override)(const QString &key));
void SetRequestHolder(bool (*holder)(
	not_null<MTP::Instance*> instance,
	const MTP::details::SerializedRequest &request));

[[nodiscard]] bool HoldInstanceUntilExit(not_null<MTP::Instance*> instance);

}
