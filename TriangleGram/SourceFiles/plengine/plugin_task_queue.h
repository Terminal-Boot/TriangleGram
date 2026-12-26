#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <utility>

namespace PLEngine {

class PluginTaskQueue final {
public:
	using Task = std::function<void()>;
	using Generation = std::uint64_t;

	~PluginTaskQueue() { close(); }

	bool grant() {
		const auto lock = std::lock_guard(_mutex);
		return !_closed && !_access->allowed.exchange(true, std::memory_order_acq_rel);
	}

	void revoke() {
		auto discarded = std::queue<Task>();
		{
			const auto lock = std::lock_guard(_mutex);
			_access->allowed.store(false, std::memory_order_release);
			_access->generation.fetch_add(1, std::memory_order_acq_rel);
			_tasks.swap(discarded);
		}
	}

	bool allowed() const {
		return _access->allowed.load(std::memory_order_acquire);
	}

	Generation generation() const {
		return _access->generation.load(std::memory_order_acquire);
	}

	bool current(Generation generation) const {
		return Current(*_access, generation);
	}

	bool push(const Task &task) {
		{
			const auto lock = std::lock_guard(_mutex);
			if (_closed || !allowed()) return false;
			_tasks.push([access = _access, generation = generation(), task] {
				if (Current(*access, generation)) task();
			});
		}
		_ready.notify_one();
		return true;
	}

	bool waitPop(Task &task) {
		auto lock = std::unique_lock(_mutex);
		_ready.wait(lock, [&] { return _closed || !_tasks.empty(); });
		if (_closed) return false;
		auto next = std::move(_tasks.front());
		_tasks.pop();
		lock.unlock();
		task = std::move(next);
		return true;
	}

	void close() {
		auto discarded = std::queue<Task>();
		{
			const auto lock = std::lock_guard(_mutex);
			if (_closed) return;
			_closed = true;
			_access->allowed.store(false, std::memory_order_release);
			_access->generation.fetch_add(1, std::memory_order_acq_rel);
			_tasks.swap(discarded);
		}
		_ready.notify_all();
	}

	std::queue<Task> *legacyQueue() { return &_tasks; }

private:
	struct Access {
		std::atomic<bool> allowed = false;
		std::atomic<Generation> generation = 0;
	};

	static bool Current(const Access &access, Generation generation) {
		return access.allowed.load(std::memory_order_acquire)
			&& access.generation.load(std::memory_order_acquire) == generation;
	}

	const std::shared_ptr<Access> _access = std::make_shared<Access>();
	std::mutex _mutex;
	std::condition_variable _ready;
	std::queue<Task> _tasks;
	bool _closed = false;
};

}
