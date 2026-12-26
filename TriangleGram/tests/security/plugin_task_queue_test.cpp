#include "plengine/plugin_task_queue.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <future>
#include <stdexcept>
#include <thread>
#include <vector>

namespace {

using Queue = PLEngine::PluginTaskQueue;
using namespace std::chrono_literals;

void Check(bool condition) {
	if (!condition) throw std::runtime_error("Plugin task queue regression");
}

void FifoAndRevocation() {
	auto queue = Queue();
	const auto legacy = queue.legacyQueue();
	Check(!queue.allowed() && !queue.push([] {}));
	Check(queue.grant() && !queue.grant());
	auto order = std::vector<int>();
	for (auto i = 0; i != 100; ++i) Check(queue.push([&, i] { order.push_back(i); }));
	auto task = Queue::Task();
	for (auto i = 0; i != 100; ++i) {
		Check(queue.waitPop(task));
		task();
		Check(order.back() == i);
	}
	Check(queue.push([&] { order.push_back(-1); }));
	Check(queue.waitPop(task));
	Check(queue.push([&] { order.push_back(-2); }));
	const auto generation = queue.generation();
	queue.revoke();
	Check(!queue.allowed() && !queue.current(generation) && legacy->empty());
	Check(queue.grant());
	task();
	Check(order.size() == 100);
	Check(queue.push([&] { order.push_back(100); }));
	Check(queue.waitPop(task));
	task();
	Check(order.back() == 100 && queue.legacyQueue() == legacy);
	queue.close();
	Check(!queue.grant() && !queue.push([] {}) && !queue.waitPop(task));
	queue.close();
}

void ConcurrentProducers() {
	auto queue = Queue();
	Check(queue.grant());
	constexpr auto count = 4000;
	auto seen = std::vector<std::atomic<int>>(count);
	for (auto &value : seen) value.store(0);
	auto consumer = std::async(std::launch::async, [&] {
		auto task = Queue::Task();
		for (auto i = 0; i != count; ++i) {
			Check(queue.waitPop(task));
			task();
		}
	});
	auto producers = std::vector<std::thread>();
	for (auto producer = 0; producer != 4; ++producer) {
		producers.emplace_back([&, producer] {
			for (auto i = producer * 1000; i != (producer + 1) * 1000; ++i) {
				Check(queue.push([&, i] { ++seen[i]; }));
			}
		});
	}
	for (auto &producer : producers) producer.join();
	Check(consumer.wait_for(2s) == std::future_status::ready);
	consumer.get();
	for (const auto &value : seen) Check(value.load() == 1);
}

void CloseAndLifetime() {
	auto queue = Queue();
	Check(queue.grant());
	auto entered = std::promise<void>();
	auto consumer = std::async(std::launch::async, [&] {
		auto task = Queue::Task();
		entered.set_value();
		return queue.waitPop(task);
	});
	entered.get_future().wait();
	queue.close();
	Check(consumer.wait_for(2s) == std::future_status::ready && !consumer.get());
	auto invoked = false;
	auto stale = Queue::Task();
	{
		auto owner = Queue();
		Check(owner.grant() && owner.push([&] { invoked = true; }));
		Check(owner.waitPop(stale));
	}
	stale();
	Check(!invoked);
}

void DestructionOutsideLock() {
	struct Reenter {
		Queue &queue;
		explicit Reenter(Queue &value) : queue(value) {}
		~Reenter() { queue.push([] {}); }
	};
	auto queue = Queue();
	Check(queue.grant());
	auto captured = std::make_shared<Reenter>(queue);
	Check(queue.push([captured] {}));
	captured.reset();
	auto revoked = std::async(std::launch::async, [&] { queue.revoke(); });
	Check(revoked.wait_for(2s) == std::future_status::ready);
	revoked.get();
}

}

int main() {
	FifoAndRevocation();
	ConcurrentProducers();
	CloseAndLifetime();
	DestructionOutsideLock();
	std::puts("PASS plugin queue FIFO, concurrent producers, revoke/regrant, stale callback lifetime, shutdown and reentrant destruction");
}
