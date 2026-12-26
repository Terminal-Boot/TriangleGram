#pragma once

namespace Main {
class Session;
}

namespace Info::Profile {

enum class FreeCodeRequest {
	Temporary,
	ResetTemporary,
	Permanent,
	ResetPermanent,
};

struct FreeCode {
	QString link;
	TimeId expires = 0;
};

[[nodiscard]] rpl::producer<int> FreeMessagesPriceValue(
	not_null<Main::Session*> session);

void RequestFreeMessagesCode(
	not_null<Main::Session*> session,
	FreeCodeRequest request,
	Fn<void(FreeCode)> done,
	Fn<void(QString)> fail);

}
