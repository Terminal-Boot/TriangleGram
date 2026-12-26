#include "plengine/plugin_settings_api.h"

namespace {

constexpr char Schema[] = R"({
 "name":"Пример настроек",
 "author":"TriangleGram",
 "version":"1.0",
 "minClientVersion":7004004,
 "items":[
  {"type":"header","title":"Основные"},
  {"type":"switch","key":"enabled","title":"Включить функцию","default":true},
  {"type":"input","key":"prefix","title":"Префикс","description":"Текст сохраняется отдельно для этого плагина","default":"TriangleGram","maxLength":64},
  {"type":"selector","key":"mode","title":"Режим","options":["Компактный","Подробный"],"default":0},
  {"type":"divider"},
  {"type":"text","title":"Изменения сохраняются автоматически. Кнопка сброса возвращает значения по умолчанию."}
 ]
})";

const TriangleGramPluginSettingsV1 Settings = {
	sizeof(TriangleGramPluginSettingsV1), 1, Schema, sizeof(Schema) - 1, nullptr,
};

}

extern "C" __declspec(dllexport) const TriangleGramPluginSettingsV1 *
TG_PLUGIN_SETTINGS_CALL trianglegramPluginSettingsV1() {
	return &Settings;
}
