// Copyright @Radolyn, 2026
#pragma once

#include "api/api_common.h"
#include "data/data_types.h"
#include "main/main_session.h"
#include "history/history.h"

namespace TriangleGramForward {

bool isForwarding(const PeerId &id, const Main::Session &session);
void cancelForward(const PeerId &id, const Main::Session &session);
void cancelAll(const Main::Session &session);
std::pair<QString, QString> stateName(const PeerId &id, const Main::Session &session);
bool isTriForwardNeeded(const std::vector<not_null<HistoryItem*>> &items);
bool isTriForwardNeeded(not_null<HistoryItem*> item);
bool isFullTriForwardNeeded(not_null<HistoryItem*> item);
void intelligentForward(not_null<Main::Session*> session, const Api::SendAction &action, const Data::ResolvedForwardDraft &draft);
void forwardMessages(not_null<Main::Session*> session, const Api::SendAction &action, bool forwardState, const Data::ResolvedForwardDraft &draft);

}
