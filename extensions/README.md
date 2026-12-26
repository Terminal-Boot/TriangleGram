# TriangleGram Plugin SDK v1

С помощью SDK можно создавать плагины TriangleGram без исходников клиента и Qt.

## Файлы SDK

- `TriangleGram/SourceFiles/plengine/trianglegram_plugin_api.h` — чистый C ABI (`<stdint.h>`, `<stddef.h>`), совместим с C, C++, Rust, Zig, MinGW, MSVC.
- `TriangleGram/SourceFiles/plengine/trianglegram_plugin.hpp` — header-only C++17 обёртка (`namespace tg`, макрос `TG_DECLARE_PLUGIN`).
- `extensions/sdk_example/` — готовый минимальный плагин с командами, контекстным меню и настройками.

## Быстрый старт (C++17)

```cpp
#include "plengine/trianglegram_plugin.hpp"

class MyPlugin final : public tg::Plugin {
public:
    tg::PluginMeta meta() const override {
        tg::PluginMeta m;
        m.id = "my_plugin";
        m.name = "My Plugin";
        m.author = "You";
        m.version = "1.0.0";
        m.description = "Описание плагина";
        return m;
    }

    tg::SettingsBuilder settings() const override {
        return tg::SettingsBuilder()
            .header("Настройки")
            .toggle("enabled", "Включить", true)
            .input("tag", "Тег", "[TG]", 32);
    }

    bool onLoad(tg::Host &h) override {
        h.addCommand(".ping", "Проверка", [&](const tg::CommandContext &) {
            h.showToast("Pong!");
            return tg::CommandAction::handled();
        });

        h.addMessageAction("Скопировать ID", [&](const tg::Message &msg) {
            h.copyToClipboard(std::to_string(msg.messageId));
            h.showToast("ID скопирован");
        });
        return true;
    }

    tg::OutgoingAction onOutgoing(const tg::OutgoingMessage &msg) override {
        if (!host().getBool("enabled", true)) {
            return tg::OutgoingAction::pass();
        }
        return tg::OutgoingAction::replace(host().getString("tag") + " " + msg.text);
    }
};

TG_DECLARE_PLUGIN(MyPlugin)
```

## Сборка плагина

```powershell
cmake -S extensions/sdk_example -B build-sdk-example -G "Visual Studio 17 2022" -A x64
cmake --build build-sdk-example --config Release
```

Скопируйте собранный `.dll` в папку `plugins/` рядом с `TriangleGram.exe` и перезапустите клиент (убедитесь, что включён локальный код-пароль).

## Возможности `tg::Host`

- **Команды чата**: `addCommand(".cmd", "описание", handler)` — перехват команд перед отправкой (можно обработать локально, заменить текст или пропустить).
- **Контекстное меню сообщений**: `addMessageAction("Название", handler)` или динамический `onContextMenu(msg, menu)`.
- **Настройки и хранилище**: `SettingsBuilder` (автоматический UI в Настройках → Плагины), `getBool / getInt / getString`, `setBool / setInt / setString`, `dataDir()`.
- **Действия клиента**: `showToast`, `copyToClipboard`, `openChat`, `sendMessage`, `sendToActiveChat`, `runOnMain`, `logInfo / logWarn / logError`.
- **Данные чата и аккаунта**: `selfInfo()`, `activeChat()`, `peerInfo(peerId)`.
- **События `tg::Plugin`**: `onLoad`, `onUnload`, `onSettingsChanged`, `onOutgoing`, `onIncoming`, `onFilter`, `onExcludeDeleted`, `onContextMenu`.
