#pragma once

#include "base/weak_ptr.h"

#include <memory>
#include <optional>
#include <vector>

namespace wallet_engine {
struct SendResult;
struct WalletClient;
struct WalletClientConfig;
struct WalletLifecycle;
}

namespace Main {
class Session;
}

namespace Wallet {

class Api;
class VaultRuntime;

enum class SecretReadFailure : uchar {
	None,
	Locked,
	Missing,
	Unreadable,
};

struct EngineError {
	QString message;

	std::exception_ptr underlying;

	SecretReadFailure secret = SecretReadFailure::None;
};

class EngineSecretStores final {
public:
	class Recording final {
	public:
		explicit Recording(not_null<EngineSecretStores*> stores);
		Recording(const Recording &other) = delete;
		Recording &operator=(const Recording &other) = delete;
		~Recording();

	private:
		EngineSecretStores *_previous = nullptr;

	};

	[[nodiscard]] Recording record();

	static void Remember(const QString &storageKey);

	[[nodiscard]] std::vector<QString> take();

private:
	std::vector<QString> _keys;

};

class SecretReadWatch final {
public:
	SecretReadWatch();
	SecretReadWatch(const SecretReadWatch &other) = delete;
	SecretReadWatch &operator=(const SecretReadWatch &other) = delete;
	~SecretReadWatch();

	[[nodiscard]] SecretReadFailure failure() const;

	static void MarkFailed(SecretReadFailure failure);

private:
	SecretReadWatch *_previous = nullptr;
	SecretReadFailure _failure = SecretReadFailure::None;

};

[[nodiscard]] SecretReadFailure ProtectedSecretFailure(
	const EngineError &error);

[[nodiscard]] std::optional<int64> DecimalInt64(const std::string &value);

enum class TransferSubmissionOutcome {
	Accepted,
	Rejected,
	Uncertain,
};

struct TransferSubmissionAnswer {
	TransferSubmissionOutcome outcome = TransferSubmissionOutcome::Uncertain;
	QString diagnostic;
};

struct TransferSubmissionData {
	QByteArray normal;
	std::optional<QByteArray> gasless;
};

class TransferSubmission final
	: public std::enable_shared_from_this<TransferSubmission> {
public:
	using Submit = Fn<void(
		TransferSubmissionData data,
		Fn<void(TransferSubmissionAnswer)> done)>;

	explicit TransferSubmission(Submit submit);

	class Recording final {
	public:
		Recording(
			std::shared_ptr<TransferSubmission> submission,
			std::optional<QByteArray> gasless);
		Recording(const Recording &other) = delete;
		Recording &operator=(const Recording &other) = delete;
		~Recording();

	private:
		std::shared_ptr<TransferSubmission> _previous;
		std::optional<QByteArray> _previousGasless;

	};

	[[nodiscard]] Recording record(
		std::optional<QByteArray> gasless = std::nullopt);

	[[nodiscard]] static std::shared_ptr<TransferSubmission> Current();

	[[nodiscard]] static std::optional<QByteArray> CurrentGasless();

	void submit(
		TransferSubmissionData data,
		Fn<void(TransferSubmissionAnswer)> done);

private:
	const Submit _submit;

};

class Engine final : public base::has_weak_ptr {
public:
	Engine(not_null<Main::Session*> session, not_null<Api*> api);
	~Engine();

	[[nodiscard]] not_null<Main::Session*> session() const {
		return _session;
	}

	[[nodiscard]] auto lifecycle()
		-> std::shared_ptr<wallet_engine::WalletLifecycle>;

	void startClient(const wallet_engine::WalletClientConfig &config);
	[[nodiscard]] auto client() const
		-> std::shared_ptr<wallet_engine::WalletClient>;

	[[nodiscard]] VaultRuntime &vault() const;

	void stopClient(Fn<void()> done);

	void dropStoredSecrets(EngineSecretStores &stores);

