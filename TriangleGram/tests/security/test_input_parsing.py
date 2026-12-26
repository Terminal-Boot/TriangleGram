from pathlib import Path
import subprocess
import tempfile

def main():
    root = Path(__file__).resolve().parents[2] / 'SourceFiles'
    ple = (root / 'plengine/PLEMains.cpp').read_text(encoding='utf-8')
    settings = (root / 'trianglegram/trianglegram_settings.cpp').read_text(encoding='utf-8')
    route = ple[ple.index('\tms.Get("/api/runtime/setPolling",'):ple.index('\n\tms.Get("/api/runtime/load",')]
    response = ple[ple.index('std::string OKResponse('):ple.index('\nstd::string GetTrustedNameByType')]
    ghost = settings[settings.index('void from_json(const nlohmann::json &j, GhostModeAccountSettings &s) {'):settings.index('\nvoid MessageShotSettings::setShowBackground')]
    load_start = settings.index('\tif (j.contains("ghostModeSettings")', settings.index('void from_json(const nlohmann::json &j, TriangleGramSettings &s)'))
    load_end = settings.index('\n\ts._useGlobalGhostMode', load_start)
    load = settings[load_start:load_end]
    code = r'''
    #include "httplib.h"
    #include "json.hpp"
    #include <atomic>
    #include <charconv>
    #include <cstdint>
    #include <cstdio>
    #include <cstdlib>
    #include <map>
    #include <memory>
    #include <thread>
    #include <vector>
    using json = nlohmann::json;
    using uint64 = std::uint64_t;
    void Require(bool ok) { if (!ok) std::abort(); }
    namespace ns {
    struct DefaultJSONResponse { bool ok; std::string error; std::string result_json; };
    void to_json(json &j, const DefaultJSONResponse &p) {
        j = json{{"ok", p.ok}, {"error", p.error}, {"result_json", p.result_json}};
    }
    }
    enum TypeTrust { runtime };
    std::atomic<int> pollingRate = 1000;
    struct { bool isEnabled = true; } memHelper;
    int trustCalls = 0;
    bool approve = true;
    std::string getUA(const httplib::Request &request) { return request.get_header_value("User-Agent"); }
    bool IsTrustedUA(std::string, TypeTrust) { ++trustCalls; return approve; }
    std::string uintToJSON(uintptr_t) { return "{}"; }
    enum class SendWithoutSoundOption { Never = 0, InGhostMode = 1, Always = 2 };
    struct GhostModeAccountSettings {
        bool _sendReadMessages, _sendReadStories, _sendOnlinePackets, _sendUploadProgress;
        bool _sendOfflinePacketAfterOnline, _markReadAfterAction, _useScheduledMessages;
        SendWithoutSoundOption _sendWithoutSound;
        bool _suggestGhostModeBeforeViewingStory, _sendReadMessagesLocked, _sendReadStoriesLocked;
        bool _sendOnlinePacketsLocked, _sendUploadProgressLocked, _sendOfflinePacketAfterOnlineLocked;
    };
    struct Settings { std::map<uint64, std::unique_ptr<GhostModeAccountSettings>> _ghostAccounts; };
    '''
    code += response + ghost + '\nvoid Load(const json &j, Settings &s) {\n' + load + '\n}\n'
    code += r'''
    int main() {
        auto records = json::object();
        for (const auto key : {"", "abc", "1x", "-1", "+1", " 1", "1 ", "1.0", "1e3", "0x1", "18446744073709551616", "9999999999999999999999999999999"}) records[key] = json::object();
        records["0"] = {{"sendReadMessages", false}};
        records["1"] = {{"sendWithoutSound", true}};
        records["2"] = {{"sendReadStories", false}, {"sendWithoutSound", 1}};
        records["18446744073709551615"] = json::object();
        records["3"] = "invalid object";
        records["4"] = {{"sendReadMessages", "invalid boolean"}};
        records["5"] = {{"sendWithoutSound", json::array()}};
        records["6"] = nullptr;
        records["7"] = json::array();
        Settings settings;
        Load(json{{"ghostModeSettings", records}}, settings);
        Require(settings._ghostAccounts.size() == 4);
        Require(!settings._ghostAccounts.at(0)->_sendReadMessages);
        Require(settings._ghostAccounts.at(1)->_sendWithoutSound == SendWithoutSoundOption::Always);
        Require(!settings._ghostAccounts.at(2)->_sendReadStories);
        Require(settings._ghostAccounts.at(2)->_sendWithoutSound == SendWithoutSoundOption::InGhostMode);
        Require(settings._ghostAccounts.count(UINT64_MAX) == 1);
        for (const auto &bad : {json(), json::array(), json("bad"), json(123)}) {
            Settings fresh;
            Load(json{{"ghostModeSettings", bad}}, fresh);
            Require(fresh._ghostAccounts.empty());
        }
        std::puts("PASS: actual ghost-settings parser rejects malformed/overflow keys and values while retaining valid accounts");
        httplib::Server ms;
    '''
    code += route
    code += r'''
        const auto port = ms.bind_to_any_port("127.0.0.1");
        Require(port > 0);
        std::thread server([&] { ms.listen_after_bind(); });
        httplib::Client client("127.0.0.1", port);
        client.set_connection_timeout(5);
        client.set_read_timeout(5);
        auto get = [&](const std::string &query) {
            return client.Get(("/api/runtime/setPolling" + query).c_str());
        };
        auto missing = get("");
        Require(missing && missing->status == 400);
        for (const auto value : {"", "abc", "1x", "1.5", "2147483648", "-2147483649", "999999999999999999999999", "%2010", "10%20", "%2B10", "nan", "0x10", "%00"}) {
            const auto result = get(std::string("?rate=") + value);
            Require(result && result->status == 400);
            Require(json::parse(result->body).at("ok") == false);
            Require(pollingRate.load() == 1000);
        }
        Require(trustCalls == 0);
        for (const auto &[value, expected] : std::vector<std::pair<std::string, int>>{{"10", 10}, {"1000", 1000}, {"2147483647", INT32_MAX}, {"0", 10}, {"-1", 10}, {"-2147483648", 10}}) {
            const auto result = get("?rate=" + value);
            Require(result && result->status == 200 && json::parse(result->body).at("ok") == true);
            Require(pollingRate.load() == expected);
        }
        approve = false;
        auto denied = get("?rate=123");
        Require(denied && json::parse(denied->body).at("ok") == false && pollingRate.load() == 10);
        approve = true;
        memHelper.isEnabled = false;
        auto disabled = get("?rate=456");
        Require(disabled && disabled->status == 200 && pollingRate.load() == 10);
        ms.stop();
        server.join();
        std::puts("PASS: actual polling HTTP handler rejects invalid and overflow rates, preserves clamp and approval gate");
    }
    '''
    with tempfile.TemporaryDirectory(prefix='trianglegram-dos-') as scratch:
        temp = Path(scratch)
        cpp = temp / 'dos.cpp'
        cpp.write_text(code, encoding='utf-8')
        exe = temp / 'dos.exe'
        subprocess.run(['cl', '/nologo', '/std:c++20', '/EHsc', '/MTd', '/Od', '/I' + str(root), str(cpp), '/Fe:' + str(exe), '/Fo:' + str(temp / 'dos.obj'), '/link', 'ws2_32.lib', 'crypt32.lib'], cwd=temp, check=True)
        subprocess.run([str(exe)], cwd=temp, check=True, timeout=30)


if __name__ == '__main__':
    main()
