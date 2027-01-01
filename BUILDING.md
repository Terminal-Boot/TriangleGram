# Сборка и выпуск TriangleGram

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

С теми же настройками Qt и API, что и выше, соберите клиент в чистом каталоге.

```powershell
cmake -S . -B out-signed -G "Ninja Multi-Config" -DCMAKE_CONFIGURATION_TYPES=Release "-DDESKTOP_APP_QT_ROOT=$qtRoot" -DDESKTOP_APP_DISABLE_CRASH_REPORTS=ON -DDESKTOP_APP_DISABLE_AUTOUPDATE=OFF "-DTRIANGLEGRAM_UPDATE_KEYS=$keys/public"
cmake --build out-signed --config Release --target TriangleGram
```

### Установщик

Установите Inno Setup 6 (проверено с 6.7.3). Для локальной проверки без подписи Windows выполните команду ниже. Упаковка проверяет версию, архитектуру, адрес GitHub Releases в клиенте и библиотеку Direct3D. Содержимое `Release/python` должно совпадать со списками файлов, которые CMake создал в `out-signed/TriangleGram`. Не запускайте клиент в каталоге сборки.

```powershell
python tools/github_release.py setup out-signed/Release build-output --unsigned
```

Запустите полученный `TriangleGram-Setup-<версия>-x64-unsigned.exe`. По умолчанию программа устанавливается для текущего пользователя в `%LOCALAPPDATA%\Programs\TriangleGram`. Удаление сохраняет профиль `tdata`. При переходе со сборки без обновлений или при замене корневого ключа установите новый клиент вручную.

Для выпуска настройте инструмент подписи `sha256` в Inno Setup и уберите `--unsigned`. Сертификат Authenticode подписывает установщик для Windows. Клиент проверяет пакеты обновлений отдельными ключами Ed25519.

### Перепаковка сохранённого ZIP

Для старой сборки можно использовать локальный архив, если сохранились исходный ZIP и его контрольная сумма. Пример для 7.4.7. В Developer PowerShell для x64 выполните команду из каталога исходников соответствующей версии. Укажите путь к библиотеке из Windows SDK.

```powershell
$zip = "TriangleGram-7.4.7-win-x64.zip"
$sha = "91a149c947507d06af7be1a5c9b76721ba3d0f394729e68175df1049500e335f"
$dll = "${env:ProgramFiles(x86)}\Windows Kits\10\Redist\D3D\x64\d3dcompiler_47.dll"
python tools/github_release.py setup-zip $zip build-output --sha256 $sha --d3d $dll --unsigned
```

Команда сверяет SHA-256 и версию клиента, проверяет состав Python, собирает `Updater.exe` и `TriangleGramStart.exe` из исходников и запускает Inno Setup. Содержимое `TriangleGram.exe` остаётся прежним. Ключи подписи и параметры Telegram API для этой операции не нужны.

При установке из ZIP можно включить дополнительную проверку для ярлыка на рабочем столе и отдельного пункта «TriangleGram (GitHub)» в меню «Пуск». Она открывает клиент сразу, запрашивает `win-x64.txt` у GitHub через системный прокси Windows и предлагает открыть страницу релиза при наличии новой версии. Прямой запуск `TriangleGram.exe` обходит дополнительную проверку. Встроенный механизм скачивания и проверки подписи работает независимо от этой опции.

### Публикация обновлений

Для существующей аудитории используйте ключ выпуска, которому доверяют установленные клиенты. Независимый комплект ключей не подходит для продолжения опубликованной цепочки.

Подготовьте следующую версию командой `python TriangleGram/build/set_version.py 7.4.8` после добавления строки с номером версии и описанием в `changelog.txt` (UTF-8 без BOM). Пересоберите приложение. На машине с ключом выпуска подготовьте новый каталог артефактов и проверьте установщик.

```powershell
python tools/github_release.py pack out-signed/Release $keys release-assets
python tools/github_release.py setup out-signed/Release release-assets
```

Установите GitHub CLI, авторизуйтесь и убедитесь, что тег выпуска (например, `v7.4.8`) уже опубликован в Terminal-Boot/TriangleGram. Сохраните описание изменений в `notes.md`. Команда ниже **публикует новый релиз** и добавляет в описание ссылку на установщик. Для выпуска без Authenticode укажите `--unsigned` у обеих команд `setup` и `publish`.

```powershell
python tools/github_release.py publish release-assets notes.md
```

Команда `pack` сохраняет рядом с проверенным пакетом файл `.sha256`. Оставьте его в каталоге до публикации. Команда `publish` сверит хеш перед загрузкой. В выпуск попадут установщик, `win-x64.txt`, подписанный пакет `td-update-win-x64-<номер>` и `SHA256SUMS.txt`. Команда не заменяет существующий релиз. Клиент запрашивает номер через `releases/latest/download/`, скачивает пакет только для более новой версии и проверяет подпись, платформу и версию перед распаковкой. Установка завершается при перезапуске.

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
