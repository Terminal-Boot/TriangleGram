// Copyright @Radolyn, 2026
#pragma once

#include "trianglegram/data/entities.h"

class History;

namespace TriangleGramMessages {

void requestDeletedMessagesRestore(not_null<History*> history);
bool isStoredDeletedMessage(not_null<HistoryItem*> item);
void forgetDeletedMessagesRestore(History *history);

void addEditedMessage(not_null<HistoryItem *> item);
std::vector<TriangleGramMessageBase> getEditedMessages(not_null<HistoryItem*> item, ID minId, ID maxId, int totalLimit);
std::vector<TriangleGramMessageBase> getEditedMessages(ID userId, ID dialogId, ID messageId, ID minId, ID maxId, int totalLimit);
bool hasRevisions(not_null<HistoryItem*> item);

void addDeletedMessage(not_null<HistoryItem*> item);
std::vector<TriangleGramMessageBase> getDeletedMessages(not_null<PeerData*> peer, ID topicId, ID minId, ID maxId, int totalLimit, const QString &searchQuery = QString());
std::vector<TriangleGramMessageBase> getDeletedMessages(ID userId, ID dialogId, ID topicId, ID minId, ID maxId, int totalLimit, const QString &searchQuery);
bool hasDeletedMessages(not_null<PeerData*> peer, ID topicId);
void removeDeletedMessage(not_null<HistoryItem*> item);
void clearDeletedMessages(not_null<PeerData*> peer, ID topicId);

}
