#pragma once

#include "base/basic_types.h"

class DocumentData;

namespace Data {
struct FileOrigin;
}

namespace rpl {
class lifetime;
}

namespace Test {

struct TransferSample {
	bool loading = false;
	int64 offset = 0;
	QString text;
};

struct TransferSaveCall {
	int sequence = 0;
	QString targetPath;
	bool autoLoading = false;
	QString source;
};

struct TransferFailure {
	int status = 0;
	bool loading = false;
	int64 offset = 0;
	QString targetPath;
	bool started = false;
};

class DocumentTransfer final {
public:
	DocumentTransfer(
		not_null<DocumentData*> document,
		QString diagnosticTag,
		Fn<void(const TransferFailure &)> failureCallback,
		rpl::lifetime &lifetime);

	void start(Data::FileOrigin origin, QString targetPath);

	[[nodiscard]] TransferSample sample() const;

	[[nodiscard]] std::vector<TransferSaveCall> saveCalls() const;

	[[nodiscard]] std::optional<TransferFailure> failure() const;

private:
	struct State;
	const std::shared_ptr<State> _state;

};

void NotifyDocumentSave(
	not_null<DocumentData*> document,
	const QString &targetPath,
	bool autoLoading);

void NotifyDocumentLoadFailed(
	not_null<DocumentData*> document,
	bool started);

}
