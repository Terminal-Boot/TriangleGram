#pragma once

#include "base/basic_types.h"
#include "mtproto/mtp_instance.h"
#include "tl/tl_boxed.h"

namespace Test {

class Runner;

struct ControlledRpcDelivery {
	enum class Route {
		Rejected,
		Success,
		Error,
		Stale,
	};

	Route route = Route::Rejected;
	bool registeredBefore = false;
	bool registeredAfter = false;
	bool invokedProcessCallback = false;
	QString diagnosis;
};

template <typename Result>
[[nodiscard]] QString DiagnoseControlledRpcResult(const mtpBuffer &buffer) {
	static_assert(tl::is_boxed_v<Result>);
	if (buffer.isEmpty()) {
		return u"empty reply buffer"_q;
	}
	auto result = Result();
	auto from = buffer.constData();
	const auto end = from + buffer.size();
	if (!result.read(from, end)) {
		return u"reply does not decode as the expected boxed result"_q;
	} else if (from != end) {
		return u"reply has trailing words after the boxed result leftover=%1"_q.arg(
			int(end - from));
	}
	return QString();
}

template <typename Request>
[[nodiscard]] ControlledRpcDelivery DeliverControlledRpcPrepared(
		not_null<MTP::Instance*> instance,
		mtpRequestId requestId,
		const mtpBuffer &reply) {
	static_assert(tl::is_boxed_v<Request>);
	static_assert(tl::is_boxed_v<typename Request::ResponseType>);

	auto delivery = ControlledRpcDelivery();
	delivery.registeredBefore = instance->hasCallback(requestId);
	delivery.diagnosis = DiagnoseControlledRpcResult<
		typename Request::ResponseType>(reply);
	if (!delivery.diagnosis.isEmpty()) {
		delivery.registeredAfter = instance->hasCallback(requestId);
		return delivery;
	} else if (!delivery.registeredBefore) {
		delivery.diagnosis = u"request is not registered"_q;
		delivery.registeredAfter = false;
		return delivery;
	}
	auto response = MTP::Response();
	response.reply = reply;
	response.requestId = requestId;
	instance->processCallback(response);
	delivery.invokedProcessCallback = true;
	delivery.route = ControlledRpcDelivery::Route::Success;
	delivery.registeredAfter = instance->hasCallback(requestId);
	return delivery;
}

template <typename Request>
[[nodiscard]] ControlledRpcDelivery DeliverControlledRpcSuccess(
		not_null<MTP::Instance*> instance,
		mtpRequestId requestId,
		const typename Request::ResponseType &result) {
	static_assert(tl::is_boxed_v<Request>);
	static_assert(tl::is_boxed_v<typename Request::ResponseType>);

	auto buffer = mtpBuffer();
	result.write(buffer);
	return DeliverControlledRpcPrepared<Request>(
		instance,
		requestId,
		buffer);
}

template <typename Request>
[[nodiscard]] ControlledRpcDelivery DeliverControlledRpcStale(
		not_null<MTP::Instance*> instance,
		mtpRequestId requestId,
		const typename Request::ResponseType &result) {
	static_assert(tl::is_boxed_v<Request>);
	static_assert(tl::is_boxed_v<typename Request::ResponseType>);

	auto buffer = mtpBuffer();
	result.write(buffer);
	auto delivery = ControlledRpcDelivery();
	delivery.registeredBefore = instance->hasCallback(requestId);
	delivery.diagnosis = DiagnoseControlledRpcResult<
		typename Request::ResponseType>(buffer);
	if (!delivery.diagnosis.isEmpty()) {
		delivery.registeredAfter = instance->hasCallback(requestId);
		return delivery;
	}
	auto response = MTP::Response();
	response.reply = buffer;
	response.requestId = requestId;
	instance->processCallback(response);
	delivery.invokedProcessCallback = true;
	delivery.route = ControlledRpcDelivery::Route::Stale;
	delivery.registeredAfter = instance->hasCallback(requestId);
	return delivery;
}

[[nodiscard]] ControlledRpcDelivery DeliverControlledRpcError(
	not_null<MTP::Instance*> instance,
	mtpRequestId requestId,
	int code,
	const QString &type);

void AppendControlledRpcSelfTest(not_null<Runner*> runner);

}
