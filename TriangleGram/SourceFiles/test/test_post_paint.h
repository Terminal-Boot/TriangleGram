#pragma once

#include "base/basic_types.h"
#include "base/weak_ptr.h"
#include "test/test_log.h"

#include <QtCore/QPointer>
#include <QtCore/QString>

#include <memory>
#include <vector>

class QWidget;

namespace Test {

class Runner;

struct PostPaintSample {
	int seq = 0;
	crl::time paintAt = 0;
	crl::time lastPaintAt = 0;
	int covered = 0;
	crl::time lo = 0;
	crl::time hi = 0;
};

[[nodiscard]] QString PostPaintSampleText(const PostPaintSample &sample);

[[nodiscard]] QString PostPaintSampleText(
	const PostPaintSample &sample,
	NumberFormat format);

struct PostPaintStop {
	QString reason;
	int seq = 0;
	bool pending = false;
	int samples = 0;
	int paints = 0;
	int ignored = 0;
	int dropped = 0;
};

[[nodiscard]] QString PostPaintStopText(
	const QString &name,
	const PostPaintStop &stop,
	NumberFormat format);

enum class PostPaintReceiptKind {
	Product,
	Untracked,
	Capture,
};

struct PostPaintReceipt {
	int index = 0;
	crl::time at = 0;
	PostPaintReceiptKind kind = PostPaintReceiptKind::Product;
};

[[nodiscard]] QString PostPaintReceiptText(const PostPaintReceipt &receipt);

struct PostPaintFirstReceipt {
	PostPaintReceipt receipt;
	QString refusal;

	[[nodiscard]] bool received() const;
};

class PostPaintCaptureScope final {
public:
	[[nodiscard]] bool capturing() const;

private:
	friend class PostPaintSampler;

	int _depth = 0;

};

class PostPaintSampler final : public base::has_weak_ptr {
public:
	PostPaintSampler(
		QString name,
		not_null<QWidget*> owner,
		Fn<void(int seq)> sample,
		std::shared_ptr<PostPaintCaptureScope> scope = nullptr);
	~PostPaintSampler();

	void sampleDuring(crl::time from, crl::time till);
	void grabFreeDuring(crl::time from, crl::time till);

	[[nodiscard]] int mark() const;
	[[nodiscard]] std::vector<PostPaintSample> samplesSince(int mark) const;

	[[nodiscard]] int receiptMark() const;
	[[nodiscard]] std::vector<PostPaintReceipt> receiptsSince(int mark) const;

	[[nodiscard]] PostPaintFirstReceipt firstReceiptSince(
		int mark,
		PostPaintReceiptKind kind = PostPaintReceiptKind::Product) const;

	[[nodiscard]] bool pending() const;

	[[nodiscard]] QString stopReason() const;
	[[nodiscard]] QString details() const;

private:
	struct Window {
		crl::time from = 0;
		crl::time till = 0;
	};

	void paintReceived();
	void receive(crl::time at, PostPaintReceiptKind kind);
	void post();
	void runPending();
	void finish(const QString &reason);

	[[nodiscard]] bool sampling(crl::time now) const;
	[[nodiscard]] bool grabFree(crl::time now) const;

	const QString _name;
	const QPointer<QWidget> _owner;
	const Fn<void(int)> _sample;
	const std::shared_ptr<PostPaintCaptureScope> _scope;
	QPointer<QObject> _filter;
	std::vector<Window> _windows;
	std::vector<Window> _grabFree;
	std::vector<PostPaintSample> _samples;
	std::vector<PostPaintReceipt> _receipts;
	QString _stopReason;
	crl::time _pendingFirstAt = 0;
	crl::time _pendingLastAt = 0;
	crl::time _longest = 0;
	int _pendingCovered = 0;
	int _paints = 0;
	int _ignored = 0;
	int _dropped = 0;
	bool _pending = false;
	bool _sampling = false;

};

void AppendPostPaintSamplerSelfTest(not_null<Runner*> runner);

}
