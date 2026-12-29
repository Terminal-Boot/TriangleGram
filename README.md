# TriangleGram 7.4.4

Неофициальный настольный клиент Telegram на C++ и Qt. В этом репозитории опубликованы исходники, ресурсы интерфейса, движок плагинов и сценарии сборки. При первом запуске на чистой системе нужно войти в свой аккаунт.

## Сборка для Windows x64

1. Установите Visual Studio 2022 с компонентами C++ для настольных приложений, Windows SDK, CMake 3.25 или новее, Ninja и Python 3.12. Откройте Developer PowerShell для x64 в корне репозитория.
2. Подготовьте зависимости. Базовые сценарии находятся в [TriangleGram/build/prepare](TriangleGram/build/prepare/). Сборка ожидает окружение Python в `../ThirdParty/python/Scripts` и библиотеки в `../Libraries/win64`. Для встроенного Python нужны `python312/include`, `python312/libs/python312.lib` и чистый дистрибутив в `python312/embed` внутри каталога библиотек. Эти внешние зависимости нужно подготовить отдельно.
3. [Зарегистрируйте своё приложение](https://my.telegram.org/apps). Перед первой конфигурацией задайте локальные переменные окружения `TDESKTOP_API_ID` и `TDESKTOP_API_HASH`. CMake сохраняет значения в каталоге сборки. Не публикуйте этот каталог.
4. Выполните команды ниже. В примере используется подготовленная сборка Qt 5.15.19.

```powershell
$env:QT = "5.15.19"
$qtRoot = (Resolve-Path "../Libraries/win64/Qt-5.15.19-release").Path
cmake -S . -B out-release -G "Ninja Multi-Config" -DCMAKE_CONFIGURATION_TYPES=Release "-DDESKTOP_APP_QT_ROOT=$qtRoot" -DDESKTOP_APP_DISABLE_CRASH_REPORTS=ON -DDESKTOP_APP_DISABLE_AUTOUPDATE=ON
cmake --build out-release --config Release --target TriangleGram
```

Исполняемый файл появится в `out-release/Release`. Для работы плагинов оставьте рядом с ним подготовленную при сборке папку `python`.

Для упаковки x64 подготовьте отдельно `cmake/win_directx_helper/modules/x64/d3d/d3dcompiler_47.dll` версии `10.0.22621.3233` и установите `pywin32` в окружении Python для сборки. Без этой библиотеки обычная конфигурация CMake выдаёт предупреждение, а упаковка переносимой версии x64 завершается ошибкой.

## Автообновление из GitHub Releases (Windows x64)

Сборка выше предназначена для разработки. Для распространяемого клиента один раз создайте ключи в защищённом каталоге вне репозитория. Закрытые ключи хранятся без пароля. Сохраните резервную копию, уберите `root.pem` в офлайн-хранилище и ограничьте доступ к `release.pem`. В сборочную среду передавайте только каталог `public`. Повторная генерация ключей разорвёт цепочку обновления установленных клиентов.

```powershell
python -m pip install cryptography pywin32
$keys = "$HOME\TriangleGramSigning"
python tools/github_release.py init $keys
```

С теми же настройками Qt и API, что и выше, соберите клиент в чистом каталоге. При первом переходе со сборки без автообновления установите вручную `TriangleGram.exe`, `Updater.exe` и папку `python` из Release.

```powershell
cmake -S . -B out-signed -G "Ninja Multi-Config" -DCMAKE_CONFIGURATION_TYPES=Release "-DDESKTOP_APP_QT_ROOT=$qtRoot" -DDESKTOP_APP_DISABLE_CRASH_REPORTS=ON -DDESKTOP_APP_DISABLE_AUTOUPDATE=OFF "-DTRIANGLEGRAM_UPDATE_KEYS=$keys/public"
cmake --build out-signed --config Release --target TriangleGram
```

Для следующего выпуска создайте в корне `changelog.txt` в UTF-8 без BOM, если его ещё нет. Добавьте ровно одну строку для выпуска. Начните её с номера версии без отступа, затем поставьте пробел и напишите описание, например `7.4.5 Обновление клиента`. Затем обновите версию командой `python TriangleGram/build/set_version.py 7.4.5`, пересоберите приложение и подпишите результат на машине с ключом выпуска. Не запускайте клиент в каталоге сборки. Проверьте содержимое `python` перед упаковкой.

```powershell
python tools/github_release.py pack out-signed/Release $keys release-assets
```

Загрузите оба файла из нового каталога `release-assets` в черновик [релиза TriangleGram](https://github.com/Terminal-Boot/TriangleGram/releases), затем опубликуйте его как Latest. Не заменяйте пакет под тем же номером версии. Для 7.4.5 это `win-x64.txt` с числом `7004005` и подписанный `td-update-win-x64-7004005`. Клиент запрашивает номер через `releases/latest/download/`, скачивает пакет только для более новой версии и проверяет подпись, платформу и версию перед распаковкой. Установка завершается при перезапуске.

## Дополнительные службы

Собственные настройки внешних служб можно передать через переменные окружения при запуске. Они не требуются для сборки.

| Назначение | Переменные |
| --- | --- |
| Перевод | `TRIANGLEGRAM_TRANSLATE_API_KEY` |
| Дополнительный источник конфигурации | `TRIANGLEGRAM_REMOTE_PROJECT`, `TRIANGLEGRAM_REMOTE_API_KEY`, `TRIANGLEGRAM_REMOTE_APP_ID` |
| Сервер отчётов о сбоях | `TRIANGLEGRAM_CRASH_ENDPOINT` |
| Дополнительные сведения о профилях | `TRIANGLEGRAM_PROFILES_URL`, `TRIANGLEGRAM_PROFILES_FALLBACK_URL` |
| Дополнительные переводы интерфейса | `TRIANGLEGRAM_LANGUAGES_URL` |
| Бот для запроса даты регистрации | `TRIANGLEGRAM_DATE_BOT_ID`, `TRIANGLEGRAM_DATE_BOT_USERNAME` |

## Публикация

Для передачи исходников используйте архив коммита. Для распространения готового приложения собирайте пакет в чистом каталоге. В рабочей папке запущенного клиента могут храниться данные входа, журналы и настройки. Не отправляйте её целиком.

Проверка правил упаковки на Windows требует Python, CMake, Ninja и 7-Zip в `PATH`.

```powershell
python tools/test_package_privacy.py
```

## Лицензия

[GNU GPL версии 3 или более поздней](LICENSE). Условия, исключения и сведения об авторах приведены в [LEGAL](LEGAL) и [NOTICES.md](NOTICES.md).
