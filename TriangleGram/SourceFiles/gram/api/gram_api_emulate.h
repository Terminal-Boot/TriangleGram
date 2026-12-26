#pragma once

#include "base/basic_types.h"
#include "gram/api/gram_api_request.h"

#include <QtCore/QByteArray>
#include <QtCore/QString>

#include <optional>

namespace Gram {

struct EmulatedTrace {
	int64 feeNano = 0;
	QString account;
};

[[nodiscard]] HttpRequest EmulateTraceRequest(const QString &bocBase64);

[[nodiscard]] std::optional<EmulatedTrace> ParseEmulatedTrace(
	const QByteArray &json);

}
