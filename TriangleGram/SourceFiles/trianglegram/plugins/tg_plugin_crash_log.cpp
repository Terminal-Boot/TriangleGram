#include "trianglegram/plugins/tg_plugin_crash_log.h"

#include <atomic>
#include <mutex>

namespace TgPlugins::CrashLog {
namespace {

std::atomic<int> PythonDepth = 0;
std::mutex ContextMutex;
QString LastMethod;
QString LastPlugin;

}

void Install() {
}

QString Folder() {
	return {};
}

std::optional<Report> TakeNewReport() {
	return std::nullopt;
}

bool ClientCrashSince(const QDateTime &) {
	return false;
}

void Note(const char *, ...) {
}

void NoteRequest(unsigned) {
}

void SetPluginContext(const QString &method, const QString &plugin) {
	auto lock = std::lock_guard(ContextMutex);
	LastMethod = method;
	LastPlugin = plugin;
}

void EnterPython() {
	++PythonDepth;
}

void LeavePython() {
	--PythonDepth;
}

}