	template <typename Job, typename Done>
	void run(Job job, Done done, Fn<void(EngineError)> fail) {
		Enqueue(_worker, Package(
			base::make_weak(this),
			_vault,
			_accountId,
			privateAccess(),
			std::move(job),
			std::move(done),
			std::move(fail)));
	}

	template <typename Job, typename Done>
	void runLocal(Job job, Done done, Fn<void(EngineError)> fail) {
		Enqueue(_localWorker, Package(
			base::make_weak(this),
			_vault,
			_accountId,
			privateAccess(),
			std::move(job),
			std::move(done),
			std::move(fail)));
	}

	template <typename Job, typename Done>
	void runQuick(Job job, Done done, Fn<void(EngineError)> fail) {
		crl::async(Package(
			base::make_weak(this),
			_vault,
			_accountId,
			privateAccess(),
			std::move(job),
			std::move(done),
			std::move(fail)));
	}

private:
	class StatuslessHost;
	class PlatformHost;
	struct Worker;
	struct PrivateAccess {
		quint32 epoch = 0;
		bool used = false;
	};

	[[nodiscard]] std::shared_ptr<PrivateAccess> privateAccess() const;
	[[nodiscard]] static bool PrivateResultCurrent(
		const VaultRuntime &vault,
		uint64 accountId,
		const PrivateAccess &access);
	[[nodiscard]] static EngineError PrivateAccessError();
	static thread_local PrivateAccess *_privateAccess;

	static void Execute(
		base::weak_ptr<Engine> weak,
		const std::shared_ptr<PrivateAccess> &access,
		FnMut<void()> job,
		Fn<void(EngineError)> fail);

	template <typename Job, typename Done>
	[[nodiscard]] static FnMut<void()> Package(
			base::weak_ptr<Engine> weak,
			std::shared_ptr<VaultRuntime> vault,
			uint64 accountId,
			std::shared_ptr<PrivateAccess> access,
			Job job,
			Done done,
			Fn<void(EngineError)> fail) {
		auto wrapped = [
			weak,
			vault,
			accountId,
			access,
			fail,
			job = std::move(job),
			done = std::move(done)
		]() mutable {
			if constexpr (std::is_void_v<std::invoke_result_t<Job>>) {
				job();
				crl::on_main(weak, [
					vault,
					accountId,
					access,
					fail,
					done = std::move(done)
				] {
					if (PrivateResultCurrent(*vault, accountId, *access)) {
						done();
					} else {
						fail(PrivateAccessError());
					}
				});
			} else {
				auto result = job();
				crl::on_main(weak, [
					vault,
					accountId,
					access,
					fail,
					done = std::move(done),
					result = std::move(result)
				]() mutable {
					if (std::is_same_v<decltype(result), wallet_engine::SendResult>
						|| PrivateResultCurrent(*vault, accountId, *access)) {
						done(std::move(result));
					} else {
						fail(PrivateAccessError());
					}
				});
			}
		};
		return [
			weak,
			access,
			wrapped = std::move(wrapped),
			fail = std::move(fail)
		]() mutable {
			Execute(weak, access, std::move(wrapped), std::move(fail));
		};
	}

	static void Enqueue(
		std::unique_ptr<Worker> &worker,
		FnMut<void()> task);
	static void WorkerLoop(not_null<Worker*> worker);

	const not_null<Main::Session*> _session;
	const uint64 _accountId;
	std::shared_ptr<StatuslessHost> _statuslessHost;
	const std::shared_ptr<VaultRuntime> _vault;
	std::shared_ptr<PlatformHost> _platformHost;
	std::shared_ptr<wallet_engine::WalletLifecycle> _lifecycle;
	std::shared_ptr<wallet_engine::WalletClient> _client;
	std::unique_ptr<Worker> _worker;
	std::unique_ptr<Worker> _localWorker;
	rpl::lifetime _lifetime;

};

}
