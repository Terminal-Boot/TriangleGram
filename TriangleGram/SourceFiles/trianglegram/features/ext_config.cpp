#include "trianglegram/features/ext_config.h"

#include "core/application.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QSaveFile>

namespace TriangleGram::Ext {
namespace {

constexpr auto kSaveDelay = crl::time(1000);

[[nodiscard]] const QJsonObject &Defaults() {
	static const auto result = QJsonObject{
		{ u"streamer_mode"_q, false },
		{ u"streamer_full"_q, false },
		{ u"streamer_capture"_q, 0 },
		{ u"streamer_name"_q, true },
		{ u"streamer_avatar"_q, true },
		{ u"streamer_profile"_q, true },
		{ u"streamer_phone"_q, 0 },
		{ u"streamer_username"_q, 0 },
		{ u"streamer_id"_q, 0 },
		{ u"streamer_private_avatar"_q, true },
		{ u"streamer_private_name"_q, true },
		{ u"streamer_private_text"_q, true },
		{ u"streamer_bots_avatar"_q, true },
		{ u"streamer_bots_name"_q, true },
		{ u"streamer_bots_text"_q, true },
		{ u"streamer_groups_avatar"_q, true },
		{ u"streamer_groups_name"_q, true },
		{ u"streamer_groups_text"_q, true },
		{ u"streamer_channels_avatar"_q, true },
		{ u"streamer_channels_name"_q, true },
		{ u"streamer_channels_text"_q, true },
		{ u"streamer_shown"_q, QString() },
		{ u"streamer_hidden"_q, QString() },
		{ u"streamer_notifications_off"_q, true },
		{ u"streamer_everywhere"_q, false },
		{ u"streamer_search_query"_q, true },
		{ u"streamer_presets"_q, QString() },
		{ u"streamer_hotkey"_q, QString() },
		{ u"streamer_hotkey_shot"_q, QString() },
		{ u"feed_in_menu"_q, true },
		{ u"feed_wide_posts"_q, true },
		{ u"feed_unread_counter"_q, true },
		{ u"feed_include_archived"_q, true },
		{ u"feed_hidden"_q, QString() },
		{ u"feed_categories"_q, QString() },
		{ u"feed_category"_q, 0 },
	};
	return result;
}

}

Config &Config::Instance() {
	static auto instance = Config();
	if (!instance._loaded) {
		instance.load();
	}
	return instance;
}

Config::Config()
: _saveTimer([=] { saveNow(); }) {
}

QString Config::path() const {
	const auto base = cWorkingDir().isEmpty()
		? QDir::currentPath()
		: cWorkingDir();
	return QDir(base).filePath(u"tdata/trianglegram_ext.json"_q);
}

void Config::load() {
	_loaded = true;
	auto file = QFile(path());
	if (!file.open(QIODevice::ReadOnly)) {
		return;
	}
	const auto doc = QJsonDocument::fromJson(file.readAll());
	if (doc.isObject()) {
		_values = doc.object();
	}
}

void Config::saveNow() {
	_saveTimer.cancel();
	const auto target = path();
	QDir().mkpath(QFileInfo(target).absolutePath());
	const auto tmp = target + u".tmp"_q;
	auto file = QFile(tmp);
	if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		return;
	}
	file.write(QJsonDocument(_values).toJson(QJsonDocument::Indented));
	file.close();
	QFile::remove(target);
	QFile::rename(tmp, target);
}

QJsonValue Config::value(const QString &key) const {
	if (_values.contains(key)) {
		return _values.value(key);
	}
	return Defaults().value(key);
}

void Config::set(const QString &key, QJsonValue value) {
	if (_values.value(key) == value && _values.contains(key)) {
		return;
	}
	_values.insert(key, value);
	_saveTimer.callOnce(kSaveDelay);
	_changes.fire_copy(key);
}

bool Config::boolValue(const QString &key) const {
	return value(key).toBool();
}

int Config::intValue(const QString &key) const {
	return value(key).toInt();
}

QString Config::stringValue(const QString &key) const {
	return value(key).toString();
}

void Config::setBool(const QString &key, bool value) {
	set(key, value);
}

void Config::setInt(const QString &key, int value) {
	set(key, value);
}

void Config::setString(const QString &key, const QString &value) {
	set(key, value);
}

QJsonValue Config::valueOf(const QString &key) const {
	return value(key);
}

void Config::setValue(const QString &key, QJsonValue value) {
	set(key, std::move(value));
}

rpl::producer<bool> Config::boolChanges(const QString &key) const {
	return rpl::single(
		boolValue(key)
	) | rpl::then(
		_changes.events(
		) | rpl::filter([=](const QString &changed) {
			return changed == key;
		}) | rpl::map([=] {
			return boolValue(key);
		})
	);
}

rpl::producer<int> Config::intChanges(const QString &key) const {
	return rpl::single(
		intValue(key)
	) | rpl::then(
		_changes.events(
		) | rpl::filter([=](const QString &changed) {
			return changed == key;
		}) | rpl::map([=] {
			return intValue(key);
		})
	);
}

rpl::producer<QString> Config::stringChanges(const QString &key) const {
	return rpl::single(
		stringValue(key)
	) | rpl::then(
		_changes.events(
		) | rpl::filter([=](const QString &changed) {
			return changed == key;
		}) | rpl::map([=] {
			return stringValue(key);
		})
	);
}

rpl::producer<QString> Config::changes() const {
	return _changes.events();
}

bool Bool(const QString &key) {
	return Config::Instance().boolValue(key);
}

int Int(const QString &key) {
	return Config::Instance().intValue(key);
}

QString String(const QString &key) {
	return Config::Instance().stringValue(key);
}

}
