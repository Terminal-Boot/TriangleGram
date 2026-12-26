#pragma once

#include <crl/common/crl_common_config.h>

#include <atomic>

namespace crl {

class semaphore {
public:
	semaphore() = default;
	semaphore(const semaphore &other) = delete;
	semaphore &operator=(const semaphore &other) = delete;
	semaphore(semaphore &&other) = delete;
	semaphore &operator=(semaphore &&other) = delete;

	void acquire() {
		while (!_signaled.exchange(0, std::memory_order_acquire)) {
			_signaled.wait(0, std::memory_order_relaxed);
		}
	}
	void release() {
		if (!_signaled.exchange(1, std::memory_order_release)) {
			_signaled.notify_one();
		}
	}

private:
	std::atomic<int> _signaled = 0;

};

}
