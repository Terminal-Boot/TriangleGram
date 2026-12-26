#include "plengine/trianglegram_plugin.hpp"

#include <algorithm>
#include <cctype>

class SdkExamplePlugin final : public tg::Plugin {
public:
	tg::PluginMeta meta() const override {
		tg::PluginMeta m;
		m.id = "sdk_example";
		m.name = "SDK Example";
		m.author = "TriangleGram";
		m.version = "1.0.0";
		m.description = "Пример плагина на новом TriangleGram Plugin SDK v1 (команды, меню сообщений, настройки)";
		m.minClientVersion = 7004004;
		return m;
	}

	tg::SettingsBuilder settings() const override {
		return tg::SettingsBuilder()
			.header("Основные")
			.toggle("enabled", "Включить префикс исходящих", false)
			.input("prefix", "Префикс сообщений", "[TG]", 64, "Добавляется перед каждым исходящим сообщением")
			.selector("caseMode", "Регистр в .echo", { "Без изменений", "ВЕРХНИЙ", "нижний" }, 0)
			.divider()
			.text("Доступные команды: .shrug, .echo <текст>, .me");
	}

	bool onLoad(tg::Host &h) override {
		h.addCommand(".shrug", "Отправить ¯\\_(ツ)_/¯", [&](const tg::CommandContext &ctx) {
			const auto text = ctx.args.empty()
				? std::string("¯\\_(ツ)_/¯")
				: (ctx.args + " ¯\\_(ツ)_/¯");
			return tg::CommandAction::replace(text);
		});

		h.addCommand(".echo", "Повторить текст с учётом регистра", [&](const tg::CommandContext &ctx) {
			if (ctx.args.empty()) {
				h.showToast("Использование: .echo <текст>");
				return tg::CommandAction::handled();
			}
			auto out = ctx.args;
			const auto mode = h.getInt("caseMode", 0);
			if (mode == 1) {
				std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
					return static_cast<char>(std::toupper(c));
				});
			} else if (mode == 2) {
				std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
					return static_cast<char>(std::tolower(c));
				});
			}
			return tg::CommandAction::replace(out);
		});

		h.addCommand(".me", "Показать информацию о текущем аккаунте", [&](const tg::CommandContext &) {
			if (const auto self = h.selfInfo()) {
				h.showToast("Вы: " + self->name + " (ID: " + std::to_string(self->bareId) + ")");
			}
			return tg::CommandAction::handled();
		});

		h.addMessageAction("Скопировать ID и текст (SDK)", [&](const tg::Message &msg) {
			const auto summary = "msg=" + std::to_string(msg.messageId)
				+ " peer=" + std::to_string(msg.peerBareId)
				+ " from=" + msg.senderName
				+ (msg.text.empty() ? "" : ("\n" + msg.text));
			h.copyToClipboard(summary);
			h.showToast("Информация о сообщении скопирована");
		});

		h.logInfo("SDK Example loaded");
		return true;
	}

	tg::OutgoingAction onOutgoing(const tg::OutgoingMessage &msg) override {
		if (!host().getBool("enabled", false)) {
			return tg::OutgoingAction::pass();
		}
		const auto prefix = host().getString("prefix");
		if (prefix.empty()) {
			return tg::OutgoingAction::pass();
		}
		return tg::OutgoingAction::replace(prefix + " " + msg.text);
	}
};

TG_DECLARE_PLUGIN(SdkExamplePlugin)
