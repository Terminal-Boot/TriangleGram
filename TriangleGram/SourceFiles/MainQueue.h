#pragma once

#include <queue>
#include <functional>

__declspec(dllexport) std::queue<std::function<void()>> *GetQueuePtr();

__declspec(dllexport) void AddToQueue(const std::function<void()> &func);
