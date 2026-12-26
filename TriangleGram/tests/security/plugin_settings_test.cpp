#include "plengine/plugin_settings.cpp"
#include <QtCore/QProcess>
#include <QtCore/QLibrary>
#include <cassert>
#include <cstdio>
#include <thread>

bool Allowed = false;
bool PluginAccessAllowed() { return Allowed; }
int Calls = 0;
QJsonObject Received;
void TG_PLUGIN_SETTINGS_CALL Changed(const char *data, uint32_t size) {
	++Calls;
	Received = QJsonDocument::fromJson(QByteArray(data, int(size))).object();
}

int main(int argc, char **argv) {
	QCoreApplication app(argc, argv);
	using namespace PLEngine;
	const auto json = QByteArray(R"({"name":"Sample","author":"Tester","version":"1.0","minClientVersion":7004000,"items":[
{"type":"header","title":"General"},{"type":"divider"},{"type":"text","title":"Description"},
{"type":"switch","key":"enabled","title":"Enabled","default":true},
{"type":"input","key":"prefix","title":"Prefix","default":"Triangle","maxLength":8},
{"type":"selector","key":"mode","title":"Mode","default":1,"options":["Short","Full"]}]})");
	const auto schema = ParsePluginSettings(json, 7004004);
	assert(schema.error.isEmpty() && schema.items.size() == 6 && schema.name == "Sample");
	assert(!ParsePluginSettings(json, 7003000).error.isEmpty());
	assert(!ParsePluginSettings(QByteArray(32769, ' '), 7004004).error.isEmpty());
	assert(!ParsePluginSettings("[]", 7004004).error.isEmpty());
	for (const auto replacement : {QByteArray("\"default\":-1"), QByteArray("\"default\":2"), QByteArray("\"default\":0.5")}) {
		auto invalid = json;
		invalid.replace("\"default\":1", replacement);
		assert(!ParsePluginSettings(invalid, 7004004).error.isEmpty());
	}
	for (const auto replacement : {QByteArray("\"maxLength\":0"), QByteArray("\"maxLength\":1025"), QByteArray("\"maxLength\":\"8\"")}) {
		auto invalid = json;
		invalid.replace("\"maxLength\":8", replacement);
		assert(!ParsePluginSettings(invalid, 7004004).error.isEmpty());
	}
	auto duplicate = json;
	duplicate.replace("\"key\":\"prefix\"", "\"key\":\"enabled\"");
	assert(!ParsePluginSettings(duplicate, 7004004).error.isEmpty());
	duplicate = json;
	duplicate.replace("\"key\":\"prefix\"", "\"key\":\"ENABLED\"");
	assert(!ParsePluginSettings(duplicate, 7004004).error.isEmpty());
	auto api = TriangleGramPluginSettingsV1{ sizeof(TriangleGramPluginSettingsV1), 1,
		json.constData(), uint32_t(json.size()), &Changed };
	assert(!RegisterPluginSettings("sample.dll", &api, 7004004));
	Allowed = true;
	assert(RegisterPluginSettings("sample.dll", &api, 7004004));
	assert(!SetPluginSetting("sample.dll", "enabled", false) && Calls == 0);
	ActivatePluginSettings("sample.dll");
	assert(Calls == 1 && Received.size() == 3);
	if (app.arguments().contains("--read")) {
		assert(!Received["enabled"].toBool(true));
		assert(Received["prefix"].toString() == "New" && Received["mode"].toInt(-1) == 0);
		puts("PASS: plugin values survive a fresh process");
		return 0;
	}
	assert(Received["enabled"].toBool() && Received["mode"].toInt() == 1);
	assert(SetPluginSetting("SAMPLE.DLL", "enabled", false));
	assert(SetPluginSetting("sample.dll", "prefix", QStringLiteral("New")));
	assert(SetPluginSetting("sample.dll", "mode", 0));
	const auto count = Calls;
	assert(!SetPluginSetting("sample.dll", "prefix", QStringLiteral("Too long value")));
	assert(!SetPluginSetting("sample.dll", "mode", -1));
	assert(!SetPluginSetting("sample.dll", "mode", 0.5));
	assert(!SetPluginSetting("sample.dll", "enabled", QStringLiteral("true")));
	assert(!SetPluginSetting("sample.dll", "../engineEnabled", false));
	assert(Calls == count && !PluginSettingValue("sample.dll", schema.items[3]).toBool(true));
	assert(QProcess::execute(app.applicationFilePath(), { "--read" }) == 0);
	assert(RegisterPluginSettings("other.dll", &api, 7004004));
	ActivatePluginSettings("other.dll");
	assert(Received["enabled"].toBool() && Received["prefix"].toString() == "Triangle");
	assert(ResetPluginSettings("sample.dll"));
	assert(Received["enabled"].toBool() && Received["mode"].toInt() == 1);
	auto worker = std::thread([&] {
		assert(!RegisterPluginSettings("worker.dll", &api, 7004004));
		assert(!SetPluginSetting("sample.dll", "enabled", false));
		NotifyPluginSettings("sample.dll");
	});
	worker.join();
	Allowed = false;
	const auto lockedCalls = Calls;
	assert(!SetPluginSetting("sample.dll", "enabled", false));
	assert(!ResetPluginSettings("sample.dll"));
	NotifyPluginSettings("sample.dll");
	assert(Calls == lockedCalls);
	RevokePluginSettings();
	Allowed = true;
	assert(PluginSettings("sample.dll").items.empty());
	api.version = 2;
	assert(!RegisterPluginSettings("invalid.dll", &api, 7004004));
	assert(!PluginSettings("invalid.dll").error.isEmpty());
	ActivatePluginSettings("invalid.dll");
	assert(Calls == lockedCalls);
	const auto example = qEnvironmentVariable("TRIANGLEGRAM_SETTINGS_EXAMPLE_DLL");
	if (!example.isEmpty()) {
		auto library = QLibrary(example);
		assert(library.load());
		const auto get = reinterpret_cast<TriangleGramGetPluginSettingsV1>(library.resolve("trianglegramPluginSettingsV1"));
		assert(get && RegisterPluginSettings("example.dll", get(), 7004004));
		ActivatePluginSettings("example.dll");
		const auto description = PluginSettings("example.dll");
		assert(description.error.isEmpty() && description.items.size() == 6);
		assert(SetPluginSetting("example.dll", "prefix", QStringLiteral("SDK")));
		assert(PluginSettingValue("example.dll", description.items[2]).toString() == "SDK");
		assert(ResetPluginSettings("example.dll"));
		RevokePluginSettings();
		assert(library.unload());
		puts("PASS: actual example DLL descriptor, host registration, values, reset and unload");
	}
	puts("PASS: plugin schema, typed validation, ownership, persistence, callback lifecycle, thread and passcode gates, reset and isolation");
}
