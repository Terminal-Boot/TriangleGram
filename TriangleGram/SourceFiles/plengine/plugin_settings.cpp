#include "plengine/plugin_settings.h"
#include "plengine/plugin_preferences.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QRegularExpression>
#include <QtCore/QSet>
#include <QtCore/QThread>
#include <map>
#include <limits>
#include <cmath>

bool PluginAccessAllowed();

namespace PLEngine {
namespace {

struct RegisteredSettings {
	PluginSettingsSchema schema;
	decltype(TriangleGramPluginSettingsV1::changed) changed = nullptr;
	bool active = false;
};

std::map<QString, RegisteredSettings> Registry;

QString Identity(const QString &file) {
	return PluginPreferenceKey(file, "settings");
}

QSettings Store() {
	return QSettings(QDir::current().absoluteFilePath("tdata/plugin-preferences.ini"), QSettings::IniFormat);
}

bool ValidValue(const PluginSetting &item, const QJsonValue &value) {
	switch (item.type) {
	case PluginSettingType::Switch: return value.isBool();
	case PluginSettingType::Input: return value.isString() && value.toString().size() <= item.limit;
	case PluginSettingType::Selector:
		return value.isDouble() && value.toDouble() >= 0
			&& value.toDouble() < item.options.size()
			&& std::floor(value.toDouble()) == value.toDouble();
	default: return false;
	}
}

bool MainThread() {
	return QCoreApplication::instance()
		&& QThread::currentThread() == QCoreApplication::instance()->thread();
}

}

PluginSettingsSchema ParsePluginSettings(const QByteArray &json, int clientVersion) {
	auto result = PluginSettingsSchema();
	const auto fail = [&](const QString &error) {
		result.items.clear();
		result.error = error;
		return result;
	};
	if (json.isEmpty() || json.size() > 32768) return fail(QString::fromUtf8("Некорректный размер настроек плагина"));
	const auto document = QJsonDocument::fromJson(json);
	if (!document.isObject()) return fail(QString::fromUtf8("Некорректное описание настроек плагина"));
	const auto object = document.object();
	for (const auto key : {"name", "author", "version"}) {
		const auto value = object.value(key);
		if (!value.isUndefined() && (!value.isString() || value.toString().size() > 256)) {
			return fail(QString::fromUtf8("Некорректные сведения о плагине"));
		}
	}
	result.author = object.value("author").toString();
	result.name = object.value("name").toString();
	result.version = object.value("version").toString();
	for (const auto key : {"minClientVersion", "maxClientVersion"}) {
		const auto value = object.value(key);
		if (value.isUndefined()) continue;
		const auto number = value.toDouble(-1);
		if (!value.isDouble() || number < 0 || number > std::numeric_limits<int>::max() || std::floor(number) != number) {
			return fail(QString::fromUtf8("Некорректная версия совместимости"));
		}
		if ((QString::fromLatin1(key) == "minClientVersion" && clientVersion < number)
			|| (QString::fromLatin1(key) == "maxClientVersion" && clientVersion > number)) {
			return fail(QString::fromUtf8("Плагин несовместим с этой версией TriangleGram"));
		}
	}
	const auto items = object.value("items");
	if (!items.isArray() || items.toArray().size() > 64) return fail(QString::fromUtf8("Слишком много настроек или неверный формат списка"));
	auto keys = QSet<QString>();
	const auto validKey = QRegularExpression("^[A-Za-z][A-Za-z0-9_.-]{0,63}$");
	for (const auto &value : items.toArray()) {
		if (!value.isObject()) return fail(QString::fromUtf8("Некорректный элемент настроек"));
		const auto data = value.toObject();
		auto item = PluginSetting();
		const auto type = data.value("type").toString();
		if (type == "header") item.type = PluginSettingType::Header;
		else if (type == "divider") item.type = PluginSettingType::Divider;
		else if (type == "text") item.type = PluginSettingType::Text;
		else if (type == "switch") item.type = PluginSettingType::Switch;
		else if (type == "input") item.type = PluginSettingType::Input;
		else if (type == "selector") item.type = PluginSettingType::Selector;
		else return fail(QString::fromUtf8("Неизвестный тип настройки"));
		item.title = data.value("title").toString();
		item.description = data.value("description").toString();
		if (item.title.size() > 256 || item.description.size() > 1024
			|| (item.type != PluginSettingType::Divider && item.title.isEmpty())) {
			return fail(QString::fromUtf8("Некорректный текст настройки"));
		}
		const auto editable = item.type == PluginSettingType::Switch
			|| item.type == PluginSettingType::Input || item.type == PluginSettingType::Selector;
		if (editable) {
			item.key = data.value("key").toString();
			if (!validKey.match(item.key).hasMatch() || keys.contains(item.key.toCaseFolded())) return fail(QString::fromUtf8("Некорректный или повторяющийся ключ настройки"));
			keys.insert(item.key.toCaseFolded());
			if (item.type == PluginSettingType::Input) {
				if (data.contains("maxLength") && !data.value("maxLength").isDouble()) return fail(QString::fromUtf8("Некорректное ограничение длины"));
				const auto limit = data.value("maxLength").toDouble(256);
				if (limit < 1 || limit > 1024 || std::floor(limit) != limit) return fail(QString::fromUtf8("Некорректное ограничение длины"));
				item.limit = int(limit);
			} else if (item.type == PluginSettingType::Selector) {
				const auto options = data.value("options");
				if (!options.isArray() || options.toArray().isEmpty() || options.toArray().size() > 32) return fail(QString::fromUtf8("Некорректный список вариантов"));
				for (const auto &option : options.toArray()) {
					if (!option.isString() || option.toString().isEmpty() || option.toString().size() > 256) return fail(QString::fromUtf8("Некорректный вариант выбора"));
					item.options.push_back(option.toString());
				}
			}
			item.fallback = data.value("default");
			if (!ValidValue(item, item.fallback)) return fail(QString::fromUtf8("Некорректное значение по умолчанию"));
		}
		result.items.push_back(std::move(item));
	}
	return result;
}

bool RegisterPluginSettings(const QString &file, const TriangleGramPluginSettingsV1 *api, int clientVersion) {
	if (!MainThread() || !PluginAccessAllowed()) return false;
	auto record = RegisteredSettings();
	if (!api || api->size < sizeof(TriangleGramPluginSettingsV1) || api->version != 1
		|| !api->schema || !api->schema_size || api->schema_size > 32768) {
		record.schema.error = QString::fromUtf8("Неподдерживаемая версия меню настроек");
	} else {
		record.schema = ParsePluginSettings(QByteArray(api->schema, int(api->schema_size)), clientVersion);
		if (record.schema.error.isEmpty()) record.changed = api->changed;
	}
	const auto valid = record.schema.error.isEmpty();
	Registry[Identity(file)] = std::move(record);
	return valid;
}

PluginSettingsSchema PluginSettings(const QString &file) {
	if (!MainThread()) return {};
	const auto i = Registry.find(Identity(file));
	if (i == Registry.end()) return {};
	auto result = i->second.schema;
	if (!i->second.active && result.error.isEmpty()) result.error = QString::fromUtf8("Плагин не запущен");
	return result;
}

QJsonValue PluginSettingValue(const QString &file, const PluginSetting &item) {
	auto settings = Store();
	const auto value = settings.value(Identity(file) + '/' + item.key);
	auto stored = QJsonValue::fromVariant(value);
	if (item.type == PluginSettingType::Switch && value.type() == QVariant::String) {
		if (value.toString() == "true") stored = true;
		else if (value.toString() == "false") stored = false;
	} else if (item.type == PluginSettingType::Selector && value.type() == QVariant::String) {
		auto ok = false;
		const auto index = value.toString().toInt(&ok);
		if (ok && QString::number(index) == value.toString()) stored = index;
	}
	return ValidValue(item, stored) ? stored : item.fallback;
}

void NotifyPluginSettings(const QString &file) {
	if (!MainThread() || !PluginAccessAllowed()) return;
	const auto i = Registry.find(Identity(file));
	if (i == Registry.end() || !i->second.active || !i->second.changed) return;
	const auto callback = i->second.changed;
	auto values = QJsonObject();
	for (const auto &item : i->second.schema.items) {
		if (!item.key.isEmpty()) values.insert(item.key, PluginSettingValue(file, item));
	}
	const auto json = QJsonDocument(values).toJson(QJsonDocument::Compact);
	callback(json.constData(), uint32_t(json.size()));
}

bool SetPluginSetting(const QString &file, const QString &key, const QJsonValue &value) {
	if (!MainThread() || !PluginAccessAllowed()) return false;
	const auto schema = PluginSettings(file);
	if (!schema.error.isEmpty()) return false;
	for (const auto &item : schema.items) {
		if (item.key != key || key.isEmpty() || !ValidValue(item, value)) continue;
		auto settings = Store();
		settings.setValue(Identity(file) + '/' + key, value.toVariant());
		settings.sync();
		if (settings.status() != QSettings::NoError) return false;
		NotifyPluginSettings(file);
		return true;
	}
	return false;
}

bool ResetPluginSettings(const QString &file) {
	if (!MainThread() || !PluginAccessAllowed() || !PluginSettings(file).error.isEmpty()) return false;
	auto settings = Store();
	settings.remove(Identity(file));
	settings.sync();
	if (settings.status() != QSettings::NoError) return false;
	NotifyPluginSettings(file);
	return true;
}

void RevokePluginSettings() {
	if (MainThread()) Registry.clear();
}

void ActivatePluginSettings(const QString &file) {
	if (!MainThread() || !PluginAccessAllowed()) return;
	const auto i = Registry.find(Identity(file));
	if (i == Registry.end() || !i->second.schema.error.isEmpty()) return;
	i->second.active = true;
	NotifyPluginSettings(file);
}

}
