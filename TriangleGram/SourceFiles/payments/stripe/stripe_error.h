#pragma once

#include <QtCore/QString>

class QJsonObject;

namespace Stripe {

class Error {
public:
	enum class Code {
		None = 0,
		JsonParse = -1,
		JsonFormat = -2,
		Network = -3,

		Unknown = 8,
		Connection = 40,
		InvalidRequest = 50,
		API = 60,
		Card = 70,
		Cancellation = 80,
		CheckoutUnknown = 5000,
		CheckoutTooManyAttempts = 5001,
	};

	Error(
		Code code,
		const QString &description,
		const QString &message,
		const QString &parameter = QString())
	: _code(code)
	, _description(description)
	, _message(message)
	, _parameter(parameter) {
	}

	[[nodiscard]] Code code() const;
	[[nodiscard]] QString description() const;
	[[nodiscard]] QString message() const;
	[[nodiscard]] QString parameter() const;

	[[nodiscard]] static Error None();
	[[nodiscard]] static Error DecodedObjectFromResponse(QJsonObject object);

	[[nodiscard]] bool empty() const;
	[[nodiscard]] explicit operator bool() const {
		return !empty();
	}

private:
	Code _code = Code::None;
	QString _description;
	QString _message;
	QString _parameter;

};

}
