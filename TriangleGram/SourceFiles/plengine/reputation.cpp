#include "plengine/reputation.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QThread>
#include <QtCore/QTimer>
#include <QtCore/QUrl>
#include <rpl/event_stream.h>
#include <algorithm>
#include <cstring>
#include <vector>

bool PluginAccessAllowed();

namespace PLEngine {
namespace {

struct Provider {
	const TriangleGramReputationPluginV1 *api;
	QTimer *timer;
};

std::vector<Provider> Providers;
rpl::event_stream<> Changes;

template <size_t Size>
bool Terminated(const char (&text)[Size]) {
	return std::find(text, text + Size, '\0') != text + Size;
}

}

bool RegisterReputationPlugin(const TriangleGramReputationPluginV1 *plugin) {
	const auto app = QCoreApplication::instance();
	if (!app || QThread::currentThread() != app->thread()
		|| !PluginAccessAllowed() || !plugin
		|| plugin->size != sizeof(TriangleGramReputationPluginV1)
		|| plugin->version != TG_REPUTATION_API_VERSION
		|| !Terminated(plugin->id) || !plugin->id[0]
		|| !Terminated(plugin->name) || !plugin->name[0]
		|| !Terminated(plugin->description)
		|| !plugin->start || !plugin->stop || !plugin->revision || !plugin->lookup) {
		return false;
	}
	for (const auto ch : std::string(plugin->id)) {
		if (!((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_')) {
			return false;
		}
	}
	for (const auto &provider : Providers) {
		if (!std::strcmp(provider.api->id, plugin->id)) return false;
	}
	const auto cache = QDir::current().absoluteFilePath("tdata/plugin-cache");
	if (!QDir().mkpath(cache)) return false;
	const auto path = QDir(cache).filePath(QString::fromLatin1(plugin->id) + ".json");
	if (!plugin->start(reinterpret_cast<const wchar_t*>(path.utf16()))) return false;
	const auto timer = new QTimer(app);
	Providers.push_back({ plugin, timer });
	QObject::connect(timer, &QTimer::timeout, timer,
		[plugin, revision = plugin->revision()]() mutable {
			const auto next = plugin->revision();
			if (next != revision) {
				revision = next;
				Changes.fire({});
			}
		});
	timer->start(1000);
	Changes.fire({});
	return true;
}

void RevokeReputationPlugins() {
	for (const auto &provider : Providers) {
		provider.timer->stop();
		provider.api->stop();
	}
	Changes.fire({});
}

rpl::producer<> ReputationChanges() {
	return Changes.events();
}

QString ReputationWarning(uint64_t peerId, uint32_t peerKind, bool russian) {
	if (!PluginAccessAllowed() || !peerId
		|| peerKind < TG_REPUTATION_USER || peerKind > TG_REPUTATION_CHANNEL) {
		return {};
	}
	for (const auto &provider : Providers) {
		auto entry = TriangleGramReputationEntryV1{};
		entry.size = sizeof(entry);
		if (provider.api->lookup(peerId, peerKind, &entry) != 1) continue;
		entry.evidence[sizeof(entry.evidence) - 1] = '\0';
		const auto subject = (peerKind == TG_REPUTATION_BOT)
			? (russian ? u"Этот бот"_q : u"This bot"_q)
			: (peerKind == TG_REPUTATION_CHANNEL)
			? (russian ? u"Этот канал или группа"_q : u"This channel or group"_q)
			: (russian ? u"Этот пользователь"_q : u"This user"_q);
		const auto source = QString::fromUtf8(provider.api->name);
		auto warning = russian
			? u"⚠ %1\n%2 есть в базе подозрительных аккаунтов автора плагина. Будьте осторожны с платежами, подарками и подключением бизнес-ботов."_q.arg(source, subject)
			: u"⚠ %1\n%2 is listed in the plugin author's suspicious-account database. Be careful with payments, gifts and business-bot connections."_q.arg(source, subject);
		const auto evidence = QString::fromUtf8(entry.evidence);
		const auto url = QUrl(evidence, QUrl::StrictMode);
		if (url.isValid() && url.scheme() == "https" && url.host() == "t.me"
			&& url.userInfo().isEmpty() && url.port(-1) == -1
			&& !evidence.contains(QChar('\n')) && !evidence.contains(QChar('\r'))) {
			warning += (russian ? u"\nИсточник записи: "_q : u"\nEntry source: "_q) + evidence;
		}
		return warning;
	}
	return {};
}

}
