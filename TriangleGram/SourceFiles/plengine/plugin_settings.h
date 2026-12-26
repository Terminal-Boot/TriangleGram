#pragma once

#include "plengine/plugin_settings_api.h"
#include <QtCore/QByteArray>
#include <QtCore/QJsonValue>
#include <QtCore/QStringList>
#include <vector>

namespace PLEngine {

enum class PluginSettingType { Header, Divider, Text, Switch, Input, Selector };

struct PluginSetting {
	PluginSettingType type = PluginSettingType::Text;
	QString key;
	QString title;
	QString description;
	QJsonValue fallback;
	QStringList options;
	int limit = 256;
};

struct PluginSettingsSchema {
	QString name;
	QString author;
	QString version;
	QString error;
	std::vector<PluginSetting> items;
};

PluginSettingsSchema ParsePluginSettings(const QByteArray &json, int clientVersion);
bool RegisterPluginSettings(const QString &file, const TriangleGramPluginSettingsV1 *api, int clientVersion);
PluginSettingsSchema PluginSettings(const QString &file);
QJsonValue PluginSettingValue(const QString &file, const PluginSetting &item);
bool SetPluginSetting(const QString &file, const QString &key, const QJsonValue &value);
bool ResetPluginSettings(const QString &file);
void NotifyPluginSettings(const QString &file);
void ActivatePluginSettings(const QString &file);
void RevokePluginSettings();

}
