#include "plengine/reputation.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QElapsedTimer>
#include <QtCore/QFile>
#include <QtCore/QThread>
#include <rpl/rpl.h>
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <thread>

namespace base::assertion {
void log(const char*, const char*, int) { std::abort(); }
}

namespace {

bool Allowed = false;
int Starts = 0;
int Stops = 0;
uint64_t Revision = 0;
const char *Evidence = "https://t.me/evidence/1";

void Check(bool condition) {
	if (!condition) throw std::runtime_error("Reputation plugin regression");
}

int TG_REPUTATION_CALL Start(const wchar_t*) { ++Starts; return 1; }
void TG_REPUTATION_CALL Stop() { ++Stops; }
uint64_t TG_REPUTATION_CALL CurrentRevision() { return Revision; }
int TG_REPUTATION_CALL Lookup(uint64_t id, uint32_t, TriangleGramReputationEntryV1 *entry) {
	if (id != 123) return 0;
	strcpy_s(entry->evidence, Evidence);
	return 1;
}

TriangleGramReputationPluginV1 Plugin = {
	sizeof(TriangleGramReputationPluginV1), TG_REPUTATION_API_VERSION,
	"test_reputation", "AntiScam Test", "Regression fixture",
	Start, Stop, CurrentRevision, Lookup,
};

}

bool PluginAccessAllowed() { return Allowed; }

int main(int argc, char *argv[]) {
	QCoreApplication application(argc, argv);
	Check(argc == 3);
	Check(QDir().mkpath(QString::fromLocal8Bit(argv[1])));
	Check(QDir::setCurrent(QString::fromLocal8Bit(argv[1])));
	Check(!PLEngine::RegisterReputationPlugin(&Plugin) && Starts == 0);
	Allowed = true;
	Check(!PLEngine::RegisterReputationPlugin(nullptr));
	auto invalid = Plugin;
	invalid.version = 2;
	Check(!PLEngine::RegisterReputationPlugin(&invalid));
	invalid = Plugin;
	std::memset(invalid.id, 'x', sizeof(invalid.id));
	Check(!PLEngine::RegisterReputationPlugin(&invalid));
	invalid = Plugin;
	strcpy_s(invalid.id, "../escape");
	Check(!PLEngine::RegisterReputationPlugin(&invalid));
	bool workerResult = true;
	std::thread worker([&] { workerResult = PLEngine::RegisterReputationPlugin(&Plugin); });
	worker.join();
	Check(!workerResult && Starts == 0);
	Check(PLEngine::RegisterReputationPlugin(&Plugin) && Starts == 1);
	Check(!PLEngine::RegisterReputationPlugin(&Plugin) && Starts == 1);
	for (uint32_t kind = TG_REPUTATION_USER; kind <= TG_REPUTATION_CHANNEL; ++kind) {
		Check(PLEngine::ReputationWarning(123, kind, true).contains(QString::fromUtf8("⚠")));
		Check(PLEngine::ReputationWarning(123, kind, false).contains("https://t.me/evidence/1"));
	}
	Check(PLEngine::ReputationWarning(456, TG_REPUTATION_USER, true).isEmpty());
	Check(PLEngine::ReputationWarning(123, 0, true).isEmpty());
	for (const auto evidence : { "", "javascript:alert(1)", "https://t.me@evil.example/1", "https://evil.example/1", "https://t.me/test/1\nspoof" }) {
		Evidence = evidence;
		const auto warning = PLEngine::ReputationWarning(123, TG_REPUTATION_USER, false);
		Check(!warning.isEmpty() && !warning.contains("Entry source:"));
	}
	Evidence = "https://t.me/evidence/1";
	rpl::lifetime lifetime;
	int changes = 0;
	PLEngine::ReputationChanges() | rpl::on_next([&] { ++changes; }, lifetime);
	++Revision;
	QElapsedTimer elapsed;
	elapsed.start();
	while (!changes && elapsed.elapsed() < 2000) {
		QCoreApplication::processEvents();
		QThread::msleep(5);
	}
	Check(changes == 1);
	QFile cache("tdata/plugin-cache/antiscam.json");
	Check(cache.open(QIODevice::WriteOnly));
	cache.write("{\"987654321\":\"https://t.me/fixture/1\",\"987654322\":\"\"}");
	cache.close();
	const auto module = LoadLibraryExW(reinterpret_cast<const wchar_t*>(
		QString::fromLocal8Bit(argv[2]).utf16()), nullptr,
		LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
	Check(module != nullptr);
	const auto getApi = reinterpret_cast<TriangleGramGetReputationPluginV1>(
		GetProcAddress(module, "trianglegramReputationPluginV1"));
	Check(getApi != nullptr);
	const auto api = getApi();
	Check(PLEngine::RegisterReputationPlugin(api));
	elapsed.restart();
	while (!api->revision() && elapsed.elapsed() < 2000) QThread::msleep(1);
	Check(api->revision() > 0);
	Check(PLEngine::ReputationWarning(987654321, TG_REPUTATION_USER, false).contains("https://t.me/fixture/1"));
	Check(!PLEngine::ReputationWarning(987654322, TG_REPUTATION_BOT, false).isEmpty());
	Allowed = false;
	Check(PLEngine::ReputationWarning(123, TG_REPUTATION_USER, false).isEmpty());
	Check(PLEngine::ReputationWarning(987654321, TG_REPUTATION_USER, false).isEmpty());
	PLEngine::RevokeReputationPlugins();
	Check(Stops == 1);
	Check(changes >= 2);
	std::puts("PASS reputation ABI, passcode gate, main-thread registration, warnings, URL validation, revision refresh and native DLL cache");
}
