#include "trianglegram/plugins/tg_plugin_badges.h"

#include "data/data_peer.h"
#include "settings.h"

#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>

namespace TgPlugins {
namespace {

base::flat_set<QString> &Hashes() {
	static auto result = base::flat_set<QString>();
	return result;
}

rpl::event_stream<> &ChangesStream() {
	static auto result = rpl::event_stream<>();
	return result;
}

void LoadLocalHashes() {
	for (const auto &path : {
			cWorkingDir() + u"tdata/trusted_hashes.json"_q,
			cExeDir() + u"trusted_hashes.json"_q }) {
		auto file = QFile(path);
		if (!file.open(QIODevice::ReadOnly)) {
			continue;
		}
		const auto doc = QJsonDocument::fromJson(file.readAll());
		auto set = base::flat_set<QString>();
		if (doc.isArray()) {
			for (const auto &item : doc.array()) {
				const auto h = item.toString().trimmed().toLower();
				if (!h.isEmpty()) {
					set.emplace(h);
				}
			}
		} else if (doc.isObject()) {
			const auto obj = doc.object();
			const auto hashes = obj.value(u"hashes"_q);
			if (hashes.isArray()) {
				for (const auto &item : hashes.toArray()) {
					const auto h = item.toString().trimmed().toLower();
					if (!h.isEmpty()) {
						set.emplace(h);
					}
				}
			} else if (hashes.isObject()) {
				for (const auto &k : hashes.toObject().keys()) {
					set.emplace(k.trimmed().toLower());
				}
			}
		}
		if (!set.empty()) {
			Hashes() = std::move(set);
			return;
		}
	}
}

}

void StartBadges() {
	LoadLocalHashes();
}

void RefreshBadges(Fn<void(bool)> done) {
	LoadLocalHashes();
	if (done) {
		done(true);
	}
}

rpl::producer<> BadgesChanges() {
	return ChangesStream().events();
}

void PaintBadgeEmoji(
		QPainter &,
		not_null<Ui::Text::CustomEmoji*>,
		const Ui::Text::CustomEmojiPaintContext &) {
}

BadgeKind BadgeKindFor(not_null<PeerData*>) {
	return BadgeKind::None;
}

DocumentId BadgeEmoji(not_null<PeerData*>) {
	return DocumentId();
}

DocumentId BadgeSecondEmoji(not_null<PeerData*>) {
	return DocumentId();
}

QString BadgeSecondText(not_null<PeerData*>) {
	return QString();
}

int BadgeNumber(not_null<PeerData*>) {
	return 0;
}

int BadgeHolders(not_null<PeerData*>) {
	return 0;
}

bool BadgeIsCustom(not_null<PeerData*>) {
	return false;
}

QString BadgeCustomText(not_null<PeerData*>) {
	return QString();
}

DocumentId BadgeTypeEmoji(const QString &) {
	return DocumentId();
}

bool IsBadgeEmoji(DocumentId) {
	return false;
}

std::optional<std::vector<TrustedSource>> TrustedSources() {
	return std::nullopt;
}

bool IsTrustedHash(const QString &sha256) {
	return Hashes().contains(sha256.toLower());
}

}
