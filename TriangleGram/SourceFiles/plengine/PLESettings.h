// Copyright (c) 2026 Emil Kh (Pomorgite). GPL-3.0.

#pragma once
#include <QtCore/QString>
#include <windows.h>
#include <string>
#include <iostream>
class PLESettings
{
	private:
		bool _consoleEnabled = isEnvSet("AYUPL_CONSOLE");
		bool _apiEnabled = isEnvSet("AYUPL_PORT");
		std::string _apiCert = qEnvironmentVariable("AYUPL_SSL_CERT").toStdString();
		std::string _apiKey = qEnvironmentVariable("AYUPL_SSL_KEY").toStdString();

		PLESettings() {
			_consoleEnabled = isEnvSet("AYUPL_CONSOLE");
			_apiEnabled = isEnvSet("AYUPL_PORT");
			_apiCert = qEnvironmentVariable("AYUPL_SSL_CERT").toStdString();
			_apiKey = qEnvironmentVariable("AYUPL_SSL_KEY").toStdString();
		}
	public:
		PLESettings(const PLESettings& obj) = delete;
		static PLESettings* getInstance() {
			static auto instance = PLESettings();
			return &instance;
		}

		static bool isEnvSet(std::string name) {
			const auto value = qEnvironmentVariable(name.c_str());
			return !value.isEmpty() && value != "0";
		}
		inline std::string apiCert() {
			return _apiCert;
		}
		inline std::string apiKey() {
			return _apiKey;
		}
		inline void setCert(std::string val) {
			_apiCert = val;
			writeRegistryEnv("AYUPL_SSL_CERT", _apiCert);
		}
		inline void setKey(std::string val) {
			_apiKey = val;
			writeRegistryEnv("AYUPL_SSL_KEY", _apiKey);
		}

		inline bool consoleEnabled() {
			return _consoleEnabled;
		}
		inline void setConsoleEnabled(bool val) {
			_consoleEnabled = val;
			val ? writeRegistryEnv("AYUPL_CONSOLE", "1") : writeRegistryEnv("AYUPL_CONSOLE", "");
		}
		inline bool apiEnabled() {
			return _apiEnabled;
		}
		inline void setapiEnabled(bool val) {
			_apiEnabled = val;
			if (val) {
				writeRegistryEnv("AYUPL_PORT", "8081");
				writeRegistryEnv("AYUPL_HOST", "127.0.0.1");
			}
			else {
				writeRegistryEnv("AYUPL_PORT", "");
				writeRegistryEnv("AYUPL_HOST", "");
			}
		}
		static bool writeRegistryEnv(const std::string &name, const std::string &value) {
			const auto wideName = QString::fromStdString(name);
			const auto wideValue = QString::fromStdString(value);
			if (wideName.contains(QChar(0)) || wideValue.contains(QChar(0))) return false;
			auto key = HKEY();
			if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Environment", 0, nullptr, 0,
					KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return false;
			const auto namePtr = reinterpret_cast<LPCWSTR>(wideName.utf16());
			const auto result = value.empty()
				? RegDeleteValueW(key, namePtr)
				: RegSetValueExW(key, namePtr, 0, REG_SZ,
					reinterpret_cast<const BYTE*>(wideValue.utf16()),
					DWORD((wideValue.size() + 1) * sizeof(wchar_t)));
			RegCloseKey(key);
			if (result != ERROR_SUCCESS && !(value.empty() && result == ERROR_FILE_NOT_FOUND)) return false;
			if (!SetEnvironmentVariableW(namePtr, value.empty() ? nullptr
					: reinterpret_cast<LPCWSTR>(wideValue.utf16()))) return false;
			auto ignored = DWORD_PTR();
			SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0,
				reinterpret_cast<LPARAM>(L"Environment"), SMTO_ABORTIFHUNG, 1000, &ignored);
			return true;
		}
};
