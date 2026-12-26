#pragma once

#include "mtproto/sender.h"

namespace Main {
class Session;
}

namespace Wallet {

class Onramp final {
public:
	explicit Onramp(not_null<Main::Session*> session);

	void requestSessionUrl(
		const QString &address,
		const QString &baseCurrency,
		Fn<void(QString)> done);

private:
	struct Request {
		QString address;
		QString baseCurrency;
		QString provider;
		Fn<void(QString)> done;
	};

	void requestProviders();
	void requestBaseCurrencies();
	void createSession(bool withBaseCurrency);
	void finish(const QString &url);

	MTP::Sender _api;
	std::optional<Request> _request;
	mtpRequestId _requestId = 0;

};

}
