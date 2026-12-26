#pragma once

#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QSettings>

namespace PLEngine {

inline QString PluginPreferenceKey(const QString &file, const QString &name) {
	return QString::fromLatin1(QFileInfo(file).fileName().toCaseFolded()
		.toUtf8().toHex()) + '/' + name;
}

inline bool PluginPreference(const QString &key, bool fallback) {
	auto settings = QSettings(QDir::current().absoluteFilePath(
		"tdata/plugin-preferences.ini"), QSettings::IniFormat);
	return settings.value(key, fallback).toBool();
}

inline bool SetPluginPreference(const QString &key, bool value) {
	auto settings = QSettings(QDir::current().absoluteFilePath(
		"tdata/plugin-preferences.ini"), QSettings::IniFormat);
	settings.setValue(key, value);
	settings.sync();
	return settings.status() == QSettings::NoError;
}

inline bool PluginEnabled(const QString &file) {
	return PluginPreference("engineEnabled", true)
		&& PluginPreference(PluginPreferenceKey(file, "enabled"), true);
}

}
