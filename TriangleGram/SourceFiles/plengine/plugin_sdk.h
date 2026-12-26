#pragma once

#include "TriangleGramLegacyPlugin.h"
#include "ExternSharedVariables.h"
#include "plengine/trianglegram_plugin_api.h"

#include <QtCore/QString>

class History;
class HistoryItem;

namespace Ui {
class PopupMenu;
}

namespace PLEngine {

bool RegisterSdkPlugin(
	const QString &file,
	const TriangleGramPluginV1 *api,
	PluginData &outData);

void RevokeSdkPlugins();

bool DispatchSdkOutgoingMessage(
	not_null<History*> history,
	MsgId replyToId,
	QString &text);

void DispatchSdkIncomingMessage(not_null<HistoryItem*> item);

FilteredState DispatchSdkFilterMessage(not_null<HistoryItem*> item);

bool DispatchSdkExcludeDeleted(not_null<HistoryItem*> item);

void DispatchSdkContextMenu(
	not_null<Ui::PopupMenu*> menu,
	HistoryItem *item);

}
