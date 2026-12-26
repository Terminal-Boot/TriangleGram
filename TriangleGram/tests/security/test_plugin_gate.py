import argparse
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('--qmake', type=Path, required=True)
parser.add_argument('--jom', type=Path, required=True)
parser.add_argument('--scratch', type=Path, required=True)
args = parser.parse_args()
args.scratch.mkdir(parents=True, exist_ok=True)
scratch = Path(tempfile.mkdtemp(prefix='plugin-gate-', dir=args.scratch))
source = (Path(__file__).resolve().parents[2] / 'SourceFiles/plengine/PLEMains.cpp').read_text()


def function(signature):
    start = source.index(signature)
    opening = source.index('{', start)
    depth = 1
    end = opening + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


loader = function('void processDLL(')
loader = loader[:loader.index('\n\tif (dllInstance == NULL)')] + '\nif (dllInstance) FreeLibrary(dllInstance);\n}'
parts = [function(signature) for signature in ['std::queue<std::function<void()>>* GetQueuePtr(', 'bool PluginAccessAllowed(', 'void GrantPluginAccess(',
         'void RevokePluginAccess(', 'void AddToQueue(', 'std::string getPLFolder(']]
prefix = r'''
#include <windows.h>
#include <QtCore/QCoreApplication>
#include <QtCore/QThread>
#include <thread>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <queue>
#include <set>
#include <string>
#include <stdexcept>
#include <cstdio>
#include "plengine/plugin_task_queue.h"
#include "plengine/plugin_preferences.h"
namespace crl {
template <typename F> void on_main(F f) { QMetaObject::invokeMethod(QCoreApplication::instance(), std::move(f), Qt::QueuedConnection); }
}
std::set<std::string> LoadedPlugins;
struct PluginRuntime { PLEngine::PluginTaskQueue queue; } runtime;
PluginRuntime &Runtime() { return runtime; }
int loads = 0;
struct Local { bool enabled = false; bool hasLocalPasscode() { return enabled; } };
struct Domain { Local value; Local &local() { return value; } };
struct Application {
    Domain value;
    bool locked = false;
    bool session = false;
    Domain &domain() { return value; }
    bool passcodeLocked() { return locked; }
    bool maybePrimarySession() { return session; }
};
namespace Core {
Application application;
bool quitting = false;
Application &App() { return application; }
bool Quitting() { return quitting; }
}
void loadKnownPlugins() { ++loads; }
namespace PLEngine { void RevokeReputationPlugins() {} void RevokePluginSettings() {} void RevokeSdkPlugins() {} }
void Check(bool correct) { if (!correct) throw std::runtime_error("Plugin gate regression"); }
'''
main = r'''
int main(int argc, char *argv[]) {
    QCoreApplication application(argc, argv);
    Check(argc == 2);
    Check(QDir::setCurrent(QString::fromLocal8Bit(argv[1])));
    const auto marker = QString::fromLocal8Bit(qgetenv("TRIANGLEGRAM_TEST_MARKER"));
    const auto attempt = [&] { processDLL("marker.dll"); };
    Check(!PluginAccessAllowed());
    attempt();
    Check(!QFile::exists(marker));
    GrantPluginAccess();
    Check(!PluginAccessAllowed() && loads == 0);
    Core::App().domain().local().enabled = true;
    Core::App().locked = true;
    GrantPluginAccess();
    Check(!PluginAccessAllowed());
    Core::App().locked = false;
    Core::quitting = true;
    GrantPluginAccess();
    Check(!PluginAccessAllowed());
    Core::quitting = false;
    GrantPluginAccess();
    GrantPluginAccess();
    Check(PluginAccessAllowed() && loads == 1);
    attempt();
    Check(!QFile::exists(marker));
    Core::App().session = true;
    Check(PLEngine::SetPluginPreference("engineEnabled", false));
    attempt();
    Check(!QFile::exists(marker));
    Check(PLEngine::SetPluginPreference("engineEnabled", true));
    const auto enabledKey = PLEngine::PluginPreferenceKey("marker.dll", "enabled");
    Check(PLEngine::SetPluginPreference(enabledKey, false));
    Check(!PLEngine::PluginEnabled("MARKER.DLL"));
    attempt();
    Check(!QFile::exists(marker));
    Check(PLEngine::SetPluginPreference(enabledKey, true));
    processDLL("../outside.dll");
    Check(!QFile::exists(marker));
    std::thread worker(attempt);
    worker.join();
    Check(!QFile::exists(marker));
    QCoreApplication::processEvents();
    Check(QFile::exists(marker));
    Check(QFile::remove(marker));
    attempt();
    Check(!QFile::exists(marker));
    auto ran = 0;
    auto &queue = *GetQueuePtr();
    AddToQueue([&] { ++ran; });
    auto pending = queue.front();
    queue.pop();
    RevokePluginAccess();
    Check(!PluginAccessAllowed() && queue.empty());
    processDLL("second.dll");
    Check(!QFile::exists(marker));
    AddToQueue([&] { ++ran; });
    Check(queue.empty());
    GrantPluginAccess();
    pending();
    Check(ran == 0);
    AddToQueue([&] { ++ran; });
    queue.front()();
    Check(ran == 1);
    puts("PASS native DLL gate, configuration states, revocation, stale callbacks and path restriction");
}
'''
(scratch / 'test.cpp').write_text(prefix + '\n'.join(parts) + '\n' + loader + main)
(scratch / 'marker.cpp').write_text(r'''
#include <windows.h>
BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        wchar_t path[32768]{};
        GetEnvironmentVariableW(L"TRIANGLEGRAM_TEST_MARKER", path, 32768);
        auto file = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    }
    return TRUE;
}
''')
(scratch / 'test.pro').write_text('QT = core\nCONFIG += console c++17 debug\nCONFIG -= app_bundle debug_and_release\nTARGET = gate_test\nSOURCES = test.cpp\nINCLUDEPATH += "' + (Path(__file__).resolve().parents[2] / 'SourceFiles').as_posix() + '"\n')
subprocess.run(['cl', '/nologo', '/LD', '/MT', str(scratch / 'marker.cpp'),
                '/link', '/OUT:' + str(scratch / 'marker.dll')], cwd=scratch, check=True)
(scratch / 'plugins').mkdir()
for name in ['marker.dll', 'second.dll']:
    (scratch / 'plugins' / name).write_bytes((scratch / 'marker.dll').read_bytes())
(scratch / 'outside.dll').write_bytes((scratch / 'marker.dll').read_bytes())
subprocess.run([str(args.qmake), 'test.pro'], cwd=scratch, check=True)
subprocess.run([str(args.jom), '/J', '2'], cwd=scratch, check=True)
import os
env = os.environ.copy()
env['TRIANGLEGRAM_TEST_MARKER'] = str(scratch / 'loaded.marker')
subprocess.run([str(scratch / 'gate_test.exe'), str(scratch)], env=env, cwd=scratch, check=True, timeout=20)
print('Scratch:', scratch)
