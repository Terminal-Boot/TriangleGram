#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QString>

#include <optional>
#include <vector>

namespace Gram {

struct StreamEndpoint {
	QString host;
	QString requestTarget;
	int port = 0;
};

enum class StreamEventKind {
	Unknown,
	AccountState,
	Transactions,
	TraceInvalidated,
};

struct StreamEvent {
	StreamEventKind kind = StreamEventKind::Unknown;
	std::vector<QString> accounts;
};

[[nodiscard]] std::optional<StreamEndpoint> ParseStreamEndpoint(
	const QString &url);
[[nodiscard]] QString StreamEndpointLabel(const StreamEndpoint &endpoint);
[[nodiscard]] StreamEvent ParseStreamEvent(const QByteArray &frame);
[[nodiscard]] QByteArray StreamSubscribeMessage(
	const QString &account,
	quint32 id);
[[nodiscard]] QByteArray StreamPingMessage(quint32 id);

}
